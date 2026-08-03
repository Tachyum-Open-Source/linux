/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef _TACHYUM_KERNEL_PROBES_SIMULATE_INSN_H
#define _TACHYUM_KERNEL_PROBES_SIMULATE_INSN_H

#include "decode-insn.h"

#define TACHYUM_INSN_SET_REJECTED(name, code, opc_types)		\
	do {								\
		if (tachyum_insn_is_##name(code, opc_types)) {		\
			return INSN_REJECTED;				\
		}							\
	} while (0)

#define TACHYUM_INSN_SET_SIMULATE(name, code, opc_types)		\
	do {								\
		if (tachyum_insn_is_##name(code, opc_types)) {		\
			api->handler = tachyum_simulate_##name;		\
			return INSN_GOOD_NO_SLOT;			\
		}							\
	} while (0)

bool tachyum_simulate_jsr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_jmp(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_ld64(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_ld32(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_ld16(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_ld8(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_st64(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_st32(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_st16(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_st8(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_beq_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_beq_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_beq_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_beq_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_bne_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bne_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bne_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bne_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_blt_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blt_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blt_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blt_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_bge_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bge_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bge_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bge_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_blo_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blo_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blo_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_blo_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

bool tachyum_simulate_bhs_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bhs_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bhs_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);
bool tachyum_simulate_bhs_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs);

#endif /* _TACHYUM_KERNEL_PROBES_SIMULATE_INSN_H */
