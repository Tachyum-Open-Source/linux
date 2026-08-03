/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum, Inc
 */

#include <linux/init.h>
#include <linux/linkage.h>

#include <asm/asm.h>
#include <asm/csr.h>
#include <asm/unistd.h>
#include <asm/thread_info.h>
#include <asm/asm-offsets.h>
#include <linux/export.h>
#include <asm/early_boot.h>

/* Flag for IVT macros */
#define USE_KIFA	(1)

/* Use these definitions for readability */
#define STACK_SKEW_SIZE	(64)

	.text

#define PUT(x, ra, rb) stl  [sp+x], ra ; stl [sp+x+8], rb

	/*
	 * Prepares to enter a system call or exception by
	 * saving *some* or *all* user and system registers
	 * to the stack.
	 */
	.macro KERNEL_ENTRY use_kifa=0
	/*
	 * Now 'tp' is an alias 'r1'. It will contain the
	 * address of kernel 'thread_info' after the
	 * mfs instruction
	 */

	mtsb ktmp0, tp
	mfsb tp, ktp
	/* Store 'TASK_TI_USER_SP' stack */
	stl [tp + TASK_TI_USER_SP], sp

#if defined(CONFIG_TACHYUM_REG_WIN)
	/* Store 'TASK_TI_USER_RSP' rsp */
	mfsb sp, rsp
	stl [tp + TASK_TI_USER_RSP], sp
#endif

	/* Skip to '1:' if coming from usermode */
	mfsb sp, kcsr
	extr sp, sp, TACHYUM_xCSR_CPL_SHIFT, TACHYUM_xCSR_CPL_LEN
	beq sp, TACHYUM_USER_LVL, 1f /* current */

	/* Store 'TASK_TI_KERNEL_SP' stack */
	ldl sp, [tp + TASK_TI_USER_SP]
	stl [tp + TASK_TI_KERNEL_SP], sp

#if defined(CONFIG_TACHYUM_REG_WIN)
	/* Store 'TASK_TI_KERNEL_RSP' rsp */
	ldl sp, [tp + TASK_TI_USER_RSP]
	stl [tp + TASK_TI_KERNEL_RSP], sp
#endif

.align 3
1:
#if defined(CONFIG_TACHYUM_REG_WIN)
	/* Load 'TASK_TI_KERNEL_RSP' as rsp */
	ldl sp, [tp + TASK_TI_KERNEL_RSP]
	mtsb rsp, sp
#endif

	/* Restore stack from kernel */
	ldl sp, [tp + TASK_TI_KERNEL_SP]

	/* Compiler is exploiting the fact that we have small negative
	 * offsets (-64 currently). So there might be stores in function
	 * prologues to the stack area before actual stack adjustment.
	 * To preserve those stores in case interruption happens before SP
	 * adjustment, we overadjust here.
	 */
	add sp, -(PT_SIZE_ON_STACK+STACK_SKEW_SIZE)

	PUT(PT_R0,  r0,  r1)
	PUT(PT_R2,  r2,  r3)
	PUT(PT_R4,  r4,  r5)
	PUT(PT_R6,  r6,  r7)
	PUT(PT_R8,  r8,  r9)
	PUT(PT_R10, r10, r11)
	PUT(PT_R12, r12, r13)
	PUT(PT_R14, r14, r15)
	PUT(PT_R16, r16, r17)
	PUT(PT_R18, r18, r19)
	PUT(PT_R20, r20, r21)
	PUT(PT_R22, r22, r23)
	PUT(PT_R24, r24, r25)
	PUT(PT_R26, r26, r27)
	PUT(PT_R28, r28, r29)
	PUT(PT_R30, r30, r31)
#undef PUT
	/*
	 * No need to disable user-memory access (CSR.KUM) here: on
	 * interruption entry the hardware loads the live CSR from
	 * KDCSR/KXDCSR, which head.S programs with only CPL (+XI/XO)
	 * set, so handlers always start with KUM clear even when the
	 * interrupted context had it enabled (SMAP-style protection).
	 * The interrupted context's KUM bit is preserved in kcsr
	 * (saved to PT_KCSR below) and restored by rfi.
	 */
	ldl T0, [tp + TASK_TI_USER_SP]
	stl [sp + PT_SP], T0
