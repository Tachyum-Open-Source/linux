// SPDX-License-Identifier: GPL-2.0+

#include <linux/bitops.h>
#include <linux/kernel.h>
#include <linux/kprobes.h>
#include <asm/relocs.h>
#include <asm/insn.h>

#include "decode-insn.h"
#include "simulate-insn.h"

#define ENC_GET_RD(insn) (((insn) >> 18) & 0x1f)
#define ENC_GET_RA(insn) (((insn) >> 13) & 0x1f)
#define ENC_GET_RB(insn) (((insn) >> 8) & 0x1f)

static inline bool tachyum_insn_reg_get_val(struct pt_regs *regs, u32 index,
				       unsigned long *ptr)
{
	*ptr = regs->regs[index];
	return true;
}

static inline bool tachyum_insn_reg_set_val(struct pt_regs *regs, u32 index,
				       unsigned long val)
{
	regs->regs[index] = val;

	return true;
}

static u64 tachyum_target_pcrel_page(uintptr_t src, const unsigned int bytes_per_jmp, s64 page_imm)
{
	const unsigned int jumps_per_page = SZ_4K / bytes_per_jmp;

	return (src / bytes_per_jmp / jumps_per_page - (page_imm)) * bytes_per_jmp * jumps_per_page;
}

static inline u32 tachyum_target_in_page_abs(const unsigned int bytes_per_jmp, u64 inpage_imm)
{
	return inpage_imm * bytes_per_jmp;
}

bool __kprobes tachyum_simulate_jsr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	u64 in_page_addr, page_addr;

	/* WIDTH-1: the page field is WIDTH bits, so its sign bit sits at bit WIDTH-1 */
	page_addr = tachyum_target_pcrel_page(addr, RELOC_JSR_B_ALIGN, TO_SIGNED(FIELD_GET(RELOC_JSR_PAGE_MASK, opcode.lo_code), RELOC_JSR_PAGE_WIDTH - 1));
	in_page_addr = tachyum_target_in_page_abs(RELOC_JSR_B_ALIGN, FIELD_GET(RELOC_JSR_ABS_MASK, opcode.lo_code));

	/* JSR return address */
	tachyum_insn_reg_set_val(regs, TACHYUM_RA, (addr + RELOC_JSR_B_ALIGN) & (~(RELOC_JSR_B_ALIGN-1)));
	instruction_pointer_set(regs, page_addr + in_page_addr);

	return 1;
}

bool __kprobes tachyum_simulate_jmp(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	u64 in_page_addr, page_addr;

	/* WIDTH-1: the page field is WIDTH bits, so its sign bit sits at bit WIDTH-1 */
	page_addr = tachyum_target_pcrel_page(addr, RELOC_JMP_B_ALIGN, TO_SIGNED(FIELD_GET(RELOC_JMP_PAGE_MASK, opcode.lo_code), RELOC_JMP_PAGE_WIDTH - 1));
	in_page_addr = tachyum_target_in_page_abs(RELOC_JMP_B_ALIGN, FIELD_GET(RELOC_JMP_ABS_MASK, opcode.lo_code));
	instruction_pointer_set(regs, page_addr + in_page_addr);

	return 1;
}

// 8B, 4B load/store
#define ENCMOPC_OFS_17_2_WIDTH (15)
#define ENCMOPC_OFS_17_2_MASK GENMASK(16, 2)
#define ENCMOPC_S_18_17_WIDTH (1)
#define ENCMOPC_S_18_17_MASK GENMASK(17, 17)
#define ENCXOPC_OFS_18_2_WIDTH (16)
#define ENCXOPC_OFS_18_2_MASK GENMASK(17, 2)
#define ENCXOPC_OFSX_17_0_WIDTH (17)
#define ENCXOPC_OFSX_17_0_MASK GENMASK(16, 0)
#define ENCXOPC_SX_18_17_WIDTH (1)
#define ENCXOPC_SX_18_17_MASK GENMASK(17, 17)

// 2B load/store 
#define ENCMOPC_OFS_17_1_WIDTH (16)
#define ENCMOPC_OFS_17_1_MASK GENMASK(16, 1)
#define ENCMOPC_S_18_17_WIDTH (1)
#define ENCMOPC_S_18_17_MASK GENMASK(17, 17)
#define ENCXOPC_OFS_18_1_WIDTH (17)
#define ENCXOPC_OFS_18_1_MASK GENMASK(17, 1)
#define ENCXOPC_OFSX_17_0_WIDTH (17)
#define ENCXOPC_OFSX_17_0_MASK GENMASK(16, 0)
#define ENCXOPC_SX_18_17_WIDTH (1)
#define ENCXOPC_SX_18_17_MASK GENMASK(17, 17)

