/* SPDX-License-Identifier: tpL-2.0 */
/*
 * Copyright (C) 2021 Tachyum, Inc
 *
 */

#include <linux/linkage.h>
#include <asm/asm.h>
#include <asm/asm-offsets.h>
#include <asm/csr.h>

	.text
	.altmacro

#if TACHYUM_A0 != 24
#error "A0 is different from R24"
#endif

#define R_PUT(base, ofs, ra) stl [base + ofs], ra
#define R_GET(base, ofs, ra) ldl ra, [base + ofs]

#if 0
  #define V_PUT(base, ofs, n) fst [base + ofs], d##n
  #define V_GET(base, ofs, n) fld d##n, [base + ofs]
#else
  #define V_PUT(base, ofs, n) vst [base + ofs], p0, l##n
  #define V_GET(base, ofs, n) vld l##n, p0, [base + ofs]
#endif

#define P_PUT(base, ofs, n) pst [base + ofs], p##n
#define P_GET(base, ofs, n) pld p##n, [base + ofs]

.macro HYP_ENTRY
	/* Load host 'vcpu_arch' */
	mtsb htmp0, TP
	mfsb TP, htp

	/* Store guest GPRs */
	R_PUT(TP, KVM_ARCH_GUEST_R0, r0)
	R_PUT(TP, KVM_ARCH_GUEST_R1, r1)
	R_PUT(TP, KVM_ARCH_GUEST_R2, r2)
	R_PUT(TP, KVM_ARCH_GUEST_R3, r3)
	R_PUT(TP, KVM_ARCH_GUEST_R4, r4)
	R_PUT(TP, KVM_ARCH_GUEST_R5, r5)
	R_PUT(TP, KVM_ARCH_GUEST_R6, r6)
	R_PUT(TP, KVM_ARCH_GUEST_R7, r7)
	R_PUT(TP, KVM_ARCH_GUEST_R8, r8)
	R_PUT(TP, KVM_ARCH_GUEST_R9, r9)
	R_PUT(TP, KVM_ARCH_GUEST_R10, r10)
	R_PUT(TP, KVM_ARCH_GUEST_R11, r11)
	R_PUT(TP, KVM_ARCH_GUEST_R12, r12)
	R_PUT(TP, KVM_ARCH_GUEST_R13, r13)
	R_PUT(TP, KVM_ARCH_GUEST_R14, r14)
	R_PUT(TP, KVM_ARCH_GUEST_R15, r15)
	R_PUT(TP, KVM_ARCH_GUEST_R16, r16)
	R_PUT(TP, KVM_ARCH_GUEST_R17, r17)
	R_PUT(TP, KVM_ARCH_GUEST_R18, r18)
	R_PUT(TP, KVM_ARCH_GUEST_R19, r19)
	R_PUT(TP, KVM_ARCH_GUEST_R20, r20)
	R_PUT(TP, KVM_ARCH_GUEST_R21, r21)
	R_PUT(TP, KVM_ARCH_GUEST_R22, r22)
	R_PUT(TP, KVM_ARCH_GUEST_R23, r23)
	R_PUT(TP, KVM_ARCH_GUEST_R24, r24)
	R_PUT(TP, KVM_ARCH_GUEST_R25, r25)
	R_PUT(TP, KVM_ARCH_GUEST_R26, r26)
	R_PUT(TP, KVM_ARCH_GUEST_R27, r27)
	R_PUT(TP, KVM_ARCH_GUEST_R28, r28)
	R_PUT(TP, KVM_ARCH_GUEST_R29, r29)
	R_PUT(TP, KVM_ARCH_GUEST_R30, r30)
	R_PUT(TP, KVM_ARCH_GUEST_R31, r31)

	/* Store guest R1/TP */
	mfsb T0, htmp0
	R_PUT(TP, KVM_ARCH_GUEST_R1, T0)

	/* Store guest PC */
	mfsb T0, hip
	R_PUT(TP, KVM_ARCH_GUEST_PC, T0)

	/* Store guest CSR */
	mfsb T0, hcsr
	R_PUT(TP, KVM_ARCH_GUEST_CSR, T0)

	/* Load host calee saved GPRs */
	R_GET(TP, KVM_ARCH_HOST_S0, S0)
	R_GET(TP, KVM_ARCH_HOST_S1, S1)
	R_GET(TP, KVM_ARCH_HOST_S2, S2)
	R_GET(TP, KVM_ARCH_HOST_S3, S3)
	R_GET(TP, KVM_ARCH_HOST_S4, S4)
	R_GET(TP, KVM_ARCH_HOST_S5, S5)
	R_GET(TP, KVM_ARCH_HOST_S6, S6)
	R_GET(TP, KVM_ARCH_HOST_S7, S7)
	R_GET(TP, KVM_ARCH_HOST_FP, FP)
	R_GET(TP, KVM_ARCH_HOST_RA, RA)
	R_GET(TP, KVM_ARCH_HOST_SP, SP)

	/* Load host 'current' */
	R_GET(TP, KVM_ARCH_HOST_HTP, TP)
	mtsb htp, TP

	/* Disable XI bit */
	mfsb T0, csr
	bic T0, T0, TACHYUM_xCSR_XI_SHIFT
	mtsb csr, T0

	ret
