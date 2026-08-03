/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see the file COPYING, or write
 * to the Free Software Foundation, Inc.,
 */

#include <linux/mm.h>
#include <linux/kernel.h>
#include <linux/interrupt.h>
#include <linux/perf_event.h>
#include <linux/signal.h>
#include <linux/uaccess.h>
#include <linux/kprobes.h>
#include <linux/kfence.h>
#include <linux/ratelimit.h>

#include <asm/pgalloc.h>
#include <asm/ptrace.h>
#include <asm/tlbflush.h>
#include <asm/asm-prototypes.h>

extern void decode_isr_bitfield(unsigned long reg);

static void die_kernel_fault(const char *msg, unsigned long addr,
		struct pt_regs *regs)
{
	bust_spinlocks(1);

	pr_alert("Unable to handle kernel %s at virtual address " REG_FMT "\n", msg,
		addr);

	bust_spinlocks(0);
	die(regs, "Oops");
	make_task_dead(SIGKILL);
}

static inline void no_context(struct pt_regs *regs, unsigned long isr, unsigned long addr)
{
	const char *msg;

	/* Are we prepared to handle this kernel fault? */
	if (fixup_exception(regs))
		return;

	/*
	 * Oops. The kernel tried to access some bad page. We'll have to
	 * terminate things with extreme prejudice.
	 */
	if (addr < PAGE_SIZE)
		msg = "NULL pointer dereference";
	else {
		if (kfence_handle_page_fault(addr, !!(isr & TACHYUM_xISR_W_MASK), regs))
			return;

		msg = "paging request";
	}

	die_kernel_fault(msg, addr, regs);
}

static inline void mm_fault_error(struct pt_regs *regs, unsigned long addr, vm_fault_t fault)
{
	if (fault & VM_FAULT_OOM) {
		/*
		 * We ran out of memory, call the OOM killer, and return the userspace
		 * (which will retry the fault, or kill us if we got oom-killed).
		 */
		if (!user_mode(regs)) {
			no_context(regs, regs->kisr, addr);
			return;
		}
		pagefault_out_of_memory();
		return;
	} else if (fault & (VM_FAULT_SIGBUS | VM_FAULT_HWPOISON | VM_FAULT_HWPOISON_LARGE)) {
		/* Kernel mode? Handle exceptions or die */
		if (!user_mode(regs)) {
			no_context(regs, regs->kisr, addr);
			return;
		}
		do_trap(regs, SIGBUS, BUS_ADRERR, addr);
		return;
	}
	BUG();
}

static inline void bad_area_nosemaphore(struct pt_regs *regs, int code, unsigned long addr)
{
	/*
	 * Something tried to access memory that isn't in our memory map.
	 * Fix it, but check if it's kernel or user first.
	 */
	/* User mode accesses just cause a SIGSEGV */
	if (user_mode(regs)) {
		do_trap(regs, SIGSEGV, code, addr);
		return;
	}

	no_context(regs, regs->kisr, addr);
}

static inline void bad_area(struct pt_regs *regs, struct mm_struct *mm, int code, unsigned long addr)
{
	mmap_read_unlock(mm);
	bad_area_nosemaphore(regs, code, addr);
}

static bool access_error(struct pt_regs *regs, u64 isr, struct vm_area_struct *vma)
{
	switch (TACHYUM_xISR_RWX_MASK & isr) {
	case TACHYUM_xISR_X_MASK:
		if (!(vma->vm_flags & VM_EXEC))
			return true;
		break;
	case TACHYUM_xISR_R_MASK:
		/* VM_WRITE implies read access */
		if (!(vma->vm_flags & (VM_READ | VM_WRITE)))
			return true;
		break;
	case TACHYUM_xISR_W_MASK:
		if (!(vma->vm_flags & VM_WRITE))
			return true;
		break;
	case TACHYUM_xISR_R_MASK | TACHYUM_xISR_W_MASK:
		/* NOTE: probably to cover 'cmpxch', 'xchg'. VM_WRITE implies read access. */
		if (!(vma->vm_flags & VM_WRITE))
			return true;
		break;
	default: {
		/*
		 * The hardware delivered an RWX encoding we don't model (not a
		 * plain X / R / W / R|W fetch-or-data fault).  This path is
		 * reachable from a user-mode fault, so it must never panic the
		 * box: report the access as one the fault handler cannot satisfy
		 * and let the caller SIGSEGV the task (user) or oops via
		 * no_context() (kernel).  Rate-limit the diagnostics so a process
		 * that can spin generating this can't flood the log.
		 */
		static DEFINE_RATELIMIT_STATE(rs, DEFAULT_RATELIMIT_INTERVAL,
					      DEFAULT_RATELIMIT_BURST);

		if (__ratelimit(&rs)) {
			pr_warn("%s: unhandled ISR RWX encoding %#llx\n",
				__func__, isr);
			decode_isr_bitfield(isr);
		}
		return true;
	}
	}
	return false;
}

/*
 * This routine handles page faults.  It determines the address and the
 * problem, and then passes it off to one of the appropriate routines.
 */
