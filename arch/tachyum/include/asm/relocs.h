/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2020 Tachyum, Inc */

#ifndef _ASM_TACHYUM_RELOCS_H

#include <linux/bitfield.h>
#include <linux/bits.h>
#include <linux/sizes.h>

#define RELOC_LIM_LO(bit_sz) (-(1L << ((bit_sz) - 1)))
#define RELOC_LIM_HI(bit_sz) ((1L << ((bit_sz) - 1)) - 1)

/*
 * Conditional branch
 * insn[18:18] <= abs[8:8], insn[7:0] <= abs[7:0], insn[21:19] <= page[2:0]
 */
#define RELOC_CBR_ABS_LO_MASK GENMASK(7, 0)
#define RELOC_CBR_ABS_LO_WIDTH (8)
#define RELOC_CBR_ABS_HI_MASK GENMASK(18, 18)
#define RELOC_CBR_ABS(abs) (FIELD_PREP(RELOC_CBR_ABS_LO_MASK, (abs)) | \
			FIELD_PREP(RELOC_CBR_ABS_HI_MASK, (abs) >> RELOC_CBR_ABS_LO_WIDTH))
#define RELOC_CBR_ABS_MASK (RELOC_CBR_ABS_LO_MASK | RELOC_CBR_ABS_HI_MASK)

#define RELOC_CBR_PAGE(pg) FIELD_PREP(RELOC_CBR_PAGE_MASK, (pg))
#define RELOC_CBR_PAGE_MASK GENMASK(21, 19)
#define RELOC_CBR_PAGE_WIDTH (3)

#define RELOC_CBR_BIT_RANGE RELOC_CBR_PAGE_WIDTH
#define RELOC_CBR_B_ALIGN (8)

/*
 * Conditional branch extended
 * insn[21:21] <= page[11:11], insn[20:19] <= page[1:0], insn[18:18] <= abs[8:8], insn[7:0] <= abs[7:0]
 * ximm[8:0] <= page[10:2]
 */
#define RELOC_CBRX_INSN_ABS_MASK RELOC_CBR_ABS_MASK
#define RELOC_CBRX_INSN_ABS(abs) RELOC_CBR_ABS(abs)

#define RELOC_CBRX_INSN_PAGE_HI_MASK GENMASK(21, 21)
#define RELOC_CBRX_INSN_PAGE_LO_MASK GENMASK(20, 19)
#define RELOC_CBRX_INSN_PAGE_LO_WIDTH (2)
#define RELOC_CBRX_INSN_PAGE(pg) (FIELD_PREP(RELOC_CBRX_INSN_PAGE_LO_MASK, (pg)) | \
				FIELD_PREP(RELOC_CBRX_INSN_PAGE_HI_MASK, (pg) >> RELOC_CBRX_INSN_PAGE_LO_WIDTH))
#define RELOC_CBRX_INSN_PAGE_MASK (RELOC_CBRX_INSN_PAGE_HI_MASK | RELOC_CBRX_INSN_PAGE_LO_MASK)
#define RELOC_CBRX_INSN_PAGE_WIDTH (3)

#define RELOC_CBRX_XIMM_PAGE(pg) FIELD_PREP(RELOC_CBRX_XIMM_PAGE_MASK, (pg) >> RELOC_CBRX_INSN_PAGE_WIDTH)
#define RELOC_CBRX_XIMM_PAGE_MASK GENMASK(8, 0)
#define RELOC_CBRX_XIMM_PAGE_WIDTH (9)

#define RELOC_CBRX_BIT_RANGE (RELOC_CBRX_INSN_PAGE_WIDTH + RELOC_CBRX_XIMM_PAGE_WIDTH)
#define RELOC_CBRX_B_ALIGN (8)

/*
 * jmp
 * insn[26:9] <= page[17:0], insn[8:0] <= abs[8:0]
 */
#define RELOC_JMP_ABS(abs) FIELD_PREP(RELOC_JMP_ABS_MASK, (abs))
#define RELOC_JMP_ABS_MASK GENMASK(8, 0)

#define RELOC_JMP_PAGE(pg) FIELD_PREP(RELOC_JMP_PAGE_MASK, (pg))
#define RELOC_JMP_PAGE_MASK GENMASK(25, 9)
#define RELOC_JMP_PAGE_WIDTH (17)

#define RELOC_JMP_BIT_RANGE RELOC_JMP_PAGE_WIDTH
#define RELOC_JMP_B_ALIGN (8)

/*
 * jsr
 * insn[24:8] <= page[16:0], insn[7:0] <= abs[7:0]
 */
#define RELOC_JSR_ABS(abs) FIELD_PREP(RELOC_JSR_ABS_MASK, (abs))
#define RELOC_JSR_ABS_MASK GENMASK(7, 0)

#define RELOC_JSR_PAGE(pg) FIELD_PREP(RELOC_JSR_PAGE_MASK, (pg))
#define RELOC_JSR_PAGE_MASK GENMASK(24, 8)
/* insn[24:8] is a 17-bit signed page displacement (page[16:0]); see mask above */
#define RELOC_JSR_PAGE_WIDTH (17)

#define RELOC_JSR_BIT_RANGE RELOC_JSR_PAGE_WIDTH
#define RELOC_JSR_B_ALIGN (16)

/*
 * h36 load
 * insn[17:0] <= addr[17:0], ximm[17:0] <= addr[36:18]
 */
#define RELOC_H36_2_INSN_ADDR_MASK GENMASK(17, 1)
#define RELOC_H36_2_INSN_ADDR(delta) FIELD_PREP(RELOC_H36_INSN_ADDR_MASK, (delta))

#define RELOC_H36_4_INSN_ADDR_MASK GENMASK(17, 2)
#define RELOC_H36_4_INSN_ADDR(delta) FIELD_PREP(RELOC_H36_INSN_ADDR_MASK, (delta))

#define RELOC_H36_INSN_ADDR_WIDTH (18)
#define RELOC_H36_INSN_ADDR_MASK GENMASK(17, 0)
#define RELOC_H36_INSN_ADDR(delta) FIELD_PREP(RELOC_H36_INSN_ADDR_MASK, (delta))

#define RELOC_H36_XIMM_ADDR_WIDTH (18)
#define RELOC_H36_XIMM_ADDR_MASK GENMASK(17, 0)
#define RELOC_H36_XIMM_ADDR(delta) FIELD_PREP(RELOC_H36_INSN_ADDR_MASK, (delta) >> RELOC_H36_INSN_ADDR_WIDTH)

#define RELOC_H36_BIT_RANGE (RELOC_H36_INSN_ADDR_WIDTH + RELOC_H36_XIMM_ADDR_WIDTH)

static inline s64 tachyum_relocs_delta_pg(uintptr_t dst, uintptr_t src, const unsigned int bytes_per_jmp)
{
	const unsigned int jumps_per_page = SZ_4K / bytes_per_jmp;

	return -((dst / bytes_per_jmp / jumps_per_page) -
		(src / bytes_per_jmp / jumps_per_page));
}

static inline u32 tachyum_relocs_abs_addr(uintptr_t dst, const unsigned int bytes_per_jmp)
{
	const unsigned int jumps_per_page = SZ_4K / bytes_per_jmp;

	return (dst / bytes_per_jmp) % jumps_per_page;
}

#endif /* _ASM_TACHYUM_RELOCS_H */