.endm


.macro HYP_EXIT
	/* Store host callee saved GPRs */
	R_PUT(A0, KVM_ARCH_HOST_S0, S0)
	R_PUT(A0, KVM_ARCH_HOST_S1, S1)
	R_PUT(A0, KVM_ARCH_HOST_S2, S2)
	R_PUT(A0, KVM_ARCH_HOST_S3, S3)
	R_PUT(A0, KVM_ARCH_HOST_S4, S4)
	R_PUT(A0, KVM_ARCH_HOST_S5, S5)
	R_PUT(A0, KVM_ARCH_HOST_S6, S6)
	R_PUT(A0, KVM_ARCH_HOST_S7, S7)
	R_PUT(A0, KVM_ARCH_HOST_FP, FP)
	R_PUT(A0, KVM_ARCH_HOST_RA, RA)
	R_PUT(A0, KVM_ARCH_HOST_SP, SP)

	/* Load guest CSR */
	ldl T0, [A0 + KVM_ARCH_GUEST_CSR]
	mts hcsr, T0

	/* Load guest PC */
	ldl T0, [A0 + KVM_ARCH_GUEST_PC]
	mts hip, T0

	/* Store host 'current'. 'TP' and 'HTP' should be the same at this point */
	mfs T0, htp
	stl [A0 + KVM_ARCH_HOST_HTP], T0

	/* Preserve 'vcpu_arch' into 'HTP' */
	mts htp, A0

	/* Restore guest GPR */
	R_GET(A0, KVM_ARCH_GUEST_R0, r0)
	R_GET(A0, KVM_ARCH_GUEST_R1, r1)
	R_GET(A0, KVM_ARCH_GUEST_R2, r2)
	R_GET(A0, KVM_ARCH_GUEST_R3, r3)
	R_GET(A0, KVM_ARCH_GUEST_R4, r4)
	R_GET(A0, KVM_ARCH_GUEST_R5, r5)
	R_GET(A0, KVM_ARCH_GUEST_R6, r6)
	R_GET(A0, KVM_ARCH_GUEST_R7, r7)
	R_GET(A0, KVM_ARCH_GUEST_R8, r8)
	R_GET(A0, KVM_ARCH_GUEST_R9, r9)
	R_GET(A0, KVM_ARCH_GUEST_R10, r10)
	R_GET(A0, KVM_ARCH_GUEST_R11, r11)
	R_GET(A0, KVM_ARCH_GUEST_R12, r12)
	R_GET(A0, KVM_ARCH_GUEST_R13, r13)
	R_GET(A0, KVM_ARCH_GUEST_R14, r14)
	R_GET(A0, KVM_ARCH_GUEST_R15, r15)
	R_GET(A0, KVM_ARCH_GUEST_R16, r16)
	R_GET(A0, KVM_ARCH_GUEST_R17, r17)
	R_GET(A0, KVM_ARCH_GUEST_R18, r18)
	R_GET(A0, KVM_ARCH_GUEST_R19, r19)
	R_GET(A0, KVM_ARCH_GUEST_R20, r20)
	R_GET(A0, KVM_ARCH_GUEST_R21, r21)
	R_GET(A0, KVM_ARCH_GUEST_R22, r22)
	R_GET(A0, KVM_ARCH_GUEST_R23, r23)
	R_GET(A0, KVM_ARCH_GUEST_R25, r25)
	R_GET(A0, KVM_ARCH_GUEST_R26, r26)
	R_GET(A0, KVM_ARCH_GUEST_R27, r27)
	R_GET(A0, KVM_ARCH_GUEST_R28, r28)
	R_GET(A0, KVM_ARCH_GUEST_R29, r29)
	R_GET(A0, KVM_ARCH_GUEST_R30, r30)
	R_GET(A0, KVM_ARCH_GUEST_R31, r31)
	/* A0 as last*/
	R_GET(A0, KVM_ARCH_GUEST_R24, r24)
