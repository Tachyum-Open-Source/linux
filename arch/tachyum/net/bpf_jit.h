/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Common functionality for RV32 and RV64 BPF JIT compilers
 *
 * Copyright (c) 2019 Björn Töpel <bjorn.topel@gmail.com>
 *
 */

#ifndef _BPF_JIT_H
#define _BPF_JIT_H

#include <asm/insn.h>
#include <linux/bpf.h>
#include <linux/filter.h>
#include <asm/cacheflush.h>

// TODO: remove dependency
#include <asm/relocs.h>

struct tachyum_jit_context {
	struct bpf_prog *prog;
	u32 *insns;		/* Tachyum insns */
	u32 *ro_insns;
	int ninsns;
	int prologue_len;
	int epilogue_offset;
	int *offset;		/* BPF to RV */
	int *aligns;
	int nexentries;
	unsigned long flags;
	int stack_size;
	u64 arena_vm_start;
	u64 user_vm_start;
	u64 phase;
};

#define TACHYUM_JIT_PHASE_ALIGN 	(1)
#define TACHYUM_JIT_PHASE_OFFSET	(2)
#define TACHYUM_JIT_PHASE_ADDR		(4)

/* Convert from ninsns to bytes. */
static inline int ninsns_off(int ninsns)
{
	return ninsns << 1;
}

struct tachyum_jit_data {
	struct bpf_binary_header *header;
	struct bpf_binary_header *ro_header;
	u8 *image;
	u8 *ro_image;
	struct tachyum_jit_context ctx;
};

static inline int epilogue_offset(struct tachyum_jit_context *ctx)
{
	int to = ctx->epilogue_offset, from = ctx->ninsns;

	return ninsns_off(to - from);
}

static inline void bpf_fill_ill_insns(void *area, unsigned int size)
{
	memset(area, 0, size);
}

static inline void bpf_flush_icache(void *start, void *end)
{
	flush_icache_range((unsigned long)start, (unsigned long)end);
}

static inline void _emit(struct tachyum_jit_context *ctx, const u32 insn)
{
	if (ctx->insns) {
		ctx->insns[ctx->ninsns] = insn;
	}
	ctx->ninsns += 1;
}

static inline int _emit_st8(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_ST8, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS8_MOPC(off)));
	return 0;
}

static inline int _emitx_st8(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_ST8, OFS_MEMOFS8_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST8, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS8_MOPC(off)));
	return 0;
}

static inline int _emit_st4(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_ST4, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS4_MOPC(off)));
	return 0;
}

static inline int _emitx_st4(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_ST4, OFS_MEMOFS4_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST4, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS4_MOPC(off)));
	return 0;
}

static inline int _emit_st2(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_ST2, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS2_MOPC(off)));
	return 0;
}

static inline int _emitx_st2(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_ST2, OFS_MEMOFS2_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST2, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS2_MOPC(off)));
	return 0;
}

static inline int _emit_st1(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_ST1, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emitx_st1(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_ST1, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST1, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_ld8(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_LD8, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS8_MOPC(off)));
	return 0;
}

static inline int _emitx_ld8(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_LD8, OFS_MEMOFS8_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD8, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS8_MOPC(off)));
	return 0;
}

static inline int _emit_ld4(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_LD4, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS4_MOPC(off)));
	return 0;
}

static inline int _emitx_ld4(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_LD4, OFS_MEMOFS4_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD4, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS4_MOPC(off)));
	return 0;
}

static inline int _emit_ld2(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_LD2, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS2_MOPC(off)));
	return 0;
}

static inline int _emitx_ld2(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_LD2, OFS_MEMOFS2_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD2, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS2_MOPC(off)));
	return 0;
}