// 1B load/store
#define ENCMOPC_OFS_17_0_WIDTH (17)
#define ENCMOPC_OFS_17_0_MASK GENMASK(16, 0)
#define ENCMOPC_S_18_17_WIDTH (1)
#define ENCMOPC_S_18_17_MASK GENMASK(17, 17)
#define ENCXOPC_OFS_18_0_WIDTH (18)
#define ENCXOPC_OFS_18_0_MASK GENMASK(17, 0)
#define ENCXOPC_OFSX_17_0_WIDTH (17)
#define ENCXOPC_OFSX_17_0_MASK GENMASK(16, 0)
#define ENCXOPC_SX_18_17_WIDTH (1)
#define ENCXOPC_SX_18_17_MASK GENMASK(17, 17)

bool __kprobes tachyum_simulate_ld64(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_2_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_2_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_2_WIDTH) << 2;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_2_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) << 2;
	}
	regs->regs[regno_d] = *((u64*)(addr + 4 + imm));
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_ld32(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_2_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_2_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_2_WIDTH) << 2;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_2_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) << 2;
	}
	regs->regs[regno_d] = *((u32*)(addr + 4 + imm));
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_ld16(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_1_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_1_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_1_WIDTH) << 1;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_1_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_1_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_1_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_1_WIDTH)) << 1;
	}
	regs->regs[regno_d] = *((u16*)(addr + 4 + imm));
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_ld8(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_0_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_0_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_0_WIDTH);
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_0_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_0_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_0_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_0_WIDTH));
	}
	regs->regs[regno_d] = *((u8*)(addr + 4 + imm));
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_st64(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_2_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_2_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_2_WIDTH) << 2;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_2_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) << 2;
	}
	*((u64*)(addr + 4 + imm)) = regs->regs[regno_d];
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_st32(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_2_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_2_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_2_WIDTH) << 2;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_2_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_2_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_2_WIDTH)) << 2;
	}
	*((u32*)(addr + 4 + imm)) = regs->regs[regno_d];
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_st16(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_1_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_1_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_1_WIDTH) << 1;
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_1_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_1_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_1_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_1_WIDTH)) << 1;
	}
	*((u16*)(addr + 4 + imm)) = regs->regs[regno_d];
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

bool __kprobes tachyum_simulate_st8(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)
{
	const u64 skip = opcode.hi_code ? 8 : 4;
	const u64 regno_d = opcode.hi_code ? ENC_GET_RD(opcode.hi_code) : ENC_GET_RD(opcode.lo_code);
	s64 imm;

	if (opcode.hi_code == 0) {
		imm = (FIELD_GET(ENCMOPC_S_18_17_MASK, opcode.lo_code) << ENCMOPC_OFS_17_0_WIDTH) | 
		      (FIELD_GET(ENCMOPC_OFS_17_0_MASK, opcode.lo_code));
		imm = TO_SIGNED(imm, ENCMOPC_OFS_17_0_WIDTH);
	} else {
		imm = (FIELD_GET(ENCXOPC_SX_18_17_MASK, opcode.lo_code) << (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_0_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFSX_17_0_MASK, opcode.lo_code) << (ENCXOPC_OFS_18_0_WIDTH)) |
		      (FIELD_GET(ENCXOPC_OFS_18_0_MASK, opcode.hi_code));
		imm = TO_SIGNED(imm, (ENCXOPC_OFSX_17_0_WIDTH + ENCXOPC_OFS_18_0_WIDTH));
	}
	*((u8*)(addr + 4 + imm)) = regs->regs[regno_d];
	instruction_pointer_set(regs, instruction_pointer(regs) + skip);

	return 0;
}

#define GET_ENCMOPC_PGREL_IMM(insn)	TO_SIGNED(((FIELD_GET(ENCMOPC_S_22_21_MASK, insn) << ENCMOPC_PGREL1_21_19_WIDTH) | FIELD_GET(ENCMOPC_PGREL1_21_19_MASK, insn)), ENCMOPC_PGREL1_21_19_WIDTH)
#define GET_ENCMOPC_ABS_IMM(insn)		((FIELD_GET(ENCMOPC_ABS2_19_18_MASK, insn) << ENCMOPC_ABS1_8_0_WIDTH) | FIELD_GET(ENCMOPC_ABS1_8_0_MASK, insn))

