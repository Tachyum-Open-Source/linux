/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2020 Tachyum, Inc
 *
 *   This program is free software; you can redistribute it and/or
 *   modify it under the terms of the GNU Genera	 Public License
 *   as published by the Free Software Foundation, version 2.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 */

#ifndef _ASM_TACHYUM_TLBFLUSH_H
#define _ASM_TACHYUM_TLBFLUSH_H

#include <linux/kconfig.h>
#include <linux/mm_types.h>
#include <linux/hardirq.h>
#include <linux/log2.h>
#include <asm/smp.h>
#include <asm/page.h>
#include <asm/purge.h>
#include <asm/stats.h>

/*
 *	TLB Invalidation
 *	================
 *
 *	This header file implements the low-level TLB invalidation routines
 *	(sometimes referred to as "flushing" in the kernel) for Prodigy.
 *
 *	Every invalidation operation uses the following template:
 *
 *	  // Ensure prior page-table updates have completed
 *	  // Invalidate the TLB
 *	  // Ensure the TLB invalidation has completed
 *      if (invalidated kernel mappings)
 *	  // Discard any instructions fetched from the old mapping
 *
 *
 *	The following functions form part of the "core" TLB invalidation API,
 *	as documented in Documentation/core-api/cachetlb.rst:
 *
 *	flush_tlb_all()
 *		Invalidate the entire TLB (kernel + user) on all CPUs
 *
 *	flush_tlb_mm(mm)
 *		Invalidate an entire user address space on all CPUs.
 *		The 'mm' argument identifies the ASID to invalidate.
 *
 *	flush_tlb_range(vma, start, end)
 *		Invalidate the virtual-address range '[start, end)' on all
 *		CPUs for the user address space corresponding to 'vma->mm'.
 *		Note that this operation also invalidates any walk-cache
 *		entries associated with translations for the specified address
 *		range.
 *
 *	flush_tlb_kernel_range(start, end)
 *		Same as flush_tlb_range(..., start, end), but applies to
 *		kernel mappings rather than a particular user address space.
 *		Whilst not explicitly documented, this function is used when
 *		unmapping pages from vmalloc/io space.
 *
 *	flush_tlb_page(vma, addr)
 *		Invalidate a single user mapping for address 'addr' in the
 *		address space corresponding to 'vma->mm'.  Note that this
 *		operation only invalidates a single, last-level page-table
 *		entry and therefore does not affect any walk-caches.
 *
 *
 *	Next, we have some undocumented invalidation routines that you probably
 *	don't want to call unless you know what you're doing:
 *
 *	local_flush_tlb_all()
 *		Same as flush_tlb_all(), but only applies to the calling CPU.
 *
 *	__flush_tlb_range(vma, start, end, stride, last_level)
 *		Invalidate the virtual-address range '[start, end)' on all
 *		CPUs for the user address space corresponding to 'vma->mm'.
 *		The invalidation operations are issued at a granularity
 *		determined by 'stride' and only affect any walk-cache entries
 *		if 'last_level' is equal to false.
 *
 *
 *	Finally, take a look at asm/tlb.h to see how tlb_flush() is implemented
 *	on top of these routines, since that is our interface to the mmu_gather
 *	API as used by munmap() and friends.
 */

/* TODO: sync stats with use-cases */

#define FLUSH_WHOLE_RANGE		(~0UL)

#define PURGESTAT_GLOBAL		(1 << 0)

#define PURGESTAT_SCOPE_USER		(1 << 1)
#define PURGESTAT_SCOPE_KERNEL		(1 << 2)
#define PURGESTAT_SCOPE_ENTIRE		(PURGESTAT_SCOPE_USER | PURGESTAT_SCOPE_KERNEL)
#define PURGESTAT_SCOPE__MASK		(PURGESTAT_SCOPE_USER | PURGESTAT_SCOPE_KERNEL)

#define PURGESTAT_RANGE_WHOLE		(1 << 3)
#define PURGESTAT_RANGE_P2N		(1 << 4)
#define PURGESTAT_RANGE__MASK		(PURGESTAT_RANGE_WHOLE | PURGESTAT_RANGE_P2N)