static inline int _emit_ld1(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_LD1, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emitx_ld1(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XOPC_LD1, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD1, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

/*
 * Unaligned narrow load/store (ldu{2,4,8} / stu{2,4,8}). The Tachyum LD{2,4,8}/
 * ST{2,4,8} opcodes *enforce* size-alignment and trap (VECTOR 0x9) on a
 * misaligned effective address; these ldu/stu forms accept any byte alignment.
 * The main word is the LD1/ST1 byte encoding (byte-granular MEMOFS1 offset, so
 * no low bits are dropped) and the width-select prefix upgrades it to a 2/4/8
 * byte access. The wide signed offset is split high(prefix)/low(main), exactly
 * like _emitx_ld1 above, so the full s16 BPF offset range is covered.
 */
static inline int _emit_ldu2(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_H, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD1, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_ldu4(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_W, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD1, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_ldu8(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_L, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_LD1, ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_stu2(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_H, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST1, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_stu4(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_W, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST1, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

static inline int _emit_stu8(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	_emit(ctx, MAKE_INSN(XPFX_LDU_STU_L, OFS_MEMOFS1_XOPC(off)));
	_emit(ctx, MAKE_INSN(MOPC_ST1, ENC_SET_RD(src_regno) | ENC_SET_RA(addr_regno) | OFS_MEMOFS1_MOPC(off)));
	return 0;
}

/*
 * Alignment-aware narrow load/store: use the cheap 1-word aligned LD/ST when the
 * compile-time offset is a multiple of the access size (the common case, which
 * the verifier's strict_alignment guarantees for the base register), otherwise
 * fall back to the 2-word unaligned ldu/stu. 1-byte access is always aligned, so
 * BPF_B callers keep using _emit_ld1/_emit_st1 directly.
 */
static inline int _emit_ld_h(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	return (off & 1) ? _emit_ldu2(ctx, dst_regno, off, addr_regno)
			 : _emit_ld2(ctx, dst_regno, off, addr_regno);
}

static inline int _emit_ld_w(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	return (off & 3) ? _emit_ldu4(ctx, dst_regno, off, addr_regno)
			 : _emit_ld4(ctx, dst_regno, off, addr_regno);
}

static inline int _emit_ld_dw(struct tachyum_jit_context *ctx, u8 dst_regno, s32 off, u8 addr_regno)
{
	return (off & 7) ? _emit_ldu8(ctx, dst_regno, off, addr_regno)
			 : _emit_ld8(ctx, dst_regno, off, addr_regno);
}

static inline int _emit_st_h(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	return (off & 1) ? _emit_stu2(ctx, addr_regno, off, src_regno)
			 : _emit_st2(ctx, addr_regno, off, src_regno);
}

static inline int _emit_st_w(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	return (off & 3) ? _emit_stu4(ctx, addr_regno, off, src_regno)
			 : _emit_st4(ctx, addr_regno, off, src_regno);
}

static inline int _emit_st_dw(struct tachyum_jit_context *ctx, u8 addr_regno, s32 off, u8 src_regno)
{
	return (off & 7) ? _emit_stu8(ctx, addr_regno, off, src_regno)
			 : _emit_st8(ctx, addr_regno, off, src_regno);
}

/*
 * Load-locked / store-conditional primitives (see asm/insn.h). The address
 * lives entirely in a register (no memofs field), so the caller must fold any
 * BPF offset into addr_regno first. 'acq'/'rel' pick the ordered forms.
 *   lld{a}{w,l}  dst, [addr]           -> dst = *addr, reservation taken
 *   st{r}c{w,l}  fail, [addr], val     -> *addr = val if reservation held;
 *                                         fail = 0 on success, non-zero on loss
 */
static inline int _emit_lld(struct tachyum_jit_context *ctx, u8 dst_regno,
			    u8 addr_regno, bool is64, bool acq)
{
	u32 mopc = is64 ? (acq ? MOPC_LLDAL : MOPC_LLDL)
			: (acq ? MOPC_LLDAW : MOPC_LLDW);
	/* Operand fields are zero in the base opcode, so OR them in directly. */
	_emit(ctx, mopc | ENC_SET_RD(dst_regno) | ENC_SET_RA(addr_regno));
	return 0;
}

static inline int _emit_stc(struct tachyum_jit_context *ctx, u8 fail_regno,
			    u8 addr_regno, u8 val_regno, bool is64, bool rel)
{
	u32 mopc = is64 ? (rel ? MOPC_STRCL : MOPC_STCL)
			: (rel ? MOPC_STRCW : MOPC_STCW);
	_emit(ctx, mopc | ENC_SET_RD(fail_regno) |
		   ENC_SET_RA(addr_regno) | ENC_SET_RB(val_regno));
	return 0;
}

static inline int _emit_add_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s32 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_ADD_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emitx_add_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s32 imm)
{
	_emit(ctx, MAKE_INSN(XOPC_ADD_I_L, OFS_ALUSIMM_XOPC(imm)));
	_emit(ctx, MAKE_INSN(MOPC_ADD_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_add_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_ADD_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_add_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s32 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_ADD_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emitx_add_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s32 imm)
{
	_emit(ctx, MAKE_INSN(XOPC_ADD_I_W, OFS_ALUSIMM_XOPC(imm)));
	_emit(ctx, MAKE_INSN(MOPC_ADD_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_add_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_ADD_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_sub_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_SUB_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_sub_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_SUB_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_jmp(struct tachyum_jit_context *ctx, s64 pgrel, u32 inpage)
{
	_emit(ctx, MAKE_INSN(MOPC_JMP, OFS_JMP_INPAGE(inpage) | OFS_JMP_PGREL(pgrel)));
	return 0;
}

static inline int _emit_ret(struct tachyum_jit_context *ctx)
{
	_emit(ctx, MAKE_INSN(MOPC_RET, 0));
	return 0;
}

static inline int _emit_jsr(struct tachyum_jit_context *ctx, u8 rd, s64 delta_pg, u32 abs_addr)
{
	_emit(ctx, MAKE_INSN(MOPC_JSR, RELOC_JSR_ABS(abs_addr) | RELOC_JSR_PAGE(delta_pg)));
	return 0;
}

static inline int _emit_nop(struct tachyum_jit_context *ctx)
{
	_emit(ctx, MAKE_INSN(MOPC_NOP, 0));
	return 0;
}

static inline int _emit_break(struct tachyum_jit_context *ctx)
{
	_emit(ctx, MAKE_INSN(MOPC_EBREAK, 0));
	return 0;
}

static inline int _emit_illop(struct tachyum_jit_context *ctx)
{
	_emit(ctx, MAKE_INSN(MOPC_ILLOP, 0));
	return 0;
}

static inline int _emit_jsrr(struct tachyum_jit_context *ctx, u32 dst_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_JSRR, ENC_SET_RA(dst_regno)));
	return 0;
}

static inline int _emit_la_xpcrel(struct tachyum_jit_context *ctx, u32 dst_regno, s64 pg_rel, u64 in_pg_abs)
{
	_emit(ctx, MAKE_INSN(XOPC_LA, OFS_PCREL1X_XOPC(pg_rel)));
	_emit(ctx, MAKE_INSN(MOPC_LA, ENC_SET_RD(dst_regno) | OFS_PCREL1X_MOPC(pg_rel, in_pg_abs)));
	return 0;
}

static inline int _emit_li(struct tachyum_jit_context *ctx, u32 dst_regno, s64 simm)
{
	_emit(ctx, MAKE_INSN(MOPC_LI, ENC_SET_RD(dst_regno) | OFS_SIMM18_MOPC(simm)));
	return 0;
}

static inline int _emitx_li(struct tachyum_jit_context *ctx, u32 dst_regno, s64 simm)
{
	_emit(ctx, MAKE_INSN(XOPC_LI, OFS_SIMM18_XOPC(simm)));
	_emit(ctx, MAKE_INSN(MOPC_LI, ENC_SET_RD(dst_regno) | OFS_SIMM18_MOPC(simm)));
	return 0;
}

static inline int _emit_lu32i(struct tachyum_jit_context *ctx, u32 dst_regno, s64 simm)
{
	_emit(ctx, MAKE_INSN(MOPC_LU32I, ENC_SET_RD(dst_regno) | OFS_SIMM18_MOPC(simm)));
	return 0;
}

static inline int _emitx_lu32i(struct tachyum_jit_context *ctx, u32 dst_regno, s64 simm)
{
	_emit(ctx, MAKE_INSN(XOPC_LU32I, OFS_SIMM18_XOPC(simm)));
	_emit(ctx, MAKE_INSN(MOPC_LU32I, ENC_SET_RD(dst_regno) | OFS_SIMM18_MOPC(simm)));
	return 0;
}

static inline int _emit_mov(struct tachyum_jit_context *ctx, u32 dst_regno, s64 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_MOV, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno)));
	return 0;
}

static inline int _emit_rsub_i_l(struct tachyum_jit_context *ctx, u8 rd, s64 simm, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_RSUB_I_L, ENC_SET_RD(rd) | ENC_SET_RB(rb) | OFS_SIMM13X_13_MOPC(simm)));
	return 0;
}

static inline int _emitx_rsub_i_l(struct tachyum_jit_context *ctx, u8 rd, s64 simm, u8 rb)
{
	_emit(ctx, MAKE_INSN(XOPC_RSUB_I_L, OFS_SIMM13X_36_XOPC(simm)));
	_emit(ctx, MAKE_INSN(MOPC_RSUB_I_L, ENC_SET_RD(rd) | ENC_SET_RB(rb) | OFS_SIMM13X_36_MOPC(simm)));
	return 0;
}

static inline int _emit_rsub_i_w(struct tachyum_jit_context *ctx, u8 rd, s64 simm, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_RSUB_I_W, ENC_SET_RD(rd) | ENC_SET_RB(rb) | OFS_SIMM13X_13_MOPC(simm)));
	return 0;
}

static inline int _emitx_rsub_i_w(struct tachyum_jit_context *ctx, u8 rd, s64 simm, u8 rb)
{
	_emit(ctx, MAKE_INSN(XOPC_RSUB_I_W, OFS_SIMM13X_36_XOPC(simm)));
	_emit(ctx, MAKE_INSN(MOPC_RSUB_I_W, ENC_SET_RD(rd) | ENC_SET_RB(rb) | OFS_SIMM13X_36_MOPC(simm)));
	return 0;
}

static inline int _emit_modu_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MODZU_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_modu_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MODZU_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_mods_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MODZS_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_mods_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MODZS_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_divu_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVZU_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_divu_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVU_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALU_UIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_divu_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVZU_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_divu_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVU_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALU_UIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_divs_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVZS_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_divs_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVS_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_divs_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVZS_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_divs_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_DIVS_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_mul_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MUL_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_mul_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_MUL_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emitx_mul_i_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(XOPC_MUL_I_L, OFS_ALUSIMM_XOPC(imm)));
	_emit(ctx, MAKE_INSN(MOPC_MUL_I_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_mul_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)
{
	_emit(ctx, MAKE_INSN(MOPC_MUL_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));
	return 0;
}

static inline int _emit_mul_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(MOPC_MUL_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emitx_mul_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u64 imm)
{
	_emit(ctx, MAKE_INSN(XOPC_MUL_I_W, OFS_ALUSIMM_XOPC(imm)));
	_emit(ctx, MAKE_INSN(MOPC_MUL_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(imm)));
	return 0;
}

static inline int _emit_shr_l(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SHR_L, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_shr_w(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SHR_W, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_shr_4i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SHR_4I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SH4_MOPC(shift_imm)));
	return 0;
}

static inline int _emit_shr_i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SHR_I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SH8_MOPC(shift_imm)));
	return 0;
}

