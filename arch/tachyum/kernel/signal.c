/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/signal.h>
#include <linux/uaccess.h>
#include <linux/syscalls.h>
#include <linux/resume_user_mode.h>
#include <linux/linkage.h>

#include <asm/ucontext.h>
#include <asm/vdso.h>
#include <asm/signal.h>
#include <asm/fstate.h>
#include <asm/csr.h>
#include <asm/asm.h>
#include <asm/asm-prototypes.h>

#define DEBUG_SIG 0

struct rt_sigframe {
	struct siginfo info;
	struct ucontext uc;
	/*
	 * We need to add addtional padding for sigframe in case async signal will be recieved
	 * in function prologue where are doing store instruction with negative offset and just
	 * later we modify SP. This padding is used in signal handler, that is creating sigframe
	 * based on actuall SP value, so it will not touch any values that we stored before
	 * adjusting SP value
	 */
	// Value 64 is from #define MEMOFS_SKEW 64 in tachyum-opc.h
	long long __sigrame_padding[64 / sizeof(long long)];
};

static long restore_fp_state(struct pt_regs *regs,
			     struct user_fpsimd_state __user *sc_fpregs)
{
	size_t i;
	struct user_fpsimd_state __user *state = sc_fpregs;
	long err = __copy_from_user(current->thread.fstate, state, sizeof(*state));
	if (unlikely(err))
		return err;

	fstate_restore(current, regs);

	/* We support no other extension state at this time. */
	for (i = 0; i < ARRAY_SIZE(sc_fpregs->__reserved); i++) {
		u32 value;

		err = __get_user(value, &sc_fpregs->__reserved[i]);
		if (unlikely(err))
			break;
		if (value != 0)
			return -EINVAL;
	}

	return 0;
}

static long restore_predicate(struct tachyum_predicate_regs __user *p)
{
	long err;
	struct tachyum_predicate_regs __user *predicate = p;
	err = __copy_from_user(current->thread.predicate, predicate, sizeof(*predicate));
	if (unlikely(err))
		return err;

	return 0;
}

static long save_fp_state(struct pt_regs *regs,
			  struct user_fpsimd_state __user *sc_fpregs)
{
	size_t i;
	long err;
	struct user_fpsimd_state __user *state = sc_fpregs;

#ifdef CONFIG_KERNEL_MODE_VPU_VER1
	/*
	 * If a kernel-mode VPU user (e.g. AES) called enable_kernel_vectors()
	 * during this syscall, the user's v8-v11/p1 were already stashed to
	 * current->thread.fstate by fstate_save_partial() and their live copies
	 * were clobbered by the kernel. A full fstate_save() here would write
	 * that kernel garbage back over the good in-memory copies, corrupting
	 * the sigframe (and the task after sigreturn). Save only the complement
	 * (v0-v7, v12-v31, p2-p7) from the live registers, leaving the partial
	 * set intact in memory -- mirroring __switch_to_aux()'s handling.
	 *
	 * Unlike __switch_to_aux() we must NOT clear TIF_PARTIAL_VECT: this task
	 * stays on-CPU and returns via ret_from_exception, whose
	 * __fstate_restore_partial step (gated on the flag) reloads the user's
	 * v8-v11/p1 into the live registers before the handler runs. Clearing
	 * the flag would skip that and leak the kernel's vector state into the
	 * signal handler.
	 */
	if (test_thread_flag(TIF_PARTIAL_VECT))
		fstate_save_complement(current, regs);
	else
		fstate_save(current, regs);
#else
	fstate_save(current, regs);
#endif
	err = __copy_to_user(state, current->thread.fstate, sizeof(*state));
	if (unlikely(err))
		return err;

	/* We support no other extension state at this time. */
	for (i = 0; i < ARRAY_SIZE(sc_fpregs->__reserved); i++) {
		err = __put_user(0, &sc_fpregs->__reserved[i]);
		if (unlikely(err))
            return err;
	}

	return 0;
}

static long save_predicate(struct tachyum_predicate_regs __user *p)
{
	long err;
	struct tachyum_predicate_regs __user *predicate = p;

	err = __copy_to_user(predicate, current->thread.predicate, sizeof(*predicate));
	if (unlikely(err))
		return err;

	return 0;
}

static long restore_sigcontext(struct pt_regs *regs,
	struct sigcontext __user *sc)
{
	long err;
	/* sc_regs is structured the same as the start of pt_regs */
	err = __copy_from_user(regs, &sc->sc_regs, sizeof(sc->sc_regs));
	/* Restore the floating-point state. */
	err |= restore_fp_state(regs, &sc->sc_fpregs);
	err |= restore_predicate(&sc->predicate);
	return err;
}

