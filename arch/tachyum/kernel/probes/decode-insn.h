/* SPDX-License-Identifier: GPL-2.0+ */

#ifndef _TACHYUM_KERNEL_KPROBES_DECODE_INSN_H
#define _TACHYUM_KERNEL_KPROBES_DECODE_INSN_H

#include <asm/sections.h>
#include <asm/kprobes.h>
#include <asm/cpu_registers.h>
#include <asm/insn.h>

enum probe_insn {
	INSN_REJECTED,
	INSN_GOOD_NO_SLOT,
	INSN_GOOD
};

enum probe_insn __kprobes
tachyum_probe_decode_insn(probe_opcode_t opcode, struct arch_probe_insn *asi);

/* Which opcode type to process */
#define OPCTYPE_MAIN	(1)
#define OPCTYPE_EXTEND	(2)
#define OPCTYPE_ALL	(OPCTYPE_MAIN | OPCTYPE_EXTEND)

#define MATCH_SLICES(val_a, shift_a, len_a, val_b, shift_b, len_b)	\
	(TACHYUM_EXTR_REG(shift_a, len_a, val_a) == TACHYUM_EXTR_REG(shift_b, len_b, val_b))

#define MATCH_POSITION(val_a, shift, len, val_b)			\
	(TACHYUM_EXTR_REG(shift, len, val_a) == TACHYUM_EXTR_REG(shift, len, val_b))

#define MATCH_SINGLE_POSITION(code, shift, val) 			\
	(MATCH_POSITION(code, shift, (32 - (shift)), val))

#define MATCH_XOPC_PFX0(code32) 		MATCH_SINGLE_POSITION(code32, 23, XOPC_PFX0)
#define MATCH_MOPC_LDST(code32, mopc)		MATCH_POSITION(code32, 23, 9, mopc) && MATCH_POSITION(code32, 0, 2, mopc)
#define MATCH_MOPC_COND_RR(code32, mopc)	MATCH_SINGLE_POSITION(code32, 22, mopc)
#define MATCH_MOPC_COND_RI(code32, mopc)	MATCH_SINGLE_POSITION(code32, 25, mopc)

/* XIMM */
static __always_inline bool tachyum_insn_is_ximm(u32 code32)
{
	return MATCH_XOPC_PFX0(code32);
}

/* System */
static __always_inline bool tachyum_insn_is_ebreak(probe_opcode_t code, const unsigned opc_types)
{
	return code.lo_code == 0x2;
}

/* Calls & Branches */
static __always_inline bool tachyum_insn_is_jsr(probe_opcode_t code, const unsigned opc_types)
{
	return IS_MOPC(MOPC_JSR, code.lo_code);
}

static __always_inline bool tachyum_insn_is_jmp(probe_opcode_t code, const unsigned opc_types)
{
	return MATCH_SINGLE_POSITION(code.lo_code, 26, MOPC_JMP);
}

/* Indirect call (jsrr) and return (ret): control transfers we neither
 * simulate nor can run out-of-line, so they must be rejected.
 */
static __always_inline bool tachyum_insn_is_jsrr(probe_opcode_t code, const unsigned opc_types)
{
	return IS_MOPC(MOPC_JSRR, code.lo_code);
}

static __always_inline bool tachyum_insn_is_ret(probe_opcode_t code, const unsigned opc_types)
{
	return IS_MOPC(MOPC_RET, code.lo_code);
}

/* LD8 */
static __always_inline bool tachyum_insn_is_ld8(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_LD1PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_LD1PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* LD16 */
static __always_inline bool tachyum_insn_is_ld16(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_LD2PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_LD2PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* LD32 */
static __always_inline bool tachyum_insn_is_ld32(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_LD4PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_LD4PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* LD64 */
static __always_inline bool tachyum_insn_is_ld64(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_LD8PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_LD8PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* ST8 */
static __always_inline bool tachyum_insn_is_st8(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_ST1PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_ST1PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* ST16 */
static __always_inline bool tachyum_insn_is_st16(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_ST2PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_ST2PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* ST32 */
static __always_inline bool tachyum_insn_is_st32(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_ST4PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_ST4PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* ST64 */
static __always_inline bool tachyum_insn_is_st64(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_ST8PC, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_ST8PC, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BEQ */
static __always_inline bool tachyum_insn_is_beq_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BEQ_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BEQ_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_beq_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BEQ_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BEQ_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_beq_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BEQ_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BEQ_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_beq_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BEQ_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BEQ_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BNE */
static __always_inline bool tachyum_insn_is_bne_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BNE_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BNE_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bne_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BNE_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BNE_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bne_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BNE_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BNE_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bne_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BNE_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BNE_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BLT */
static __always_inline bool tachyum_insn_is_blt_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLT_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLT_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blt_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLT_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLT_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blt_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLT_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLT_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blt_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLT_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLT_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BGE */
static __always_inline bool tachyum_insn_is_bge_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BGE_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BGE_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bge_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BGE_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BGE_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bge_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BGE_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BGE_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bge_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BGE_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BGE_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BLO */
static __always_inline bool tachyum_insn_is_blo_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLO_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLO_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blo_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLO_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLO_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blo_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLO_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLO_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_blo_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BLO_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BLO_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BHS */
static __always_inline bool tachyum_insn_is_bhs_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BHS_RR, code.lo_code)) || 
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BHS_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bhs_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BHS_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BHS_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bhs_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BHS_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BHS_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_bhs_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BHS_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BHS_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

/* BAN: conditional branch we do not simulate, so it must be rejected. */
static __always_inline bool tachyum_insn_is_ban_rr(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BAN_RR, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BAN_RR, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_ban_ww(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BAN_WW, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BAN_WW, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_ban_ri(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BAN_RI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BAN_RI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

static __always_inline bool tachyum_insn_is_ban_wi(probe_opcode_t code, const unsigned opc_types)
{
	return ((opc_types & OPCTYPE_MAIN) && IS_MOPC(MOPC_BAN_WI, code.lo_code)) ||
	       ((opc_types & OPCTYPE_EXTEND) && IS_MOPC(MOPC_BAN_WI, code.hi_code) && MATCH_XOPC_PFX0(code.lo_code));
}

#endif /* _TACHYUM_KERNEL_KPROBES_DECODE_INSN_H */