#if IS_BUILTIN(CONFIG_TACHYUM_INSPECT_KPMF_IN_PTREGS)
	/* Keep instruction counter */
	mfs T0, kinst
	stl [sp + PT_KINST], T0
#endif
	/* Load SPR values */
	mfs T0, kip
	.if \use_kifa
	mfs T1, kifa
	.endif
	mfs T2, kisr
	mfs T3, kcsr
	mfs T4, ktmp0
	/* Store SPR into context */
	stl [sp + PT_PC],   T0
	.if \use_kifa
	stl [sp + PT_KIFA], T1
	.endif
	stl [sp + PT_KISR], T2
	stl [sp + PT_KCSR], T3
	stl [sp + PT_TP],   T4

#if defined(CONFIG_TACHYUM_REG_WIN)
	ldl T0, [tp + TASK_TI_USER_RSP]
	stl [sp + PT_RSP], T0
#endif

	/* critical section ends here */
	mfsb T0, csr
	bic T0, T0, TACHYUM_xCSR_XI_SHIFT
	mtsb csr, T0
	.endm

	/*
	 * Prepares to return from a system call
	 * or exception by restoring all registers
	 * from the stack.
	 */
	.macro KERNEL_EXIT
	/* critical section starts here */
	mfsb T1, csr
	bis T1, T1, TACHYUM_xCSR_XI_SHIFT
	mtsb csr, T1

	ldl T1, [sp + PT_PC]
	ldl T4, [sp + PT_KCSR]
#if defined(CONFIG_TACHYUM_REG_WIN)
	ldl T3, [sp + PT_RSP]
	mtsb rsp, T3
#endif
	mtsb kip,  T1
	mtsb kcsr, T4

#define GET(x, ra, rb) ldl ra, [sp+x] ; ldl rb, [sp+x+8]

	/*
	 * Restoring all registers
	 * NOTE that we need to puncture a hole
	 * in the sequence to restore sp last
	 * as we are using it for indexing
	 */
	GET(PT_R2,  r2,  r3)
	GET(PT_R4,  r4,  r5)
	GET(PT_R6,  r6,  r7)
	GET(PT_R8,  r8,  r9)
	GET(PT_R10, r10, r11)
	GET(PT_R12, r12, r13)
	GET(PT_R14, r14, r15)
	GET(PT_R16, r16, r17)
	GET(PT_R18, r18, r19)
	GET(PT_R20, r20, r21)
	GET(PT_R22, r22, r23)
	GET(PT_R24, r24, r25)
	GET(PT_R26, r26, r27)
	GET(PT_R28, r28, r29)
	GET(PT_R30, r30, r31)

	/* SP is currently at r0, so this pair is last */
	ldl tp, [sp + PT_TP]
	ldl sp, [sp + PT_SP]
	.endm

#if !IS_ENABLED(CONFIG_PREEMPT)
.set resume_kernel, restore_all
#endif

/*
 * Setup exception handling code for IVT calls
 */
	.macro IVT_SETUP use_kifa=0 vect_nr=0
	KERNEL_ENTRY \use_kifa
#ifdef CONFIG_TACHYUM_VECTORS_STATS
	.if (\vect_nr == TACHYUM_V_TIMER) || (\vect_nr == TACHYUM_V_KHCALL)
		mov A0, sp
		jsr tachyum_stats_ivt_enter
		.align 4
		.if \vect_nr == TACHYUM_V_KHCALL
			/* Restore syscall arguments */
			ldl A0, [sp + PT_R24]
			ldl A1, [sp + PT_R25]
			ldl A2, [sp + PT_R26]
			ldl A3, [sp + PT_R27]
			ldl A4, [sp + PT_R28]
			ldl A5, [sp + PT_R29]
			ldl A6, [sp + PT_R30]
			ldl A7, [sp + PT_R31]
		.endif
	.endif
#endif
	la ra, :xpcrel36: ret_from_exception
	.endm

	.macro IVT_ENABLE_IE
	ei
	.endm

	.macro IVT_PREPARE_FN_ARGS
	mov A0, sp 		/* arg0 - pt_regs */
	ldl A1, [sp + PT_KISR]	/* arg1 - kisr */
	.endm