SYSCALL_DEFINE0(rt_sigreturn)
{
	struct pt_regs *regs = current_pt_regs();
	struct rt_sigframe __user *frame;
	struct task_struct *task;
	sigset_t set;

	/* Always make any pending restarted system calls return -EINTR */
	current->restart_block.fn = do_no_restart_syscall;

	frame = (struct rt_sigframe __user *)regs->regs[TACHYUM_SP];

	if (!access_ok(frame, sizeof(*frame)))
		goto badframe;

	if (__copy_from_user(&set, &frame->uc.uc_sigmask, sizeof(set)))
		goto badframe;

	set_current_blocked(&set);

	if (restore_sigcontext(regs, &frame->uc.uc_mcontext))
		goto badframe;

	if (restore_altstack(&frame->uc.uc_stack))
		goto badframe;

#if defined(CONFIG_TACHYUM_REG_WIN)
	/* Restore RSP to former frame for RW_ABI */
	if (task_pt_regs(current)->kcsr & xCSR_WE)
		regs->rsp -= TACHYUM_REGWIN_SIZE;
#endif

	return regs->regs[TACHYUM_SC0];

badframe:
	task = current;
	if (show_unhandled_signals) {
		pr_info_ratelimited(
			"%s[%d]: bad frame in %s: frame=%p pc=%p sp=%p\n",
			task->comm, task_pid_nr(task), __func__,
			frame, (void *)regs->pc, (void *)regs->regs[TACHYUM_SP]);
	}
	force_sig(SIGSEGV);
	return 0;
}

static long setup_sigcontext(struct rt_sigframe __user *frame,
	struct pt_regs *regs)
{
	struct sigcontext __user *sc = &frame->uc.uc_mcontext;
	long err;
	/* sc_regs is structured the same as the start of pt_regs */
	err = __copy_to_user(&sc->sc_regs, regs, sizeof(sc->sc_regs));
	/* Save the floating-point state. */
	err |= save_fp_state(regs, &sc->sc_fpregs);
	err |= save_predicate(&sc->predicate);
	return err;
}

static inline void __user *get_sigframe(struct ksignal *ksig,
	struct pt_regs *regs, size_t framesize)
{
	unsigned long sp;
	/* Default to using normal stack */
	sp = regs->regs[TACHYUM_SP];

	/*
	 * If we are on the alternate signal stack and would overflow it, don't.
	 * Return an always-bogus address instead so we will die with SIGSEGV.
	 */
	if (on_sig_stack(sp) && !likely(on_sig_stack(sp - framesize)))
		return (void __user __force *)(-1UL);

	/* This is the X/Open sanctioned signal stack switching. */
	sp = sigsp(sp, ksig) - framesize;

	/* Align the stack frame. */
	sp &= ~0xfUL;

	return (void __user *)sp;
}

static int setup_rt_frame(struct ksignal *ksig, sigset_t *set,
	struct pt_regs *regs)
{
	struct rt_sigframe __user *frame;
	long err = 0;
	u64 sa_restorer;

	frame = get_sigframe(ksig, regs, sizeof(*frame));
	if (!access_ok(frame, sizeof(*frame)))
		return -EFAULT;

	/*
	 * libgcc unwinder needs to know if sigaltstack is used as stacks
	 * are not consecutive
	 */
	regs->sigaltstack_use_flag = on_sig_stack((unsigned long)frame);

	/* Create the ucontext. */
	err |= __put_user(0, &frame->uc.uc_flags);
	err |= __put_user(NULL, &frame->uc.uc_link);
	err |= __save_altstack(&frame->uc.uc_stack, regs->regs[TACHYUM_SP]);
	err |= setup_sigcontext(frame, regs);
	err |= __copy_to_user(&frame->uc.uc_sigmask, set, sizeof(*set));
	err |= copy_siginfo_to_user(&frame->info, &ksig->info);
	if (err)
		return -EFAULT;

	/* Set up to return from userspace. */
	sa_restorer = (unsigned long)VDSO_SYMBOL(
		current->mm->context.vdso, rt_sigreturn);

	/*
	 * Set up registers for signal handler.
	 * Registers that we don't modify keep the value they had from
	 * user-space at the time we took the signal.
	 * We always pass siginfo and mcontext, regardless of SA_SIGINFO,
	 * since some things rely on this (e.g. glibc's debug/segfault.c).
	 */
	regs->pc = (unsigned long)ksig->ka.sa.sa_handler;
	regs->regs[TACHYUM_SP] = (unsigned long)frame;
	regs->regs[TACHYUM_SC0] = ksig->sig; /* Set signal number */
	regs->regs[TACHYUM_SC1] = (unsigned long)(&frame->info);
	regs->regs[TACHYUM_SC2] = (unsigned long)(&frame->uc);

	/* Libc sa_restorer */
	/* TODO: is it needed ? */
	if (ksig->ka.sa.sa_flags & SA_RESTORER)
		sa_restorer = (unsigned long)ksig->ka.sa.sa_restorer;

