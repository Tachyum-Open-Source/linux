/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2017 Andes Technology Corporation */
/* Copyright (C) 2023 Tachyum, Inc */

#include <linux/init.h>
#include <linux/linkage.h>
#include <asm/asm.h>
#include <asm/csr.h>
#include <asm/unistd.h>
#include <asm/thread_info.h>
#include <asm/asm-offsets.h>
#include <linux/export.h>
#include <asm/ftrace.h>

	.text

	.macro SAVE_ABI_STATE
	add	sp, sp, -16
	stl [sp + 8], A1
	stl [sp + 0], ra
	.endm

	.macro RESTORE_ABI_STATE
	ldl	ra, [sp + 0]
	ldl	A1, [sp + 8]
	add	sp, sp, 16
	.endm

ENTRY(ftrace_stub)
#ifdef CONFIG_DYNAMIC_FTRACE
	.global MCOUNT_NAME
	.set    MCOUNT_NAME, ftrace_stub
#endif
	ret
ENDPROC(ftrace_stub)

#ifdef CONFIG_FUNCTION_GRAPH_TRACER
ENTRY(return_to_handler)
	// NOTE: RiscV stores only necessary register, ARM stores all ABI regs. No idea why.
	add	sp, sp, -(8*8)
	stl	[sp + 0*8], A0
	stl	[sp + 1*8], A1
	stl	[sp + 2*8], A2
	stl	[sp + 3*8], A3
	stl	[sp + 4*8], A4
	stl	[sp + 5*8], A5
	stl	[sp + 6*8], A6
	stl	[sp + 7*8], A7

	add	A0, sp, -(8*8)		// parent's fp
	jsr	ftrace_return_to_handler// addr = ftrace_return_to_hander(fp);
.align 4

	mov	ra, A0			// restore the original return address

	/* restore return value regs */
	ldl	A0, [sp + 0*8]
	ldl	A1, [sp + 1*8]
	ldl	A2, [sp + 2*8]
	ldl	A3, [sp + 3*8]
	ldl	A4, [sp + 4*8]
	ldl	A5, [sp + 5*8]
	ldl	A6, [sp + 6*8]
	ldl	A7, [sp + 7*8]
	add	sp, sp, (8*8)

	ret
ENDPROC(return_to_handler)
#endif

#ifndef CONFIG_DYNAMIC_FTRACE
#if ARCH_SUPPORTS_FTRACE_OPS
#error Static tracing does not have FTRACE_OPS support !
#endif

ENTRY(MCOUNT_NAME)
	la	T0, :xpcrel36:ftrace_stub
#ifdef CONFIG_FUNCTION_GRAPH_TRACER
	la	T1, :xpcrel36:ftrace_graph_return
	ldl	T1, [T1]
	bne	T1, T0, do_ftrace_graph_caller

	la	T1, :xpcrel36:ftrace_graph_entry
	ldl	T1, [T1]
	la	T2, :xpcrel36:ftrace_graph_entry_stub
	bne	T2, T1, do_ftrace_graph_caller
#endif
	la	T1, :xpcrel36:ftrace_trace_function
	ldl	T1, [T1]
	bne	T0, T1, do_trace
	ret

#ifdef CONFIG_FUNCTION_GRAPH_TRACER
/*
 * A pseudo representation for the function graph tracer:
 * prepare_to_return(&ra_to_caller_of_caller, ra_to_caller)
 */
.align 4
do_ftrace_graph_caller:
	SAVE_ABI_STATE

	add	A0, sp, 16 // frame address of parent ra.
	mov	A1, ra
#ifdef HAVE_FUNCTION_GRAPH_FP_TEST
#error not tested yet
#endif
	jsr	prepare_ftrace_return

.align 4
	RESTORE_ABI_STATE
	ret
#endif

/*
 * A pseudo representation for the function tracer:
 * (*ftrace_trace_function)(ra_to_caller, ra_to_caller_of_caller)
 */
.align 3
do_trace:
	SAVE_ABI_STATE

	mov A1, A0
	mov	A0, ra
	jsrr T1

.align 4
	RESTORE_ABI_STATE
	ret
ENDPROC(MCOUNT_NAME)
#endif
EXPORT_SYMBOL(MCOUNT_NAME)
