/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2018-2021 Tachyum, Inc.
 */

#define GENERATING_ASM_OFFSETS

#include <linux/kbuild.h>
#include <linux/sched.h>
#include <asm/kvm_host.h>
#include <asm/thread_info.h>
#include <asm/ptrace.h>

void asm_offsets(void);

void asm_offsets(void)
{
	OFFSET(TASK_THREAD_RA,  task_struct, thread.ra);
	OFFSET(TASK_THREAD_SP,  task_struct, thread.sp);
	OFFSET(TASK_THREAD_RSP, task_struct, thread.rsp);
	OFFSET(TASK_THREAD_FP,  task_struct, thread.sreg[TACHYUM_SREG_FP]);
	OFFSET(TASK_THREAD_S0,  task_struct, thread.sreg[TACHYUM_SREG_S0]);
	OFFSET(TASK_THREAD_S1,  task_struct, thread.sreg[TACHYUM_SREG_S1]);
	OFFSET(TASK_THREAD_S2,  task_struct, thread.sreg[TACHYUM_SREG_S2]);
	OFFSET(TASK_THREAD_S3,  task_struct, thread.sreg[TACHYUM_SREG_S3]);
	OFFSET(TASK_THREAD_S4,  task_struct, thread.sreg[TACHYUM_SREG_S4]);
	OFFSET(TASK_THREAD_S5,  task_struct, thread.sreg[TACHYUM_SREG_S5]);
	OFFSET(TASK_THREAD_S6,  task_struct, thread.sreg[TACHYUM_SREG_S6]);
	OFFSET(TASK_THREAD_S7,  task_struct, thread.sreg[TACHYUM_SREG_S7]);
	OFFSET(TASK_THREAD_S8,  task_struct, thread.sreg[TACHYUM_SREG_S8]);
	OFFSET(TASK_THREAD_S9,  task_struct, thread.sreg[TACHYUM_SREG_S9]);
	OFFSET(TASK_THREAD_S10, task_struct, thread.sreg[TACHYUM_SREG_S10]);
	OFFSET(TASK_THREAD_S11, task_struct, thread.sreg[TACHYUM_SREG_S11]);
	OFFSET(TASK_THREAD_S12, task_struct, thread.sreg[TACHYUM_SREG_S12]);
	OFFSET(TASK_THREAD_S13, task_struct, thread.sreg[TACHYUM_SREG_S13]);
	OFFSET(TASK_THREAD_S14, task_struct, thread.sreg[TACHYUM_SREG_S14]);

	OFFSET(TASK_STACK, task_struct, stack);
	OFFSET(TASK_TI, task_struct, thread_info);
	OFFSET(TASK_TI_FLAGS, task_struct, thread_info.flags);
	OFFSET(TASK_TI_PREEMPT_COUNT, task_struct, thread_info.preempt_count);

	OFFSET(TASK_TI_KERNEL_SP, task_struct, thread_info.kernel_sp);
	OFFSET(TASK_TI_USER_SP, task_struct, thread_info.user_sp);
	OFFSET(TASK_TI_CPU, task_struct, thread_info.cpu);

	DEFINE(PT_SIZE, sizeof(struct pt_regs));
	OFFSET(PT_A0,  pt_regs, regs[TACHYUM_A0]);
	OFFSET(PT_A1,  pt_regs, regs[TACHYUM_A1]);
	OFFSET(PT_A2,  pt_regs, regs[TACHYUM_A2]);
	OFFSET(PT_A3,  pt_regs, regs[TACHYUM_A3]);
	OFFSET(PT_A4,  pt_regs, regs[TACHYUM_A4]);
	OFFSET(PT_A5,  pt_regs, regs[TACHYUM_A5]);
	OFFSET(PT_A6,  pt_regs, regs[TACHYUM_A6]);
	OFFSET(PT_A7,  pt_regs, regs[TACHYUM_A7]);

	OFFSET(PT_SC0, pt_regs, regs[TACHYUM_SC0]);
	OFFSET(PT_SC1, pt_regs, regs[TACHYUM_SC1]);
	OFFSET(PT_SC2, pt_regs, regs[TACHYUM_SC2]);
	OFFSET(PT_SC3, pt_regs, regs[TACHYUM_SC3]);
	OFFSET(PT_SC4, pt_regs, regs[TACHYUM_SC4]);
	OFFSET(PT_SC5, pt_regs, regs[TACHYUM_SC5]);
	OFFSET(PT_SC6, pt_regs, regs[TACHYUM_SC6]);
	OFFSET(PT_SC7, pt_regs, regs[TACHYUM_SC7]);

	OFFSET(PT_T0, pt_regs, regs[TACHYUM_T0]);
	OFFSET(PT_T1, pt_regs, regs[TACHYUM_T1]);
	OFFSET(PT_T2, pt_regs, regs[TACHYUM_T2]);
	OFFSET(PT_T3, pt_regs, regs[TACHYUM_T3]);
	OFFSET(PT_T4, pt_regs, regs[TACHYUM_T4]);

	OFFSET(PT_R0,  pt_regs, regs[0]);
	OFFSET(PT_R1,  pt_regs, regs[1]);
	OFFSET(PT_R2,  pt_regs, regs[2]);
	OFFSET(PT_R3,  pt_regs, regs[3]);
	OFFSET(PT_R4,  pt_regs, regs[4]);
	OFFSET(PT_R5,  pt_regs, regs[5]);
	OFFSET(PT_R6,  pt_regs, regs[6]);
	OFFSET(PT_R7,  pt_regs, regs[7]);
	OFFSET(PT_R8,  pt_regs, regs[8]);
	OFFSET(PT_R9,  pt_regs, regs[9]);
	OFFSET(PT_R10, pt_regs, regs[10]);
	OFFSET(PT_R11, pt_regs, regs[11]);
	OFFSET(PT_R12, pt_regs, regs[12]);
	OFFSET(PT_R13, pt_regs, regs[13]);
	OFFSET(PT_R14, pt_regs, regs[14]);
	OFFSET(PT_R15, pt_regs, regs[15]);
	OFFSET(PT_R16, pt_regs, regs[16]);
	OFFSET(PT_R17, pt_regs, regs[17]);
	OFFSET(PT_R18, pt_regs, regs[18]);
	OFFSET(PT_R19, pt_regs, regs[19]);
	OFFSET(PT_R20, pt_regs, regs[20]);
	OFFSET(PT_R21, pt_regs, regs[21]);
	OFFSET(PT_R22, pt_regs, regs[22]);
	OFFSET(PT_R23, pt_regs, regs[23]);
	OFFSET(PT_R24, pt_regs, regs[24]);
	OFFSET(PT_R25, pt_regs, regs[25]);
	OFFSET(PT_R26, pt_regs, regs[26]);
	OFFSET(PT_R27, pt_regs, regs[27]);
	OFFSET(PT_R28, pt_regs, regs[28]);
	OFFSET(PT_R29, pt_regs, regs[29]);
	OFFSET(PT_R30, pt_regs, regs[30]);
	OFFSET(PT_R31, pt_regs, regs[31]);

	OFFSET(PT_RA,   pt_regs, regs[TACHYUM_RA]);
	OFFSET(PT_SP,   pt_regs, regs[TACHYUM_SP]);
	OFFSET(PT_TP,   pt_regs, regs[TACHYUM_TP]);
	OFFSET(PT_PC,   pt_regs, pc);
	OFFSET(PT_RSP,  pt_regs, rsp);
	OFFSET(PT_KCSR, pt_regs, kcsr);
	OFFSET(PT_KIFA, pt_regs, kifa);
	OFFSET(PT_KISR, pt_regs, kisr);
	OFFSET(PT_ORIG_A0, pt_regs, orig_a0);
#if IS_BUILTIN(CONFIG_TACHYUM_INSPECT_KPMF_IN_PTREGS)
	OFFSET(PT_KINST, pt_regs, inst_retired);
#endif
	OFFSET(PT_SIGALTSTACK, pt_regs, sigaltstack_use_flag);

	OFFSET(TASK_THREAD_PREDICATE,  task_struct, thread.predicate);
	OFFSET(PREDICATE_P1,  tachyum_predicate_regs, pred_regs[1]);
	OFFSET(PREDICATE_P2,  tachyum_predicate_regs, pred_regs[2]);
	OFFSET(PREDICATE_P3,  tachyum_predicate_regs, pred_regs[3]);
	OFFSET(PREDICATE_P4,  tachyum_predicate_regs, pred_regs[4]);
	OFFSET(PREDICATE_P5,  tachyum_predicate_regs, pred_regs[5]);
	OFFSET(PREDICATE_P6,  tachyum_predicate_regs, pred_regs[6]);
	OFFSET(PREDICATE_P7,  tachyum_predicate_regs, pred_regs[7]);

	OFFSET(TASK_THREAD_FSTATE,  task_struct, thread.fstate);
	OFFSET(FSTATE_F0,   user_fpsimd_state, vregs[0]);
	OFFSET(FSTATE_F1,   user_fpsimd_state, vregs[1]);
	OFFSET(FSTATE_F2,   user_fpsimd_state, vregs[2]);
	OFFSET(FSTATE_F3,   user_fpsimd_state, vregs[3]);
	OFFSET(FSTATE_F4,   user_fpsimd_state, vregs[4]);
	OFFSET(FSTATE_F5,   user_fpsimd_state, vregs[5]);
	OFFSET(FSTATE_F6,   user_fpsimd_state, vregs[6]);
	OFFSET(FSTATE_F7,   user_fpsimd_state, vregs[7]);
	OFFSET(FSTATE_F8,   user_fpsimd_state, vregs[8]);
	OFFSET(FSTATE_F9,   user_fpsimd_state, vregs[9]);
	OFFSET(FSTATE_F10,  user_fpsimd_state, vregs[10]);
	OFFSET(FSTATE_F11,  user_fpsimd_state, vregs[11]);
	OFFSET(FSTATE_F12,  user_fpsimd_state, vregs[12]);
	OFFSET(FSTATE_F13,  user_fpsimd_state, vregs[13]);
	OFFSET(FSTATE_F14,  user_fpsimd_state, vregs[14]);
	OFFSET(FSTATE_F15,  user_fpsimd_state, vregs[15]);
	OFFSET(FSTATE_F16,  user_fpsimd_state, vregs[16]);
	OFFSET(FSTATE_F17,  user_fpsimd_state, vregs[17]);
	OFFSET(FSTATE_F18,  user_fpsimd_state, vregs[18]);
	OFFSET(FSTATE_F19,  user_fpsimd_state, vregs[19]);
	OFFSET(FSTATE_F20,  user_fpsimd_state, vregs[20]);
	OFFSET(FSTATE_F21,  user_fpsimd_state, vregs[21]);
	OFFSET(FSTATE_F22,  user_fpsimd_state, vregs[22]);
	OFFSET(FSTATE_F23,  user_fpsimd_state, vregs[23]);
	OFFSET(FSTATE_F24,  user_fpsimd_state, vregs[24]);
	OFFSET(FSTATE_F25,  user_fpsimd_state, vregs[25]);
	OFFSET(FSTATE_F26,  user_fpsimd_state, vregs[26]);
	OFFSET(FSTATE_F27,  user_fpsimd_state, vregs[27]);
	OFFSET(FSTATE_F28,  user_fpsimd_state, vregs[28]);
	OFFSET(FSTATE_F29,  user_fpsimd_state, vregs[29]);
	OFFSET(FSTATE_F30,  user_fpsimd_state, vregs[30]);
	OFFSET(FSTATE_F31,  user_fpsimd_state, vregs[31]);
	OFFSET(FSTATE_FCSR, user_fpsimd_state, fcsr);

	/* The assembler needs access to THREAD_SIZE as well. */
	DEFINE(ASM_THREAD_SIZE, THREAD_SIZE);

	/*
	 * We allocate a pt_regs on the stack when entering the kernel.  This
	 * ensures the alignment is sane.
	 */
	DEFINE(PT_SIZE_ON_STACK, ALIGN(sizeof(struct pt_regs), STACK_ALIGN));

#ifdef CONFIG_KVM
	OFFSET(KVM_ARCH_HOST_RSP, kvm_vcpu_arch, host_context.rsp);
	OFFSET(KVM_ARCH_HOST_HTP, kvm_vcpu_arch, host_context.htp);

	OFFSET(KVM_ARCH_HOST_S0,  kvm_vcpu_arch, host_context.regs[0]);
	OFFSET(KVM_ARCH_HOST_S1,  kvm_vcpu_arch, host_context.regs[1]);
	OFFSET(KVM_ARCH_HOST_S2,  kvm_vcpu_arch, host_context.regs[2]);
	OFFSET(KVM_ARCH_HOST_S3,  kvm_vcpu_arch, host_context.regs[3]);
	OFFSET(KVM_ARCH_HOST_S4,  kvm_vcpu_arch, host_context.regs[4]);
	OFFSET(KVM_ARCH_HOST_S5,  kvm_vcpu_arch, host_context.regs[5]);
	OFFSET(KVM_ARCH_HOST_S6,  kvm_vcpu_arch, host_context.regs[6]);
	OFFSET(KVM_ARCH_HOST_S7,  kvm_vcpu_arch, host_context.regs[7]);
	OFFSET(KVM_ARCH_HOST_S8,  kvm_vcpu_arch, host_context.regs[8]);
	OFFSET(KVM_ARCH_HOST_S9,  kvm_vcpu_arch, host_context.regs[9]);
	OFFSET(KVM_ARCH_HOST_S10, kvm_vcpu_arch, host_context.regs[10]);
	OFFSET(KVM_ARCH_HOST_S11, kvm_vcpu_arch, host_context.regs[11]);
	OFFSET(KVM_ARCH_HOST_S12, kvm_vcpu_arch, host_context.regs[12]);
	OFFSET(KVM_ARCH_HOST_S13, kvm_vcpu_arch, host_context.regs[13]);
	OFFSET(KVM_ARCH_HOST_S14, kvm_vcpu_arch, host_context.regs[14]);
	OFFSET(KVM_ARCH_HOST_FP,  kvm_vcpu_arch, host_context.regs[15]);
	OFFSET(KVM_ARCH_HOST_RA,  kvm_vcpu_arch, host_context.regs[16]);
	OFFSET(KVM_ARCH_HOST_SP,  kvm_vcpu_arch, host_context.regs[17]);

	OFFSET(KVM_ARCH_GUEST_FREGS, kvm_vcpu_arch, guest_fregs);
	OFFSET(KVM_GUEST_FREGS_F0,  user_fpsimd_state, vregs[0]);
	OFFSET(KVM_GUEST_FREGS_F1,  user_fpsimd_state, vregs[1]);
	OFFSET(KVM_GUEST_FREGS_F2,  user_fpsimd_state, vregs[2]);
	OFFSET(KVM_GUEST_FREGS_F3,  user_fpsimd_state, vregs[3]);
	OFFSET(KVM_GUEST_FREGS_F4,  user_fpsimd_state, vregs[4]);
	OFFSET(KVM_GUEST_FREGS_F5,  user_fpsimd_state, vregs[5]);
	OFFSET(KVM_GUEST_FREGS_F6,  user_fpsimd_state, vregs[6]);
	OFFSET(KVM_GUEST_FREGS_F7,  user_fpsimd_state, vregs[7]);
	OFFSET(KVM_GUEST_FREGS_F8,  user_fpsimd_state, vregs[8]);
	OFFSET(KVM_GUEST_FREGS_F9,  user_fpsimd_state, vregs[9]);
	OFFSET(KVM_GUEST_FREGS_F10, user_fpsimd_state, vregs[10]);
	OFFSET(KVM_GUEST_FREGS_F11, user_fpsimd_state, vregs[11]);
	OFFSET(KVM_GUEST_FREGS_F12, user_fpsimd_state, vregs[12]);
	OFFSET(KVM_GUEST_FREGS_F13, user_fpsimd_state, vregs[13]);
	OFFSET(KVM_GUEST_FREGS_F14, user_fpsimd_state, vregs[14]);
	OFFSET(KVM_GUEST_FREGS_F15, user_fpsimd_state, vregs[15]);
	OFFSET(KVM_GUEST_FREGS_F16, user_fpsimd_state, vregs[16]);
	OFFSET(KVM_GUEST_FREGS_F17, user_fpsimd_state, vregs[17]);
	OFFSET(KVM_GUEST_FREGS_F18, user_fpsimd_state, vregs[18]);
	OFFSET(KVM_GUEST_FREGS_F19, user_fpsimd_state, vregs[19]);
	OFFSET(KVM_GUEST_FREGS_F20, user_fpsimd_state, vregs[20]);
	OFFSET(KVM_GUEST_FREGS_F21, user_fpsimd_state, vregs[21]);
	OFFSET(KVM_GUEST_FREGS_F22, user_fpsimd_state, vregs[22]);
	OFFSET(KVM_GUEST_FREGS_F23, user_fpsimd_state, vregs[23]);
	OFFSET(KVM_GUEST_FREGS_F24, user_fpsimd_state, vregs[24]);
	OFFSET(KVM_GUEST_FREGS_F25, user_fpsimd_state, vregs[25]);
	OFFSET(KVM_GUEST_FREGS_F26, user_fpsimd_state, vregs[26]);
	OFFSET(KVM_GUEST_FREGS_F27, user_fpsimd_state, vregs[27]);
	OFFSET(KVM_GUEST_FREGS_F28, user_fpsimd_state, vregs[28]);
	OFFSET(KVM_GUEST_FREGS_F29, user_fpsimd_state, vregs[29]);
	OFFSET(KVM_GUEST_FREGS_F30, user_fpsimd_state, vregs[30]);
	OFFSET(KVM_GUEST_FREGS_F31, user_fpsimd_state, vregs[31]);

	OFFSET(KVM_ARCH_GUEST_PREGS, kvm_vcpu_arch, guest_pregs);
	OFFSET(KVM_GUEST_PREGS_P1, tachyum_predicate_regs, pred_regs[0]);
	OFFSET(KVM_GUEST_PREGS_P2, tachyum_predicate_regs, pred_regs[1]);
	OFFSET(KVM_GUEST_PREGS_P3, tachyum_predicate_regs, pred_regs[2]);
	OFFSET(KVM_GUEST_PREGS_P4, tachyum_predicate_regs, pred_regs[3]);
	OFFSET(KVM_GUEST_PREGS_P5, tachyum_predicate_regs, pred_regs[4]);
	OFFSET(KVM_GUEST_PREGS_P6, tachyum_predicate_regs, pred_regs[5]);
	OFFSET(KVM_GUEST_PREGS_P7, tachyum_predicate_regs, pred_regs[6]);

	OFFSET(KVM_ARCH_GUEST_FCSR, kvm_vcpu_arch, guest_fregs.fcsr);

	OFFSET(KVM_ARCH_GUEST_CSR, kvm_vcpu_arch, guest_csr.csr);
	OFFSET(KVM_ARCH_GUEST_KCSR, kvm_vcpu_arch, guest_csr.kcsr);
	OFFSET(KVM_ARCH_GUEST_KIFA, kvm_vcpu_arch, guest_csr.kifa);
	OFFSET(KVM_ARCH_GUEST_KIP, kvm_vcpu_arch, guest_csr.kip);

	OFFSET(KVM_ARCH_GUEST_RA, kvm_vcpu_arch, guest_context.regs[TACHYUM_RA]);
	OFFSET(KVM_ARCH_GUEST_SP, kvm_vcpu_arch, guest_context.regs[TACHYUM_SP]);
	OFFSET(KVM_ARCH_GUEST_PC, kvm_vcpu_arch, guest_context.pc);
	OFFSET(KVM_ARCH_GUEST_RSP, kvm_vcpu_arch, guest_context.rsp);

	OFFSET(KVM_ARCH_GUEST_R0,  kvm_vcpu_arch, guest_context.regs[0]);
	OFFSET(KVM_ARCH_GUEST_R1,  kvm_vcpu_arch, guest_context.regs[1]);
	OFFSET(KVM_ARCH_GUEST_R2,  kvm_vcpu_arch, guest_context.regs[2]);
	OFFSET(KVM_ARCH_GUEST_R3,  kvm_vcpu_arch, guest_context.regs[3]);
	OFFSET(KVM_ARCH_GUEST_R4,  kvm_vcpu_arch, guest_context.regs[4]);
	OFFSET(KVM_ARCH_GUEST_R5,  kvm_vcpu_arch, guest_context.regs[5]);
	OFFSET(KVM_ARCH_GUEST_R6,  kvm_vcpu_arch, guest_context.regs[6]);
	OFFSET(KVM_ARCH_GUEST_R7,  kvm_vcpu_arch, guest_context.regs[7]);
	OFFSET(KVM_ARCH_GUEST_R8,  kvm_vcpu_arch, guest_context.regs[8]);
	OFFSET(KVM_ARCH_GUEST_R9,  kvm_vcpu_arch, guest_context.regs[9]);
	OFFSET(KVM_ARCH_GUEST_R10, kvm_vcpu_arch, guest_context.regs[10]);
	OFFSET(KVM_ARCH_GUEST_R11, kvm_vcpu_arch, guest_context.regs[11]);
	OFFSET(KVM_ARCH_GUEST_R12, kvm_vcpu_arch, guest_context.regs[12]);
	OFFSET(KVM_ARCH_GUEST_R13, kvm_vcpu_arch, guest_context.regs[13]);
	OFFSET(KVM_ARCH_GUEST_R14, kvm_vcpu_arch, guest_context.regs[14]);
	OFFSET(KVM_ARCH_GUEST_R15, kvm_vcpu_arch, guest_context.regs[15]);
	OFFSET(KVM_ARCH_GUEST_R16, kvm_vcpu_arch, guest_context.regs[16]);
	OFFSET(KVM_ARCH_GUEST_R17, kvm_vcpu_arch, guest_context.regs[17]);
	OFFSET(KVM_ARCH_GUEST_R18, kvm_vcpu_arch, guest_context.regs[18]);
	OFFSET(KVM_ARCH_GUEST_R19, kvm_vcpu_arch, guest_context.regs[19]);
	OFFSET(KVM_ARCH_GUEST_R20, kvm_vcpu_arch, guest_context.regs[20]);
	OFFSET(KVM_ARCH_GUEST_R21, kvm_vcpu_arch, guest_context.regs[21]);
	OFFSET(KVM_ARCH_GUEST_R22, kvm_vcpu_arch, guest_context.regs[22]);
	OFFSET(KVM_ARCH_GUEST_R23, kvm_vcpu_arch, guest_context.regs[23]);
	OFFSET(KVM_ARCH_GUEST_R24, kvm_vcpu_arch, guest_context.regs[24]);
	OFFSET(KVM_ARCH_GUEST_R25, kvm_vcpu_arch, guest_context.regs[25]);
	OFFSET(KVM_ARCH_GUEST_R26, kvm_vcpu_arch, guest_context.regs[26]);
	OFFSET(KVM_ARCH_GUEST_R27, kvm_vcpu_arch, guest_context.regs[27]);
	OFFSET(KVM_ARCH_GUEST_R28, kvm_vcpu_arch, guest_context.regs[28]);
	OFFSET(KVM_ARCH_GUEST_R29, kvm_vcpu_arch, guest_context.regs[29]);
	OFFSET(KVM_ARCH_GUEST_R30, kvm_vcpu_arch, guest_context.regs[30]);
	OFFSET(KVM_ARCH_GUEST_R31, kvm_vcpu_arch, guest_context.regs[31]);
#endif /* CONFIG_KVM */
}
