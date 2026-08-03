/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) Tachyum, Inc.
 */

#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/sched/debug.h>
#include <linux/sched/task_stack.h>
#include <linux/tick.h>
#include <linux/ptrace.h>
#include <linux/uaccess.h>

#include <asm/unistd.h>
#include <asm/processor.h>
#include <asm/csr.h>
#include <asm/string.h>
#include <asm/fstate.h>
#include <asm/switch_to.h>
#include <asm/hw_breakpoint.h>

#include <linux/mm.h>
#include <linux/mman.h>
#include <linux/bitfield.h>
#include <linux/cpu.h>

extern asmlinkage void ret_from_fork(void);
extern asmlinkage void ret_from_kernel_thread(void);

extern struct task_struct *cpu_switch_to(struct task_struct *,
				       struct task_struct *);

#ifdef CONFIG_KERNEL_MODE_VPU_VER1
void enable_kernel_vectors(void)
{
	if (TASK_HAS_FSTATE(current))
		if (!(current->thread_info.flags & _TIF_PARTIAL_VECT)) {
			fstate_save_partial(current, task_pt_regs(current));
			/*
			 * Atomic: remote CPUs set other TIF bits
			 * (SIGPENDING/NEED_RESCHED) on this flags word with
			 * set_tsk_thread_flag(), so a plain RMW would drop them.
			 */
			set_tsk_thread_flag(current, TIF_PARTIAL_VECT);
		}
}
EXPORT_SYMBOL_GPL(enable_kernel_vectors);

void disable_kernel_vectors(void)
{ }
EXPORT_SYMBOL_GPL(disable_kernel_vectors);
#endif

struct task_struct *__switch_to(struct task_struct *prev,
		                struct task_struct *next)
{
	struct task_struct *last;

	// has to be done before calling cpu_switch_to
	hw_breakpoint_restore(next);

	__switch_to_aux(prev, next);
	last = cpu_switch_to(prev, next);

	return last;
}

void arch_cpu_idle(void)
{
	wait_for_interrupt();
	local_irq_enable();
}

void decode_isr_bitfield(unsigned long reg);

void decode_isr_bitfield(unsigned long reg)
{
	if (TACHYUM_xISR_XIMM_EXTR(reg))
		pr_cont("XIMM ");
	pr_cont("  FPS: ");
	if (TACHYUM_xISR_FPD_EXTR(reg))
		pr_cont("D");
	if (TACHYUM_xISR_FPV_EXTR(reg))
		pr_cont("V");
	if (TACHYUM_xISR_FPZ_EXTR(reg))
		pr_cont("Z");
	if (TACHYUM_xISR_FPO_EXTR(reg))
		pr_cont("O");
	if (TACHYUM_xISR_FPU_EXTR(reg))
		pr_cont("U");
	if (TACHYUM_xISR_FPI_EXTR(reg))
		pr_cont("I");
	pr_cont("\n");
	if (TACHYUM_xISR_NI_EXTR(reg))
		pr_cont("NI ");
	if (TACHYUM_xISR_IR_EXTR(reg))
		pr_cont("IR ");
	if (TACHYUM_xISR_RS_EXTR(reg))
		pr_cont("RS ");
	pr_cont("  PROT: ");
	if (TACHYUM_xISR_W_EXTR(reg))
		pr_cont("W");
	if (TACHYUM_xISR_R_EXTR(reg))
		pr_cont("R");
	if (TACHYUM_xISR_X_EXTR(reg))
		pr_cont("X");
	pr_cont("\n");
	pr_cont("  FDR: 0x%lx\n", TACHYUM_xISR_FDR_EXTR(reg));
	pr_cont("  FDS: 0x%lx\n", TACHYUM_xISR_FDS_EXTR(reg));
	pr_cont("  FDT: 0x%lx\n", TACHYUM_xISR_FDT_EXTR(reg));
	pr_cont("  SPR: 0x%lx\n", TACHYUM_xISR_SPR_EXTR(reg));
	pr_cont("  ORDER: 0x%lx\n", TACHYUM_xISR_ORDER_EXTR(reg));
	pr_cont("  VECTOR: 0x%lx\n", TACHYUM_xISR_VECTOR_EXTR(reg));
}

