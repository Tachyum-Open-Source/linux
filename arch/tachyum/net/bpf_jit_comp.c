// SPDX-License-Identifier: GPL-2.0
/* BPF JIT compiler for RV64G
 *
 * Copyright(c) 2019 Björn Töpel <bjorn.topel@gmail.com>
 *
 */

#include <linux/bitfield.h>
#include <linux/bpf.h>
#include <linux/filter.h>
#include <linux/memory.h>
#include <linux/stop_machine.h>
#include <asm/patch.h>
#include <asm/cfi.h>
#include <asm/percpu.h>
#include "bpf_jit.h"

#define TACHYUM_MAX_REG_ARGS 8
#define TACHYUM_FENTRY_NINSNS 2
#define TACHYUM_FENTRY_NBYTES (TACHYUM_FENTRY_NINSNS * 4)
#define TACHYUM_KCFI_NINSNS (IS_ENABLED(CONFIG_CFI_CLANG) ? 1 : 0)
/* imm that allows emit_imm to emit max count insns */
#define TACHYUM_MAX_COUNT_IMM 0x7FFF7FF7FF7FF7FF

#define TACHYUM_REG_TCC TACHYUM_A6
#define RV_REG_TCC_SAVED TACHYUM_S6 /* Store A6 in S6 if program do calls */
#define RV_REG_ARENA TACHYUM_S7 /* For storing arena_vm_start */



#define TACHYUM_BPF_REG_0 TACHYUM_A5		// r29 - ctx ptr
#define TACHYUM_BPF_REG_1 TACHYUM_A0		// r24
#define TACHYUM_BPF_REG_2 TACHYUM_A1		// r25
#define TACHYUM_BPF_REG_3 TACHYUM_A2		// r26
#define TACHYUM_BPF_REG_4 TACHYUM_A3		// r27
#define TACHYUM_BPF_REG_5 TACHYUM_A4		// r28
#define TACHYUM_BPF_REG_6 TACHYUM_S1		// r9
#define TACHYUM_BPF_REG_7 TACHYUM_S2		// r10
#define TACHYUM_BPF_REG_8 TACHYUM_S3		// r11
#define TACHYUM_BPF_REG_9 TACHYUM_S4		// r12
#define TACHYUM_BPF_REG_FP TACHYUM_S5		// r13
#define TACHYUM_BPF_REG_AX TACHYUM_T0		// r2

#define TACHYUM_BPF_REG_TMP_0 TACHYUM_T1	// r3
#define TACHYUM_BPF_REG_TMP_1 TACHYUM_T2	// r4
/*
 * Two extra scratch regs for the LL/SC atomic loops (__emit_atomic). T0 is
 * BPF_REG_AX (can be live), so use T3/T4, which are never mapped to a BPF reg.
 */
#define TACHYUM_BPF_REG_TMP_2 TACHYUM_T3	// r5
#define TACHYUM_BPF_REG_TMP_3 TACHYUM_T4	// r6
#define TACHYUM_BPF_REG_SP TACHYUM_SP		// r0


static const int regmap[] = {
	[BPF_REG_0] =	TACHYUM_BPF_REG_0,
	[BPF_REG_1] =	TACHYUM_BPF_REG_1,
	[BPF_REG_2] =	TACHYUM_BPF_REG_2, // r25
	[BPF_REG_3] =	TACHYUM_BPF_REG_3, // r26
	[BPF_REG_4] =	TACHYUM_BPF_REG_4, // r27
	[BPF_REG_5] =	TACHYUM_BPF_REG_5, // r28
	[BPF_REG_6] =	TACHYUM_BPF_REG_6, // r9
	[BPF_REG_7] =	TACHYUM_BPF_REG_7, // r10
	[BPF_REG_8] =	TACHYUM_BPF_REG_8, // r11
	[BPF_REG_9] =	TACHYUM_BPF_REG_9, // r12
	[BPF_REG_FP] =	TACHYUM_BPF_REG_FP, // r13
	[BPF_REG_AX] =	TACHYUM_BPF_REG_AX, // auxiliary register, TODO: why
};

static const int pt_regmap[] = {
	[TACHYUM_BPF_REG_0] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_0]),
	[TACHYUM_BPF_REG_1] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_1]),
	[TACHYUM_BPF_REG_2] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_2]),
	[TACHYUM_BPF_REG_3] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_3]),
	[TACHYUM_BPF_REG_4] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_4]),
	[TACHYUM_BPF_REG_5] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_5]),
	[TACHYUM_BPF_REG_6] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_6]),
	[TACHYUM_BPF_REG_7] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_7]),
	[TACHYUM_BPF_REG_8] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_8]),
	[TACHYUM_BPF_REG_9] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_9]),
	[TACHYUM_BPF_REG_FP] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_FP]),
	[TACHYUM_BPF_REG_AX] = offsetof(struct pt_regs, regs[TACHYUM_BPF_REG_AX]),
};

enum {
	RV_CTX_F_SEEN_TAIL_CALL =	0,
	RV_CTX_F_SEEN_CALL =		TACHYUM_RA,
	RV_CTX_F_SEEN_S1 =		TACHYUM_S1,
	RV_CTX_F_SEEN_S2 =		TACHYUM_S2,
	RV_CTX_F_SEEN_S3 =		TACHYUM_S3,
	RV_CTX_F_SEEN_S4 =		TACHYUM_S4,
	RV_CTX_F_SEEN_S5 =		TACHYUM_S5,
	RV_CTX_F_SEEN_S6 =		TACHYUM_S6,
};

static u8 bpf_to_tachyum_reg(int bpf_reg, struct tachyum_jit_context *ctx)
{
	u8 reg = regmap[bpf_reg];

	switch (reg) {
	case RV_CTX_F_SEEN_S1:
	case RV_CTX_F_SEEN_S2:
	case RV_CTX_F_SEEN_S3:
	case RV_CTX_F_SEEN_S4:
	case RV_CTX_F_SEEN_S5:
	case RV_CTX_F_SEEN_S6:
		__set_bit(reg, &ctx->flags);
	}
	return reg;
};

#if 0
static bool seen_reg(int reg, struct tachyum_jit_context *ctx)
{
	switch (reg) {
	case RV_CTX_F_SEEN_CALL:
	case RV_CTX_F_SEEN_S1:
	case RV_CTX_F_SEEN_S2:
	case RV_CTX_F_SEEN_S3:
	case RV_CTX_F_SEEN_S4:
	case RV_CTX_F_SEEN_S5:
	case RV_CTX_F_SEEN_S6:
		return test_bit(reg, &ctx->flags);
	}
	return false;
}
#endif

#if 0
static void mark_fp(struct tachyum_jit_context *ctx)
{
	__set_bit(RV_CTX_F_SEEN_S5, &ctx->flags);
}
#endif

#if 0
static void mark_call(struct tachyum_jit_context *ctx)
{
	__set_bit(RV_CTX_F_SEEN_CALL, &ctx->flags);
}
#endif

#if 0
static bool seen_call(struct tachyum_jit_context *ctx)
{
	return test_bit(RV_CTX_F_SEEN_CALL, &ctx->flags);
}
#endif

#if 0
static void mark_tail_call(struct tachyum_jit_context *ctx)
{
	__set_bit(RV_CTX_F_SEEN_TAIL_CALL, &ctx->flags);
}
#endif

#if 0
static bool seen_tail_call(struct tachyum_jit_context *ctx)
{
	return test_bit(RV_CTX_F_SEEN_TAIL_CALL, &ctx->flags);
}
#endif

#if 0
/* Emit fixed-length instructions for address */
static int emit_addr(u8 rd, u64 addr, bool extra_pass, struct tachyum_jit_context *ctx)
{
	/*
	 * Use the ro_insns(RX) to calculate the offset as the BPF program will
	 * finally run from this memory region.
	 */
	u64 ip = (u64)(ctx->ro_insns + ctx->ninsns);
	s64 off = addr - ip;
	s64 upper = (off + (1 << 11)) >> 12;
	s64 lower = off & 0xfff;

	if (extra_pass && !in_auipc_jalr_range(off)) {
		pr_err("bpf-jit: target offset 0x%llx is out of range\n", off);
		return -ERANGE;
	}

	emit(rv_auipc(rd, upper), ctx);
	emit(rv_addi(rd, rd, lower), ctx);
	return 0;
}
#endif

#if 0
/* Emit variable-length instructions for 32-bit and 64-bit imm */
static void emit_imm(u8 rd, s64 val, struct tachyum_jit_context *ctx)
{
	/* Note that the immediate from the add is sign-extended,
	 * which means that we need to compensate this by adding 2^12,
	 * when the 12th bit is set. A simpler way of doing this, and
	 * getting rid of the check, is to just add 2**11 before the
	 * shift. The "Loading a 32-Bit constant" example from the
	 * "Computer Organization and Design, RISC-V edition" book by
	 * Patterson/Hennessy highlights this fact.
	 *
	 * This also means that we need to process LSB to MSB.
	 */
	s64 upper = (val + (1 << 11)) >> 12;
	/* Sign-extend lower 12 bits to 64 bits since immediates for li, addiw,
	 * and addi are signed and RVC checks will perform signed comparisons.
	 */
	s64 lower = ((val & 0xfff) << 52) >> 52;
	int shift;

	if (is_32b_int(val)) {
		if (upper)
			emit_lui(rd, upper, ctx);

		if (!upper) {
			emit_li(rd, lower, ctx);
			return;
		}

		emit_addiw(rd, rd, lower, ctx);
		return;
	}

	shift = __ffs(upper);
	upper >>= shift;
	shift += 12;

	emit_imm(rd, upper, ctx);

	emit_slli(rd, rd, shift, ctx);
	if (lower)
		emit_addi(rd, rd, lower, ctx);
}
#endif

#if 0
static int emit_bpf_tail_call(int insn, struct tachyum_jit_context *ctx)
{
	//TODO: fix tail call support
	int tc_ninsn, off, start_insn = ctx->ninsns;
	u8 tcc = rv_tail_call_reg(ctx);

	/* a0: &ctx
	 * a1: &array
	 * a2: index
	 *
	 * if (index >= array->map.max_entries)
	 *	goto out;
	 */
	tc_ninsn = insn ? ctx->offset[insn] - ctx->offset[insn - 1] :
		   ctx->offset[0];
	emit_zextw(TACHYUM_A2, TACHYUM_A2, ctx);

	off = offsetof(struct bpf_array, map.max_entries);
	if (is_12b_check(off, insn))
		return -1;
	emit(rv_lwu(TACHYUM_T1, off, TACHYUM_A1), ctx);
	off = ninsns_off(tc_ninsn - (ctx->ninsns - start_insn));
	emit_branch(BPF_JGE, TACHYUM_A2, TACHYUM_T1, off, ctx);

	/* if (--TCC < 0)
	 *     goto out;
	 */
	emit_addi(TACHYUM_REG_TCC, tcc, -1, ctx);
	off = ninsns_off(tc_ninsn - (ctx->ninsns - start_insn));
	emit_branch(BPF_JSLT, TACHYUM_REG_TCC, TACHYUM_S14, off, ctx);

	/* prog = array->ptrs[index];
	 * if (!prog)
	 *     goto out;
	 */
	emit_sh3add(TACHYUM_T2, TACHYUM_A2, TACHYUM_A1, ctx);
	off = offsetof(struct bpf_array, ptrs);
	if (is_12b_check(off, insn))
		return -1;
	emit_ld(TACHYUM_T2, off, TACHYUM_T2, ctx);
	off = ninsns_off(tc_ninsn - (ctx->ninsns - start_insn));
	emit_branch(BPF_JEQ, TACHYUM_T2, TACHYUM_S14, off, ctx);

	/* goto *(prog->bpf_func + 4); */
	off = offsetof(struct bpf_prog, bpf_func);
	if (is_12b_check(off, insn))
		return -1;
	emit_ld(TACHYUM_T3, off, TACHYUM_T2, ctx);
	__build_epilogue(true, ctx);
	return 0;
}
#endif

