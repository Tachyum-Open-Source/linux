// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum, Inc.
 *
 * Generation-based ASID allocator, modelled on arch/riscv/mm/context.c.
 *
 * The hardware kasid CSR holds a TACHYUM_ASID_BITS-wide ASID.  A plain
 * monotonic counter wraps after 2^TACHYUM_ASID_BITS mm creations and would
 * then hand the same ASID to two live address spaces with nothing flushing
 * the stale translations (memory corruption + cross-process information
 * leak).  Instead we keep a bitmap of in-use ASIDs plus a rollover
 * "generation": when the ASID space is exhausted we bump the generation,
 * clear the bitmap, preserve the ASIDs currently active/reserved on each
 * CPU, and force every CPU to flush its TLB before it next runs a user mm.
 */

#include <linux/bitops.h>
#include <linux/cpumask.h>
#include <linux/mm.h>
#include <linux/percpu.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <asm/tlbflush.h>
#include <asm/mmu_context.h>

extern u64 tachyum_mmu_opts;

/*
 * Point kummu at the always-empty reserved_pg_dir.  Reset leaves the
 * register as garbage and nothing else writes it before the first
 * switch_mm(), so every CPU must call this on bringup or an early
 * kernel-mode uaccess walks a random root (with random PWL bits).
 */
void kummu_set_reserved(void)
{
	csr_write(kummu, FIELD_PREP(xUMMU_PA, virt_to_pfn(reserved_pg_dir)) | tachyum_mmu_opts);
}

static unsigned long num_asids;

static atomic_long_t current_version;

static DEFINE_RAW_SPINLOCK(context_lock);
static cpumask_t context_tlb_flush_pending;
static unsigned long *context_asid_map;

static DEFINE_PER_CPU(atomic_long_t, active_context);
static DEFINE_PER_CPU(unsigned long, reserved_context);

static bool check_update_reserved_context(unsigned long cntx,
					  unsigned long newcntx)
{
	int cpu;
	bool hit = false;

	/*
	 * Iterate over the set of reserved CONTEXT looking for a match.
	 * If we find one, then we can update our mm to use new CONTEXT
	 * (i.e. the same CONTEXT in the current_version) but we can't
	 * exit the loop early, since we need to ensure that all copies
	 * of the old CONTEXT are updated to reflect the mm. Failure to do
	 * so could result in us missing the reserved CONTEXT in a future
	 * version.
	 */
	for_each_possible_cpu(cpu) {
		if (per_cpu(reserved_context, cpu) == cntx) {
			hit = true;
			per_cpu(reserved_context, cpu) = newcntx;
		}
	}

	return hit;
}

static void __flush_context(void)
{
	int i;
	unsigned long cntx;

	/* Must be called with context_lock held */
	lockdep_assert_held(&context_lock);

	/* Update the list of reserved ASIDs and the ASID bitmap. */
	bitmap_zero(context_asid_map, num_asids);

	/* Mark already active ASIDs as used */
	for_each_possible_cpu(i) {
		cntx = atomic_long_xchg_relaxed(&per_cpu(active_context, i), 0);
		/*
		 * If this CPU has already been through a rollover, but
		 * hasn't run another task in the meantime, we must preserve
		 * its reserved CONTEXT, as this is the only trace we have of
		 * the process it is still running.
		 */
		if (cntx == 0)
			cntx = per_cpu(reserved_context, i);

		__set_bit(cntx2asid(cntx), context_asid_map);
		per_cpu(reserved_context, i) = cntx;
	}

	/* Mark ASID #0 as used because it is used at boot-time */
	__set_bit(0, context_asid_map);

	/* Queue a TLB invalidation for each CPU on next context-switch */
	cpumask_setall(&context_tlb_flush_pending);
}

static unsigned long __new_context(struct mm_struct *mm)
{
	static u32 cur_idx = 1;
	unsigned long cntx = atomic_long_read(&mm->context.id);
	unsigned long asid, ver = atomic_long_read(&current_version);

	/* Must be called with context_lock held */
	lockdep_assert_held(&context_lock);

	if (cntx != 0) {
		unsigned long newcntx = ver | cntx2asid(cntx);

		/*
		 * If our current CONTEXT was active during a rollover, we
		 * can continue to use it and this was just a false alarm.
		 */
		if (check_update_reserved_context(cntx, newcntx))
			return newcntx;

		/*
		 * We had a valid CONTEXT in a previous life, so try to
		 * re-use it if possible.
		 */
		if (!__test_and_set_bit(cntx2asid(cntx), context_asid_map))
			return newcntx;
	}

	/*
	 * Allocate a free ASID. If we can't find one then increment
	 * current_version and flush all ASIDs.
	 */
	asid = find_next_zero_bit(context_asid_map, num_asids, cur_idx);
	if (asid != num_asids)
		goto set_asid;

	/* We're out of ASIDs, so increment current_version */
	ver = atomic_long_add_return_relaxed(BIT(TACHYUM_ASID_BITS), &current_version);

	/* Flush everything  */
	__flush_context();

	/* We have more ASIDs than CPUs, so this will always succeed */
	asid = find_next_zero_bit(context_asid_map, num_asids, 1);

set_asid:
	__set_bit(asid, context_asid_map);
	cur_idx = asid;
	return asid | ver;
}