#define GET_INSX_PGREL_IMM(insn, insx)	TO_SIGNED(( \
						(FIELD_GET(ENCXOPC_S_22_21_MASK, insn) << (ENCXOPC_XPGREL2_9_0_WIDTH + ENCXOPC_PGREL1_21_19_WIDTH)) | \
						(FIELD_GET(ENCXOPC_XPGREL2_9_0_MASK, insx) << (ENCXOPC_PGREL1_21_19_WIDTH)) | \
						FIELD_GET(ENCXOPC_PGREL1_21_19_MASK, insn)), (ENCXOPC_XPGREL2_9_0_WIDTH + ENCXOPC_PGREL1_21_19_WIDTH))
#define GET_INSX_ABS_IMM(insn)		((FIELD_GET(ENCMOPC_ABS2_19_18_MASK, insn) << ENCMOPC_ABS1_8_0_WIDTH) | FIELD_GET(ENCMOPC_ABS1_8_0_MASK, insn))

#define GET_INSN_UIMM(insn)		((FIELD_GET(ENCMOPC_IMM_25_24_MASK, insn) << (ENCMOPC_IMM_24_22_WIDTH + ENCMOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCMOPC_IMM_24_22_MASK, insn) << (ENCMOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCMOPC_IMM_13_8_MASK, insn)))

#define GET_INSX_UIMM(insn, insx)	((FIELD_GET(ENCXOPC_IMM_25_24_MASK, insn) << (ENCXOPC_XIMM_23_9_WIDTH + ENCXOPC_IMM_24_22_WIDTH + ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_XIMM_23_9_MASK, insx) << (ENCXOPC_IMM_24_22_WIDTH + ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_IMM_24_22_MASK, insn) << (ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_IMM_13_8_MASK, insn)))

#define GET_INSN_SIMM(insn)		TO_SIGNED((FIELD_GET(ENCMOPC_IMM_25_24_MASK, insn) << (ENCMOPC_IMM_24_22_WIDTH + ENCMOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCMOPC_IMM_24_22_MASK, insn) << (ENCMOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCMOPC_IMM_13_8_MASK, insn)), (ENCMOPC_IMM_24_22_WIDTH + ENCMOPC_IMM_13_8_WIDTH))

#define GET_INSX_SIMM(insn, insx)	TO_SIGNED((FIELD_GET(ENCXOPC_IMM_25_24_MASK, insn) << (ENCXOPC_XIMM_23_9_WIDTH + ENCXOPC_IMM_24_22_WIDTH + ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_XIMM_23_9_MASK, insx) << (ENCXOPC_IMM_24_22_WIDTH + ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_IMM_24_22_MASK, insn) << (ENCXOPC_IMM_13_8_WIDTH)) | \
                                         (FIELD_GET(ENCXOPC_IMM_13_8_MASK, insn)), (ENCXOPC_XIMM_23_9_WIDTH + ENCXOPC_IMM_24_22_WIDTH + ENCXOPC_IMM_13_8_WIDTH))

#define CBR_TMPL(t_name, t_operator, t_int, t_intw, t_us_imm)										\
bool __kprobes tachyum_simulate_##t_name##_rr(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)				\
{																	\
	const u64 skip = opcode.hi_code ? 8 : 4;											\
	const u64 regno_a = opcode.hi_code ? ENC_GET_RA(opcode.hi_code) : ENC_GET_RA(opcode.lo_code);					\
	const u64 regno_b = opcode.hi_code ? ENC_GET_RB(opcode.hi_code) : ENC_GET_RB(opcode.lo_code);					\
	const t_int val_a = (t_int)regs->regs[regno_a];											\
	const t_int val_b = (t_int)regs->regs[regno_b];											\
	s64 in_page_addr, page_addr;													\
																	\
	if (opcode.hi_code == 0) {													\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_ENCMOPC_PGREL_IMM(opcode.lo_code));			\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_ENCMOPC_ABS_IMM(opcode.lo_code));			\
	} else {															\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_INSX_PGREL_IMM(opcode.hi_code, opcode.lo_code));	\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_INSX_ABS_IMM(opcode.hi_code));			\
	}																\
	instruction_pointer_set(regs, ((val_a) t_operator (val_b)) ? page_addr + in_page_addr : addr + skip);				\
																	\
	return 0;															\
}																	\
																	\