static inline void purgestat_inc(u32 stats, u32 stride, u32 p2n)
{
	u8 locality_id = PSTATID_LOCALITY_LOCAL;
	u8 scope_id = PSTATID_SCOPE_ENTIRE;
	u8 range_id = PSTATID_RANGE_WHOLE;

	if (stats & PURGESTAT_GLOBAL)
		locality_id = PSTATID_LOCALITY_GLOBAL;

	if ((stats & PURGESTAT_SCOPE__MASK) == PURGESTAT_SCOPE_KERNEL)
		scope_id = PSTATID_SCOPE_KERNEL;
	else if ((stats & PURGESTAT_SCOPE__MASK) == PURGESTAT_SCOPE_USER)
		scope_id = PSTATID_SCOPE_USER;

	// XXX the mapping below only makes sense for 4k. It should be tweaked for 64k case
	if ((stats & PURGESTAT_RANGE__MASK) == PURGESTAT_RANGE_P2N) {
		if (stride == PURGE_SZ_0)
			range_id = PSTATID_RANGE_PURGE_SZ_0;
		else if (stride == PURGE_SZ_1)
			range_id = PSTATID_RANGE_PURGE_SZ_1;
		else if (stride == PURGE_SZ_2)
			range_id = PSTATID_RANGE_PURGE_SZ_2;
		add_cpu_stat(purge[locality_id][scope_id][range_id].purgesz_cnt, (1 << p2n));
	}

	inc_cpu_stat(purge[locality_id][scope_id][range_id].insn_cnt);
}

#define tlbflush_gen(impact, stats)								\
static inline void __tlbflush_user_##impact##_whole(u32 asid)					\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_USER | PURGESTAT_RANGE_WHOLE, 0, 0);		\
	purge_user_##impact##_whole(asid);							\
}												\
static inline void __tlbflush_user_##impact##_p2n(u32 asid, u64 start, u64 p2n, u64 stride)	\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_USER | PURGESTAT_RANGE_P2N, stride, p2n);	\
	purge_user_##impact##_p2n(asid, start, p2n, stride);					\
}												\
static inline void __tlbflush_user_##impact##_single(u32 asid, u64 start, u64 stride)		\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_USER | PURGESTAT_RANGE_P2N, stride, 0);		\
	purge_user_##impact##_p2n(asid, start, 0, stride);					\
}												\
static inline void __tlbflush_kernel_##impact##_whole(void)					\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_KERNEL | PURGESTAT_RANGE_WHOLE, 0, 0);		\
	purge_kernel_##impact##_whole();							\
}												\
static inline void __tlbflush_kernel_##impact##_p2n(u64 start, u64 p2n, u64 stride)		\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_KERNEL | PURGESTAT_RANGE_P2N, stride, p2n);	\
	purge_kernel_##impact##_p2n(start, p2n, stride);					\
}												\
static inline void __tlbflush_kernel_##impact##_single(u64 start, u64 stride)			\
{												\
	purgestat_inc((stats) | PURGESTAT_SCOPE_KERNEL | PURGESTAT_RANGE_P2N, stride, 0);	\
	purge_kernel_##impact##_p2n(start, 0, stride);						\
}												\
static inline void __tlbflush_user_##impact(u32 asid, u64 start, u64 end, u64 page_sz, u64 purge_sz_id)	\
{												\
	if (end == FLUSH_WHOLE_RANGE)								\
		__tlbflush_user_##impact##_whole(asid);						\
	else if (IS_ENABLED(CONFIG_TACHYUM_SUPPORT_P2N)						\
			&& RANGE_IS_P2N(start, end, page_sz))					\
		__tlbflush_user_##impact##_p2n(asid, start,					\
			RANGE_TO_P2N(start, end, page_sz), purge_sz_id);			\
	else if (RANGE_IN_THRESHOLD(start, end, page_sz))					\
		do {										\
			__tlbflush_user_##impact##_single(asid, start, purge_sz_id);		\
			start += page_sz;							\
		} while (start < end);								\
	else											\
		__tlbflush_user_##impact##_whole(asid);						\
}												\
static inline void __tlbflush_kernel_##impact(u64 start, u64 end, u64 page_sz, u64 purge_sz_id)	\
{												\
	if (end == FLUSH_WHOLE_RANGE)								\
		__tlbflush_kernel_##impact##_whole();						\
	else if (IS_ENABLED(CONFIG_TACHYUM_SUPPORT_P2N)						\
			&& RANGE_IS_P2N(start, end, page_sz))					\
		__tlbflush_kernel_##impact##_p2n(start, 					\
			RANGE_TO_P2N(start, end, page_sz), purge_sz_id);			\
	else if (RANGE_IN_THRESHOLD(start, end, page_sz))					\
		do {										\
			__tlbflush_kernel_##impact##_single(start, purge_sz_id);		\
			start += page_sz;							\
		} while (start < end);								\
	else											\
		__tlbflush_kernel_##impact##_whole();						\
}