static void init_regs(u8 *rd, u8 *rs, const struct bpf_insn *insn,
		      struct tachyum_jit_context *ctx)
{
	u8 code = insn->code;

	switch (code) {
	case BPF_JMP | BPF_JA:
	case BPF_JMP | BPF_CALL:
	case BPF_JMP | BPF_EXIT:
	case BPF_JMP | BPF_TAIL_CALL:
		break;
	default:
		*rd = bpf_to_tachyum_reg(insn->dst_reg, ctx);
	}

	/*
	 * Set the source register for every insn that actually has a src_reg
	 * operand: X-form ALU/ALU64/JMP/JMP32, plus all LDX/STX.  The previous
	 * bitwise-AND tests (e.g. `code & (BPF_ALU | BPF_X)`) were bit masks,
	 * not class/source comparisons, and only worked by coincidence; use the
	 * BPF_CLASS()/BPF_SRC() accessors like riscv/arm64 do. (#521)
	 */
	if (((BPF_CLASS(code) == BPF_ALU || BPF_CLASS(code) == BPF_ALU64 ||
	      BPF_CLASS(code) == BPF_JMP || BPF_CLASS(code) == BPF_JMP32) &&
	     BPF_SRC(code) == BPF_X) ||
	    BPF_CLASS(code) == BPF_LDX || BPF_CLASS(code) == BPF_STX)
		*rs = bpf_to_tachyum_reg(insn->src_reg, ctx);
}

int __emit_alignment_nops(struct tachyum_jit_context *ctx, u8 insn_align)
{
	u64 nop_i, nops_nr;
	nops_nr = insn_align - (ctx->ninsns & (insn_align - 1));

	for (nop_i = 0; nop_i < nops_nr && nops_nr < insn_align; nop_i++)
		_emit_nop(ctx);
	return 0;
}

static int __emit_call(struct tachyum_jit_context *ctx, u64 addr, bool fixed_addr, int i_block)
{
	s64 delta_pg = 0;
	u32 abs_addr;
	u64 ip;
	const s64 jsr_limit_lo = RELOC_LIM_LO(RELOC_JSR_BIT_RANGE);
	const s64 jsr_limit_hi = RELOC_LIM_HI(RELOC_JSR_BIT_RANGE);

	// store ra on stack
	_emit_add_i_l(ctx, TACHYUM_SP, TACHYUM_SP, -8);
	_emit_st8(ctx, TACHYUM_SP, 0, TACHYUM_RA);

	if (addr && ctx->insns && ctx->ro_insns) {
		/*
		 * Use the ro_insns(RX) to calculate the offset as the BPF
		 * program will finally run from this memory region.
		 */
		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);
		delta_pg = tachyum_relocs_delta_pg(addr, ip, RELOC_JSR_B_ALIGN);
		abs_addr = tachyum_relocs_abs_addr(addr, RELOC_JSR_B_ALIGN);
	}

	if (!(delta_pg >= jsr_limit_lo && delta_pg <= jsr_limit_hi)) {
		pr_err("jsr out of limit");
	}

	_emit_jsr(ctx, TACHYUM_RA, delta_pg, abs_addr);
	if (ctx->phase != TACHYUM_JIT_PHASE_ALIGN) {
		__emit_alignment_nops(ctx, 4);
	}
	_emit_ld8(ctx, TACHYUM_RA, 0, TACHYUM_SP);
	_emit_add_i_l(ctx, TACHYUM_SP, TACHYUM_SP, +8);
	// preserve return value from fn call
	_emit_mov(ctx, TACHYUM_BPF_REG_0, TACHYUM_A0);

	// return emit_jump_and_link(TACHYUM_RA, off, fixed_addr, ctx);
	return 0;
}


static int __emit_goto(struct tachyum_jit_context *ctx, const struct bpf_insn *insn)
{
	s64 pgrel = 0;
	u32 inpage = 0;
	u64 ip = 0, addr = 0;
	int ret, i = insn - ctx->prog->insnsi;
	/*
	 * #536: unconditional jump displacement.  BPF_JMP | BPF_JA carries it in
	 * the 16-bit off; BPF_JMP32 | BPF_JA ("gotol") carries a 32-bit imm and
	 * leaves off == 0.  Pick the right field by class (cf. riscv/arm64).
	 */
	s32 off = (BPF_CLASS(insn->code) == BPF_JMP) ? insn->off : insn->imm;

	ret = -1;

	if (ctx->insns && ctx->ro_insns) {
		addr = (u64)(long)(ctx->ro_insns + ctx->offset[i + off]);
		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);
		/* JMP is a single (no-prefix) instruction: delta is from its main
		 * opcode, which sits at ip -- no +INSN_SIZE (see __emit_condi). */
		pgrel = ofs_pgrel(addr, ip, RELOC_JMP_B_ALIGN);
		inpage = ofs_in_page(addr, RELOC_JMP_B_ALIGN);
	}

	ctx->aligns[i + off + 1] = 2;

 	return _emit_jmp(ctx, pgrel, inpage);
}

// used only for epilogue
static int __emit_goto_offset(struct tachyum_jit_context *ctx, u64 offset_idx)
{
	s64 pgrel = 0;
	u32 inpage = 0;
	u64 ip = 0, addr = 0;

	if (ctx->insns && ctx->ro_insns) {
		addr = (u64)(long)(ctx->ro_insns + offset_idx);
		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);
		pgrel = ofs_pgrel(addr, ip, RELOC_JMP_B_ALIGN);
		inpage = ofs_in_page(addr, RELOC_JMP_B_ALIGN);
	}

	/*
	 * NB: do NOT mark ctx->aligns[] here.  offset_idx is ctx->epilogue_offset,
	 * an emitted-instruction (ninsns) count -- not a BPF instruction index --
	 * whereas ctx->aligns[] is sized prog->len and indexed by BPF insn.  The
	 * old ctx->aligns[offset_idx + 1] = 2 therefore wrote far past the array
	 * (e.g. aligns[59] into a 26-entry array), corrupting the heap.  The
	 * epilogue is already aligned by build_body()'s trailing
	 * __emit_alignment_nops(ctx, 2), so no marker is needed.
	 */

 	return _emit_jmp(ctx, pgrel, inpage);
}

/* Width-correct RMW ALU used by the LL/SC atomic loops below. */
static void _emit_atomic_alu(struct tachyum_jit_context *ctx, s32 op,
			     u8 rd, u8 ra, u8 rb, bool is64)
{
	switch (op) {
	case BPF_ADD:
		is64 ? _emit_add_l(ctx, rd, ra, rb) : _emit_add_w(ctx, rd, ra, rb);
		break;
	case BPF_AND:
		is64 ? _emit_and_l(ctx, rd, ra, rb) : _emit_and_w(ctx, rd, ra, rb);
		break;
	case BPF_OR:
		is64 ? _emit_or_l(ctx, rd, ra, rb) : _emit_or_w(ctx, rd, ra, rb);
		break;
	case BPF_XOR:
		is64 ? _emit_xor_l(ctx, rd, ra, rb) : _emit_xor_w(ctx, rd, ra, rb);
		break;
	}
}

/*
 * BPF_STX | BPF_ATOMIC: emit a genuinely atomic RMW / xchg / cmpxchg (#430).
 *
 * The buildable Tachyum configs use the SIMPLE load-locked/store-conditional
 * atomics (asm/atomic.h; __TACHYUM_FEATURE_ADV_ATOMICS is not set for
 * prodigy-1-p2), so every op lowers to an lld/stc retry loop:
 *
 *	1:	lld{a}{w,l}  old, [addr]	    ; a = acquire-load
 *		<alu>	     new, old, src	; omitted for xchg
 *		st{r}c{w,l}  fail, [addr], new	; r = release-store
 *		bne	     fail, 0, 1b	; retry if the reservation was lost
 *
 * The loop head is a branch target and so must be 8-byte aligned: force this
 * BPF block to start 8-byte aligned (aligns[i] = 2) and keep the number of
 * instructions emitted before the lld even (pad a nop when it is odd). The
 * 32-bit forms use the *_w ops and lld{a}w zero-extends "old" into the 64-bit
 * register, so the value copied out is already zero-extended per BPF.
 *
 * Ordering matches the interpreter / RISC-V JIT: plain RMW forms (no
 * BPF_FETCH) are relaxed; the value-returning forms (BPF_FETCH / XCHG /
 * CMPXCHG) are fully ordered (acquire-load + release-store).
 */
static int __emit_atomic(struct tachyum_jit_context *ctx, const struct bpf_insn *insn)
{
	s64 pgrel = 0;
	u32 inpage = 0;
	u64 ip = 0, addr = 0;
	int i = insn - ctx->prog->insnsi;
	u8 rd = -1, rs = -1;
	s16 off = insn->off;
	s32 imm = insn->imm;
	bool is64 = BPF_SIZE(insn->code) == BPF_DW;
	/*
	 * BPF_XCHG (0xe1) and BPF_CMPXCHG (0xf1) already include the BPF_FETCH
	 * bit, so dispatch on the raw imm; only the plain RMW ops (ADD/AND/OR/
	 * XOR, optionally |BPF_FETCH) are matched with the fetch bit stripped.
	 */
	bool is_xchg = imm == BPF_XCHG;
	bool is_cmpxchg = imm == BPF_CMPXCHG;
	bool fetch = imm & BPF_FETCH;
	s32 aluop = imm & ~BPF_FETCH;
	bool ordered = fetch || is_xchg || is_cmpxchg;
	u8 areg, old = TACHYUM_BPF_REG_TMP_0, fail = TACHYUM_BPF_REG_TMP_1;
	int pre, loop;

	init_regs(&rd, &rs, insn, ctx);

	/* Force this block (hence the loop head) onto an 8-byte boundary. */
	ctx->aligns[i] = 2;

	/*
	 * lld/stc have no memory-offset field, so fold the BPF offset into a
	 * base register once. insn->off is s16 and always fits the 18-bit
	 * ALUSIMM field, so this is a single instruction. Count the
	 * instructions emitted before the loop head and pad to an even count
	 * so the head lands on the (8-byte aligned) block start.
	 */
	pre = 0;
	areg = rd;
	if (off) {
		_emit_add_i_l(ctx, TACHYUM_BPF_REG_TMP_2, rd, off);
		areg = TACHYUM_BPF_REG_TMP_2;
		pre++;
	}
	/* cmpxchg compares against R0; the 32-bit form needs it zero-extended. */
	if (is_cmpxchg && !is64) {
		_emit_zxw(ctx, TACHYUM_BPF_REG_TMP_3, TACHYUM_BPF_REG_0);
		pre++;
	}
	if (pre & 1)
		_emit_nop(ctx);

	loop = ctx->ninsns;
	_emit_lld(ctx, old, areg, is64, ordered);

	if (is_cmpxchg) {
		u8 exp = is64 ? TACHYUM_BPF_REG_0 : TACHYUM_BPF_REG_TMP_3;

		/*
		 * old != expected -> skip the store; R0 must still end up
		 * holding old, which the trailing mov does on both paths.
		 */
		if (ctx->insns && ctx->ro_insns) {
			ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);
			addr = ip + 3 * 4;	/* the 'mov r0, old' after the loop */
			pgrel = tachyum_relocs_delta_pg(addr, ip, RELOC_CBR_B_ALIGN);
			inpage = tachyum_relocs_abs_addr(addr, RELOC_CBR_B_ALIGN);
		}
		_emit_bne_rr(ctx, old, exp, pgrel, inpage);
		_emit_stc(ctx, fail, areg, rs, is64, ordered);
	} else if (is_xchg) {
		_emit_stc(ctx, fail, areg, rs, is64, ordered);
	} else {
		/* RMW: fetch keeps "old", so compute "new" into a separate reg. */
		u8 nval = fetch ? TACHYUM_BPF_REG_TMP_1 : old;

		if (fetch)
			fail = TACHYUM_BPF_REG_TMP_3;
		_emit_atomic_alu(ctx, aluop, nval, old, rs, is64);
		_emit_stc(ctx, fail, areg, nval, is64, ordered);
	}

	/* bne fail, 0, 1b -- retry if the store-conditional lost the reservation. */
	pgrel = 0;
	inpage = 0;
	if (ctx->insns && ctx->ro_insns) {
		u64 target = (u64)(long)(ctx->ro_insns + loop);

		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);
		pgrel = tachyum_relocs_delta_pg(target, ip, RELOC_CBR_B_ALIGN);
		inpage = tachyum_relocs_abs_addr(target, RELOC_CBR_B_ALIGN);
	}
	_emit_bne_wi(ctx, fail, 0, pgrel, inpage);

	/* Publish the loaded value: cmpxchg -> R0, fetch/xchg -> src_reg. */
	if (is_cmpxchg)
		_emit_mov(ctx, TACHYUM_BPF_REG_0, old);
	else if (fetch || is_xchg)
		_emit_mov(ctx, rs, old);

	return 0;
}

