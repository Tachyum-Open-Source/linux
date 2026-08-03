// SPDX-License-Identifier: GPL-2.0-only

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/smp.h>
#include <linux/spinlock.h>
#include <linux/stop_machine.h>
#include <linux/uaccess.h>
#include <linux/memory.h>

#include <asm/cacheflush.h>
#include <asm/fixmap.h>
#include <asm/insn.h>
#include <asm/kprobes.h>
#include <asm/patch.h>
#include <asm/patching.h>
#include <asm/sections.h>

static DEFINE_RAW_SPINLOCK(patch_lock);

static bool is_image_text(unsigned long addr)
{
	return core_kernel_text(addr);
}

static __always_inline void *patch_map(void *addr, int fixmap)
{
#if 0
	uintptr_t uintaddr = (uintptr_t) addr;
	struct page *page;

	//TODO: MAJOX: is_kernel_exittext
	if (core_kernel_text(uintaddr) /* || is_kernel_exittext(uintaddr)*/ )
		page = phys_to_page(__pa_symbol(addr));
	else if (IS_ENABLED(CONFIG_STRICT_MODULE_RWX))
		page = vmalloc_to_page(addr);
	else
		return addr;

	BUG_ON(!page);
	return (void *)set_fixmap_offset(fixmap, page_to_phys(page) +
			(uintaddr & ~PAGE_MASK));
#endif

	unsigned long uintaddr = (uintptr_t) addr;
	bool image = is_image_text(uintaddr);
	struct page *page;

	if (image)
		page = phys_to_page(__pa_symbol(addr));
	else if (IS_ENABLED(CONFIG_EXECMEM))
		page = vmalloc_to_page(addr);
	else
		return addr;

	BUG_ON(!page);
	return (void *)set_fixmap_offset(fixmap, page_to_phys(page) +
			(uintaddr & ~PAGE_MASK));
}

static void patch_unmap(int fixmap)
{
	clear_fixmap(fixmap);
}
NOKPROBE_SYMBOL(patch_unmap);

static int __tachyum_insn_write(void *addr, const char *insn, size_t len)
{
	bool across_pages = (offset_in_page(addr) + len) > PAGE_SIZE;
	void *waddr;
	unsigned long flags = 0;
	int ret;

	/*
	 * A write may straddle a page boundary -- e.g. bpf_arch_text_copy()
	 * copies a whole JIT image into a prog-pack slot that is only 64-byte
	 * aligned.  patch_map() only establishes one fixmap page per slot, so
	 * map the second page at FIX_TEXT_POKE1 (which sits at POKE0 +
	 * PAGE_SIZE, see asm/fixmap.h) and let the single copy run contiguously
	 * across both.  Without this the overflow bytes land in an unmapped
	 * fixmap page; copy_to_kernel_nofault() then silently truncates and the
	 * JIT text is left incomplete, faulting as an illegal instruction when
	 * executed (see #516).  At most two pages can be mapped at once.
	 */
	if (len + offset_in_page(addr) > 2 * PAGE_SIZE)
		return -EINVAL;

	raw_spin_lock_irqsave(&patch_lock, flags);

	if (across_pages)
		patch_map(addr + PAGE_SIZE, FIX_TEXT_POKE1);

	waddr = patch_map(addr, FIX_TEXT_POKE0);

	ret = copy_to_kernel_nofault(waddr, insn, len);

	patch_unmap(FIX_TEXT_POKE0);

	if (across_pages)
		patch_unmap(FIX_TEXT_POKE1);

	raw_spin_unlock_irqrestore(&patch_lock, flags);

	return ret;
}
NOKPROBE_SYMBOL(__tachyum_insn_write);

int tachyum_insn_write(void *addr, const char *insn, size_t len)
{
	size_t size;
	int ret;

	/*
	 * __tachyum_insn_write() can only map two pages at a time, so copy the
	 * image two pages at a time.  bpf_arch_text_copy() hands us a whole JIT
	 * image in one call and those routinely exceed two pages (e.g. the
	 * lib/test_bpf.c "X + 1 + 1 + ..." chains are tens of KB); without this
	 * loop the copy of a >2-page program is left truncated and faults as an
	 * illegal instruction when executed.  Mirrors riscv patch_insn_write().
	 */
	while (len) {
		size = min(len, PAGE_SIZE * 2 - offset_in_page(addr));
		ret = __tachyum_insn_write(addr, insn, size);
		if (ret)
			return ret;

		addr += size;
		insn += size;
		len -= size;
	}

	return 0;
}
NOKPROBE_SYMBOL(tachyum_insn_write);

int tachyum_insn_write_nosync(void *addr, const char *insn, size_t len)
{
	u32 *tp = addr;
	int ret;

	ret = tachyum_insn_write(tp, insn, len);

	if (!ret) {
		smp_mb();
		flush_icache_range((uintptr_t) tp, (uintptr_t) tp + len);
	}

	return ret;
}
NOKPROBE_SYMBOL(tachyum_insn_write_nosync);