bool __kprobes tachyum_simulate_##t_name##_ww(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)				\
{																	\
	const u64 skip = opcode.hi_code ? 8 : 4;											\
	const u64 regno_a = opcode.hi_code ? ENC_GET_RA(opcode.hi_code) : ENC_GET_RA(opcode.lo_code);					\
	const u64 regno_b = opcode.hi_code ? ENC_GET_RB(opcode.hi_code) : ENC_GET_RB(opcode.lo_code);					\
	const t_intw val_a = (t_intw)(regs->regs[regno_a] & 0xFFFFFFFF);								\
	const t_intw val_b = (t_intw)(regs->regs[regno_b] & 0xFFFFFFFF);								\
	s64 in_page_addr, page_addr;													\
																	\
	if (opcode.hi_code == 0) {													\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_ENCMOPC_PGREL_IMM(opcode.lo_code));			\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_ENCMOPC_ABS_IMM(opcode.lo_code));			\
	} else {															\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_INSX_PGREL_IMM(opcode.hi_code, opcode.lo_code));	\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_INSX_ABS_IMM(opcode.hi_code));			\
	}																\
	instruction_pointer_set(regs, ((val_a) t_operator (val_b)) ? page_addr + in_page_addr : addr + skip);				\
																	\
	return 0;															\
}																	\
																	\
bool __kprobes tachyum_simulate_##t_name##_ri(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)				\
{																	\
	const u64 skip = opcode.hi_code ? 8 : 4;											\
	const u64 regno_a = opcode.hi_code ? ENC_GET_RA(opcode.hi_code) : ENC_GET_RA(opcode.lo_code);					\
	const t_int val_a = (t_int)regs->regs[regno_a];											\
	s64 in_page_addr, page_addr;													\
	t_int imm;															\
																	\
	if (opcode.hi_code == 0) {													\
		imm = (t_int)(GET_INSN_##t_us_imm(opcode.lo_code));									\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_ENCMOPC_PGREL_IMM(opcode.lo_code));			\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_ENCMOPC_ABS_IMM(opcode.lo_code));			\
	} else {															\
		imm = (t_int)(GET_INSX_##t_us_imm(opcode.hi_code, opcode.lo_code));							\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_INSX_PGREL_IMM(opcode.hi_code, opcode.lo_code));	\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_INSX_ABS_IMM(opcode.hi_code));			\
	}																\
	instruction_pointer_set(regs, ((val_a) t_operator (imm)) ? page_addr + in_page_addr : addr + skip);				\
																	\
	return 0;															\
}																	\
																	\
bool __kprobes tachyum_simulate_##t_name##_wi(probe_opcode_t opcode, unsigned long addr, struct pt_regs *regs)				\
{																	\
	const u64 skip = opcode.hi_code ? 8 : 4;											\
	const u64 regno_a = opcode.hi_code ? ENC_GET_RA(opcode.hi_code) : ENC_GET_RA(opcode.lo_code);					\
	const t_intw val_a = (t_intw)(regs->regs[regno_a] & 0xFFFFFFFF);								\
	s64 in_page_addr, page_addr;													\
	t_intw imm;															\
																	\
	if (opcode.hi_code == 0) {													\
		imm = GET_INSN_##t_us_imm(opcode.lo_code);										\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_ENCMOPC_PGREL_IMM(opcode.lo_code));			\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_ENCMOPC_ABS_IMM(opcode.lo_code));			\
	} else {															\
		imm = GET_INSX_##t_us_imm(opcode.hi_code, opcode.lo_code);								\
		page_addr = tachyum_target_pcrel_page(addr, RELOC_CBRX_B_ALIGN, GET_INSX_PGREL_IMM(opcode.hi_code, opcode.lo_code));	\
		in_page_addr = tachyum_target_in_page_abs(RELOC_CBRX_B_ALIGN, GET_INSX_ABS_IMM(opcode.hi_code));			\
	}																\
	instruction_pointer_set(regs, ((val_a) t_operator (imm)) ? page_addr + in_page_addr : addr + skip);				\
																	\
	return 0;															\
}

CBR_TMPL(beq, ==, u64, u32, UIMM)
CBR_TMPL(bne, !=, u64, u32, UIMM)
CBR_TMPL(blt, <, s64, s32, SIMM)
CBR_TMPL(bge, >=, s64, s32, SIMM)
CBR_TMPL(blo, <, u64, u32, UIMM)
CBR_TMPL(bhs, >=, u64, u32, UIMM)