SYM_FUNC_START(handle_syscall)
	/* save the initial A0 value (needed in signal handlers) */
	stl [sp + PT_ORIG_A0], A0

	/* Trace syscalls, but only if requested by the user. */
	ldl T0, [tp + TASK_TI_FLAGS]
	ban T0, `_TIF_SYSCALL_WORK, handle_syscall_trace_enter

.align 3
check_syscall_nr:
	/* Check to make sure we don't jump to a bogus syscall number. */
	la T1, :xpcrel36: sys_ni_syscall
	/* Syscall number held in SC7 */
	bhs SC7, `__NR_syscalls, .L1
	la T0, :xpcrel36: sys_call_table
	ldl T1, [SC7 * 8 + T0]

.align 3
.L1:
	jsrr T1
.align 4

	/* After syscall: set user A0 to kernel A0 */
	stl [sp + PT_A0], A0

.align 3
ret_from_syscall_rejected:
	/*
	 * Reached directly when a tracer or seccomp asked to cancel the
	 * syscall: the syscall body never ran and PT_A0 already holds the
	 * return value the tracer/seccomp installed, so we skip the store
	 * above and must not clobber it.
	 *
	 * Trace syscalls, but only if requested by the user. With
	 * CONFIG_DEBUG_RSEQ we must always take the slow path so that
	 * do_syscall_trace_exit() -> rseq_syscall() runs on every syscall.
	 */
#ifndef CONFIG_DEBUG_RSEQ
	ldl S0, [tp + TASK_TI_FLAGS]
	baz S0, `(_TIF_SYSCALL_WORK|_TIF_SINGLESTEP), ret_from_exception
#endif
	mov A0, sp
	jsr do_syscall_trace_exit
.align 4

.align 3
.global ret_from_exception
ret_from_exception:
	ldw S0, [sp + PT_KCSR]
	/* There is no di instruction without an operand, but here we don't
	 * care, so we just use T0, as it's "good enough"
	 */
	di T0
	/* check if CPL has USER_LVL */
	/* if not, resume kernel */
	extr S0, S0, TACHYUM_xCSR_CPL_SHIFT, TACHYUM_xCSR_CPL_LEN
	bne S0, TACHYUM_USER_LVL, resume_kernel
	/* resume userspace: Interrupts must be disabled here
           so flags are checked atomically */
	ldl S0, [tp + TASK_TI_FLAGS]  /* current_thread_info->flags */
	li T0, _TIF_WORK_MASK
	ban S0, T0, work_pending
#ifdef CONFIG_KERNEL_MODE_VPU_VER1
	baz S0, `_TIF_PARTIAL_VECT, 1f
	jsr __fstate_restore_partial
.align 4
1:
#endif
	/* Revert stack change on kernel entry  and
	 * aave unwound kernel stack pointer in thread_info */
	add T0, sp, PT_SIZE_ON_STACK+STACK_SKEW_SIZE
	stl [tp + TASK_TI_KERNEL_SP], T0
#if defined(CONFIG_TACHYUM_REG_WIN)
	flushw
	mfsb T0, rsp
	/* Save register window kernel stack pointer in thread_info */
	stl [tp + TASK_TI_KERNEL_RSP], T0
#endif

.align 3
restore_all:
#ifdef CONFIG_TACHYUM_VECTORS_STATS
	mov A0, sp
	jsr tachyum_stats_ivt_exit
	.align 4
#endif
	KERNEL_EXIT
	rfi

.align 3
ret_from_error:
	GET(PT_R2, r2, r3)
	GET(PT_R4, r4, r5)
	GET(PT_R6, r6, r7)
	GET(PT_R8, r8, r9)
	GET(PT_R10, r10, r11)
	GET(PT_R12, r12, r13)
	GET(PT_R14, r14, r15)
	GET(PT_R16, r16, r17)
	GET(PT_R18, r18, r19)
	GET(PT_R20, r20, r21)
	GET(PT_R22, r22, r23)
	GET(PT_R24, r24, r25)
	GET(PT_R26, r26, r27)
	GET(PT_R28, r28, r29)
	GET(PT_R30, r30, r31)
	GET(PT_R0, r0, r1)
	rfi

#if IS_ENABLED(CONFIG_PREEMPT)

.align 3
resume_kernel:
	ldl T0, [tp + TASK_TI_PREEMPT_COUNT]
	bne T0, 0, restore_all

.align 3
.Lneed_resched:
	ldl S0, [tp + TASK_TI_FLAGS]
	baz S0, _TIF_NEED_RESCHED, restore_all
	jsr preempt_schedule_irq