// TODO: redundant, unify name convention
int patch_text_nosync(void *addr, const void *insns, size_t len)
{
	return tachyum_insn_write_nosync(addr, insns, len);
}
NOKPROBE_SYMBOL(patch_text_nosync);

struct patch_insn {
	void *addr;
	const void *insns;
	size_t len;
	atomic_t cpu_count;
};

/*
 * Set while patch_text() (or the ftrace equivalent) is patching live text from
 * inside stop_machine.  Mirrors riscv_patch_in_stop_machine: it advertises that
 * the low-level writer is running in the stop_machine context so any
 * text_mutex lockdep check on the write path can be elided.
 */
int tachyum_patch_in_stop_machine;

static int patch_text_cb(void *data)
{
	struct patch_insn *patch = data;
	int ret = 0;

	/*
	 * The last CPU to arrive does the write while every other CPU spins;
	 * this guarantees no core is executing (or has prefetched) the text
	 * being patched, so a multi-word instruction sequence can never be
	 * observed half-written.
	 */
	if (atomic_inc_return(&patch->cpu_count) == num_online_cpus()) {
		ret = __tachyum_insn_write(patch->addr, patch->insns,
					   patch->len);
		/*
		 * Make the patching store globally visible *before* the counter
		 * increment that releases the spinning CPUs.  The release pairs
		 * with the smp_mb() on the waiting CPUs so they resume execution
		 * only once the new text is in place.  Tachyum instruction fetch
		 * is coherent with data stores, so no explicit icache
		 * maintenance is needed here (unlike riscv).
		 */
		atomic_inc_return_release(&patch->cpu_count);
	} else {
		while (atomic_read(&patch->cpu_count) <= num_online_cpus())
			cpu_relax();
		smp_mb();
	}

	return ret;
}
NOKPROBE_SYMBOL(patch_text_cb);

int patch_text(void *addr, const void *insns, size_t len)
{
	int ret;
	struct patch_insn patch = {
		.addr = addr,
		.insns = insns,
		.len = len,
		.cpu_count = ATOMIC_INIT(0),
	};

	/*
	 * kprobes takes text_mutex before calling patch_text(), but stop_machine
	 * runs the write in a different context; keep the lock held across
	 * stop_machine and advertise it via tachyum_patch_in_stop_machine so the
	 * lockdep check in the write path is elided.
	 */
	lockdep_assert_held(&text_mutex);
	tachyum_patch_in_stop_machine = true;
	ret = stop_machine_cpuslocked(patch_text_cb, &patch, cpu_online_mask);
	tachyum_patch_in_stop_machine = false;

	return ret;
}
NOKPROBE_SYMBOL(patch_text);

static int __patch_insn_set(void *addr, u8 c, size_t len)
{
	bool across_pages = (offset_in_page(addr) + len) > PAGE_SIZE;
	void *waddr = addr;

	/*
	 * Only two pages can be mapped at a time for writing.
	 */
	if (len + offset_in_page(addr) > 2 * PAGE_SIZE)
		return -EINVAL;
	/*
	 * Before reaching here, it was expected to lock the text_mutex
	 * already, so we don't need to give another lock here and could
	 * ensure that it was safe between each cores.
	 */
	lockdep_assert_held(&text_mutex);

	preempt_disable();

	if (across_pages)
		patch_map(addr + PAGE_SIZE, FIX_TEXT_POKE1);

	waddr = patch_map(addr, FIX_TEXT_POKE0);

	memset(waddr, c, len);

	patch_unmap(FIX_TEXT_POKE0);

	if (across_pages)
		patch_unmap(FIX_TEXT_POKE1);

	preempt_enable();

	return 0;
}
NOKPROBE_SYMBOL(__patch_insn_set);

static int patch_insn_set(void *addr, u8 c, size_t len)
{
	size_t size;
	int ret;

	/*
	 * __patch_insn_set() can only work on 2 pages at a time so call it in a
	 * loop with len <= 2 * PAGE_SIZE.
	 */
	while (len) {
		size = min(len, PAGE_SIZE * 2 - offset_in_page(addr));
		ret = __patch_insn_set(addr, c, size);
		if (ret)
			return ret;

		addr += size;
		len -= size;
	}

	return 0;
}
NOKPROBE_SYMBOL(patch_insn_set);

int patch_text_set_nosync(void *addr, u8 c, size_t len)
{
	int ret;

	ret = patch_insn_set(addr, c, len);
	if (!ret)
		flush_icache_range((uintptr_t)addr, (uintptr_t)addr + len);

	return ret;
}
NOKPROBE_SYMBOL(patch_text_set_nosync);