tlbflush_gen(local, 0)
tlbflush_gen(global, PURGESTAT_GLOBAL)

static inline void __tlbflush_entire_local(void)
{
	purgestat_inc(PURGESTAT_SCOPE_ENTIRE | PURGESTAT_RANGE_WHOLE, 0, 0);
	purge_entire_local();
}

static inline void local_flush_tlb_all(void)
{
	__tlbflush_entire_local();
	inc_cpu_stat(local_flush_tlb_all);
}

static inline void local_flush_tlb_page(unsigned long page_addr)
{
	/* TODO: confirm this case, it seems to be used only in arch code */
	BUG_ON(!(page_addr >> 63)); // only comes for kernel pages during early fixmaps handling
	__tlbflush_kernel_local_single(page_addr, PURGE_SZ_0);
	inc_cpu_stat(local_flush_tlb_page);
}

#ifndef CONFIG_TACHYUM_IPI_TLBFLUSH

static inline void flush_tlb_all(void)
{
#ifdef CONFIG_SMP
	purgestat_inc(PURGESTAT_GLOBAL | PURGESTAT_SCOPE_ENTIRE | PURGESTAT_RANGE_WHOLE, 0, 0);
	purge_entire_global();
#else
	purgestat_inc(PURGESTAT_SCOPE_ENTIRE | PURGESTAT_RANGE_WHOLE, 0, 0);
	purge_entire_local();
#endif
	inc_cpu_stat(flush_tlb_all);
}

static inline void __flush_tlb_range(struct vm_area_struct *vma,
		u64 start, u64 end, u64 page_sz, u32 purge_sz_id)
{
	pid_t asid = cntx2asid(atomic_long_read(&vma->vm_mm->context.id));
#ifdef CONFIG_SMP
	struct cpumask *mask;
	unsigned int cpuid;

	mask = mm_cpumask(vma->vm_mm);
	if (cpumask_empty(mask))
		return;

	cpuid = get_cpu();
	if (cpumask_any_but(mask, cpuid) >= nr_cpu_ids)
		__tlbflush_user_local(asid, start, end, page_sz, purge_sz_id);
	else
		__tlbflush_user_global(asid, start, end, page_sz, purge_sz_id);
	put_cpu();
#else
	__tlbflush_user_local(asid, start, end, stride);
#endif
}

static inline void flush_tlb_range(struct vm_area_struct *vma, unsigned long start, unsigned long end)
{
	__flush_tlb_range(vma, start, end, PAGE_SIZE, PURGE_SZ_0);
	inc_cpu_stat(flush_tlb_range);
}

static inline void flush_tlb_page(struct vm_area_struct *vma, unsigned long addr)
{
	__flush_tlb_range(vma, addr, addr + PAGE_SIZE, PAGE_SIZE, PURGE_SZ_0);
	inc_cpu_stat(flush_tlb_page);
}

static inline void flush_tlb_mm(struct mm_struct *mm)
{
	u32 asid = cntx2asid(atomic_long_read(&mm->context.id));
#ifdef CONFIG_SMP
	struct cpumask *mask;
	unsigned int cpuid;

	mask = mm_cpumask(mm);
	if (cpumask_empty(mask))
		return;

	cpuid = get_cpu();
	if (cpumask_any_but(mask, cpuid) >= nr_cpu_ids)
		__tlbflush_user_local_whole(asid);
	else
		__tlbflush_user_global_whole(asid);
	put_cpu();
#else

	__tlbflush_user_local_whole(asid);
#endif
	inc_cpu_stat(flush_tlb_mm);
}