static inline int _emit_shl_l(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SHL_L, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_shl_w(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SHL_W, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_shl_4i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SHL_4I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SHLI4_MOPC((64 - (shift_imm)) & 63)));
	return 0;
}

static inline int _emit_shl_i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SHL_I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SH8_MOPC((64 - (shift_imm)) & 63)));
	return 0;
}

static inline int _emit_sar_l(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SAR_L, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_sar_w(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_SAR_W, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | ENC_SET_RB(shift_regno)));
	return 0;
}

static inline int _emit_sar_4i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SAR_4I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SH4_MOPC(shift_imm)));
	return 0;
}

static inline int _emit_sar_i(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno, u32 shift_imm)
{
	_emit(ctx, MAKE_INSN(MOPC_SAR_I, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno) | OFS_SH8_MOPC(shift_imm)));
	return 0;
}

static inline int _emit_bswap2(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_BSWAP2, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno)));
	return 0;
}

static inline int _emit_bswap4(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_BSWAP4, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno)));
	return 0;
}

static inline int _emit_bswap8(struct tachyum_jit_context *ctx, u32 dst_regno, u32 src_regno)
{
	_emit(ctx, MAKE_INSN(MOPC_BSWAP8, ENC_SET_RD(dst_regno) | ENC_SET_RA(src_regno)));
	return 0;
}