.endm

SYM_FUNC_START(kvm_tachyum_switch_to)
	HYP_EXIT
	rfi
SYM_FUNC_END(kvm_tachyum_switch_to)

.section .text.hot
.align 17 /* 64 entries x 2K -> Expected 128K alignement */
SYM_CODE_START(virt_tachyum_ivt)

/* 0x0000 Dirty Bit Vector */
ENTRY_IVT(virt_v_dirty)
	HYP_ENTRY
SYM_FUNC_END(virt_v_dirty)

/* 0x0800 Access Bit Vector */
ENTRY_IVT(virt_v_access)
	HYP_ENTRY
SYM_FUNC_END(virt_v_access)

/* 0x1000 Break Instruction Vector */
ENTRY_IVT(virt_v_break)
	HYP_ENTRY
SYM_FUNC_END(virt_v_break)

/* 0x1800 External interrupt Vector */
ENTRY_IVT(virt_v_extint)
	HYP_ENTRY
SYM_FUNC_END(virt_v_extint)

/* 0x2000 Virtual External interrupt */
ENTRY_IVT(virt_v_vextint)
	HYP_ENTRY
SYM_FUNC_END(virt_v_vextint)

/* 0x2800 Page Not Present */
ENTRY_IVT(virt_v_page)
	HYP_ENTRY
SYM_FUNC_END(virt_v_page)

/* 0x3000 Single Step Vector */
ENTRY_IVT(virt_v_sstep)
	HYP_ENTRY
SYM_FUNC_END(virt_v_sstep)

/* 0x3800 General Exception Vector */
ENTRY_IVT(virt_v_general)
	HYP_ENTRY
SYM_FUNC_END(virt_v_general)

/* 0x4000 Debug Vector */
ENTRY_IVT(virt_v_debug)
	HYP_ENTRY
SYM_FUNC_END(virt_v_debug)

/* 0x4800 Unaligned fault */
ENTRY_IVT(virt_v_unalign)
	HYP_ENTRY
SYM_FUNC_END(virt_v_unalign)

/* 0x5000 Floating Point fault */
ENTRY_IVT(virt_v_fp_fault)
	HYP_ENTRY
SYM_FUNC_END(virt_v_fp_fault)

/* 0x5800 Floating Point trap */
ENTRY_IVT(virt_v_fp_trap)
	HYP_ENTRY
SYM_FUNC_END(virt_v_fp_trap)

/* 0x6000 Virtualization Vector */
ENTRY_IVT(virt_v_virt)
	HYP_ENTRY
SYM_FUNC_END(virt_v_virt)

/* 0x6800 Performance Counters Vector */
ENTRY_IVT(virt_v_perf)
	HYP_ENTRY
SYM_FUNC_END(virt_v_perf)

/* 0x7000 Access Rights Vector */
ENTRY_IVT(virt_v_rights)
	HYP_ENTRY
SYM_FUNC_END(virt_v_rights)

/* 0x7800 Taken Branch Vector */
ENTRY_IVT(virt_v_taken_br)
	HYP_ENTRY
SYM_FUNC_END(virt_v_taken_br)

/* 0x8000 Unsupported Data Reference Vector */
ENTRY_IVT(virt_v_unsup)
	HYP_ENTRY
SYM_FUNC_END(virt_v_unsup)

/* 0x8800 Lower Privilege Transfer Vector */
ENTRY_IVT(virt_v_low_priv)
	HYP_ENTRY
SYM_FUNC_END(virt_v_low_priv)

/* 0x9000 Thermal Sensor Interrupt Vector */
ENTRY_IVT(virt_v_therm)
	HYP_ENTRY
SYM_FUNC_END(virt_v_therm)

/* 0x9800 Machine Check and Recovery Vector */
ENTRY_IVT(virt_v_mcr)
	HYP_ENTRY
SYM_FUNC_END(virt_v_mcr)

/* 0xA000 INIT Interrupt Vector */
ENTRY_IVT(virt_v_init)
	HYP_ENTRY
SYM_FUNC_END(virt_v_init)

/* 0xA800 Platform Management Interrupt Vector */
ENTRY_IVT(virt_v_pmi)
	HYP_ENTRY
SYM_FUNC_END(virt_v_pmi)