static void set_mm(struct mm_struct *mm, unsigned int cpu)
{
	unsigned long flags;
	bool need_flush_tlb = false;
	unsigned long cntx, old_active_cntx;

	cntx = atomic_long_read(&mm->context.id);

	/*
	 * If our active_context is non-zero and the context matches the
	 * current_version, then we update the active_context entry with a
	 * relaxed cmpxchg.
	 *
	 * Following is how we handle racing with a concurrent rollover:
	 *
	 * - We get a zero back from the cmpxchg and end up waiting on the
	 *   lock. Taking the lock synchronises with the rollover and so
	 *   we are forced to see the updated version.
	 *
	 * - We get a valid context back from the cmpxchg then we continue
	 *   using old ASID because __flush_context() would have marked ASID
	 *   of active_context as used and next context switch we will
	 *   allocate new context.
	 */
	old_active_cntx = atomic_long_read(&per_cpu(active_context, cpu));
	if (old_active_cntx &&
	    (cntx2version(cntx) == atomic_long_read(&current_version)) &&
	    atomic_long_cmpxchg_relaxed(&per_cpu(active_context, cpu),
					old_active_cntx, cntx))
		goto switch_mm_fast;

	raw_spin_lock_irqsave(&context_lock, flags);

	/* Check that our ASID belongs to the current_version. */
	cntx = atomic_long_read(&mm->context.id);
	if (cntx2version(cntx) != atomic_long_read(&current_version)) {
		cntx = __new_context(mm);
		atomic_long_set(&mm->context.id, cntx);
	}

	if (cpumask_test_and_clear_cpu(cpu, &context_tlb_flush_pending))
		need_flush_tlb = true;

	atomic_long_set(&per_cpu(active_context, cpu), cntx);

	raw_spin_unlock_irqrestore(&context_lock, flags);

switch_mm_fast:
	csr_write(kasid, cntx2asid(cntx));
	csr_write(kummu, FIELD_PREP(xUMMU_PA, virt_to_pfn(mm->pgd)) | tachyum_mmu_opts);

	if (need_flush_tlb)
		local_flush_tlb_all();
}

void switch_mm(struct mm_struct *prev, struct mm_struct *next,
	struct task_struct *task)
{
	unsigned int cpu;

	if (unlikely(prev == next))
		return;

	/*
	 * Mark the current MM context as inactive, and the next as
	 * active.  This is at least used by the icache flushing
	 * routines in order to determine who should be flushed.
	 *
	 * The mm_cpumask footmark is left set across switches (never
	 * cleared for prev): with ASIDs a lazily-flushed stale entry can
	 * outlive the switch, so a later flush_tlb_mm() must still reach
	 * every CPU that ran the mm.
	 */
	cpu = smp_processor_id();
	cpumask_set_cpu(cpu, mm_cpumask(next));

	set_mm(next, cpu);
}

static int __init asids_init(void)
{
	BUILD_BUG_ON(TACHYUM_ASID_BITS != TACHYUM_KASID_ASID_LEN);

	num_asids = 1UL << TACHYUM_ASID_BITS;

	/*
	 * We must have more ASIDs than CPUs so that __new_context() can
	 * always find a free ASID after a rollover.  With a 20-bit ASID
	 * space this holds on any real configuration.
	 */
	BUG_ON(num_asids <= (2 * num_possible_cpus()));

	atomic_long_set(&current_version, BIT(TACHYUM_ASID_BITS));

	context_asid_map = bitmap_zalloc(num_asids, GFP_KERNEL);
	if (!context_asid_map)
		panic("Failed to allocate bitmap for %lu ASIDs\n", num_asids);

	/* ASID #0 is reserved for the kernel / init_mm at boot time. */
	__set_bit(0, context_asid_map);

	pr_info("ASID allocator using %u bits (%lu entries)\n",
		TACHYUM_ASID_BITS, num_asids);

	return 0;
}
early_initcall(asids_init);