#define TMPL_COND(name, opc)																		\
static inline int _emit_##name##_ri(struct tachyum_jit_context *ctx, u32 src_regno, s64 simm, s64 pgrel, u64 in_page)							\
{																					\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_RI, ENC_SET_RA(src_regno) | OFS_CBRSIM8_MOPC(simm) | OFS_CBROFS_PGREL3_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emitx_##name##_ri(struct tachyum_jit_context *ctx, u32 src_regno, s64 simm, s64 pgrel, u64 in_page)							\
{																					\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_RI, OFS_CBROFS_PGREL12_XOPC(pgrel) | OFS_CBRSIM22_XOPC(simm)));								\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_RI, ENC_SET_RA(src_regno) | OFS_CBRSIM22_MOPC(simm) | OFS_CBROFS_PGREL12_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emit_##name##_rr(struct tachyum_jit_context *ctx, u32 src1_regno, s64 src2_regno, s64 pgrel, u64 in_page)						\
{																					\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_RR, ENC_SET_RA(src1_regno) | ENC_SET_RB(src2_regno) | OFS_CBROFS_PGREL3_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emitx_##name##_rr(struct tachyum_jit_context *ctx, u32 src1_regno, s64 src2_regno, s64 pgrel, u64 in_page)						\
{																					\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_RR, OFS_CBROFS_PGREL12_XOPC(pgrel)));											\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_RR, ENC_SET_RA(src1_regno) | ENC_SET_RB(src2_regno) | OFS_CBROFS_PGREL12_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emit_##name##_wi(struct tachyum_jit_context *ctx, u32 src_regno, s64 simm, s64 pgrel, u64 in_page)							\
{																					\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_WI, ENC_SET_RA(src_regno) | OFS_CBRSIM8_MOPC(simm) | OFS_CBROFS_PGREL3_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emitx_##name##_wi(struct tachyum_jit_context *ctx, u32 src_regno, s64 simm, s64 pgrel, u64 in_page)							\
{																					\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_WI, OFS_CBROFS_PGREL12_XOPC(pgrel) | OFS_CBRSIM22_XOPC(simm)));								\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_WI, ENC_SET_RA(src_regno) | OFS_CBRSIM22_MOPC(simm) | OFS_CBROFS_PGREL12_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emit_##name##_ww(struct tachyum_jit_context *ctx, u32 src1_regno, s64 src2_regno, s64 pgrel, u64 in_page)						\
{																					\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_WW, ENC_SET_RA(src1_regno) | ENC_SET_RB(src2_regno) | OFS_CBROFS_PGREL3_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}																					\
static inline int _emitx_##name##_ww(struct tachyum_jit_context *ctx, u32 src1_regno, s64 src2_regno, s64 pgrel, u64 in_page)						\
{																					\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_WW, OFS_CBROFS_PGREL12_XOPC(pgrel)));											\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_WW, ENC_SET_RA(src1_regno) | ENC_SET_RB(src2_regno) | OFS_CBROFS_PGREL12_MOPC(pgrel) | OFS_CBROFS_INPAGE_MOPC(in_page)));	\
	return 0;																			\
}

