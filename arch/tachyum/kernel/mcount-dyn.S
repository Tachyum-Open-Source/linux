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

	.macro SAVE_ABI
	add	sp, sp, -(8*10)
	stl	[sp + 8*0], A0
	stl	[sp + 8*1], A1
	stl	[sp + 8*2], A2
	stl	[sp + 8*3], A3
	stl	[sp + 8*4], A4
	stl	[sp + 8*5], A5
	stl	[sp + 8*6], A6
	stl	[sp + 8*7], A7
	stl	[sp + 8*8], T0 // parent IP
	stl	[sp + 8*9], ra // caller IP
	.endm

	.macro RESTORE_ABI
	ldl	A0, [sp + 8*0]
	ldl	A1, [sp + 8*1]
	ldl	A2, [sp + 8*2]
	ldl	A3, [sp + 8*3]
	ldl	A4, [sp + 8*4]
	ldl	A5, [sp + 8*5]
	ldl	A6, [sp + 8*6]
	ldl	A7, [sp + 8*7]
	ldl	ra, [sp + 8*8] // parent IP
	ldl	T0, [sp + 8*9] // caller IP
	add	sp, sp, (8*10)
	.endm

	.macro SAVE_ALL
	add	sp, sp, -(PT_SIZE_ON_STACK)
	stl	[sp + PT_R1], r1
	stl	[sp + PT_R2], r2 // parent IP
	stl	[sp + PT_R3], r3
	stl	[sp + PT_R4], r4
	stl	[sp + PT_R5], r5
	stl	[sp + PT_R6], r6
	stl	[sp + PT_R7], r7
	stl	[sp + PT_R8], r8
	stl	[sp + PT_R9], r9
	stl	[sp + PT_R10], r10
	stl	[sp + PT_R11], r11
	stl	[sp + PT_R12], r12
	stl	[sp + PT_R13], r13
	stl	[sp + PT_R14], r14
	stl	[sp + PT_R15], r15 // caller IP
	stl	[sp + PT_R16], r16
	stl	[sp + PT_R17], r17
	stl	[sp + PT_R18], r18
	stl	[sp + PT_R19], r19
	stl	[sp + PT_R20], r20
	stl	[sp + PT_R21], r21
	stl	[sp + PT_R22], r22
	stl	[sp + PT_R23], r23
	stl	[sp + PT_R24], r24
	stl	[sp + PT_R25], r25
	stl	[sp + PT_R26], r26
	stl	[sp + PT_R27], r27
	stl	[sp + PT_R28], r28
	stl	[sp + PT_R29], r29
	stl	[sp + PT_R30], r30
	stl	[sp + PT_R31], r31
	add T1, sp, (PT_SIZE_ON_STACK)
	stl	[sp + PT_R0], T1
	.endm

	.macro RESTORE_ALL
	ldl	r1, [sp + PT_R1]
	ldl	ra, [sp + PT_R2] // parent IP
	ldl	r3, [sp + PT_R3]
	ldl	r4, [sp + PT_R4]
	ldl	r5, [sp + PT_R5]
	ldl	r6, [sp + PT_R6]
	ldl	r7, [sp + PT_R7]
	ldl	r8, [sp + PT_R8]
	ldl	r9, [sp + PT_R9]
	ldl	r10, [sp + PT_R10]
	ldl	r11, [sp + PT_R11]
	ldl	r12, [sp + PT_R12]
	ldl	r13, [sp + PT_R13]
	ldl	r14, [sp + PT_R14]
	ldl	T0, [sp + PT_R15] // caller IP
	ldl	r16, [sp + PT_R16]
	ldl	r17, [sp + PT_R17]
	ldl	r18, [sp + PT_R18]
	ldl	r19, [sp + PT_R19]
	ldl	r20, [sp + PT_R20]
	ldl	r21, [sp + PT_R21]
	ldl	r22, [sp + PT_R22]
	ldl	r23, [sp + PT_R23]
	ldl	r24, [sp + PT_R24]
	ldl	r25, [sp + PT_R25]
	ldl	r26, [sp + PT_R26]
	ldl	r27, [sp + PT_R27]
	ldl	r28, [sp + PT_R28]
	ldl	r29, [sp + PT_R29]
	ldl	r30, [sp + PT_R30]
	ldl	r31, [sp + PT_R31]
	add	sp, sp, (PT_SIZE_ON_STACK)
	.endm

ENTRY(ftrace_caller)
	SAVE_ABI

	mov A0, ra
	mov	A1, T0
	la	A2, :xpcrel36:function_trace_op
	ldl	A2, [A2]
	mov	A3, sp

ftrace_call:
	.global ftrace_call
	jsr	ftrace_stub
	.align 4

#ifdef CONFIG_FUNCTION_GRAPH_TRACER
	add	A0, sp, + 8*8
	ldl	A1, [sp + 8*9]
	li	A2, 0
#ifdef HAVE_FUNCTION_GRAPH_FP_TEST
	#error Unsupported yet
#endif
ftrace_graph_call:
	.global ftrace_graph_call
	jsr	ftrace_stub
	.align 4
#endif

	RESTORE_ABI
	jmpr T0
ENDPROC(ftrace_caller)

#ifdef CONFIG_DYNAMIC_FTRACE_WITH_REGS
ENTRY(ftrace_regs_caller)
	SAVE_ALL

	mov	A0, ra
	mov	A1, T0
	la	A2, :xpcrel36:function_trace_op
	ldl	A2, [A2]
	mov	A3, sp

ftrace_regs_call:
	.global ftrace_regs_call
	jsr	ftrace_stub
	.align 4

#ifdef CONFIG_FUNCTION_GRAPH_TRACER
	add	A0, sp, + PT_R2
	ldl	A1, [sp + PT_RA]
	li	A2, 0
#ifdef HAVE_FUNCTION_GRAPH_FP_TEST
	#error Unsupported yet
#endif
ftrace_graph_regs_call:
	.global ftrace_graph_regs_call
	jsr	ftrace_stub
	.align 4
#endif

	RESTORE_ALL
	jmpr T0
ENDPROC(ftrace_regs_caller)
#endif /* CONFIG_DYNAMIC_FTRACE_WITH_REGS */