typedef union {
		u32 ui32;
		s32 si32;
		u64 ui64;
		s64 si64;
} itypes;


// TODO: implementation for comparison with +1 and __RR kind of instruction is not a good idea,
//	 but proper solution requires to exchange operands and reverse jump logic.
//	 So far I don't have any good solution for inter-block-jump offsets.

static int __emit_condi(struct tachyum_jit_context *ctx, const struct bpf_insn *insn)
{
	s64 pgrel = 0;
	u32 inpage = 0;
	u64 ip = 0, addr = 0;
	int ret, i = insn - ctx->prog->insnsi;
	u8 rd = -1, rs = -1, code = insn->code;
	s16 off = insn->off;
	u64 uimm64 = (u32)(insn->imm);
	s64 simm64 = (s32)(insn->imm);

	ret = 0;
	init_regs(&rd, &rs, insn, ctx);

	if (ctx->insns && ctx->ro_insns) {
		// target is in 'i + off + 1' but offset is stored in prev block
		addr = (u64)(long)(ctx->ro_insns + ctx->offset[i + off]);
		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);

		// TODO: make more robust
		// exceeds range for single instruction, requires preceeding '_emitx_li'
		if (
		    (code == (BPF_JMP | BPF_JGT | BPF_K)) ||
		    (code == (BPF_JMP | BPF_JGE | BPF_K)) ||
		    (code == (BPF_JMP | BPF_JLT | BPF_K)) ||
		    (code == (BPF_JMP | BPF_JLE | BPF_K))
		) {
			/*
			 * #534: the 64-bit unsigned JGT/JGE/JLT/JLE|K are lowered
			 * as _emitx_li(sign-extended imm) + a reg-reg compare (see
			 * the switch), so the 8-byte li prefix is ALWAYS present.
			 * BPF sign-extends the s32 immediate to 64 bits even for
			 * unsigned compares; the old uimm64 = (u32)imm zero-extended
			 * it and miscompiled negative immediates, and JGT/JLE also
			 * overflowed the "rd >= K+1" lowering at K = U64_MAX
			 * (imm == -1).  Loading the value into a register and
			 * swapping operands for the strict forms fixes both (#481).
			 */
			ip += 8;
		} else if (
		    (code == (BPF_JMP32 | BPF_JLT | BPF_K)) ||
		    (code == (BPF_JMP32 | BPF_JGE | BPF_K))
		) {
			/*
			 * #519: the JMP32 JLT/JGE K-branches emit an unsigned
			 * compare against uimm64 with an _emitx_li (8-byte) prefix
			 * only when out of the CBRUIM22 immediate range.
			 */
			if (!IN_RANGE_CBRUIM22_MOPC(uimm64))
				ip += 8;
		} else if (
		    (code == (BPF_JMP32 | BPF_JGT | BPF_K)) ||
		    (code == (BPF_JMP32 | BPF_JLE | BPF_K))
		) {
			if (!IN_RANGE_CBRUIM22_MOPC(uimm64 + 1))
				ip += 12;
		} else if (
		    (code == (BPF_JMP | BPF_JSGT | BPF_K)) || 
		    (code == (BPF_JMP | BPF_JSLE | BPF_K))
		) {
			if (!IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				ip += 8;
		} else if (
		    (code == (BPF_JMP32 | BPF_JSGT | BPF_K)) || 
		    (code == (BPF_JMP32 | BPF_JSLE | BPF_K))
		) {
			if (!IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				ip += 12;
		} else {
			if (!IN_RANGE_CBRSIM22_MOPC(simm64))
				ip += 8;
		}

		// addr = (addr + 7) & (~7UL); // alignment
		/*
		 * #535: every conditional branch below now uses the XIMM-prefixed
		 * X-form (12-bit pgrel), never the single-word _emit_*_ri/wi form
		 * whose 3-bit pgrel (±4 pages) silently truncated far targets and
		 * miscompiled long/staggered branches with small immediates.  The
		 * prefix word puts the main opcode -- off which hardware resolves
		 * the page-relative delta -- at ip + INSN_SIZE, exactly as the
		 * reg-reg path does (#528, __emit_cond).  The li/extend advance for
		 * out-of-CBRxIM22 immediates was already added above.
		 */
		ip += TACHYUM_INSN_SIZE;
		pgrel = ofs_pgrel(addr, ip, RELOC_CBR_B_ALIGN);
		inpage = ofs_in_page(addr, RELOC_CBR_B_ALIGN);
	}

	ctx->aligns[i + off + 1] = 2;

	switch (code) {
		case BPF_JMP | BPF_JEQ | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_beq_ri(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_beq_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JEQ | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_beq_wi(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_beq_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JLT | BPF_K:
			/* #534: rd < K (unsigned, 64-bit); K = sign-extended imm. */
			_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
			_emitx_blo_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			break;
		case BPF_JMP32 | BPF_JLT | BPF_K:
			if (IN_RANGE_CBRUIM22_MOPC(uimm64))
				_emitx_blo_wi(ctx, rd, uimm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, uimm64);
				_emitx_blo_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JGT | BPF_K:
			/*
			 * #534: rd > K (unsigned, 64-bit).  K is the s32 immediate
			 * sign-extended to 64 bits.  Load it and swap operands
			 * (rd > K <=> K < rd) so we never form K+1, which would
			 * overflow to 0 at K = U64_MAX (imm == -1) and make the
			 * branch always taken (cf. #481, reg-reg path).
			 */
			_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
			_emitx_blo_rr(ctx, TACHYUM_BPF_REG_TMP_0, rd, pgrel, inpage);
			break;
		case BPF_JMP32 | BPF_JGT | BPF_K:
			if (IN_RANGE_CBRUIM22_MOPC(uimm64 + 1))
				_emitx_bhs_wi(ctx, rd, uimm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, uimm64 + 1);
				_emit_zxw(ctx, TACHYUM_BPF_REG_TMP_1, rd);
				_emitx_bhs_rr(ctx, TACHYUM_BPF_REG_TMP_1, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JGE | BPF_K:
			/* #534: rd >= K (unsigned, 64-bit); K = sign-extended imm. */
			_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
			_emitx_bhs_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			break;
		case BPF_JMP32 | BPF_JGE | BPF_K:
			if (IN_RANGE_CBRUIM22_MOPC(uimm64))
				_emitx_bhs_wi(ctx, rd, uimm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, uimm64);
				_emitx_bhs_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JLE | BPF_K:
			/* #534: rd <= K <=> K >= rd (unsigned, 64-bit); avoids K+1 overflow. */
			_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
			_emitx_bhs_rr(ctx, TACHYUM_BPF_REG_TMP_0, rd, pgrel, inpage);
			break;
		case BPF_JMP32 | BPF_JLE | BPF_K:
			if (IN_RANGE_CBRUIM22_MOPC(uimm64 + 1))
				_emitx_blo_wi(ctx, rd, uimm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, uimm64 + 1);
				_emit_zxw(ctx, TACHYUM_BPF_REG_TMP_1, rd);
				_emitx_blo_rr(ctx, TACHYUM_BPF_REG_TMP_1, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JSET | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_ban_ri(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_ban_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JSET | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_ban_wi(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_ban_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JNE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_bne_ri(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_bne_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JNE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_bne_wi(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_bne_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JSGT | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				_emitx_bge_ri(ctx, rd, simm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64 + 1);
				_emitx_bge_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JSGT | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				_emitx_bge_wi(ctx, rd, simm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64 + 1);
				_emit_sxw(ctx, TACHYUM_BPF_REG_TMP_1, rd);
				_emitx_bge_rr(ctx, TACHYUM_BPF_REG_TMP_1, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JSGE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_bge_ri(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_bge_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JSGE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_bge_wi(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_bge_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JSLT | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_blt_ri(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_blt_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JSLT | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64))
				_emitx_blt_wi(ctx, rd, simm64, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64);
				_emitx_blt_ww(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP | BPF_JSLE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				_emitx_blt_ri(ctx, rd, simm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64 + 1);
				_emitx_blt_rr(ctx, rd, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
		case BPF_JMP32 | BPF_JSLE | BPF_K:
			if (IN_RANGE_CBRSIM22_MOPC(simm64 + 1))
				_emitx_blt_wi(ctx, rd, simm64 + 1, pgrel, inpage);
			else {
				_emitx_li(ctx, TACHYUM_BPF_REG_TMP_0, simm64 + 1);
				_emit_sxw(ctx, TACHYUM_BPF_REG_TMP_1, rd);
				_emitx_blt_rr(ctx, TACHYUM_BPF_REG_TMP_1, TACHYUM_BPF_REG_TMP_0, pgrel, inpage);
			}
			break;
	}

	return ret;
}

static int __emit_cond(struct tachyum_jit_context *ctx, const struct bpf_insn *insn)
{
	s64 pgrel = 0;
	u32 inpage = 0;
	u64 ip = 0, addr = 0;
	int ret, i = insn - ctx->prog->insnsi;
	u8 rd = -1, rs = -1, code = insn->code;
	s16 off = insn->off;

	ret = -1;
	init_regs(&rd, &rs, insn, ctx);

	if (ctx->insns && ctx->ro_insns) {
		// addr = (u64)(long)(ctx->ro_insns + ctx->offset[i - 1]);
		//TODO: check & fix
		//addr = (u64)(long)(ctx->ro_insns + ctx->offset[i - 1 + off]);
		// target block is 'i + off + 1' but offset is in previous block
		addr = (u64)(long)(ctx->ro_insns + ctx->offset[i + off]);
		ip = (u64)(long)(ctx->ro_insns + ctx->ninsns);

		/*
		 * Every X-form conditional below emits exactly one branch and
		 * nothing ahead of it.  #528: those branches now use the
		 * XIMM-prefixed _emitx_*_rr/ww form (12-bit pgrel, ~±8M pages)
		 * instead of the single-word _emit_*_rr/ww (3-bit pgrel, ±4
		 * pages) which silently truncated long reg-reg branches.  The
		 * prefix word means the *main opcode* -- off which hardware
		 * resolves the page-relative delta -- sits at ip + INSN_SIZE,
		 * so advance ip before computing pgrel (cf. __emit_condi()).
		 */
		ip += TACHYUM_INSN_SIZE;
		pgrel = ofs_pgrel(addr, ip, RELOC_CBR_B_ALIGN);
		inpage = ofs_in_page(addr, RELOC_CBR_B_ALIGN);
	}

	ctx->aligns[i + off + 1] = 2;

	switch (code) {
		case BPF_JMP | BPF_JEQ | BPF_X:
			return _emitx_beq_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JEQ | BPF_X:
			return _emitx_beq_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JLT | BPF_X:
			return _emitx_blo_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JLT | BPF_X:
			return _emitx_blo_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JGT | BPF_X:
			/* rd > rs (u64)  <=>  rs < rd; swap to avoid rs+1 overflow */
			return _emitx_blo_rr(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP32 | BPF_JGT | BPF_X:
			/* rd > rs (u32)  <=>  rs < rd */
			return _emitx_blo_ww(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP | BPF_JGE | BPF_X:
			return _emitx_bhs_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JGE | BPF_X:
			return _emitx_bhs_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JLE | BPF_X:
			/* rd <= rs (u64)  <=>  rs >= rd */
			return _emitx_bhs_rr(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP32 | BPF_JLE | BPF_X:
			/* rd <= rs (u32)  <=>  rs >= rd */
			return _emitx_bhs_ww(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP | BPF_JSET | BPF_X:
			return _emitx_ban_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JSET | BPF_X:
			return _emitx_ban_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JNE | BPF_X:
			return _emitx_bne_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JNE | BPF_X:
			return _emitx_bne_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JSGT | BPF_X:
			/* rd > rs (s64)  <=>  rs < rd; swap to avoid rs+1 overflow */
			return _emitx_blt_rr(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP32 | BPF_JSGT | BPF_X:
			/* rd > rs (s32)  <=>  rs < rd */
			return _emitx_blt_ww(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP | BPF_JSGE | BPF_X:
			return _emitx_bge_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JSGE | BPF_X:
			return _emitx_bge_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JSLT | BPF_X:
			return _emitx_blt_rr(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP32 | BPF_JSLT | BPF_X:
			return _emitx_blt_ww(ctx, rd, rs, pgrel, inpage);
		case BPF_JMP | BPF_JSLE | BPF_X:
			/* rd <= rs (s64)  <=>  rs >= rd */
			return _emitx_bge_rr(ctx, rs, rd, pgrel, inpage);
		case BPF_JMP32 | BPF_JSLE | BPF_X:
			/* rd <= rs (s32)  <=>  rs >= rd */
			return _emitx_bge_ww(ctx, rs, rd, pgrel, inpage);
	}

	return ret;
}

static int __emit_imm(struct tachyum_jit_context *ctx, u32 rd, u64 imm)
{
	_emitx_lu32i(ctx, TACHYUM_BPF_REG_TMP_0, (imm >> 32));
	_emitx_li(ctx, rd, (imm & 0xFFFFFFFF));
	_emit_or_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);

	return 0;
}

#if 0
static inline void emit_kcfi(u32 hash, struct tachyum_jit_context *ctx)
{
	if (IS_ENABLED(CONFIG_CFI_CLANG))
		emit(hash, ctx);
}
#endif


#define BPF_FIXUP_OFFSET_MASK   GENMASK(26, 0)
#define BPF_FIXUP_REG_MASK      GENMASK(31, 27)
#define REG_DONT_CLEAR_MARKER	0	/* TACHYUM_S14 unused in pt_regmap */

/*
 * BPF_PROBE_MEM / BPF_PROBE_MEMSX / BPF_PROBE_MEM32 exception-safe loads are
 * not implemented (#434). There is no BPF_PROBE_MEM* case in the insn switch,
 * so such programs fall through to the default case and are cleanly rejected
 * with -EINVAL -- they are never mis-JITed, so this is a capability gap, not a
 * correctness/security bug. The verifier already counts prog->aux->num_exentries
 * and bpf_jit_core.c already sizes/allocates the extable from it; only the JIT
 * codegen below is missing.
 *
 * The ex_handler_bpf() / add_exception_handler() helpers kept below are the
 * riscv originals and assume riscv's typed, PC-relative extable (ex->type ==
 * EX_TYPE_BPF, relative insn/fixup). Tachyum instead uses the generic absolute
 * extable (asm-generic/extable.h: { unsigned long insn, fixup; }) whose
 * fixup_exception() only does regs->pc = ex->fixup and cannot clear a register.
 * Implementing PROBE_MEM here therefore does NOT need this scaffolding: emit the
 * load, an unconditional branch over a one-instruction "li dst, 0" stub, then
 * the stub, and record an absolute { fault_pc, stub_pc } entry -- the generic
 * search_bpf_extables()/fixup_exception() path then redirects a faulting load to
 * the stub, which zeroes dst per the BPF contract. Left unimplemented pending
 * runtime validation (lib/test_bpf.c has no PROBE_MEM coverage; it needs the
 * bpf selftests / test_progs). These helpers stay #if 0'd as a reference.
 */
#if 0
bool ex_handler_bpf(const struct exception_table_entry *ex,
		    struct pt_regs *regs)
{
	off_t offset = FIELD_GET(BPF_FIXUP_OFFSET_MASK, ex->fixup);
	int regs_offset = FIELD_GET(BPF_FIXUP_REG_MASK, ex->fixup);

	if (regs_offset != REG_DONT_CLEAR_MARKER)
		*(unsigned long *)((void *)regs + pt_regmap[regs_offset]) = 0;
	regs->pc = (unsigned long)&ex->fixup - offset;

	return true;
}
#endif

#if 0
/* For accesses to BTF pointers, add an entry to the exception table */
static int add_exception_handler(const struct bpf_insn *insn,
				 struct tachyum_jit_context *ctx,
				 int dst_reg, int insn_len)
{
	struct exception_table_entry *ex;
	unsigned long pc;
	off_t ins_offset;
	off_t fixup_offset;

	if (!ctx->insns || !ctx->ro_insns || !ctx->prog->aux->extable ||
	    (BPF_MODE(insn->code) != BPF_PROBE_MEM && BPF_MODE(insn->code) != BPF_PROBE_MEMSX &&
	     BPF_MODE(insn->code) != BPF_PROBE_MEM32))
		return 0;

	if (WARN_ON_ONCE(ctx->nexentries >= ctx->prog->aux->num_exentries))
		return -EINVAL;

	if (WARN_ON_ONCE(insn_len > ctx->ninsns))
		return -EINVAL;

	ex = &ctx->prog->aux->extable[ctx->nexentries];
	pc = (unsigned long)&ctx->ro_insns[ctx->ninsns - insn_len];

	/*
	 * This is the relative offset of the instruction that may fault from
	 * the exception table itself. This will be written to the exception
	 * table and if this instruction faults, the destination register will
	 * be set to '0' and the execution will jump to the next instruction.
	 */
	ins_offset = pc - (long)&ex->insn;
	if (WARN_ON_ONCE(ins_offset >= 0 || ins_offset < INT_MIN))
		return -ERANGE;

	/*
	 * Since the extable follows the program, the fixup offset is always
	 * negative and limited to BPF_JIT_REGION_SIZE. Store a positive value
	 * to keep things simple, and put the destination register in the upper
	 * bits. We don't need to worry about buildtime or runtime sort
	 * modifying the upper bits because the table is already sorted, and
	 * isn't part of the main exception table.
	 *
	 * The fixup_offset is set to the next instruction from the instruction
	 * that may fault. The execution will jump to this after handling the
	 * fault.
	 */
	fixup_offset = (long)&ex->fixup - (pc + insn_len * sizeof(u16));
	if (!FIELD_FIT(BPF_FIXUP_OFFSET_MASK, fixup_offset))
		return -ERANGE;

	/*
	 * The offsets above have been calculated using the RO buffer but we
	 * need to use the R/W buffer for writes.
	 * switch ex to rw buffer for writing.
	 */
	ex = (void *)ctx->insns + ((void *)ex - (void *)ctx->ro_insns);

	ex->insn = ins_offset;

	ex->fixup = FIELD_PREP(BPF_FIXUP_OFFSET_MASK, fixup_offset) |
		FIELD_PREP(BPF_FIXUP_REG_MASK, dst_reg);
//MAJOX:	ex->type = EX_TYPE_BPF;

	ctx->nexentries++;
	return 0;
}
#endif

int bpf_arch_text_poke(void *ip, enum bpf_text_poke_type poke_type,
		       void *old_addr, void *new_addr)
{
	return 0;
}

#if 0
static void store_args(int nr_arg_slots, int args_off, struct tachyum_jit_context *ctx)
{
	int i;

	for (i = 0; i < nr_arg_slots; i++) {
		if (i < TACHYUM_MAX_REG_ARGS) {
			_emit_st8(ctx, TACHYUM_FP, -args_off, TACHYUM_A0 + i);
		} else {
			/* skip slots for T0 and FP of traced function */
			_emit_ld8(ctx, TACHYUM_T1, 16 + (i - TACHYUM_MAX_REG_ARGS) * 8, TACHYUM_FP);
			_emit_st8(ctx, TACHYUM_FP, -args_off, TACHYUM_T1);
		}
		args_off -= 8;
	}
}
#endif

#if 0
static void restore_args(int nr_reg_args, int args_off, struct tachyum_jit_context *ctx)
{
	int i;

	for (i = 0; i < nr_reg_args; i++) {
		_emit_ld8(ctx, TACHYUM_A0 + i, -args_off, TACHYUM_FP);
		args_off -= 8;
	}
}
#endif

#if 0
static void restore_stack_args(int nr_stack_args, int args_off, int stk_arg_off,
			       struct tachyum_jit_context *ctx)
{
	int i;

	for (i = 0; i < nr_stack_args; i++) {
		_emit_ld8(ctx, TACHYUM_T1, -(args_off - TACHYUM_MAX_REG_ARGS * 8), TACHYUM_FP);
		_emit_st8(ctx, TACHYUM_FP, -stk_arg_off, TACHYUM_T1);
		args_off -= 8;
		stk_arg_off -= 8;
	}
}
#endif

#if 0
static int invoke_bpf_prog(struct bpf_tramp_link *l, int args_off, int retval_off,
			   int run_ctx_off, bool save_ret, struct tachyum_jit_context *ctx)
{
	int ret, branch_off;
	struct bpf_prog *p = l->link.prog;
	int cookie_off = offsetof(struct bpf_tramp_run_ctx, bpf_cookie);

//TODO: fixme
	if (l->cookie) {
		emit_imm(TACHYUM_T1, l->cookie, ctx);
		emit_sd(TACHYUM_FP, -run_ctx_off + cookie_off, TACHYUM_T1, ctx);
	} else {
		emit_sd(TACHYUM_FP, -run_ctx_off + cookie_off, TACHYUM_S14, ctx);
	}

	/* arg1: prog */
	emit_imm(TACHYUM_A0, (const s64)p, ctx);
	/* arg2: &run_ctx */
	emit_addi(TACHYUM_A1, TACHYUM_FP, -run_ctx_off, ctx);
	ret = emit_call((const u64)bpf_trampoline_enter(p), true, ctx);
	if (ret)
		return ret;

	/* store prog start time */
	emit_mv(TACHYUM_S1, TACHYUM_A0, ctx);

	/* if (__bpf_prog_enter(prog) == 0)
	 *	goto skip_exec_of_prog;
	 */
	branch_off = ctx->ninsns;
	/* nop reserved for conditional jump */
	emit(rv_nop(), ctx);

	/* arg1: &args_off */
	emit_addi(TACHYUM_A0, TACHYUM_FP, -args_off, ctx);
	if (!p->jited)
		/* arg2: progs[i]->insnsi for interpreter */
		emit_imm(TACHYUM_A1, (const s64)p->insnsi, ctx);
	ret = emit_call((const u64)p->bpf_func, true, ctx);
	if (ret)
		return ret;

	if (save_ret) {
		emit_sd(TACHYUM_FP, -retval_off, TACHYUM_A0, ctx);
		emit_sd(TACHYUM_FP, -(retval_off - 8), regmap[BPF_REG_0], ctx);
	}

	/* update branch with beqz */
	if (ctx->insns) {
		int offset = ninsns_off(ctx->ninsns - branch_off);
		u32 insn = rv_beq(TACHYUM_A0, TACHYUM_S14, offset >> 1);
		*(u32 *)(ctx->insns + branch_off) = insn;
	}

	/* arg1: prog */
	emit_imm(TACHYUM_A0, (const s64)p, ctx);
	/* arg2: prog start time */
	emit_mv(TACHYUM_A1, TACHYUM_S1, ctx);
	/* arg3: &run_ctx */
	emit_addi(TACHYUM_A2, TACHYUM_FP, -run_ctx_off, ctx);
	ret = emit_call((const u64)bpf_trampoline_exit(p), true, ctx);

	return ret;
}
#endif

static int __arch_prepare_bpf_trampoline(struct bpf_tramp_image *im,
					 const struct btf_func_model *m,
					 struct bpf_tramp_links *tlinks,
					 void *func_addr, u32 flags,
					 struct tachyum_jit_context *ctx)
{
//TODO: fixme
#if 0
	int i, ret, offset;
	int *branches_off = NULL;
	int stack_size = 0, nr_arg_slots = 0;
	int retval_off, args_off, nregs_off, ip_off, run_ctx_off, sreg_off, stk_arg_off;
	struct bpf_tramp_links *fentry = &tlinks[BPF_TRAMP_FENTRY];
	struct bpf_tramp_links *fexit = &tlinks[BPF_TRAMP_FEXIT];
	struct bpf_tramp_links *fmod_ret = &tlinks[BPF_TRAMP_MODIFY_RETURN];
	bool is_struct_ops = flags & BPF_TRAMP_F_INDIRECT;
	void *orig_call = func_addr;
	bool save_ret;
	u32 insn;

	/* Two types of generated trampoline stack layout:
	 *
	 * 1. trampoline called from function entry
	 * --------------------------------------
	 * FP + 8	    [ RA to parent func	] return address to parent
	 *					  function
	 * FP + 0	    [ FP of parent func ] frame pointer of parent
	 *					  function
	 * FP - 8           [ T0 to traced func ] return address of traced
	 *					  function
	 * FP - 16	    [ FP of traced func ] frame pointer of traced
	 *					  function
	 * --------------------------------------
	 *
	 * 2. trampoline called directly
	 * --------------------------------------
	 * FP - 8	    [ RA to caller func ] return address to caller
	 *					  function
	 * FP - 16	    [ FP of caller func	] frame pointer of caller
	 *					  function
	 * --------------------------------------
	 *
	 * FP - retval_off  [ return value      ] BPF_TRAMP_F_CALL_ORIG or
	 *					  BPF_TRAMP_F_RET_FENTRY_RET
	 *                  [ argN              ]
	 *                  [ ...               ]
	 * FP - args_off    [ arg1              ]
	 *
	 * FP - nregs_off   [ regs count        ]
	 *
	 * FP - ip_off      [ traced func	] BPF_TRAMP_F_IP_ARG
	 *
	 * FP - run_ctx_off [ bpf_tramp_run_ctx ]
	 *
	 * FP - sreg_off    [ callee saved reg	]
	 *
	 *		    [ pads              ] pads for 16 bytes alignment
	 *
	 *		    [ stack_argN        ]
	 *		    [ ...               ]
	 * FP - stk_arg_off [ stack_arg1        ] BPF_TRAMP_F_CALL_ORIG
	 */

	if (flags & (BPF_TRAMP_F_ORIG_STACK | BPF_TRAMP_F_SHARE_IPMODIFY))
		return -ENOTSUPP;

	if (m->nr_args > MAX_BPF_FUNC_ARGS)
		return -ENOTSUPP;

	for (i = 0; i < m->nr_args; i++)
		nr_arg_slots += round_up(m->arg_size[i], 8) / 8;

	/* room of trampoline frame to store return address and frame pointer */
	stack_size += 16;

	save_ret = flags & (BPF_TRAMP_F_CALL_ORIG | BPF_TRAMP_F_RET_FENTRY_RET);
	if (save_ret) {
		stack_size += 16; /* Save both A5 (BPF R0) and A0 */
		retval_off = stack_size;
	}

	stack_size += nr_arg_slots * 8;
	args_off = stack_size;

	stack_size += 8;
	nregs_off = stack_size;

	if (flags & BPF_TRAMP_F_IP_ARG) {
		stack_size += 8;
		ip_off = stack_size;
	}

	stack_size += round_up(sizeof(struct bpf_tramp_run_ctx), 8);
	run_ctx_off = stack_size;

	stack_size += 8;
	sreg_off = stack_size;

	if ((flags & BPF_TRAMP_F_CALL_ORIG) && (nr_arg_slots - TACHYUM_MAX_REG_ARGS > 0))
		stack_size += (nr_arg_slots - TACHYUM_MAX_REG_ARGS) * 8;

	stack_size = round_up(stack_size, STACK_ALIGN);

	/* room for args on stack must be at the top of stack */
	stk_arg_off = stack_size;

	if (!is_struct_ops) {
		/* For the trampoline called from function entry,
		 * the frame of traced function and the frame of
		 * trampoline need to be considered.
		 */
		emit_addi(TACHYUM_SP, TACHYUM_SP, -16, ctx);
		emit_sd(TACHYUM_SP, 8, TACHYUM_RA, ctx);
		emit_sd(TACHYUM_SP, 0, TACHYUM_FP, ctx);
		emit_addi(TACHYUM_FP, TACHYUM_SP, 16, ctx);

		emit_addi(TACHYUM_SP, TACHYUM_SP, -stack_size, ctx);
		emit_sd(TACHYUM_SP, stack_size - 8, TACHYUM_T0, ctx);
		emit_sd(TACHYUM_SP, stack_size - 16, TACHYUM_FP, ctx);
		emit_addi(TACHYUM_FP, TACHYUM_SP, stack_size, ctx);
	} else {
		/* emit kcfi hash */
		//MAJOX: emit_kcfi(cfi_get_func_hash(func_addr), ctx);
		/* For the trampoline called directly, just handle
		 * the frame of trampoline.
		 */
		emit_addi(TACHYUM_SP, TACHYUM_SP, -stack_size, ctx);
		emit_sd(TACHYUM_SP, stack_size - 8, TACHYUM_RA, ctx);
		emit_sd(TACHYUM_SP, stack_size - 16, TACHYUM_FP, ctx);
		emit_addi(TACHYUM_FP, TACHYUM_SP, stack_size, ctx);
	}

	/* callee saved register S1 to pass start time */
	emit_sd(TACHYUM_FP, -sreg_off, TACHYUM_S1, ctx);

	/* store ip address of the traced function */
	if (flags & BPF_TRAMP_F_IP_ARG) {
		emit_imm(TACHYUM_T1, (const s64)func_addr, ctx);
		emit_sd(TACHYUM_FP, -ip_off, TACHYUM_T1, ctx);
	}

	emit_li(TACHYUM_T1, nr_arg_slots, ctx);
	emit_sd(TACHYUM_FP, -nregs_off, TACHYUM_T1, ctx);

	store_args(nr_arg_slots, args_off, ctx);

	/* skip to actual body of traced function */
	if (flags & BPF_TRAMP_F_SKIP_FRAME)
		orig_call += TACHYUM_FENTRY_NINSNS * 4;

	if (flags & BPF_TRAMP_F_CALL_ORIG) {
		emit_imm(TACHYUM_A0, ctx->insns ? (const s64)im : TACHYUM_MAX_COUNT_IMM, ctx);
		ret = emit_call((const u64)__bpf_tramp_enter, true, ctx);
		if (ret)
			return ret;
	}

	for (i = 0; i < fentry->nr_links; i++) {
		ret = invoke_bpf_prog(fentry->links[i], args_off, retval_off, run_ctx_off,
				      flags & BPF_TRAMP_F_RET_FENTRY_RET, ctx);
		if (ret)
			return ret;
	}

	if (fmod_ret->nr_links) {
		branches_off = kcalloc(fmod_ret->nr_links, sizeof(int), GFP_KERNEL);
		if (!branches_off)
			return -ENOMEM;

		/* cleanup to avoid garbage return value confusion */
		emit_sd(TACHYUM_FP, -retval_off, TACHYUM_S14, ctx);
		for (i = 0; i < fmod_ret->nr_links; i++) {
			ret = invoke_bpf_prog(fmod_ret->links[i], args_off, retval_off,
					      run_ctx_off, true, ctx);
			if (ret)
				goto out;
			emit_ld(TACHYUM_T1, -retval_off, TACHYUM_FP, ctx);
			branches_off[i] = ctx->ninsns;
			/* nop reserved for conditional jump */
			emit(rv_nop(), ctx);
		}
	}

	if (flags & BPF_TRAMP_F_CALL_ORIG) {
		restore_args(min_t(int, nr_arg_slots, TACHYUM_MAX_REG_ARGS), args_off, ctx);
		restore_stack_args(nr_arg_slots - TACHYUM_MAX_REG_ARGS, args_off, stk_arg_off, ctx);
		ret = emit_call((const u64)orig_call, true, ctx);
		if (ret)
			goto out;
		emit_sd(TACHYUM_FP, -retval_off, TACHYUM_A0, ctx);
		emit_sd(TACHYUM_FP, -(retval_off - 8), regmap[BPF_REG_0], ctx);
		im->ip_after_call = ctx->ro_insns + ctx->ninsns;
		/* 2 nops reserved for auipc+jalr pair */
		emit(rv_nop(), ctx);
		emit(rv_nop(), ctx);
	}

	/* update branches saved in invoke_bpf_mod_ret with bnez */
	for (i = 0; ctx->insns && i < fmod_ret->nr_links; i++) {
		offset = ninsns_off(ctx->ninsns - branches_off[i]);
		insn = rv_bne(TACHYUM_T1, TACHYUM_S14, offset >> 1);
		*(u32 *)(ctx->insns + branches_off[i]) = insn;
	}

	for (i = 0; i < fexit->nr_links; i++) {
		ret = invoke_bpf_prog(fexit->links[i], args_off, retval_off,
				      run_ctx_off, false, ctx);
		if (ret)
			goto out;
	}

	if (flags & BPF_TRAMP_F_CALL_ORIG) {
		im->ip_epilogue = ctx->ro_insns + ctx->ninsns;
		emit_imm(TACHYUM_A0, ctx->insns ? (const s64)im : TACHYUM_MAX_COUNT_IMM, ctx);
		ret = emit_call((const u64)__bpf_tramp_exit, true, ctx);
		if (ret)
			goto out;
	}

	if (flags & BPF_TRAMP_F_RESTORE_REGS)
		restore_args(min_t(int, nr_arg_slots, TACHYUM_MAX_REG_ARGS), args_off, ctx);

	if (save_ret) {
		emit_ld(TACHYUM_A0, -retval_off, TACHYUM_FP, ctx);
		emit_ld(regmap[BPF_REG_0], -(retval_off - 8), TACHYUM_FP, ctx);
	}

	emit_ld(TACHYUM_S1, -sreg_off, TACHYUM_FP, ctx);

	if (!is_struct_ops) {
		/* trampoline called from function entry */
		emit_ld(TACHYUM_T0, stack_size - 8, TACHYUM_SP, ctx);
		emit_ld(TACHYUM_FP, stack_size - 16, TACHYUM_SP, ctx);
		emit_addi(TACHYUM_SP, TACHYUM_SP, stack_size, ctx);

		emit_ld(TACHYUM_RA, 8, TACHYUM_SP, ctx);
		emit_ld(TACHYUM_FP, 0, TACHYUM_SP, ctx);
		emit_addi(TACHYUM_SP, TACHYUM_SP, 16, ctx);

		if (flags & BPF_TRAMP_F_SKIP_FRAME)
			/* return to parent function */
			emit_jalr(TACHYUM_S14, TACHYUM_RA, 0, ctx);
		else
			/* return to traced function */
			emit_jalr(TACHYUM_S14, TACHYUM_T0, 0, ctx);
	} else {
		/* trampoline called directly */
		emit_ld(TACHYUM_RA, stack_size - 8, TACHYUM_SP, ctx);
		emit_ld(TACHYUM_FP, stack_size - 16, TACHYUM_SP, ctx);
		emit_addi(TACHYUM_SP, TACHYUM_SP, stack_size, ctx);

		emit_jalr(TACHYUM_S14, TACHYUM_RA, 0, ctx);
	}

	ret = ctx->ninsns;
out:
	kfree(branches_off);
	return ret;
#endif
	return 0;
}

int arch_bpf_trampoline_size(const struct btf_func_model *m, u32 flags,
			     struct bpf_tramp_links *tlinks, void *func_addr)
{
	struct bpf_tramp_image im;
	struct tachyum_jit_context ctx;
	int ret;

	ctx.ninsns = 0;
	ctx.insns = NULL;
	ctx.ro_insns = NULL;
	ret = __arch_prepare_bpf_trampoline(&im, m, tlinks, func_addr, flags, &ctx);

	return ret < 0 ? ret : ninsns_off(ctx.ninsns);
}

void *arch_alloc_bpf_trampoline(unsigned int size)
{
	return bpf_prog_pack_alloc(size, bpf_fill_ill_insns);
}

void arch_free_bpf_trampoline(void *image, unsigned int size)
{
	bpf_prog_pack_free(image, size);
}

int arch_prepare_bpf_trampoline(struct bpf_tramp_image *im, void *ro_image,
				void *ro_image_end, const struct btf_func_model *m,
				u32 flags, struct bpf_tramp_links *tlinks,
				void *func_addr)
{
	int ret;
	void *image, *res;
	struct tachyum_jit_context ctx;
	u32 size = ro_image_end - ro_image;

	image = kvmalloc(size, GFP_KERNEL);
	if (!image)
		return -ENOMEM;

	ctx.ninsns = 0;
	ctx.insns = image;
	ctx.ro_insns = ro_image;
	ret = __arch_prepare_bpf_trampoline(im, m, tlinks, func_addr, flags, &ctx);
	if (ret < 0)
		goto out;

	if (WARN_ON(size < ninsns_off(ctx.ninsns))) {
		ret = -E2BIG;
		goto out;
	}

	res = bpf_arch_text_copy(ro_image, image, size);
	if (IS_ERR(res)) {
		ret = PTR_ERR(res);
		goto out;
	}

	bpf_flush_icache(ro_image, ro_image_end);
out:
	kvfree(image);
	return ret < 0 ? ret : size;
}

static int __helper_emit_sli(struct tachyum_jit_context *ctx, u8 dst_regno, s64 imm, u8 tmp_regno)
{
	if ((imm < (s64)(TO_MASK(OFS_SIMM18_MOPC_17_0__WIDTH - 1))) && 
	    (imm > -(s64)(TO_SHIFT(OFS_SIMM18_MOPC_17_0__WIDTH - 1)))) {
		_emit_li(ctx, dst_regno, imm);
	} else if (
	    (imm < (s64)(TO_MASK(OFS_SIMM18_MOPC_17_0__WIDTH + OFS_SIMM18_XOPC_22_0__WIDTH - 1))) &&
	    (imm > -(s64)(TO_SHIFT(OFS_SIMM18_MOPC_17_0__WIDTH + OFS_SIMM18_XOPC_22_0__WIDTH - 1)))
	) {
		_emitx_li(ctx, dst_regno, imm);
	} else {
		_emitx_lu32i(ctx, TACHYUM_BPF_REG_TMP_0, (imm >> 32));
		_emitx_li(ctx, dst_regno, (imm & 0xFFFFFFFF));
		_emit_or_l(ctx, dst_regno, dst_regno, TACHYUM_BPF_REG_TMP_0);		
	}
	return 0;
}


int bpf_jit_emit_insn(const struct bpf_insn *insn, struct tachyum_jit_context *ctx,
		      bool extra_pass)
{
	int ret = -EINVAL, i_block = insn - ctx->prog->insnsi;
	u8 rd = -1, rs = -1, code = insn->code;
	s16 off = insn->off;
	s32 imm = insn->imm;
	// u64 my_pos = ctx->ninsns;

	init_regs(&rd, &rs, insn, ctx);

//https://github.com/iovisor/bpf-docs/blob/master/eBPF.md

	switch (code) {
	// lddw dst, imm
	case BPF_LD | BPF_IMM | BPF_DW:
	{
		struct bpf_insn insn1 = insn[1];
		u64 imm64;

		//TODO: 42 bits vs 64 bits
		imm64 = ((u64)(insn1.imm) << 32) | (u32)imm;

		if (!bpf_pseudo_func(insn))
		{
			__emit_imm(ctx, rd, imm64);
			ret = 1;
		}
		break;
	}

	/*
	 * Note: there is deliberately no BPF_LD|BPF_ABS / BPF_LD|BPF_IND case.
	 * Classic LD_ABS/LD_IND are packet-relative skb loads, not absolute
	 * addresses; both the cBPF converter (convert_bpf_ld_abs) and the eBPF
	 * verifier (gen_ld_abs) rewrite them into a call to bpf_skb_load_helper_*
	 * before the program ever reaches the JIT, exactly as on riscv/arm64/x86.
	 * The previous cases dereferenced the imm as a raw kernel pointer (info
	 * leak / crash) and the BPF_ST|BPF_ABS cases were not real eBPF opcodes
	 * at all (they used the uninitialised src reg). See #432.
	 */
	// ldxw dst, [src+off]
	case BPF_LDX | BPF_MEMSX | BPF_W:
		ret = _emit_ld_w(ctx, rd, off, rs);
		ret = _emit_sxw(ctx, rd, rd);
		break;
	// ldxh dst, [src+off]
	case BPF_LDX | BPF_MEMSX | BPF_H:
		ret = _emit_ld_h(ctx, rd, off, rs);
		ret = _emit_sxh(ctx, rd, rd);
		break;
	// ldxb dst, [src+off]
	case BPF_LDX | BPF_MEMSX | BPF_B:
		ret = _emit_ld1(ctx, rd, off, rs);
		ret = _emit_sxb(ctx, rd, rd);
		break;
	// ldxw dst, [src+off]
	case BPF_LDX | BPF_MEM | BPF_W:
		ret = _emit_ld_w(ctx, rd, off, rs);
		break;
	// ldxh dst, [src+off]
	case BPF_LDX | BPF_MEM | BPF_H:
		ret = _emit_ld_h(ctx, rd, off, rs);
		break;
	// ldxb dst, [src+off]
	case BPF_LDX | BPF_MEM | BPF_B:
		ret = _emit_ld1(ctx, rd, off, rs);
		break;
	// ldxdw dst, [src+off]
	case BPF_LDX | BPF_MEM | BPF_DW:
		ret = _emit_ld_dw(ctx, rd, off, rs);
		break;

	// stw [dst+off], imm
	case BPF_ST | BPF_MEM | BPF_W:
		ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
		ret = _emit_st_w(ctx, rd, off, TACHYUM_BPF_REG_TMP_0);
		break;
	// sth [dst+off], imm
	case BPF_ST | BPF_MEM | BPF_H:
		ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
		ret = _emit_st_h(ctx, rd, off, TACHYUM_BPF_REG_TMP_0);
		break;
	// stb [dst+off], imm
	case BPF_ST | BPF_MEM | BPF_B:
		ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
		ret = _emit_st1(ctx, rd, off, TACHYUM_BPF_REG_TMP_0);
		break;
 	// stdw [dst+off], imm
	case BPF_ST | BPF_MEM | BPF_DW:
		ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
		ret = _emit_st_dw(ctx, rd, off, TACHYUM_BPF_REG_TMP_0);
		break;
	// stxw [dst+off], src
	case BPF_STX | BPF_MEM | BPF_W:
		ret = _emit_st_w(ctx, rd, off, rs);
		break;
	// stxh [dst+off], src
	case BPF_STX | BPF_MEM | BPF_H:
		ret = _emit_st_h(ctx, rd, off, rs);
		break;
	// stxb [dst+off], src
	case BPF_STX | BPF_MEM | BPF_B:
		ret = _emit_st1(ctx, rd, off, rs);
		break;
	// stxdw [dst+off], src
	case BPF_STX | BPF_MEM | BPF_DW:
		ret = _emit_st_dw(ctx, rd, off, rs);
		break;
	// add dst, imm
	case BPF_ALU64 | BPF_ADD | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_add_i_l(ctx, rd, rd, imm);
		else
			ret = _emitx_add_i_l(ctx, rd, rd, imm);
		break;
	// add dst, src
	case BPF_ALU64 | BPF_ADD | BPF_X:
		ret = _emit_add_l(ctx, rd, rd, rs);
		break;
	// sub dst, imm
	case BPF_ALU64 | BPF_SUB | BPF_K: {
		/*
		 * #521: negate in 64-bit -- plain `-imm` is undefined for
		 * imm==INT_MIN (the result 2^31 does not fit s32), so route that
		 * one value through a register add.
		 */
		s64 neg = -(s64)imm;
		if (IN_RANGE_ALUSIMM_MOPC(neg))
			ret = _emit_add_i_l(ctx, rd, rd, neg);
		else if (neg == (s32)neg)
			ret = _emitx_add_i_l(ctx, rd, rd, neg);
		else {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, neg, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_add_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		}
		break;
	}
	// sub dst, src
	case BPF_ALU64 | BPF_SUB | BPF_X:
		ret = _emit_sub_l(ctx, rd, rd, rs);
		break;
	// mul dst, imm
	case BPF_ALU64 | BPF_MUL | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm)) 
			ret = _emit_mul_i_l(ctx, rd, rd, imm);
		else
			ret = _emitx_mul_i_l(ctx, rd, rd, imm);
		break;
	// mul dst, src
	case BPF_ALU64 | BPF_MUL | BPF_X:
		ret = _emit_mul_l(ctx, rd, rd, rs);
		break;
	// div dst, imm
	case BPF_ALU64 | BPF_DIV | BPF_K:
		/*
		 * #518: always materialise the divisor into a register and use
		 * the register-form DIV.  The old immediate-DIV path guarded on
		 * `imm <= IN_RANGE_ALU*IMM_MOPC(imm)` -- but IN_RANGE_* expands
		 * to a boolean, so it compared `imm <= 0/1`, making the imm form
		 * effectively dead and wrongly routing small negative divisors
		 * through it (where the 32-bit signed imm is truncated into the
		 * unsigned immediate field).  The register form loads the full
		 * imm and uses DIVZ (non-trapping, X/0 == 0, see #438), which is
		 * correct for every divisor including 0 / negative / large.
		 *
		 * #533: materialise the divisor with __helper_emit_sli for both the
		 * signed and unsigned forms.  BPF sign-extends the s32 immediate to
		 * 64 bits, so the signed helper produces the correct divisor; the old
		 * __helper_emit_uli sized the signed LI field one bit too wide
		 * (`imm <= TO_MASK(WIDTH)` vs the signed `WIDTH-1`), so divisors with
		 * magnitude in [2^17, 2^18) were sign-extended to the wrong value.
		 */
		if (off) {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_divs_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		} else {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_divu_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		}
		break;
	// div dst, src
	case BPF_ALU64 | BPF_DIV | BPF_X:
		if (off) {
			ret = _emit_divs_l(ctx, rd, rd, rs);
		} else {
			ret = _emit_divu_l(ctx, rd, rd, rs);
		}
		break;
	// or dst, imm
	case BPF_ALU64 | BPF_OR | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_or_i(ctx, rd, rd, imm);
		else
			ret = _emitx_or_i(ctx, rd, rd, imm);
		break;
	// or dst, src
	case BPF_ALU64 | BPF_OR | BPF_X:
		ret = _emit_or_l(ctx, rd, rd, rs);
		break;
	// and dst, imm
	case BPF_ALU64 | BPF_AND | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_and_i(ctx, rd, rd, imm);
		else
			ret = _emitx_and_i(ctx, rd, rd, imm);
		break;
	// and dst, src
	case BPF_ALU64 | BPF_AND | BPF_X:
		ret = _emit_and_l(ctx, rd, rd, rs);
		break;
	// rsh dst, imm
	case BPF_ALU64 | BPF_LSH | BPF_K:
		ret = _emit_shl_i(ctx, rd, rd, imm);
		break;
	// rsh dst, src
	case BPF_ALU64 | BPF_LSH | BPF_X:
		ret = _emit_shl_l(ctx, rd, rd, rs);
		break;
	// rsh dst, imm
	case BPF_ALU64 | BPF_RSH | BPF_K:
		ret = _emit_shr_i(ctx, rd, rd, imm);
		break;
	// rsh dst, src
	case BPF_ALU64 | BPF_RSH | BPF_X:
		ret = _emit_shr_l(ctx, rd, rd, rs);
		break;
	// neg dst, src
	case BPF_ALU64 | BPF_NEG:
		ret = _emit_rsub_i_l(ctx, rd, 0, rd);
		break;
	// mod dst, imm
	case BPF_ALU64 | BPF_MOD | BPF_K:
		if (off) {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_mods_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		} else {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_modu_l(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		}
		break;
	// mod dst, src
	case BPF_ALU64 | BPF_MOD | BPF_X:
		if (off) {
			ret = _emit_mods_l(ctx, rd, rd, rs);
		} else {
			ret = _emit_modu_l(ctx, rd, rd, rs);
		}
		break;
	// xor dst, imm
	case BPF_ALU64 | BPF_XOR | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_xor_i(ctx, rd, rd, imm);
		else
			ret = _emitx_xor_i(ctx, rd, rd, imm);
		break;
	// xor dst, src
	case BPF_ALU64 | BPF_XOR | BPF_X:
		ret = _emit_xor_l(ctx, rd, rd, rs);
		break;
	// mov dst, imm
	case BPF_ALU64 | BPF_MOV | BPF_K:
		ret = __helper_emit_sli(ctx, rd, imm, TACHYUM_BPF_REG_TMP_1);
		break;
	// mov dst, src
	case BPF_ALU64 | BPF_MOV | BPF_X:
		if (off == 0) {
			ret = _emit_mov(ctx, rd, rs);
		} else if (off == 8) {
			ret = _emit_sxb(ctx, rd, rs);
		} else if (off == 16) {
			ret = _emit_sxh(ctx, rd, rs);
		} else if (off == 32) {
			ret = _emit_sxw(ctx, rd, rs);
		}
		break;
	// arsh dst, imm
	case BPF_ALU64 | BPF_ARSH | BPF_K:
		ret = _emit_sar_i(ctx, rd, rd, imm);
		break;
	// arsh dst, src
	case BPF_ALU64 | BPF_ARSH | BPF_X:
		ret = _emit_sar_l(ctx, rd, rd, rs);
		break;
	// add32 dst, imm
	case BPF_ALU | BPF_ADD | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_add_i_w(ctx, rd, rd, imm);
		else
			ret = _emitx_add_i_w(ctx, rd, rd, imm);
		break;
	// add32 dst, src
	case BPF_ALU | BPF_ADD | BPF_X:
		ret = _emit_add_w(ctx, rd, rd, rs);
		break;
	// sub32 dst, imm
	case BPF_ALU | BPF_SUB | BPF_K: {
		/*
		 * #521: 32-bit two's-complement negation is well-defined for all
		 * imm (including INT_MIN) and correct modulo 2^32; plain `-imm`
		 * is undefined at INT_MIN.
		 */
		s32 neg = (s32)(0u - (u32)imm);
		if (IN_RANGE_ALUSIMM_MOPC(neg))
			ret = _emit_add_i_w(ctx, rd, rd, neg);
		else
			ret = _emitx_add_i_w(ctx, rd, rd, neg);
		break;
	}
	// sub32 dst, src
	case BPF_ALU | BPF_SUB | BPF_X:
		ret = _emit_sub_w(ctx, rd, rd, rs);
		break;
	// mul32 dst, imm
	case BPF_ALU | BPF_MUL | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_mul_i_w(ctx, rd, rd, imm);
		else
			ret = _emitx_mul_i_w(ctx, rd, rd, imm);
		break;
	// mul32 dst, src
	case BPF_ALU | BPF_MUL | BPF_X:
		ret = _emit_mul_w(ctx, rd, rd, rs);
		break;
	// div dst, imm
	case BPF_ALU | BPF_DIV | BPF_K:
		/* #518: see BPF_ALU64|BPF_DIV|BPF_K -- reg-form DIVZ only. */
		if (off) {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_divs_w(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		} else {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_divu_w(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		}
		break;
	// div dst, src
	case BPF_ALU | BPF_DIV | BPF_X:
		if (off) {
			ret = _emit_divs_w(ctx, rd, rd, rs);
		} else {
			ret = _emit_divu_w(ctx, rd, rd, rs);
		}
		break;
	// or32 dst, imm
	case BPF_ALU | BPF_OR | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_or_i_w(ctx, rd, rd, imm);
		else
			ret = _emitx_or_i_w(ctx, rd, rd, imm);
		break;
	// or32 dst, src
	case BPF_ALU | BPF_OR | BPF_X:
		ret = _emit_or_w(ctx, rd, rd, rs);
		break;
	// and32 dst, imm
	case BPF_ALU | BPF_AND | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_and_i_w(ctx, rd, rd, imm);
		else
			ret = _emitx_and_i_w(ctx, rd, rd, imm);
		break;
	// and32 dst, src
	case BPF_ALU | BPF_AND | BPF_X:
		ret = _emit_and_w(ctx, rd, rd, rs);
		break;
	// lsh32 dst, imm
	case BPF_ALU | BPF_LSH | BPF_K:
		ret = _emit_shl_4i(ctx, rd, rd, imm);
		break;
	// lsh32 dst, src
	case BPF_ALU | BPF_LSH | BPF_X:
		ret = _emit_shl_w(ctx, rd, rd, rs);
		break;
	// rsh32 dst, imm
	case BPF_ALU | BPF_RSH | BPF_K:
		ret = _emit_shr_4i(ctx, rd, rd, imm);
		break;
	// rsh32 dst, src
	case BPF_ALU | BPF_RSH | BPF_X:
		ret = _emit_shr_w(ctx, rd, rd, rs);
		break;
	// neg dst, src
	case BPF_ALU | BPF_NEG:
		ret = _emit_rsub_i_w(ctx, rd, 0, rd);
		break;
	// mod32 dst, imm
	case BPF_ALU | BPF_MOD | BPF_K:
		if (off) {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_mods_w(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		} else {
			ret = __helper_emit_sli(ctx, TACHYUM_BPF_REG_TMP_0, imm, TACHYUM_BPF_REG_TMP_1);
			ret = _emit_modu_w(ctx, rd, rd, TACHYUM_BPF_REG_TMP_0);
		}
		break;
	// mod32 dst, src
	case BPF_ALU | BPF_MOD | BPF_X:
		if (off) {
			ret = _emit_mods_w(ctx, rd, rd, rs);
		} else {
			ret = _emit_modu_w(ctx, rd, rd, rs);
		}
		break;
	// xor32 dst, imm
	case BPF_ALU | BPF_XOR | BPF_K:
		if (IN_RANGE_ALUSIMM_MOPC(imm))
			ret = _emit_xor_i_w(ctx, rd, rd, imm);
		else
			ret = _emitx_xor_i_w(ctx, rd, rd, imm);
		break;
	// xor32 dst, src
	case BPF_ALU | BPF_XOR | BPF_X:
		ret = _emit_xor_w(ctx, rd, rd, rs);
		break;
	// mov32 dst, imm
	case BPF_ALU | BPF_MOV | BPF_K:
		ret = __helper_emit_sli(ctx, rd, (imm & 0xFFFFFFFF), TACHYUM_BPF_REG_TMP_1);
		break;
	// F: mov32 dst, src
	case BPF_ALU | BPF_MOV | BPF_X:
		if (off == 0) {
			ret = _emit_zxw(ctx, rd, rs);
		} else if (off == 8) {
			ret = _emit_sxb(ctx, rd, rs);
			ret = _emit_zxw(ctx, rd, rd);
		} else if (off == 16) {
			ret = _emit_sxh(ctx, rd, rs);
			ret = _emit_zxw(ctx, rd, rd);
		} else if (off == 32) {
			ret = _emit_sxw(ctx, rd, rs);
			ret = _emit_zxw(ctx, rd, rd);
		}
		break;
	// arsh32 dst, imm
	case BPF_ALU | BPF_ARSH | BPF_K:
		ret = _emit_sar_4i(ctx, rd, rd, imm);
		break;
	// arsh32 dst, src
	case BPF_ALU | BPF_ARSH | BPF_X:
		ret = _emit_sar_w(ctx, rd, rd, rs);
		break;
	case BPF_JMP | BPF_JEQ | BPF_K:
	case BPF_JMP32 | BPF_JEQ | BPF_K:
	case BPF_JMP | BPF_JGT | BPF_K:
	case BPF_JMP32 | BPF_JGT | BPF_K:
	case BPF_JMP | BPF_JGE | BPF_K:
	case BPF_JMP32 | BPF_JGE | BPF_K:
	case BPF_JMP | BPF_JLT | BPF_K:
	case BPF_JMP32 | BPF_JLT | BPF_K:
	case BPF_JMP | BPF_JLE | BPF_K:
	case BPF_JMP32 | BPF_JLE | BPF_K:
	case BPF_JMP | BPF_JSET | BPF_K:
	case BPF_JMP32 | BPF_JSET | BPF_K:
	case BPF_JMP | BPF_JNE | BPF_K:
	case BPF_JMP32 | BPF_JNE | BPF_K:
	case BPF_JMP | BPF_JSGT | BPF_K:
	case BPF_JMP32 | BPF_JSGT | BPF_K:
	case BPF_JMP | BPF_JSGE | BPF_K:
	case BPF_JMP32 | BPF_JSGE | BPF_K:
	case BPF_JMP | BPF_JSLT | BPF_K:
	case BPF_JMP32 | BPF_JSLT | BPF_K:
	case BPF_JMP | BPF_JSLE | BPF_K:
	case BPF_JMP32 | BPF_JSLE | BPF_K:
	{
		ret = __emit_condi(ctx, insn);
		break;
	}
	case BPF_JMP | BPF_JEQ | BPF_X:
	case BPF_JMP32 | BPF_JEQ | BPF_X:
	case BPF_JMP | BPF_JGT | BPF_X:
	case BPF_JMP32 | BPF_JGT | BPF_X:
	case BPF_JMP | BPF_JGE | BPF_X:
	case BPF_JMP32 | BPF_JGE | BPF_X:
	case BPF_JMP | BPF_JLT | BPF_X:
	case BPF_JMP32 | BPF_JLT | BPF_X:
	case BPF_JMP | BPF_JLE | BPF_X:
	case BPF_JMP32 | BPF_JLE | BPF_X:
	case BPF_JMP | BPF_JSET | BPF_X:
	case BPF_JMP32 | BPF_JSET | BPF_X:
	case BPF_JMP | BPF_JNE | BPF_X:
	case BPF_JMP32 | BPF_JNE | BPF_X:
	case BPF_JMP | BPF_JSGT | BPF_X:
	case BPF_JMP32 | BPF_JSGT | BPF_X:
	case BPF_JMP | BPF_JSGE | BPF_X:
	case BPF_JMP32 | BPF_JSGE | BPF_X:
	case BPF_JMP | BPF_JSLT | BPF_X:
	case BPF_JMP32 | BPF_JSLT | BPF_X:
	case BPF_JMP | BPF_JSLE | BPF_X:
	case BPF_JMP32 | BPF_JSLE | BPF_X:
	{
		ret = __emit_cond(ctx, insn);
		break;
	}
	case BPF_JMP | BPF_JA:
	case BPF_JMP32 | BPF_JA:
	{
		ret = __emit_goto(ctx, insn);
		break;
	}
	case BPF_CALL | BPF_JMP:
	{
		bool fixed_addr;
		u64 addr;

		ret = bpf_jit_get_func_addr(ctx->prog, insn, extra_pass,
				&addr, &fixed_addr);
		if (ret < 0)
			return ret;
		ret = __emit_call(ctx, addr, addr, i_block);
		break;
	}
	case BPF_EXIT | BPF_JMP:
	{
		ret = __emit_goto_offset(ctx, ctx->epilogue_offset);
		break;
	}
    case BPF_JMP | BPF_TAIL_CALL:
		pr_err("bpf_jit_comp: Tail calls are not supported");
	    // if (emit_bpf_tail_call(i_block, ctx))
        //     return -1;
        // ret = 0;
        break;
	case BPF_ALU | BPF_END | BPF_FROM_LE:
		/*
		 * #521: FROM_LE on a little-endian host just truncates dst to
		 * the requested width (zero-extend); it operates in place on
		 * dst.  These emitters previously used rs, which is not a source
		 * operand for BPF_END (src_reg is unused) -- it only happened to
		 * work when init_regs() spuriously set rs to R0's register and
		 * dst == R0.  Use rd.
		 */
		switch (imm) {
			case 16:
				ret = _emit_zxh(ctx, rd, rd);
				break;
			case 32:
				ret = _emit_zxw(ctx, rd, rd);
				break;
			case 64:
				ret = 0;
				break;
		}
		break;
	case BPF_ALU | BPF_END | BPF_FROM_BE:
	case BPF_ALU64 | BPF_END | BPF_FROM_LE:
		switch (imm) {
			case 16:
				ret = _emit_bswap2(ctx, rd, rd);
				break;
			case 32:
				ret = _emit_bswap4(ctx, rd, rd);
				break;
			case 64:
				ret = _emit_bswap8(ctx, rd, rd);
				break;
		}
		break;
	case BPF_STX | BPF_ATOMIC | BPF_W:
	case BPF_STX | BPF_ATOMIC | BPF_DW:
	{
		ret = __emit_atomic(ctx, insn);
		break;
	}
	default:
	// 	_emit_nop(ctx);
		pr_err("bpf-jit: unknown opcode %02x\n", code);
		return -EINVAL;
	}


	
	if (ctx->phase == TACHYUM_JIT_PHASE_ALIGN && !ctx->aligns[i_block]) {
		ctx->aligns[i_block] = 1;
	}

	/* Align next block */
	if ((ctx->phase != TACHYUM_JIT_PHASE_ALIGN) && \
		(ctx->prog->len > (i_block + 1)) && \
	    (ctx->aligns[i_block + 1] && (ctx->ninsns & (ctx->aligns[i_block + 1] - 1)) \
	)) {
		__emit_alignment_nops(ctx, ctx->aligns[i_block + 1]);
	}

	return ret;
}

#define NR_SAVED_REGISTERS 8


void bpf_jit_build_prologue(struct tachyum_jit_context *ctx, bool is_subprog)
{
	int stack_adjust = 0, bpf_stack_adjust;

	bpf_stack_adjust = round_up(ctx->prog->aux->stack_depth, STACK_ALIGN);

	/* Make space for callee-saved registers. */
	stack_adjust += NR_SAVED_REGISTERS * sizeof(u64);

	/* Make space for BPF stack. */
	stack_adjust += bpf_stack_adjust;

	/* Round up for stack alignment. */
	stack_adjust = round_up(stack_adjust, STACK_ALIGN);

	_emit_add_i_l(ctx, TACHYUM_BPF_REG_SP, TACHYUM_BPF_REG_SP, -stack_adjust);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 1*8, TACHYUM_S1);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 2*8, TACHYUM_S2);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 3*8, TACHYUM_S3);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 4*8, TACHYUM_S4);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 5*8, TACHYUM_S5);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 6*8, TACHYUM_RA);
	_emit_st8(ctx, TACHYUM_BPF_REG_SP, stack_adjust - 7*8, TACHYUM_FP);
	_emit_add_i_l(ctx, TACHYUM_BPF_REG_FP, TACHYUM_BPF_REG_SP, stack_adjust - 8*8);

	ctx->stack_size = stack_adjust;


#if 0
	if (bpf_stack_adjust)
		mark_fp(ctx);

	if (seen_reg(TACHYUM_RA, ctx))
		stack_adjust += 8;
	stack_adjust += 8; /* TACHYUM_FP */
	if (seen_reg(TACHYUM_S1, ctx))
		stack_adjust += 8;
	if (seen_reg(TACHYUM_S2, ctx))
		stack_adjust += 8;
	if (seen_reg(TACHYUM_S3, ctx))
		stack_adjust += 8;
	if (seen_reg(TACHYUM_S4, ctx))
		stack_adjust += 8;
	if (seen_reg(TACHYUM_S5, ctx))
		stack_adjust += 8;
	if (seen_reg(TACHYUM_S6, ctx))
		stack_adjust += 8;
	if (ctx->arena_vm_start)
		stack_adjust += 8;

	stack_adjust = round_up(stack_adjust, STACK_ALIGN);
	stack_adjust += bpf_stack_adjust;

	store_offset = stack_adjust - 8;

	/* emit kcfi type preamble immediately before the  first insn */
	//MAJOX: emit_kcfi(is_subprog ? cfi_bpf_subprog_hash : cfi_bpf_hash, ctx);

	/* nops reserved for auipc+jalr pair */
	for (i = 0; i < TACHYUM_FENTRY_NINSNS; i++)
		emit(rv_nop(), ctx);

	/* First instruction is always setting the tail-call-counter
	 * (TCC) register. This instruction is skipped for tail calls.
	 * Force using a 4-byte (non-compressed) instruction.
	 */
	emit(rv_addi(TACHYUM_REG_TCC, TACHYUM_S14, MAX_TAIL_CALL_CNT), ctx);

	emit_addi(TACHYUM_SP, TACHYUM_SP, -stack_adjust, ctx);

	if (seen_reg(TACHYUM_RA, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_RA, ctx);
		store_offset -= 8;
	}
	emit_sd(TACHYUM_SP, store_offset, TACHYUM_FP, ctx);
	store_offset -= 8;
	if (seen_reg(TACHYUM_S1, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S1, ctx);
		store_offset -= 8;
	}
	if (seen_reg(TACHYUM_S2, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S2, ctx);
		store_offset -= 8;
	}
	if (seen_reg(TACHYUM_S3, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S3, ctx);
		store_offset -= 8;
	}
	if (seen_reg(TACHYUM_S4, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S4, ctx);
		store_offset -= 8;
	}
	if (seen_reg(TACHYUM_S5, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S5, ctx);
		store_offset -= 8;
	}
	if (seen_reg(TACHYUM_S6, ctx)) {
		emit_sd(TACHYUM_SP, store_offset, TACHYUM_S6, ctx);
		store_offset -= 8;
	}
	if (ctx->arena_vm_start) {
		emit_sd(TACHYUM_SP, store_offset, RV_REG_ARENA, ctx);
		store_offset -= 8;
	}

	emit_addi(TACHYUM_FP, TACHYUM_SP, stack_adjust, ctx);

	if (bpf_stack_adjust)
		emit_addi(TACHYUM_S5, TACHYUM_SP, bpf_stack_adjust, ctx);

	/* Program contains calls and tail calls, so TACHYUM_REG_TCC need
	 * to be saved across calls.
	 */
	if (seen_tail_call(ctx) && seen_call(ctx))
		emit_mv(RV_REG_TCC_SAVED, TACHYUM_REG_TCC, ctx);

	ctx->stack_size = stack_adjust;

	if (ctx->arena_vm_start)
		emit_imm(RV_REG_ARENA, ctx->arena_vm_start, ctx);
#endif
}

void bpf_jit_build_epilogue(struct tachyum_jit_context *ctx)
{
	int stack_adjust = ctx->stack_size;

	_emit_ld8(ctx, TACHYUM_S1, stack_adjust - 1*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_S2, stack_adjust - 2*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_S3, stack_adjust - 3*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_S4, stack_adjust - 4*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_S5, stack_adjust - 5*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_RA, stack_adjust - 6*8, TACHYUM_SP);
	_emit_ld8(ctx, TACHYUM_FP, stack_adjust - 7*8, TACHYUM_SP);
	_emit_add_i_l(ctx, TACHYUM_SP, TACHYUM_SP, stack_adjust);
	// return value
	_emit_mov(ctx, TACHYUM_A0, TACHYUM_BPF_REG_0);
	_emit_ret(ctx);
}

bool bpf_jit_supports_kfunc_call(void)
{
	return true;
}

bool bpf_jit_supports_ptr_xchg(void)
{
	return true;
}

bool bpf_jit_supports_arena(void)
{
	/*
	 * Not implemented yet: the arena prologue (RV_REG_ARENA /
	 * arena_vm_start) is still #if 0'd out and the load/store path never
	 * adds the arena base for BPF_PROBE_MEM32, so advertising support would
	 * let the verifier admit arena accesses the JIT mis-codes (#435).
	 */
	return false;
}

bool bpf_jit_supports_percpu_insn(void)
{
	/*
	 * Not implemented yet: there is no handling of insn_is_mov_percpu_addr,
	 * so the per-cpu base is never added. Report unsupported until it is
	 * (#435).
	 */
	return false;
}

bool bpf_jit_inlines_helper_call(s32 imm)
{
	switch (imm) {
	case BPF_FUNC_get_smp_processor_id:
		return true;
	default:
		return false;
	}
}