void show_regs(struct pt_regs *regs)
{
	show_regs_print_info(KERN_DEFAULT);

	pr_cont(" pc : " REG_FMT " ra : " REG_FMT " sp : " REG_FMT "\n", regs->pc, regs->regs[TACHYUM_RA], regs->regs[TACHYUM_SP]);
	/* Symbolize the kernel PC/RA so BUG_ON()s and Oopses self-identify. */
	if (!user_mode(regs)) {
		pr_cont(" pc : %pS\n", (void *)regs->pc);
		pr_cont(" ra : %pS\n", (void *)regs->regs[TACHYUM_RA]);
	}
	pr_cont(" tp : " REG_FMT " fp : " REG_FMT "\n", regs->regs[TACHYUM_TP], regs->regs[TACHYUM_FP]);
	pr_cont(" r0 : " REG_FMT " r1 : " REG_FMT " r2 : " REG_FMT " r3 : " REG_FMT "\n", regs->regs[0],  regs->regs[1],  regs->regs[2],  regs->regs[3]);
	pr_cont(" r4 : " REG_FMT " r5 : " REG_FMT " r6 : " REG_FMT " r7 : " REG_FMT "\n", regs->regs[4],  regs->regs[5],  regs->regs[6],  regs->regs[7]);
	pr_cont(" r8 : " REG_FMT " r9 : " REG_FMT " r10: " REG_FMT " r11: " REG_FMT "\n", regs->regs[8],  regs->regs[9],  regs->regs[10], regs->regs[11]);
	pr_cont(" r12: " REG_FMT " r13: " REG_FMT " r14: " REG_FMT " r15: " REG_FMT "\n", regs->regs[12], regs->regs[13], regs->regs[14], regs->regs[15]);
	pr_cont(" r16: " REG_FMT " r17: " REG_FMT " r18: " REG_FMT " r19: " REG_FMT "\n", regs->regs[16], regs->regs[17], regs->regs[18], regs->regs[19]);
	pr_cont(" r20: " REG_FMT " r21: " REG_FMT " r22: " REG_FMT " r23: " REG_FMT "\n", regs->regs[20], regs->regs[21], regs->regs[22], regs->regs[23]);
	pr_cont(" r24: " REG_FMT " r25: " REG_FMT " r26: " REG_FMT " r27: " REG_FMT "\n", regs->regs[24], regs->regs[25], regs->regs[26], regs->regs[27]);
	pr_cont(" r28: " REG_FMT " r29: " REG_FMT " r30: " REG_FMT " r31: " REG_FMT "\n", regs->regs[28], regs->regs[29], regs->regs[30], regs->regs[31]);
#if defined(CONFIG_TACHYUM_REG_WIN)
	pr_cont("rsp: " REG_FMT "\n", regs->rsp);
#endif
#if IS_BUILTIN(CONFIG_TACHYUM_INSPECT_KPMF_IN_PTREGS)
	pr_cont("kinst: " REG_FMT "\n", regs->inst_retired);
#endif
	pr_cont(" ktp: " REG_FMT "\n", (unsigned long) current);
	pr_cont("kifa: " REG_FMT "\n", regs->kifa);
	pr_cont("kcsr: " REG_FMT "\n", regs->kcsr);
	pr_cont("kisr: " REG_FMT "\n", regs->kisr);
	decode_isr_bitfield(regs->kisr);
}