TMPL_COND(beq, BEQ)
TMPL_COND(bne, BNE)
TMPL_COND(blt, BLT)
TMPL_COND(bge, BGE)
TMPL_COND(blo, BLO)
TMPL_COND(bhs, BHS)
TMPL_COND(ban, BAN)

#define TMPL_ALU(name, opc)											\
static inline int _emit_##name##_l(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)			\
{														\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_L, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));		\
	return 0;												\
}														\
static inline int _emit_##name##_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, u8 rb)			\
{														\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | ENC_SET_RB(rb)));		\
	return 0;												\
}														\
static inline int _emit_##name##_i(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s64 simm)			\
{														\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_I, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(simm)));	\
	return 0;												\
}														\
static inline int _emitx_##name##_i(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s64 simm)			\
{														\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_I, OFS_ALUSIMM_XOPC(simm)));						\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_I, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(simm)));	\
	return 0;												\
}														\
static inline int _emit_##name##_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s64 simm)			\
{														\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(simm)));	\
	return 0;												\
}														\
static inline int _emitx_##name##_i_w(struct tachyum_jit_context *ctx, u8 rd, u8 ra, s64 simm)			\
{														\
	_emit(ctx, MAKE_INSN(XOPC_##opc##_I, OFS_ALUSIMM_XOPC(simm)));						\
	_emit(ctx, MAKE_INSN(MOPC_##opc##_I_W, ENC_SET_RD(rd) | ENC_SET_RA(ra) | OFS_ALUSIMM_MOPC(simm)));	\
	return 0;												\
}

TMPL_ALU(and, AND)
TMPL_ALU(or, OR)
TMPL_ALU(xor, XOR)

static inline int _emit_sxb(struct tachyum_jit_context *ctx, u8 rd, u8 ra)
{
	_emit(ctx, MAKE_INSN(MOPC_SXB, ENC_SET_RD(rd) | ENC_SET_RA(ra)));
	return 0;
}

static inline int _emit_sxh(struct tachyum_jit_context *ctx, u8 rd, u8 ra)
{
	_emit(ctx, MAKE_INSN(MOPC_SXH, ENC_SET_RD(rd) | ENC_SET_RA(ra)));
	return 0;
}

static inline int _emit_sxw(struct tachyum_jit_context *ctx, u8 rd, u8 ra)
{
	_emit(ctx, MAKE_INSN(MOPC_SXW, ENC_SET_RD(rd) | ENC_SET_RA(ra)));
	return 0;
}

static inline int _emit_zxw(struct tachyum_jit_context *ctx, u8 rd, u8 ra)
{
	_emit(ctx, MAKE_INSN(MOPC_ZXW, ENC_SET_RD(rd) | ENC_SET_RA(ra)));
	return 0;
}

static inline int _emit_zxh(struct tachyum_jit_context *ctx, u8 rd, u8 ra)
{
	_emit(ctx, MAKE_INSN(MOPC_ZXH, ENC_SET_RD(rd) | ENC_SET_RA(ra)));
	return 0;
}

int bpf_jit_emit_insn(const struct bpf_insn *insn, struct tachyum_jit_context *ctx,
		      bool extra_pass);
int __emit_alignment_nops(struct tachyum_jit_context *ctx, u8 insn_align);
void bpf_jit_build_epilogue(struct tachyum_jit_context *ctx);
void bpf_jit_build_prologue(struct tachyum_jit_context *ctx, bool is_subprog);

#endif /* _BPF_JIT_H */