.align 4

	jmp .Lneed_resched
#endif

.align 3
work_pending:
	/* Enter slow path for supplementary processing */
	la ra, :xpcrel36: ret_from_exception
	ban S0, _TIF_NEED_RESCHED, work_resched

.align 3
work_notifysig:
	/* Handle pending signals and notify-resume requests */
	ei
	mov A0, sp  /* pt_regs */
	mov A1, S0  /* current_thread_info->flags */
	jmp do_notify_resume

.align 3
work_resched:
	jmp schedule

/* Slow paths for ptrace. */

SYM_CODE_START(handle_syscall_trace_enter)
	mov A0, sp
	jsr do_syscall_trace_enter
.align 4

	/*
	 * do_syscall_trace_enter() returns nonzero when a tracer or seccomp
	 * asked to suppress this syscall.  Save it before the argument reload
	 * below clobbers A0 (== SC0), then take the reject path.
	 */
	mov T0, A0
	GET(PT_SC0, SC0, SC1)
	GET(PT_SC2, SC2, SC3)
	GET(PT_SC4, SC4, SC5)
	GET(PT_SC6, SC6, SC7)
#undef GET
	bne T0, 0, ret_from_syscall_rejected
	jmp check_syscall_nr
SYM_CODE_END(handle_syscall_trace_enter)

SYM_FUNC_END(handle_syscall)

SYM_FUNC_START(ret_from_fork)
	la ra, :xpcrel36: ret_from_exception
	jmp schedule_tail
SYM_FUNC_END(ret_from_fork)

SYM_FUNC_START(ret_from_kernel_thread)
	jsr schedule_tail
.align 4

	/* Call fn(arg) */
	la ra, :xpcrel36: ret_from_exception
	mov A0, S1
	jmpr S0
SYM_FUNC_END(ret_from_kernel_thread)

/*
 * Integer register context switch
 * The callee-saved registers must be saved and restored.
 * check arch/tachyum/include/asm/asm.h
 *
 *   A0: previous task_struct (must be preserved across the switch)
 *   A1: next task_struct
 *
 * The value of A0 and A1 must be preserved by this function, as that's how
 * arguments are passed to schedule_tail.
 */
SYM_FUNC_START(cpu_switch_to)
#if TASK_TI != 0
#error "TASK_TI != 0: T1 will contain a 'struct thread_info', not a 'struct task_struct' so get_current() won't work."
#endif
	/* Save context into prev->thread */
	/* Restore context from next->thread */

	stl [A0 + TASK_THREAD_RA], ra
	stl [A0 + TASK_THREAD_SP], sp
	ldl ra,  [A1 + TASK_THREAD_RA]
	ldl sp,  [A1 + TASK_THREAD_SP]

#define GET(x, ra, rb) ldl ra, [A1+x] ; ldl rb, [A1+x+8]
#define PUT(x, ra, rb) stl  [A0+x], ra ; stl [A0+x+8], rb
	PUT(TASK_THREAD_S1, S1, S2)
	GET(TASK_THREAD_S1, S1, S2)

	PUT(TASK_THREAD_S3, S3, S4)
	GET(TASK_THREAD_S3, S3, S4)

	PUT(TASK_THREAD_S5, S5, S6)
	GET(TASK_THREAD_S5, S5, S6)

	PUT(TASK_THREAD_S7, S7, S8)
	GET(TASK_THREAD_S7, S7, S8)

	PUT(TASK_THREAD_S9, S9, S10)
	GET(TASK_THREAD_S9, S9, S10)

	PUT(TASK_THREAD_S11, S11, S12)
	GET(TASK_THREAD_S11, S11, S12)

	PUT(TASK_THREAD_S13, S13, S14)
	GET(TASK_THREAD_S13, S13, S14)

	PUT(TASK_THREAD_FP, FP, S0)
	GET(TASK_THREAD_FP, FP, S0)
#undef PUT
#undef GET

	/* Swap the CPU entry around. */
	ldw T0, [A0 + TASK_TI_CPU]
	ldw T1, [A1 + TASK_TI_CPU]
	stw [A1 + TASK_TI_CPU], T0
	stw [A0 + TASK_TI_CPU], T1

	mtsb ktp, A1
	mov tp, A1