static inline void flush_tlb_kernel_range(unsigned long start,
		unsigned long end)
{
	__tlbflush_kernel_global(start, end, PAGE_SIZE, PURGE_SZ_0);
	inc_cpu_stat(flush_tlb_kernel_range);
}

#else /* !CONFIG_TACHYUM_IPI_TLBFLUSH */

#define IPI_TLBFLUSH_WAIT

#ifdef IPI_TLBFLUSH_WAIT
extern atomic64_t tachyum_global_tlb_count_lock;
extern atomic64_t tachyum_kernel_tlb_count_lock;
extern atomic64_t tachyum_user_tlb_count_lock;
#endif /* IPI_TLBFLUSH_WAIT */

extern u64 tachyum_kernel_tlb_start_addr;
extern u64 tachyum_kernel_tlb_end_addr;
extern u64 tachyum_kernel_tlb_stride;
extern u64 tachyum_user_tlb_start_addr;
extern u64 tachyum_user_tlb_end_addr;
extern u64 tachyum_user_tlb_asid;
extern u64 tachyum_user_tlb_stride;

static inline void tachyum_user_tlb_wait_to_request_ipi_purge(struct cpumask *in_mask, struct cpumask *out_mask)
{
#ifdef IPI_TLBFLUSH_WAIT
# if 1
	// Sanity check - this should not happen
	if (arch_irqs_disabled() && num_online_cpus() > 1)
		BUG();
# endif
	/* Acquire lock */
	while (atomic64_cmpxchg(&tachyum_user_tlb_count_lock, 0L, ~(0UL)) != 0)
		cpu_relax();
	/*
	 * Snapshot the target set, restricted to online CPUs.  mm_cpumask is a
	 * footmark that is never cleared (see switch_mm()), so it can name CPUs
	 * that have since gone offline via hotplug.  Such a CPU never services
	 * the purge IPI, so counting it here would leave the count-lock forever
	 * non-zero -- hanging tachyum_user_tlb_wait_ipi_complete() and, because
	 * the lock stays held, deadlocking every later user TLB flush.
	 */
	cpumask_and(out_mask, in_mask, cpu_online_mask);
	atomic64_set(&tachyum_user_tlb_count_lock, cpumask_weight(out_mask));
#else
	/* Take copy of current cpumask (online CPUs only, see above) */
	cpumask_and(out_mask, in_mask, cpu_online_mask);
#endif
}

static inline void tachyum_user_tlb_core_completed_ipi_purge(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	atomic64_sub(1, &tachyum_user_tlb_count_lock);
#endif
}

/*
 * Block until every CPU targeted by the just-issued shootdown has serviced
 * its purge IPI and decremented the count-lock back to zero.  Without this
 * the flusher returns while remote CPUs may still hold stale translations
 * (including writable mappings of freed pages), which is a use-after-free /
 * data-corruption window for callers such as rmap unmap, mprotect and vfree
 * that require remote TLBs to be clean on return.  Only reached with IRQs
 * enabled (see the arch_irqs_disabled() BUG in the acquire helpers), so a
 * remote CPU is always able to service the IPI while we spin here.
 */
static inline void tachyum_user_tlb_wait_ipi_complete(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	while (atomic64_read(&tachyum_user_tlb_count_lock) != 0)
		cpu_relax();
#endif
}

static inline void tachyum_user_tlb_set_remote_purge_info(u64 start, u64 end, u32 asid, u64 stride)
{
	tachyum_user_tlb_start_addr = start;
	tachyum_user_tlb_end_addr = end;
	tachyum_user_tlb_asid = asid;
	tachyum_user_tlb_stride = stride;
}

