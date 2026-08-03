/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) Tachyum, Inc.
 *
 */

#include <asm/ptrace.h>
#include <asm/syscall.h>
#include <asm/thread_info.h>
#include <asm/asm.h>
#include <asm/asm-prototypes.h>
#include <linux/audit.h>
#include <linux/ptrace.h>
#include <linux/elf.h>
#include <linux/regset.h>
#include <linux/perf_event.h>
#include <linux/hw_breakpoint.h>
#include <linux/seccomp.h>
#include <linux/rseq.h>
#include <linux/sched.h>
#include <linux/sched/task_stack.h>

#define CREATE_TRACE_POINTS
#include <trace/events/syscalls.h>

enum tachyum_regset {
	REGSET_X,
	REGSET_F,
	REGSET_PREDICATE,
	REGSET_HW_DEBUG,
};

void user_enable_single_step(struct task_struct *child)
{
	task_pt_regs(child)->kcsr |= TACHYUM_xCSR_SS_MASK;
	set_tsk_thread_flag(child, TIF_SINGLESTEP);
}

void user_disable_single_step(struct task_struct *child)
{
	task_pt_regs(child)->kcsr &= ~TACHYUM_xCSR_SS_MASK;
	clear_tsk_thread_flag(child, TIF_SINGLESTEP);
}

#ifdef CONFIG_HAVE_HW_BREAKPOINT
/*
 * Unregister breakpoints from this task and reset the pointers in the thread_struct.
 */
void flush_ptrace_hw_breakpoint(struct task_struct *tsk)
{
	int i;
	struct thread_struct *t = &tsk->thread;

	for (i = 0; i < TACHYUM_MAX_HW_BP; i++) {
		if (t->hbp_break[i]) {
			unregister_hw_breakpoint(t->hbp_break[i]);
			t->hbp_break[i] = NULL;
		}
	}

	for (i = 0; i < TACHYUM_MAX_HW_WP; i++) {
		if (t->hbp_watch[i]) {
			unregister_hw_breakpoint(t->hbp_watch[i]);
			t->hbp_watch[i] = NULL;
		}
	}
}

/*
 * arch_dup_task_struct() copies the parent's hbp_break[]/hbp_watch[]
 * perf_event pointers into the child, but those events belong to the
 * parent: if they leak into the child, its exit-time
 * flush_ptrace_hw_breakpoint() unregisters the parent's events.
 */
void ptrace_hw_copy_thread(struct task_struct *tsk)
{
	memset(tsk->thread.hbp_break, 0, sizeof(tsk->thread.hbp_break));
	memset(tsk->thread.hbp_watch, 0, sizeof(tsk->thread.hbp_watch));
}

#endif /* CONFIG_HAVE_HW_BREAKPOINT */

static int tachyum_gpr_get(struct task_struct *target,
			 const struct user_regset *regset,
			 struct membuf to)
{
	return membuf_write(&to, task_pt_regs(target),
				sizeof(struct user_pt_regs));
}

static int tachyum_gpr_set(struct task_struct *target,
			 const struct user_regset *regset,
			 unsigned int pos, unsigned int count,
			 const void *kbuf, const void __user *ubuf)
{
	int ret;
	struct pt_regs *regs;

	regs = task_pt_regs(target);
	ret = user_regset_copyin(&pos, &count, &kbuf, &ubuf, regs, 0, -1);
	return ret;
}

static int tachyum_fpr_get(struct task_struct *target,
			 const struct user_regset *regset,
			 struct membuf to)
{
	const struct user_fpsimd_state *fstate = target->thread.fstate;
	return membuf_write(&to, fstate, sizeof(struct user_fpsimd_state));
}

static int tachyum_fpr_set(struct task_struct *target,
			 const struct user_regset *regset,
			 unsigned int pos, unsigned int count,
			 const void *kbuf, const void __user *ubuf)
{
	struct user_fpsimd_state *fstate = target->thread.fstate;
	return user_regset_copyin(&pos, &count, &kbuf, &ubuf, fstate, 0,
		sizeof(struct user_fpsimd_state));
}

static int tachyum_predicate_get(struct task_struct *target,
                         const struct user_regset *regset,
                         struct membuf to)
{
	const struct tachyum_predicate_regs *predicate_regs = target->thread.predicate;
	return
	    membuf_write(&to, predicate_regs, sizeof(struct tachyum_predicate_regs));
}

static int tachyum_predicate_set(struct task_struct *target,
                         const struct user_regset *regset,
                         unsigned int pos, unsigned int count,
                         const void *kbuf, const void __user *ubuf)
{
	int ret;
	struct tachyum_predicate_regs *predicate_regs = target->thread.predicate;
	ret = user_regset_copyin(&pos, &count, &kbuf, &ubuf, predicate_regs,
	    0, sizeof(struct tachyum_predicate_regs));
	return ret;
}