/* 0xB000 Timer Vector */
ENTRY_IVT(virt_v_timer)
	HYP_ENTRY
SYM_FUNC_END(virt_v_timer)

/* 0xB800 Corrected Machine Check Interrupt Vector */
ENTRY_IVT(virt_v_cmc)
	HYP_ENTRY
SYM_FUNC_END(virt_v_cmc)

/* 0xC000 Internal Error Interrupt Vector */
ENTRY_IVT(virt_v_err)
	HYP_ENTRY
SYM_FUNC_END(virt_v_err)

/* 0xC800 Inter-Processor Interrupt Vector 0 */
ENTRY_IVT(virt_v_ipi0)
	HYP_ENTRY
SYM_FUNC_END(virt_v_ipi0)

/* 0xD000 Inter-Processor Interrupt Vector 1 */
ENTRY_IVT(virt_v_ipi1)
	HYP_ENTRY
SYM_FUNC_END(virt_v_ipi1)

/* 0xD800 Inter-Processor Interrupt Vector 2 */
ENTRY_IVT(virt_v_ipi2)
	HYP_ENTRY
SYM_FUNC_END(virt_v_ipi2)

/* 0xE000 Inter-Processor Interrupt Vector 3 */
ENTRY_IVT(virt_v_ipi3)
	HYP_ENTRY
SYM_FUNC_END(virt_v_ipi3)

/* 0xE800 System Calls */
ENTRY_IVT(virt_v_khcall)
	HYP_ENTRY
SYM_FUNC_END(virt_v_khcall)

/* 0xF000 External Pin 0 Interrupt */
ENTRY_IVT(virt_v_epin0)
	HYP_ENTRY
SYM_FUNC_END(virt_v_epin0)

/* 0xF800 External Pin 1 Interrupt */
ENTRY_IVT(virt_v_epin1)
	HYP_ENTRY
SYM_FUNC_END(virt_v_epin1)

/* 0x10000 Unrestored Vector Registers */
ENTRY_IVT(virt_v_ruvr)
	HYP_ENTRY
SYM_FUNC_END(virt_v_ruvr)

SYM_CODE_END(virt_tachyum_ivt)