static inline void tachyum_global_tlb_wait_to_request_ipi_purge(void)
{
#ifdef IPI_TLBFLUSH_WAIT
# if 1
	// Sanity check - this should not happen
	if (arch_irqs_disabled() && num_online_cpus() > 1)
		BUG();
# endif
	while (atomic64_cmpxchg(&tachyum_global_tlb_count_lock, 0L, num_online_cpus()) != 0)
		cpu_relax();
#endif
}

static inline void tachyum_global_tlb_core_completed_ipi_purge(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	atomic64_sub(1, &tachyum_global_tlb_count_lock);
#endif
}

/* See tachyum_user_tlb_wait_ipi_complete(). */
static inline void tachyum_global_tlb_wait_ipi_complete(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	while (atomic64_read(&tachyum_global_tlb_count_lock) != 0)
		cpu_relax();
#endif
}

static inline void tachyum_kernel_tlb_wait_to_request_ipi_purge(void)
{
#ifdef IPI_TLBFLUSH_WAIT
# if 1
	// Sanity check - this should not happen
	if (arch_irqs_disabled() && num_online_cpus() > 1)
		BUG();
# endif
	while (atomic64_cmpxchg(&tachyum_kernel_tlb_count_lock, 0L, num_online_cpus()) != 0)
		cpu_relax();
#endif
}

static inline void tachyum_kernel_tlb_core_completed_ipi_purge(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	atomic64_sub(1, &tachyum_kernel_tlb_count_lock);
#endif
}

/* See tachyum_user_tlb_wait_ipi_complete(). */
static inline void tachyum_kernel_tlb_wait_ipi_complete(void)
{
#ifdef IPI_TLBFLUSH_WAIT
	while (atomic64_read(&tachyum_kernel_tlb_count_lock) != 0)
		cpu_relax();
#endif
}

static inline void tachyum_kernel_tlb_set_remote_purge_info(u64 start, u64 end, u64 stride)
{
	tachyum_kernel_tlb_start_addr = start;
	tachyum_kernel_tlb_end_addr = end;
	tachyum_kernel_tlb_stride = stride;
}

static inline void ipi_flush_tlb_all(void)
{
	__tlbflush_entire_local();
	tachyum_global_tlb_core_completed_ipi_purge();
}

static inline void flush_tlb_all(void)
{
#ifdef CONFIG_SMP
	tachyum_global_tlb_wait_to_request_ipi_purge();
	__tlbflush_entire_local();
	tachyum_global_tlb_core_completed_ipi_purge();
	smp_send_flush_tlb_all();
	tachyum_global_tlb_wait_ipi_complete();
#else
	__tlbflush_entire_local();
#endif
	inc_cpu_stat(flush_tlb_all);
}

static inline void ipi_flush_tlb_user_range(void)
{
	// XXX use of PAGE_SIZE is incorrect in the line below. we shoudl make mapping from stride_id to page_size
	__tlbflush_user_local(tachyum_user_tlb_asid, tachyum_user_tlb_start_addr, tachyum_user_tlb_end_addr, PAGE_SIZE, tachyum_user_tlb_stride);
	tachyum_user_tlb_core_completed_ipi_purge();
}

static inline void flush_tlb_mm(struct mm_struct *mm)
{
	u32 asid = cntx2asid(atomic_long_read(&mm->context.id));
#ifdef CONFIG_SMP
	struct cpumask *mask, tmp_mask;
	unsigned int cpuid;

	cpuid = get_cpu();
	mask = mm_cpumask(mm);
	if (!cpumask_empty(mask)) {
		if (cpumask_any_but(mask, cpuid) >= nr_cpu_ids)
			__tlbflush_user_local_whole(asid);
		else {
			tachyum_user_tlb_wait_to_request_ipi_purge(mask, &tmp_mask);
			tachyum_user_tlb_set_remote_purge_info(0, FLUSH_WHOLE_RANGE, asid, PURGE_SZ_0);
			if (cpumask_test_cpu(cpuid, &tmp_mask)) {
				__tlbflush_user_local_whole(asid);
				tachyum_user_tlb_core_completed_ipi_purge();
			}
			smp_send_flush_tlb_user_range(&tmp_mask);
			tachyum_user_tlb_wait_ipi_complete();
		}
	}
	put_cpu();

#else
	__tlbflush_user_local_whole(asid);
#endif
	inc_cpu_stat(flush_tlb_mm);
}