static int tachyum_hwdebug_get(struct task_struct *target,
                         const struct user_regset *regset,
                         struct membuf to)
{
	const struct tachyum_hwdebug_regs *hwdebug_regs = &target->thread.hwdebug;
	return
	    membuf_write(&to, hwdebug_regs, sizeof(struct tachyum_hwdebug_regs));
}

static int tachyum_hwdebug_set(struct task_struct *target,
                         const struct user_regset *regset,
                         unsigned int pos, unsigned int count,
                         const void *kbuf, const void __user *ubuf)
{
	int ret;
	struct tachyum_hwdebug_regs *hwdebug_regs = &target->thread.hwdebug;
	ret = user_regset_copyin(&pos, &count, &kbuf, &ubuf, hwdebug_regs,
	    0, sizeof(struct tachyum_hwdebug_regs));
	set_hw_debug_enabled(task_pt_regs(target));
	return ret;
}

static const struct user_regset tachyum_user_regset[] = {
	[REGSET_X] = {
		.core_note_type = NT_PRSTATUS,
		.n = ELF_NGREG,
		.size = sizeof(elf_greg_t),
		.align = sizeof(elf_greg_t),
		.regset_get = &tachyum_gpr_get,
		.set = &tachyum_gpr_set,
	},
	[REGSET_F] = {
		.core_note_type = NT_PRFPREG,
		.n = ELF_NFPREG,
		.size = sizeof(elf_fpreg_t),
		.align = sizeof(elf_fpreg_t),
		.regset_get = &tachyum_fpr_get,
		.set = &tachyum_fpr_set,
	},
	[REGSET_PREDICATE] = {
		.core_note_type = NT_TACHYUM_PREDICATE,
		.n = ELF_NPREDREG,
		.size = sizeof(tachyum_pred_reg_t),
		.align = 4,
		.regset_get = tachyum_predicate_get,
		.set = tachyum_predicate_set,
	},
	[REGSET_HW_DEBUG] = {
		.core_note_type = NT_TACHYUM_HW_DEBUG,
		.n = sizeof(struct tachyum_hwdebug_regs) / sizeof(u64),
		.size = sizeof(u64),
		.align = sizeof(u64),
		.regset_get = tachyum_hwdebug_get,
		.set = tachyum_hwdebug_set,
	},
};

static const struct user_regset_view tachyum_user_native_view = {
	.name = "tachyum",
	.e_machine = EM_TACHYUM,
	.regsets = tachyum_user_regset,
	.n = ARRAY_SIZE(tachyum_user_regset),
};

const struct user_regset_view *task_user_regset_view(struct task_struct *task)
{
	return &tachyum_user_native_view;
}

void ptrace_disable(struct task_struct *child)
{
	clear_tsk_thread_flag(child, TIF_SYSCALL_TRACE);
	user_disable_single_step(child);
}

long arch_ptrace(struct task_struct *child, long request,
		 unsigned long addr, unsigned long data)
{
	long ret = -EIO;

	switch (request) {
	default:
		ret = ptrace_request(child, request, addr, data);
		break;
	}

	return ret;
}

/*
 * Allows PTRACE_SYSCALL to work.  These are called from entry.S in
 * {handle,ret_from}_syscall.
 */
asmlinkage __visible int do_syscall_trace_enter(struct pt_regs *regs)
{
	if (test_thread_flag(TIF_SYSCALL_TRACE))
		if (ptrace_report_syscall_entry(regs))
			return -1;

	/*
	 * Do seccomp after ptrace, to catch any tracer changes: a
	 * SECCOMP_RET_ERRNO/TRAP/KILL decision (return -1) must suppress the
	 * syscall.  entry.S honors the -1 return via ret_from_syscall_rejected.
	 */
	if (secure_computing() == -1)
		return -1;

#ifdef CONFIG_HAVE_SYSCALL_TRACEPOINTS
	if (test_thread_flag(TIF_SYSCALL_TRACEPOINT))
		trace_sys_enter(regs, syscall_get_nr(current, regs));
#endif
	audit_syscall_entry(regs->regs[TACHYUM_SC7], regs->regs[TACHYUM_SC0], regs->regs[TACHYUM_SC1], regs->regs[TACHYUM_SC2], regs->regs[TACHYUM_SC3]);
	return 0;
}