asmlinkage void do_page_fault(struct pt_regs *regs, u64 isr)
{
	struct task_struct *tsk;
	struct vm_area_struct *vma;
	struct mm_struct *mm;
	unsigned long addr;
	unsigned int flags = FAULT_FLAG_DEFAULT;
	int code = SEGV_MAPERR;
	vm_fault_t fault;

	addr = regs->kifa;
	tsk = current;
	mm = tsk->mm;

	if (kprobe_page_fault(regs, isr))
		return;

	/*
	 * Kernel-space vmalloc/module faults.  On Tachyum the kernel address
	 * space is translated through a dedicated MMU root (kmmu ->
	 * swapper_pg_dir) that every CPU shares; there is no per-task PGD to
	 * lazily sync (unlike riscv's single-satp model).  A fault in this range
	 * therefore means the address is genuinely unmapped in the one kernel
	 * page table, so route it to no_context(): an extable fixup
	 * (copy_from_kernel_nofault(), KGDB, perf callchain probes, set_memory_*
	 * walkers) can recover, otherwise we oops.  User-mode faults at these
	 * addresses fall through to the normal path and get a SIGSEGV like any
	 * other bad access.
	 */
	if (unlikely(!user_mode(regs) &&
		     (addr >= VMALLOC_START) && (addr < VMALLOC_END))) {
		no_context(regs, isr, addr);
		return;
	}

	/*
	 * Module-range faults need no special case: modules also live in the
	 * shared kernel page table (kmmu), so an unmapped module address reaches
	 * no_context() through the normal no-VMA path below, same as any other
	 * bad kernel access.
	 */

#if 0
	/* TODO_marian: Need to verify, currently interrupts are always enabled */
	/* Enable interrupts if they were enabled in the parent context. */
	if (likely(regs->status & SR_PIE))
		local_irq_enable();
#endif

	/*
	 * If we're in an interrupt, have no user context, or are running
	 * in an atomic region, then we must not take the fault.
	 */
	if (unlikely(faulthandler_disabled() || !mm)) {
		no_context(regs, isr, addr);
		return;
	}

	if (user_mode(regs))
		flags |= FAULT_FLAG_USER;

#if !defined(CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE)
	if (!user_mode(regs) && addr < TASK_SIZE && unlikely(!(regs->kcsr & TACHYUM_xCSR_KUM_MASK)))
		die_kernel_fault("access to user memory without uaccess routines", addr, regs);
	/*
	 * NOTE: This check is valid only for KUM bit. Without KUM bit support in HW,
	 * kernel can get into userspace-address-page-fault only by unprivilege ld/st.
	 * Normal ld/st access of userspace range by kernel creates a general fault.
	 */
#endif

	perf_sw_event(PERF_COUNT_SW_PAGE_FAULTS, 1, regs, addr);

	/* evaluate flag before retry */
	if (isr & TACHYUM_xISR_W_MASK)
		flags |= FAULT_FLAG_WRITE;
	else if (isr & TACHYUM_xISR_X_MASK)
		flags |= FAULT_FLAG_INSTRUCTION;
	if (!(flags & FAULT_FLAG_USER))
		goto lock_mmap;

	vma = lock_vma_under_rcu(mm, addr);
	if (!vma)
		goto lock_mmap;

	if (unlikely(access_error(regs, isr, vma))) {
		vma_end_read(vma);
		goto lock_mmap;
	}

	fault = handle_mm_fault(vma, addr, flags | FAULT_FLAG_VMA_LOCK, regs);
	if (!(fault & (VM_FAULT_RETRY | VM_FAULT_COMPLETED)))
		vma_end_read(vma);

	if (!(fault & VM_FAULT_RETRY)) {
		count_vm_vma_lock_event(VMA_LOCK_SUCCESS);
		goto done;
	}
	count_vm_vma_lock_event(VMA_LOCK_RETRY);

	if (fault_signal_pending(fault, regs)) {
		if (!user_mode(regs))
			no_context(regs, isr, addr);
		return;
	}
lock_mmap:

retry:
	vma = lock_mm_and_find_vma(mm, addr, regs);
	if (unlikely(!vma)) {
		bad_area_nosemaphore(regs, code, addr);
		return;
	}

	/*
	 * Ok, we have a good vm_area for this memory access, so
	 * we can handle it.
	 */
	code = SEGV_ACCERR;

	if (unlikely(access_error(regs, isr, vma))) {
		bad_area(regs, mm, code, addr);
		return;
	}

	/*
	 * If for any reason at all we could not handle the fault,
	 * make sure we exit gracefully rather than endlessly redo
	 * the fault.
	 */
	fault = handle_mm_fault(vma, addr, flags, regs);

	/*
	 * If we need to retry but a fatal signal is pending, handle the
	 * signal first. We do not need to release the mmap_lock because it
	 * would already be released in __lock_page_or_retry in mm/filemap.c.
	 */
	if (fault_signal_pending(fault, regs)) {
		if (!user_mode(regs))
			no_context(regs, isr, addr);
		return;
	}

	/* The fault is fully completed (including releasing mmap lock) */
	if (fault & VM_FAULT_COMPLETED)
		return;

	if (unlikely(fault & VM_FAULT_RETRY)) {
		flags |= FAULT_FLAG_TRIED;

		/*
		 * No need to mmap_read_unlock(mm) as we would
		 * have already released it in __lock_page_or_retry
		 * in mm/filemap.c.
		 */
		goto retry;
	}

	mmap_read_unlock(mm);

done:
	if (unlikely(fault & VM_FAULT_ERROR)) {
		mm_fault_error(regs, addr, fault);
		return;
	}
	return;
}
NOKPROBE_SYMBOL(do_page_fault);
