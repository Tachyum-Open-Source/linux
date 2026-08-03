/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 *
 */

#ifndef _ASM_TACHYUM_SYSCALL_H
#define _ASM_TACHYUM_SYSCALL_H

#include <uapi/linux/audit.h>
#include <linux/err.h>
#include <linux/syscalls.h>
#include <asm/asm.h>

/* The array of function pointers for syscalls. */
typedef void (*syscall_t)(void);

extern asmlinkage const syscall_t sys_call_table[__NR_syscalls] ____cacheline_aligned;

/*
 * Only the low 32 bits of orig_a0 are meaningful, so we return int.
 * This importantly ignores the high bits on 64-bit, so comparisons
 * sign-extend the low 32 bits.
 */
static inline int syscall_get_nr(struct task_struct *task,
				 struct pt_regs *regs)
{
	return regs->regs[TACHYUM_A7];
}

static inline void syscall_set_nr(struct task_struct *task,
				  struct pt_regs *regs,
				  int sysno)
{
	regs->regs[TACHYUM_A7] = sysno;
}

static inline void syscall_rollback(struct task_struct *task,
				    struct pt_regs *regs)
{
        regs->regs[TACHYUM_A0] = regs->orig_a0;
}

static inline long syscall_get_error(struct task_struct *task,
				     struct pt_regs *regs)
{
	unsigned long error = regs->regs[TACHYUM_A0];

	return IS_ERR_VALUE(error) ? error : 0;
}

static inline long syscall_get_return_value(struct task_struct *task,
					    struct pt_regs *regs)
{
	return regs->regs[TACHYUM_A0];
}

static inline void syscall_set_return_value(struct task_struct *task,
					    struct pt_regs *regs,
					    int error, long val)
{
	regs->regs[TACHYUM_A0] = (long) error ?: val;
}

static inline void syscall_get_arguments(struct task_struct *task,
					 struct pt_regs *regs,
					 unsigned long *args)
{
	args[0] = regs->orig_a0;
	args++;
	memmove(args, &regs->regs[TACHYUM_A1], 5 * sizeof(args[0]));
}

static inline void syscall_set_arguments(struct task_struct *task,
					 struct pt_regs *regs,
					 const unsigned long *args)
{
	regs->orig_a0 = args[0];
	args++;
	memmove(&regs->regs[TACHYUM_A1], args, 5 * sizeof(regs->regs[0]));
}

static inline int syscall_get_arch(struct task_struct *task)
{
	return AUDIT_ARCH_TACHYUM;
}

#endif	/* _ASM_TACHYUM_SYSCALL_H */