asmlinkage __visible void do_syscall_trace_exit(struct pt_regs *regs)
{
	int step;

	audit_syscall_exit(regs);

	step = test_thread_flag(TIF_SINGLESTEP);
	if (step || test_thread_flag(TIF_SYSCALL_TRACE))
		ptrace_report_syscall_exit(regs, step);

#ifdef CONFIG_HAVE_SYSCALL_TRACEPOINTS
	if (test_thread_flag(TIF_SYSCALL_TRACEPOINT))
		trace_sys_exit(regs, regs->regs[TACHYUM_SC0]);
#endif

	rseq_syscall(regs);
}

/**
 * regs_within_kernel_stack() - check the address in the stack
 * @regs:      pt_regs which contains kernel stack pointer.
 * @addr:      address which is checked.
 *
 * regs_within_kernel_stack() checks @addr is within the kernel stack page(s).
 * If @addr is within the kernel stack, it returns true. If not, returns false.
 */
static bool regs_within_kernel_stack(struct pt_regs *regs, unsigned long addr)
{
	return (addr & ~(THREAD_SIZE - 1))  ==
		(kernel_stack_pointer(regs) & ~(THREAD_SIZE - 1));
}

/**
 * regs_get_kernel_stack_nth() - get Nth entry of the stack
 * @regs:	pt_regs which contains kernel stack pointer.
 * @n:		stack entry number.
 *
 * regs_get_kernel_stack_nth() returns @n th entry of the kernel stack which
 * is specified by @regs. If the @n th entry is NOT in the kernel stack,
 * this returns 0.
 */
unsigned long regs_get_kernel_stack_nth(struct pt_regs *regs, unsigned int n)
{
	unsigned long *addr = (unsigned long *)kernel_stack_pointer(regs);

	addr += n;
	if (regs_within_kernel_stack(regs, (unsigned long)addr))
		return *addr;
	else
		return 0;
}

struct pt_regs_offset {
	const char *name;
	int offset;
};

#define REG_OFFSET_NAME(r) {.name = #r, .offset = offsetof(struct pt_regs, r)}
#define REG_OFFSET_END {.name = NULL, .offset = 0}
#define GPR_OFFSET_NAME(r) \
	{.name = "r" #r, .offset = offsetof(struct pt_regs, regs[r])}

static const struct pt_regs_offset regoffset_table[] = {
	GPR_OFFSET_NAME(0),
	{.name = "sp", .offset = offsetof(struct pt_regs, regs[0])},
	GPR_OFFSET_NAME(1),
	GPR_OFFSET_NAME(2),
	GPR_OFFSET_NAME(3),
	GPR_OFFSET_NAME(4),
	GPR_OFFSET_NAME(5),
	GPR_OFFSET_NAME(6),
	GPR_OFFSET_NAME(7),
	GPR_OFFSET_NAME(8),
	GPR_OFFSET_NAME(9),
	GPR_OFFSET_NAME(10),
	GPR_OFFSET_NAME(11),
	GPR_OFFSET_NAME(12),
	GPR_OFFSET_NAME(13),
	GPR_OFFSET_NAME(14),
	GPR_OFFSET_NAME(15),
	{.name = "ra", .offset = offsetof(struct pt_regs, regs[15])},
	GPR_OFFSET_NAME(16),
	GPR_OFFSET_NAME(17),
	GPR_OFFSET_NAME(18),
	GPR_OFFSET_NAME(19),
	GPR_OFFSET_NAME(20),
	GPR_OFFSET_NAME(21),
	GPR_OFFSET_NAME(22),
	GPR_OFFSET_NAME(23),
	GPR_OFFSET_NAME(24),
	GPR_OFFSET_NAME(25),
	GPR_OFFSET_NAME(26),
	GPR_OFFSET_NAME(27),
	GPR_OFFSET_NAME(28),
	GPR_OFFSET_NAME(29),
	GPR_OFFSET_NAME(30),
	GPR_OFFSET_NAME(31),
	REG_OFFSET_NAME(pc),
	REG_OFFSET_NAME(rsp),
	REG_OFFSET_NAME(sigaltstack_use_flag),
	REG_OFFSET_NAME(rwra),
	REG_OFFSET_NAME(kifa),
	REG_OFFSET_NAME(kcsr),
	REG_OFFSET_NAME(kisr),
	REG_OFFSET_NAME(orig_a0),
	REG_OFFSET_END,
};

/**
 * regs_query_register_offset() - query register offset from its name
 * @name:	the name of a register
 *
 * regs_query_register_offset() returns the offset of a register in struct
 * pt_regs from its name. If the name is invalid, this returns -EINVAL;
 */
int regs_query_register_offset(const char *name)
{
	const struct pt_regs_offset *roff;

	for (roff = regoffset_table; roff->name != NULL; roff++)
		if (!strcmp(roff->name, name))
			return roff->offset;
	return -EINVAL;
}