static inline void __flush_tlb_range(struct vm_area_struct *vma, u64 start, u64 end, u64 page_sz, u32 purge_sz_id)
{
	pid_t asid = cntx2asid(atomic_long_read(&vma->vm_mm->context.id));
#ifdef CONFIG_SMP
	struct cpumask *mask, tmp_mask;
	unsigned int cpuid;

	cpuid = get_cpu();
	mask = mm_cpumask(vma->vm_mm);
	if (!cpumask_empty(mask)) {
		if (cpumask_any_but(mask, cpuid) >= nr_cpu_ids)
			__tlbflush_user_local(asid, start, end, page_sz, purge_sz_id);
		else {
			tachyum_user_tlb_wait_to_request_ipi_purge(mask, &tmp_mask);
			tachyum_user_tlb_set_remote_purge_info(start, end, asid, purge_sz_id);
			if (cpumask_test_cpu(cpuid, &tmp_mask)) {
				__tlbflush_user_local(asid, start, end, page_sz, purge_sz_id);
				tachyum_user_tlb_core_completed_ipi_purge();
			}
			smp_send_flush_tlb_user_range(&tmp_mask);
			tachyum_user_tlb_wait_ipi_complete();
		}
	}
	put_cpu();
#else
	__tlbflush_user_local(asid, start, end, stride);
#endif
}

static inline void flush_tlb_range(struct vm_area_struct *vma, unsigned long start, unsigned long end)
{
	__flush_tlb_range(vma, start, end, PAGE_SIZE, PURGE_SZ_0);
	inc_cpu_stat(flush_tlb_range);
}

// XXX can we call signle page purge API directly?
static inline void flush_tlb_page(struct vm_area_struct *vma, unsigned long addr)
{
	__flush_tlb_range(vma, addr, addr + PAGE_SIZE, PAGE_SIZE, PURGE_SZ_0);
	inc_cpu_stat(flush_tlb_page);
}

static inline void ipi_flush_tlb_kernel_range(void)
{
	// XXX forced use of PAGE_SIZE is incorrect. either pass it or derive it from stride
	__tlbflush_kernel_local(tachyum_kernel_tlb_start_addr, tachyum_kernel_tlb_end_addr, PAGE_SIZE, tachyum_kernel_tlb_stride);
	tachyum_kernel_tlb_core_completed_ipi_purge();
}

// XXX will this function even be called for a range mapped with larger than base pages?
static inline void flush_tlb_kernel_range(unsigned long start, unsigned long end)
{
#ifdef CONFIG_SMP
	tachyum_kernel_tlb_wait_to_request_ipi_purge();
	tachyum_kernel_tlb_set_remote_purge_info(start, end, PURGE_SZ_0);
	__tlbflush_kernel_local(start, end, PAGE_SIZE, PURGE_SZ_0);
	tachyum_kernel_tlb_core_completed_ipi_purge();
	smp_send_flush_tlb_kernel_range();
	tachyum_kernel_tlb_wait_ipi_complete();
#else
	__tlbflush_kernel_local(start, end, PURGE_SZ_0);
#endif
	inc_cpu_stat(flush_tlb_kernel_range);
}

#endif /* CONFIG_TACHYUM_IPI_TLBFLUSH */

static inline void __flush_pmd_tlb_range(struct vm_area_struct *vma, unsigned long start, unsigned long end)
{
	__flush_tlb_range(vma, start, end, PMD_SIZE, PAGE_SIZE == SZ_4K ? PURGE_SZ_1 : PURGE_SZ_2);
	inc_cpu_stat(flush_pmd_tlb_range);
}

#ifdef TACHYUM_HAS_LEAF_PUD
static inline void __flush_pud_tlb_range(struct vm_area_struct *vma, unsigned long start, unsigned long end)
{
	__flush_tlb_range(vma, start, end, PUD_SIZE, PURGE_SZ_2);
	inc_cpu_stat(flush_pud_tlb_range);
}
#endif

#endif /* _ASM_TACHYUM_TLBFLUSH_H */
