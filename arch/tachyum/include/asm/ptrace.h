/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 *
 *   This program is free software; you can redistribute it and/or
 *   modify it under the terms of the GNU General Public License
 *   as published by the Free Software Foundation, version 2.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 */

#ifndef _ASM_TACHYUM_PTRACE_H
#define _ASM_TACHYUM_PTRACE_H

#include <uapi/asm/ptrace.h>
#include <asm/csr.h>
#include <asm/asm.h>
#include <linux/compiler.h>

#ifndef __ASSEMBLY__

/*
 * This struct defines the way the registers are stored on the stack
 * during an exception. Note that sizeof(struct pt_regs) has to be a
 * multiple of 16 (for stack alignment). struct user_pt_regs must form
 * a prefix of struct pt_regs.
 */
struct pt_regs {
        /* XXX - Since user_pt_regs is identical to the second struct in this union,
         *       do we need the union?
         */
	union {
		struct user_pt_regs user_regs;
		struct {
			unsigned long regs[32];
			unsigned long pc;
			unsigned long rsp;
			unsigned long sigaltstack_use_flag;
			unsigned long rwra;
		};
	};
	unsigned long kifa;
	unsigned long kcsr;
	unsigned long kisr;
	/* r0 value before the syscall */
	unsigned long orig_a0;
#if IS_BUILTIN(CONFIG_TACHYUM_INSPECT_KPMF_IN_PTREGS)
	unsigned long inst_retired;
	unsigned long resv0;
#endif
};

#define REG_FMT "%016lx"

#define user_mode(regs) (TACHYUM_xCSR_CPL_EXTR((regs)->kcsr) == TACHYUM_USER_LVL)

#define MAX_REG_OFFSET offsetof(struct pt_regs, orig_a0)

extern int regs_query_register_offset(const char *name);
extern unsigned long regs_get_kernel_stack_nth(struct pt_regs *regs,
					       unsigned int n);

/**
 * regs_get_register() - get register value from its offset
 * @regs:	pt_regs from which register value is gotten
 * @offset:	offset of the register.
 *
 * regs_get_register returns the value of a register whose offset from @regs.
 * The @offset is the offset of the register in struct pt_regs.
 * If @offset is bigger than MAX_REG_OFFSET, this returns 0.
 */
static inline unsigned long regs_get_register(struct pt_regs *regs,
					      unsigned int offset)
{
	if (unlikely(offset > MAX_REG_OFFSET))
		return 0;

	return *(unsigned long *)((unsigned long)regs + offset);
}

#define arch_has_single_step()    (1)

static inline unsigned long instruction_pointer(struct pt_regs *regs)
{
	return regs->pc;
}
static inline void instruction_pointer_set(struct pt_regs *regs,
					   unsigned long val)
{
	regs->pc = val;
}

#define profile_pc(regs) instruction_pointer(regs)

static inline unsigned long user_stack_pointer(struct pt_regs *regs)
{
	return regs->regs[TACHYUM_SP];
}
static inline void user_stack_pointer_set(struct pt_regs *regs,
					  unsigned long val)
{
	regs->regs[TACHYUM_SP] = val;
}

/* Valid only for Kernel mode traps. */
static inline unsigned long kernel_stack_pointer(struct pt_regs *regs)
{
	return regs->regs[TACHYUM_SP];
}

static inline unsigned long frame_pointer(struct pt_regs *regs)
{
	return regs->regs[TACHYUM_FP];
}
static inline void frame_pointer_set(struct pt_regs *regs,
				     unsigned long val)
{
	regs->regs[TACHYUM_FP] = val;
}

static inline unsigned long regs_return_value(struct pt_regs *regs)
{
	return regs->regs[TACHYUM_SC0];
}

static inline void set_hw_debug_enabled(struct pt_regs *regs)
{
	regs->kcsr |= TACHYUM_xCSR_DE_MASK;
}

static inline void set_hw_debug_disabled(struct pt_regs *regs)
{
	regs->kcsr &= ~TACHYUM_xCSR_DE_MASK;
}

static inline bool is_hw_debug_enabled(const struct pt_regs *regs)
{
	return regs->kcsr & TACHYUM_xCSR_DE_MASK;
}

#endif /* __ASSEMBLY__ */

#endif /* _ASM_TACHYUM_PTRACE_H */