void start_thread(struct pt_regs *regs, unsigned long pc, unsigned long sp)
{
	unsigned long addr;

	regs->kcsr &= ~TACHYUM_xCSR_CPL_MASK;
	regs->kcsr |= TACHYUM_xCSR_CPL_DEPS(TACHYUM_USER_LVL);
	regs->kcsr |= TACHYUM_xCSR_IE_MASK;

	regs->pc = pc;
	regs->regs[TACHYUM_SP] = sp;
	addr = current->thread.stack_top - current->thread.max_stack_size + PAGE_SIZE;
	addr = ALIGN(addr, STACK_ALIGN);
#if defined(CONFIG_TACHYUM_REG_WIN)
	regs->rsp = addr;
#endif
}

void flush_thread(void)
{
	/* In case of recycling kthread as user task */
	if (!TASK_HAS_FSTATE(current))
		fstate_alloc_ctx(current);
	else
		memset(current->thread.fstate, 0, sizeof(struct user_fpsimd_state));
	fstate_restore(current, task_pt_regs(current));
	// TODO: find out if we need flush TLS or HW breakpoints too
}

int arch_dup_task_struct(struct task_struct *dst, struct task_struct *src)
{
	*dst = *src;

	if (TASK_HAS_FSTATE(src)) {
		fstate_save(src, task_pt_regs(src));
		fstate_null_ctx(dst);
		fstate_alloc_ctx(dst);
		fstate_copy_ctx(dst, src);
	}

	return 0;
}

void arch_release_task_struct(struct task_struct *task)
{
	// NOTE: At this point CSR.IE=1
	if (TASK_HAS_FSTATE(task)) {
		fstate_free_ctx(task);
	}
}

int copy_thread(struct task_struct *p, const struct kernel_clone_args *args)
{
	unsigned long clone_flags = args->flags;
	unsigned long usp = args->stack;
	unsigned long tls = args->tls;
	struct pt_regs *childregs = task_pt_regs(p);


	/* p->thread holds context to be restored by __switch_to() */
	if (unlikely(args->fn)) {
		/* Kernel thread */
		memset(childregs, 0, sizeof(struct pt_regs));
		/* Return to the same CPL */
		childregs->kcsr = csr_read(csr) & TACHYUM_xCSR_CPL_MASK;
		childregs->kcsr |= TACHYUM_xCSR_IE_MASK;

		p->thread.ra = (unsigned long)ret_from_kernel_thread;
		p->thread.sreg[TACHYUM_SREG_S0] = (unsigned long)args->fn; /* fn */
		p->thread.sreg[TACHYUM_SREG_S1] = (unsigned long)args->fn_arg;
	} else {
		*childregs = *(current_pt_regs());
		if (usp) {/* User fork */
			childregs->regs[TACHYUM_SP] = usp;
#if defined(CONFIG_TACHYUM_REG_WIN)
			/*
			 * The register-window spill stack lives at the low end
			 * of the thread's stack region and grows up toward SP
			 * (which grows down from usp), mirroring start_thread().
			 * Only clone3() supplies the region size (args->stack_size,
			 * with args->stack already pointing at the top); legacy
			 * clone(2) passes stack_size == 0, so rsp is left as
			 * inherited, matching the pre-kernel_clone_args behaviour.
			 * NB: args->fn_arg is the kernel-thread fn argument and is
			 * always 0 on this user-fork branch -- do not use it here.
			 */
			if (args->stack_size) {
				childregs->rsp = usp - args->stack_size + 16;
			}
#endif
		}
		if (clone_flags & CLONE_SETTLS)
			childregs->regs[TACHYUM_TP] = tls;
		childregs->regs[TACHYUM_A0] = 0; /* Return value of fork() */
		p->thread.ra = (unsigned long)ret_from_fork;
	}

	p->thread.sp = (unsigned long)childregs; /* kernel sp */
#if defined(CONFIG_TACHYUM_REG_WIN)
	p->thread.rsp = (unsigned long)(task_stack_page(p) + PAGE_SIZE);
#endif

	memset(&p->thread.hwdebug, 0, sizeof(p->thread.hwdebug));
	ptrace_hw_copy_thread(p);
	return 0;
}