#if defined(CONFIG_TACHYUM_REG_WIN)
	mfsb T2, rsp
	stl [A0 + TASK_THREAD_RSP], T2
	ldl T2, [A1 + TASK_THREAD_RSP]
	mtsb rsp, T2
	jmpr ra
#else
	ret
#endif
SYM_FUNC_END(cpu_switch_to)

#if defined(CONFIG_TACHYUM_INSPECT_EARLY_BOOT_CHECK)
.data
.global tachyum_exceptions_en
.align 3
tachyum_exceptions_en:
	.quad 0

#define IVT_EARLY_BOOT_CHECKPOINT				\
	la T1, :xpcrel36:tachyum_exceptions_en;			\
	ldl T2, [T1];						\
	beq T2, `0xab, 31f;					\
	EARLY_BOOT_WAIT_FOR_EMPTY_TX(EARLY_BOOT_UART, T1) 	\
	EARLY_BOOT_PRINT_NL(EARLY_BOOT_UART, T1)		\
	EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kifa, T1, T2)	\
	EARLY_BOOT_PRINT_NL(EARLY_BOOT_UART, T1)		\
	EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kip, T1, T2)	\
	EARLY_BOOT_PRINT_NL(EARLY_BOOT_UART, T1)		\
	EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kisr, T1, T2)	\
.align 3;							\
30:;		/* infinite loop */				\
	nop;							\
	jmp 30b;						\
.align 3;							\
31:
#else
#define IVT_EARLY_BOOT_CHECKPOINT
#endif

/*
 * Tachyum Interrupt Vector Table
 */

.section .text.hot
.align 17 /* 64 entrties x 2K -> Expected 128K alignement */

SYM_CODE_START(tachyum_ivt)

/* 0x0000 Dirty Bit Vector */
ENTRY_IVT(v_dirty)
	IVT_SETUP  USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unknown
SYM_FUNC_END(v_dirty)

/* 0x0800 Access Bit Vector */
ENTRY_IVT(v_access)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unknown
SYM_FUNC_END(v_access)

/* 0x1000 Break Instruction Vector */
ENTRY_IVT(v_break)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_break
SYM_FUNC_END(v_break)

/* 0x1800 External interrupt Vector */
ENTRY_IVT(v_extint)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	/* Same vector for NMI & IRQ, what a 'brilliant' idea ! */
	extr T0, A1, TACHYUM_xISR_ORDER_SHIFT, TACHYUM_xISR_ORDER_LEN
	beq T0, TACHYUM_I_NMI, 1f
.align 3
	jmp do_IRQ
.align 3
1:
	jmp do_NMI
SYM_FUNC_END(v_extint)

/* 0x2000 Virtual External interrupt */
ENTRY_IVT(v_vextint)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_trap_unknown
SYM_FUNC_END(v_vextint)

/* 0x2800 Page Not Present */
ENTRY_IVT(v_page)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_page_fault
SYM_FUNC_END(v_page)

/* 0x3000 Single Step Vector */
ENTRY_IVT(v_sstep)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_user_single_step
SYM_FUNC_END(v_sstep)

/* 0x3800 General Exception Vector */
ENTRY_IVT(v_general)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_general
SYM_FUNC_END(v_general)

/* 0x4000 Debug Vector */
ENTRY_IVT(v_debug)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_hwbreak
SYM_FUNC_END(v_debug)

/* 0x4800 Unaligned fault */
ENTRY_IVT(v_unalign)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unaligned_fault
SYM_FUNC_END(v_unalign)

/* 0x5000 Floating Point fault */
ENTRY_IVT(v_fp_fault)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_floating_point
SYM_FUNC_END(v_fp_fault)

/* 0x5800 Floating Point trap */
ENTRY_IVT(v_fp_trap)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_floating_point
SYM_FUNC_END(v_fp_trap)

/* 0x6000 Virtualization Vector */
ENTRY_IVT(v_virt)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	ldl T0, [:xpcrel36:tachyum_virt_callback]
	jmpr T0
SYM_FUNC_END(v_virt)

/* 0x6800 Performance Counters Vector */
ENTRY_IVT(v_perf)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_perf_pmc_IRQ
SYM_FUNC_END(v_perf)

/* 0x7000 Access Rights Vector */
ENTRY_IVT(v_rights)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_page_fault
SYM_FUNC_END(v_rights)

/* 0x7800 Taken Branch Vector */
ENTRY_IVT(v_taken_br)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unknown
SYM_FUNC_END(v_taken_br)

/* 0x8000 Unsupported Data Reference Vector */
ENTRY_IVT(v_unsup)
	IVT_SETUP USE_KIFA
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unknown
SYM_FUNC_END(v_unsup)

/* 0x8800 Lower Privilege Transfer Vector */
ENTRY_IVT(v_low_priv)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp do_trap_unknown
SYM_FUNC_END(v_low_priv)

/* 0x9000 Thermal Sensor Interrupt Vector */
ENTRY_IVT(v_therm)
	IVT_EARLY_BOOT_CHECKPOINT
.align 3
	jmp .
SYM_FUNC_END(v_therm)

/* 0x9800 Machine Check and Recovery Vector */
ENTRY_IVT(v_mcr)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_MCE
SYM_FUNC_END(v_mcr)

/* 0xA000 INIT Interrupt Vector */
ENTRY_IVT(v_init)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_init)

/* 0xA800 Platform Management Interrupt Vector */
ENTRY_IVT(v_pmi)
	IVT_EARLY_BOOT_CHECKPOINT
.align 3
	jmp .
SYM_FUNC_END(v_pmi)

/* 0xB000 Timer Vector */
ENTRY_IVT(v_timer)
	IVT_SETUP vect_nr=TACHYUM_V_TIMER
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_timer)

/* 0xB800 Corrected Machine Check Interrupt Vector */
ENTRY_IVT(v_cmc)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_MCE
SYM_FUNC_END(v_cmc)

/* 0xC000 Internal Error Interrupt Vector */
ENTRY_IVT(v_err)
	IVT_EARLY_BOOT_CHECKPOINT
.align 3
	jmp .
SYM_FUNC_END(v_err)

/* 0xC800 Inter-Processor Interrupt Vector 0 */
ENTRY_IVT(v_ipi0)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_ipi0)

/* 0xD000 Inter-Processor Interrupt Vector 1 */
ENTRY_IVT(v_ipi1)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_ipi1)

/* 0xD800 Inter-Processor Interrupt Vector 2 */
ENTRY_IVT(v_ipi2)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_ipi2)

/* 0xE000 Inter-Processor Interrupt Vector 3 */
ENTRY_IVT(v_ipi3)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_IRQ
SYM_FUNC_END(v_ipi3)

/* 0xE800 System Calls */
ENTRY_IVT(v_khcall)
	IVT_SETUP vect_nr=TACHYUM_V_KHCALL
	IVT_EARLY_BOOT_CHECKPOINT
	IVT_ENABLE_IE
	jmp handle_syscall
SYM_FUNC_END(v_khcall)

/* 0xF000 External Pin 0 Interrupt */
ENTRY_IVT(v_epin0)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	jmp do_IRQ
SYM_FUNC_END(v_epin0)

/* 0xF800 External Pin 1 Interrupt */
ENTRY_IVT(v_epin1)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	jmp do_IRQ
SYM_FUNC_END(v_epin1)

/* 0x10000 Unrestored Vector Registers */
ENTRY_IVT(v_ruvr)
	IVT_EARLY_BOOT_CHECKPOINT
.align 3
	jmp .
SYM_FUNC_END(v_ruvr)

/* 0x10800 Machine Check Fault Vector */
/* Treat same as MCE */
ENTRY_IVT(v_mcr_fault)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_MCE
SYM_FUNC_END(v_mcr_fault)

/* 0x11000 Divide_Error_Fault */
ENTRY_IVT(v_divide_error)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	jmp do_trap_divide_by_zero
SYM_FUNC_END(v_divide_error)

/* 0x11800 System Management Mode */
ENTRY_IVT(v_smm)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	jmp do_trap_unknown
SYM_FUNC_END(v_smm)

/* 0x12000 Instruction Profiling Vector for Fetches and Execution Samples */
ENTRY_IVT(v_ipu)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_perf_ipu_IRQ
SYM_FUNC_END(v_ipu)

/* 0x12800 Security Interrupt */
ENTRY_IVT(v_sec)
	IVT_SETUP
	IVT_PREPARE_FN_ARGS
	IVT_EARLY_BOOT_CHECKPOINT
	jmp do_trap_unknown
SYM_FUNC_END(v_sec)


SYM_CODE_END(tachyum_ivt)
