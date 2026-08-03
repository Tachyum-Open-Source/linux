// SPDX-License-Identifier: GPL-2.0+

#include <linux/kernel.h>
#include <linux/kprobes.h>
#include <linux/module.h>
#include <linux/kallsyms.h>
#include <asm/sections.h>

#include "decode-insn.h"
#include "simulate-insn.h"

/* Return:
 *   INSN_REJECTED     If instruction is one not allowed to kprobe,
 *   INSN_GOOD_NO_SLOT If instruction is supported but doesn't use its slot.
 */
enum probe_insn __kprobes
tachyum_probe_decode_insn(probe_opcode_t opcode, struct arch_probe_insn *api)
{
	TACHYUM_INSN_SET_SIMULATE(jsr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(jmp, opcode, OPCTYPE_ALL);

	/*
	 * Control transfers we do not simulate must be rejected: run
	 * out-of-line they jump to their target, never reach the ss-slot
	 * ebreak, and leave the kprobe wedged in KPROBE_HIT_SS (next probe
	 * BUG()s). Indirect call, return and the ban conditional branch.
	 */
	TACHYUM_INSN_SET_REJECTED(jsrr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_REJECTED(ret, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_REJECTED(ban_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_REJECTED(ban_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_REJECTED(ban_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_REJECTED(ban_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(ld8, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(ld16, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(ld32, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(ld64, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(st8, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(st16, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(st32, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(st64, opcode, OPCTYPE_ALL);

	/* TODO: ordering from specific to more general encoding */
	TACHYUM_INSN_SET_SIMULATE(beq_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(beq_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(beq_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(beq_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(bne_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bne_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bne_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bne_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(blt_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blt_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blt_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blt_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(bge_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bge_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bge_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bge_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(blo_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blo_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blo_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(blo_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_SIMULATE(bhs_rr, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bhs_ww, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bhs_ri, opcode, OPCTYPE_ALL);
	TACHYUM_INSN_SET_SIMULATE(bhs_wi, opcode, OPCTYPE_ALL);

	TACHYUM_INSN_SET_REJECTED(ebreak, opcode, OPCTYPE_ALL);

	// Everything which is not forbidden is allowed
	return INSN_GOOD;
}