.section .text
SYM_CODE_START(__kvm_arch_vcpu_put)
	add T0, A0, KVM_ARCH_GUEST_FREGS
	V_PUT(T0, KVM_GUEST_FREGS_F0, 0)
	V_PUT(T0, KVM_GUEST_FREGS_F1, 1)
	V_PUT(T0, KVM_GUEST_FREGS_F2, 2)
	V_PUT(T0, KVM_GUEST_FREGS_F3, 3)
	V_PUT(T0, KVM_GUEST_FREGS_F4, 4)
	V_PUT(T0, KVM_GUEST_FREGS_F5, 5)
	V_PUT(T0, KVM_GUEST_FREGS_F6, 6)
	V_PUT(T0, KVM_GUEST_FREGS_F7, 7)
	V_PUT(T0, KVM_GUEST_FREGS_F8, 8)
	V_PUT(T0, KVM_GUEST_FREGS_F9, 9)
	V_PUT(T0, KVM_GUEST_FREGS_F10, 10)
	V_PUT(T0, KVM_GUEST_FREGS_F11, 11)
	V_PUT(T0, KVM_GUEST_FREGS_F12, 12)
	V_PUT(T0, KVM_GUEST_FREGS_F13, 13)
	V_PUT(T0, KVM_GUEST_FREGS_F14, 14)
	V_PUT(T0, KVM_GUEST_FREGS_F15, 15)
	V_PUT(T0, KVM_GUEST_FREGS_F16, 16)
	V_PUT(T0, KVM_GUEST_FREGS_F17, 17)
	V_PUT(T0, KVM_GUEST_FREGS_F18, 18)
	V_PUT(T0, KVM_GUEST_FREGS_F19, 19)
	V_PUT(T0, KVM_GUEST_FREGS_F20, 20)
	V_PUT(T0, KVM_GUEST_FREGS_F21, 21)
	V_PUT(T0, KVM_GUEST_FREGS_F22, 22)
	V_PUT(T0, KVM_GUEST_FREGS_F23, 23)
	V_PUT(T0, KVM_GUEST_FREGS_F24, 24)
	V_PUT(T0, KVM_GUEST_FREGS_F25, 25)
	V_PUT(T0, KVM_GUEST_FREGS_F26, 26)
	V_PUT(T0, KVM_GUEST_FREGS_F27, 27)
	V_PUT(T0, KVM_GUEST_FREGS_F28, 28)
	V_PUT(T0, KVM_GUEST_FREGS_F29, 29)
	V_PUT(T0, KVM_GUEST_FREGS_F30, 30)
	V_PUT(T0, KVM_GUEST_FREGS_F31, 31)
	add T0, A0, `KVM_ARCH_GUEST_PREGS
	P_PUT(T0, KVM_GUEST_PREGS_P1, 1)
	P_PUT(T0, KVM_GUEST_PREGS_P2, 2)
	P_PUT(T0, KVM_GUEST_PREGS_P3, 3)
	P_PUT(T0, KVM_GUEST_PREGS_P4, 4)
	P_PUT(T0, KVM_GUEST_PREGS_P5, 5)
	P_PUT(T0, KVM_GUEST_PREGS_P6, 6)
	P_PUT(T0, KVM_GUEST_PREGS_P7, 7)
	mfsb T0, fcsr
	R_PUT(A0, KVM_ARCH_GUEST_FCSR, T0)
	ret
SYM_CODE_END(__kvm_arch_vcpu_put)

SYM_CODE_START(__kvm_arch_vcpu_load)
	add T0, A0, KVM_ARCH_GUEST_FREGS
	V_GET(T0, KVM_GUEST_FREGS_F0, 0)
	V_GET(T0, KVM_GUEST_FREGS_F1, 1)
	V_GET(T0, KVM_GUEST_FREGS_F2, 2)
	V_GET(T0, KVM_GUEST_FREGS_F3, 3)
	V_GET(T0, KVM_GUEST_FREGS_F4, 4)
	V_GET(T0, KVM_GUEST_FREGS_F5, 5)
	V_GET(T0, KVM_GUEST_FREGS_F6, 6)
	V_GET(T0, KVM_GUEST_FREGS_F7, 7)
	V_GET(T0, KVM_GUEST_FREGS_F8, 8)
	V_GET(T0, KVM_GUEST_FREGS_F9, 9)
	V_GET(T0, KVM_GUEST_FREGS_F10, 10)
	V_GET(T0, KVM_GUEST_FREGS_F11, 11)
	V_GET(T0, KVM_GUEST_FREGS_F12, 12)
	V_GET(T0, KVM_GUEST_FREGS_F13, 13)
	V_GET(T0, KVM_GUEST_FREGS_F14, 14)
	V_GET(T0, KVM_GUEST_FREGS_F15, 15)
	V_GET(T0, KVM_GUEST_FREGS_F16, 16)
	V_GET(T0, KVM_GUEST_FREGS_F17, 17)
	V_GET(T0, KVM_GUEST_FREGS_F18, 18)
	V_GET(T0, KVM_GUEST_FREGS_F19, 19)
	V_GET(T0, KVM_GUEST_FREGS_F20, 20)
	V_GET(T0, KVM_GUEST_FREGS_F21, 21)
	V_GET(T0, KVM_GUEST_FREGS_F22, 22)
	V_GET(T0, KVM_GUEST_FREGS_F23, 23)
	V_GET(T0, KVM_GUEST_FREGS_F24, 24)
	V_GET(T0, KVM_GUEST_FREGS_F25, 25)
	V_GET(T0, KVM_GUEST_FREGS_F26, 26)
	V_GET(T0, KVM_GUEST_FREGS_F27, 27)
	V_GET(T0, KVM_GUEST_FREGS_F28, 28)
	V_GET(T0, KVM_GUEST_FREGS_F29, 29)
	V_GET(T0, KVM_GUEST_FREGS_F30, 30)
	V_GET(T0, KVM_GUEST_FREGS_F31, 31)
	add T0, A0, `KVM_ARCH_GUEST_PREGS
	P_GET(T0, KVM_GUEST_PREGS_P1, 1)
	P_GET(T0, KVM_GUEST_PREGS_P2, 2)
	P_GET(T0, KVM_GUEST_PREGS_P3, 3)
	P_GET(T0, KVM_GUEST_PREGS_P4, 4)
	P_GET(T0, KVM_GUEST_PREGS_P5, 5)
	P_GET(T0, KVM_GUEST_PREGS_P6, 6)
	P_GET(T0, KVM_GUEST_PREGS_P7, 7)
	R_GET(A0, KVM_ARCH_GUEST_FCSR, T0)
	mtsb fcsr, T0
	ret
SYM_CODE_END(__kvm_arch_vcpu_load)