	/* Force 'sa_restorer' as return address for RW_ABI / FLAT_ABI */
#if defined(CONFIG_TACHYUM_REG_WIN)
	if (task_pt_regs(current)->kcsr & xCSR_WE) {
		u64 regwin_frame[TACHYUM_REGWIN_WIDTH];
		/* Prepare a new frame ahead of current to deliver signal */
		err |= copy_from_user(regwin_frame, (u64 *)(regs->rsp - sizeof(regwin_frame)), sizeof(regwin_frame));
		regwin_frame[TACHYUM_REGWIN_RA_OF] = sa_restorer;
		if (on_sig_stack((unsigned long)frame)) {
			/* set rsp at the top of the alternate stack */
			regs->rsp = current->sas_ss_sp;
		}
		err |= copy_to_user((u64 *)regs->rsp, regwin_frame, sizeof(regwin_frame));
		if (err)
			return -EFAULT;
		/* Update RSP address for signal frame */
		regs->rsp += sizeof(regwin_frame);
	} else {
		regs->regs[TACHYUM_RA] = sa_restorer;
	}
#else
		regs->regs[TACHYUM_RA] = sa_restorer;
#endif

#if DEBUG_SIG
	pr_info("SIG deliver (%s:%d): sig=%d pc=%p ra=%p sp=%p\n",
		current->comm, task_pid_nr(current), ksig->sig,
		(void *)regs->pc, (void *)regs->regs[TACHYUM_RA], frame);
#endif

	return 0;
}

static inline u64 regs_have_syscall(struct pt_regs *regs)
{
	return FIELD_GET(TACHYUM_xISR_VECTOR_MASK, regs->kisr) == TACHYUM_V_KHCALL;
}

static inline void drop_regs_syscall(struct pt_regs *regs)
{
	/* Set VECTOR field to invalid (-1) value */
	regs->kisr = (regs->kisr & ~(TACHYUM_xISR_VECTOR_MASK)) | TACHYUM_xISR_VECTOR_DEPS(TACHYUM_INVALID_VECT);
}

static void handle_signal(struct ksignal *ksig, struct pt_regs *regs)
{
	sigset_t *oldset = sigmask_to_save();
	int ret;

	rseq_signal_deliver(ksig, regs);

	/* Set up the stack frame */
	ret = setup_rt_frame(ksig, oldset, regs);

	/* Step into the signal handler if we are stepping */
	signal_setup_done(ret, ksig, test_thread_flag(TIF_SINGLESTEP));
}

/* NOTE: inspired by RiscV & Arm64 */
static void do_signal(struct pt_regs *regs)
{
	struct ksignal ksig;
	u64 continue_pc = 0, restart_pc = 0, retval = 0;
	u64 processing_syscall = regs_have_syscall(regs);

	if (processing_syscall) {
		continue_pc = regs->pc;
		/* Expected PC to restart a syscall */
		restart_pc = regs->pc - 4;
		/* Syscall return value */
		retval = regs->regs[TACHYUM_SC0];
		/* Avoid additional syscall restarting via ret_from_exception */
		drop_regs_syscall(regs);
		/* Restart flow, restore PC and A0 to former values */
		switch (retval) {
		case -ERESTARTNOHAND:
		case -ERESTARTSYS:
		case -ERESTARTNOINTR:
		case -ERESTART_RESTARTBLOCK:
			regs->regs[TACHYUM_SC0] = regs->orig_a0;
			regs->pc = restart_pc;
			break;
		}
	}

	/* Ptrace might get/set inferior pt_regs */
	if (get_signal(&ksig)) {
		/* Undo previous pt_regs restart on signal delivery */
		if (regs->pc == restart_pc) {
			switch (retval) {
			case -ERESTARTSYS:
				if (!(ksig.ka.sa.sa_flags & SA_RESTART)) {
					regs->regs[TACHYUM_SC0] = -EINTR;
					regs->pc = continue_pc;
				}
				break;
			case -ERESTARTNOHAND:
			case -ERESTART_RESTARTBLOCK:
				regs->regs[TACHYUM_SC0] = -EINTR;
				regs->pc = continue_pc;
				break;
			}
		}
		/* Actually deliver the signal */
		handle_signal(&ksig, regs);
		return;
	}

	if (processing_syscall && regs->pc == restart_pc && retval == -ERESTART_RESTARTBLOCK)
		regs->regs[TACHYUM_SC7] = __NR_restart_syscall;

	/* Put the saved sigmask back. */
	restore_saved_sigmask();
}

/*
 * Handle any pending work on the resume-to-userspace path, as indicated by
 * _TIF_WORK_MASK. Entered from assembly with IRQs off.
 */
asmlinkage __visible void do_notify_resume(struct pt_regs *regs,
					   unsigned long thread_flags)
{
	do {
		if (thread_flags & _TIF_NEED_RESCHED) {
			schedule();
		} else {
			local_irq_enable();
			if (thread_flags & _TIF_UPROBE)
				uprobe_notify_resume(regs);
			/* Handle pending signal delivery */
			if (thread_flags & (_TIF_SIGPENDING |
						 _TIF_NOTIFY_SIGNAL))
				do_signal(regs);
			if (thread_flags & _TIF_NOTIFY_RESUME)
				resume_user_mode_work(regs);
		}
		local_irq_disable();
		thread_flags = read_thread_flags();
	} while (thread_flags & _TIF_WORK_MASK);
}
