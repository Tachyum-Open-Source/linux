/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2017 Andes Technology Corporation */
/* Copyright (C) 2023 Tachyum, Inc */

#ifndef _ASM_TACHYUM_FTRACE_H
#define _ASM_TACHYUM_FTRACE_H

/* Number of bytes for fentry block */
#define FENTRY_BLOCK_SIZE	(16)
/* Number of bytes for fentry block */
#define FENTRY_CALLBLOCK_SIZE	(8)
/* 'jsr' offset in bytes in fentry block */
#define FENTRY_BLOCK_JSR_OFFSET	(4)
/* Required by generic ftrace to compare 'rec' and dump */
#define MCOUNT_INSN_SIZE	(16)

/*
 * The graph frame test is not possible if CONFIG_FRAME_POINTER is not enabled.
 * Check arch/riscv/kernel/mcount.S for detail.
 */
#if defined(CONFIG_FUNCTION_GRAPH_TRACER) && defined(CONFIG_FRAME_POINTER)
// NOTE: No support to trace frame pointer yet, to be done
// #define HAVE_FUNCTION_GRAPH_FP_TEST
#endif
#define HAVE_FUNCTION_GRAPH_RET_ADDR_PTR

/*
 * Clang prior to 13 had "mcount" instead of "_mcount":
 * https://reviews.llvm.org/D98881
 */
#if defined(CONFIG_CC_IS_GCC) || CONFIG_CLANG_VERSION >= 130000
#define MCOUNT_NAME _mcount
#else
#define MCOUNT_NAME mcount
#endif

/*
 * NOTE:
 * ARCH_SUPPORTS_FTRACE_OPS requires to pass 4 arguments to generic layer:
 *   caller, caller's caller, ops pointer (NULL), regs pointer.
 * otherwise it requires 2 arguments:
 *   caller, caller's caller
 * Decided to use simple version for static tracing
 */
#if defined(CONFIG_DYNAMIC_FTRACE)
#define ARCH_SUPPORTS_FTRACE_OPS 1
#else
#define ARCH_SUPPORTS_FTRACE_OPS 0
#endif

#ifndef __ASSEMBLY__
void MCOUNT_NAME(void);
static inline unsigned long ftrace_call_adjust(unsigned long addr)
{
	/*
	 * Analyzing caller position ('jsr _mcount' in stream of instructions)
	 * based on RA in backward is quite costly. FENTRY has no such a problem (jsr has always 4B offset),
	 * but to keep unify approach we trace RA address instead of the caller address.
	 */
	return (addr + FENTRY_BLOCK_SIZE) & (~(FENTRY_BLOCK_SIZE - 1));
}

struct dyn_arch_ftrace {
};
#endif

#ifdef CONFIG_DYNAMIC_FTRACE

#define MCOUNT_ADDR		((unsigned long)MCOUNT_NAME)
#define TACHYUM_INSN_JSR		(0x52000000U)
#define TACHYUM_INSN_NOP		(0x00000001U)
#define TACHYUM_INSN_MOV_T0_RA	(0x0009e010U)

#ifndef __ASSEMBLY__
struct dyn_ftrace;
int ftrace_init_nop(struct module *mod, struct dyn_ftrace *rec);
#define ftrace_init_nop ftrace_init_nop
void prepare_ftrace_return(unsigned long *parent, unsigned long self_addr,
			   unsigned long frame_pointer);
#endif

#endif

#endif /* _ASM_TACHYUM_FTRACE_H */
