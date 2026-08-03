// SPDX-License-Identifier: GPL-2.0-only
/*
 *  Copyright (C) 2017 Zihao Yu
 *  Copyright (C) 2019 Tachyum, Inc
 */

#include <linux/elf.h>
#include <linux/err.h>
#include <linux/errno.h>
#include <linux/moduleloader.h>
#include <linux/vmalloc.h>
#include <asm/pgtable.h>
#include <asm/page.h>
#include <asm/relocs.h>
#include <asm/insn.h>

/* TODO: FIXME: We need to figure out all the relocations that will
 *              be needed by a kernel module and implment them here.
 *              We will also have to update module.h.
 *              For now, I will remove these functions to make progress
 *              then come back to this when we need to support modules.
 */

static inline void patch_insn(u32 *insn_loc, u32 mask, u32 value)
{
	*(insn_loc) = ((*insn_loc) & ~(mask)) | (mask & value);
}

static inline void patch_ximm(u32 *ximm_loc, u32 mask, u32 value)
{
	*(ximm_loc) = ((*ximm_loc) & ~(mask)) | (mask & value);
}

#if 0
static inline s64 tachyum_relocs_delta_pg(Elf64_Addr dst, void *src, const unsigned int bytes_per_jmp)
{
	const unsigned int jumps_per_page = SZ_4K / bytes_per_jmp;

	return -(((u64)dst / bytes_per_jmp / jumps_per_page) -
		((u64)src / bytes_per_jmp / jumps_per_page));
}

static inline u32 tachyum_relocs_abs_addr(Elf64_Addr dst, const unsigned int bytes_per_jmp)
{
	const unsigned int jumps_per_page = SZ_4K / bytes_per_jmp;

	return ((u64)dst / bytes_per_jmp) % jumps_per_page;
}
#endif

static int apply_r_tachyum_64_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* No relocation needed */
	*(u64 *)location = v;
	return 0;
}

static int apply_r_tachyum_add8_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u8 *)location += (u8)v;
	return 0;
}

static int apply_r_tachyum_add16_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u16 *)location += (u16)v;
	return 0;
}

static int apply_r_tachyum_add32_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u32 *)location += (u32)v;
	return 0;
}

static int apply_r_tachyum_add64_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u64 *)location += (u64)v;
	return 0;
}

static int apply_r_tachyum_sub8_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u8 *)location -= (u8)v;
	return 0;
}

static int apply_r_tachyum_sub16_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u16 *)location -= (u16)v;
	return 0;
}

static int apply_r_tachyum_sub32_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u32 *)location -= (u32)v;
	return 0;
}

static int apply_r_tachyum_sub64_rela(struct module *me, void *location, Elf64_Addr v)
{
	*(u64 *)location -= (u64)v;
	return 0;
}

static int apply_r_tachyum_32_pcrel_rela(struct module *me, void *location, Elf64_Addr v)
{
	/*
	 * 32-bit PC-relative data word: store S + A - P.  The tachyum toolchain
	 * emits .eh_frame (DWARF CFI) unconditionally, whose FDE pointers use
	 * this relocation; without a handler every module carrying .eh_frame
	 * fails to load ("Unknown relocation type 20").  The referenced symbol
	 * lives in the same module as the field, so the delta fits s32.
	 */
	s64 delta = (s64)v - (s64)(uintptr_t)location;

	if (delta != (s64)(s32)delta) {
		pr_err("%s: R_TACHYUM_32_PCREL relocation overflow\n", me->name);
		return -ENOEXEC;
	}
	*(u32 *)location = (u32)delta;
	return 0;
}

static int apply_r_tachyum_h36_pc_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* h36 occupies 36 bits in insn[17:0] and ximm[17:0] */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_H36_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_H36_BIT_RANGE);
	s64 delta = (s64)v - ((s64)location + TACHYUM_INSN_SIZE);
	/* out of range */
	if (delta < limit_lo || delta > limit_hi)
		return -ENOEXEC;
	patch_insn(location + TACHYUM_INSN_SIZE, RELOC_H36_INSN_ADDR_MASK, RELOC_H36_INSN_ADDR(delta));
	patch_ximm(location, RELOC_H36_XIMM_ADDR_MASK, RELOC_H36_XIMM_ADDR(delta));
	return 0;
}

static int apply_r_tachyum_h36_pc2_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* h36 occupies 36 bits in insn[17:1] and ximm[17:0] */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_H36_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_H36_BIT_RANGE);
	s64 delta = (s64)v - ((s64)location + TACHYUM_INSN_SIZE);
	/* out of range */
	if (delta < limit_lo || delta > limit_hi)
		return -ENOEXEC;
	patch_insn(location + TACHYUM_INSN_SIZE, RELOC_H36_2_INSN_ADDR_MASK, RELOC_H36_2_INSN_ADDR(delta));
	patch_ximm(location, RELOC_H36_XIMM_ADDR_MASK, RELOC_H36_XIMM_ADDR(delta));
	return 0;
}

static int apply_r_tachyum_h36_pc4_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* h36 occupies 36 bits in insn[17:2] and ximm[17:0] */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_H36_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_H36_BIT_RANGE);
	s64 delta = (s64)v - ((s64)location + TACHYUM_INSN_SIZE);
	/* out of range */
	if (delta < limit_lo || delta > limit_hi)
		return -ENOEXEC;
	patch_insn(location + TACHYUM_INSN_SIZE, RELOC_H36_4_INSN_ADDR_MASK, RELOC_H36_4_INSN_ADDR(delta));
	patch_ximm(location, RELOC_H36_XIMM_ADDR_MASK, RELOC_H36_XIMM_ADDR(delta));
	return 0;
}

static int apply_r_tachyum_jump_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* insn[26:9] signed pc_rel page, insn[8:0] abs addr of 8B in 4K page */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_JMP_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_JMP_BIT_RANGE);
	const u32 mask = RELOC_JMP_ABS_MASK | RELOC_JMP_PAGE_MASK;
	s64 delta_pg = tachyum_relocs_delta_pg((uintptr_t)v, (uintptr_t)location, RELOC_JMP_B_ALIGN);
	u32 abs_addr = tachyum_relocs_abs_addr((uintptr_t)v, RELOC_JMP_B_ALIGN);
	u64 plt_addr;

	/* in insn range */
	if (delta_pg >= limit_lo && delta_pg <= limit_hi)
		patch_insn(location, mask, RELOC_JMP_ABS(abs_addr) | RELOC_JMP_PAGE(delta_pg));
	else {
		/* in plt range */
		plt_addr = module_emit_plt_entry(me, location, v);
		if (!plt_addr)
			return -ENOEXEC;
		delta_pg = tachyum_relocs_delta_pg((uintptr_t)plt_addr, (uintptr_t)location, RELOC_JMP_B_ALIGN);
		abs_addr = tachyum_relocs_abs_addr((uintptr_t)plt_addr, RELOC_JMP_B_ALIGN);
		patch_insn(location, mask, RELOC_JMP_ABS(abs_addr) | RELOC_JMP_PAGE(delta_pg));
	}

	return 0;
}

static int apply_r_tachyum_jsr_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* insn[24:8] signed pc_rel page, insn[7:0] abs addr of 16B in 4K page */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_JSR_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_JSR_BIT_RANGE);
	const u32 mask = RELOC_JSR_ABS_MASK | RELOC_JSR_PAGE_MASK;
	s64 delta_pg = tachyum_relocs_delta_pg((uintptr_t)v, (uintptr_t)location, RELOC_JSR_B_ALIGN);
	u32 abs_addr = tachyum_relocs_abs_addr((uintptr_t)v, RELOC_JSR_B_ALIGN);
	u64 plt_addr;

	/* in insn range */
	if (delta_pg >= limit_lo && delta_pg <= limit_hi)
		patch_insn(location, mask, RELOC_JSR_ABS(abs_addr) | RELOC_JSR_PAGE(delta_pg));
	else {
		/* in plt range */
		plt_addr = module_emit_plt_entry(me, location, v);
		if (!plt_addr)
			return -ENOEXEC;
		delta_pg = tachyum_relocs_delta_pg((uintptr_t)plt_addr, (uintptr_t)location, RELOC_JSR_B_ALIGN);
		abs_addr = tachyum_relocs_abs_addr((uintptr_t)plt_addr, RELOC_JSR_B_ALIGN);
		patch_insn(location, mask, RELOC_JSR_ABS(abs_addr) | RELOC_JSR_PAGE(delta_pg));
	}

	return 0;
}

static int apply_r_tachyum_cbranch_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* insn[21:19] signed pc_rel page, insn[18:18][7:0] abs addr of 8B in 4K page */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_CBR_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_CBR_BIT_RANGE);
	const u32 mask = RELOC_CBR_ABS_MASK | RELOC_CBR_PAGE_MASK;
	const s64 delta_pg = tachyum_relocs_delta_pg((uintptr_t)v, (uintptr_t)location, RELOC_CBR_B_ALIGN);
	const u32 abs_addr = tachyum_relocs_abs_addr((uintptr_t)v, RELOC_CBR_B_ALIGN);
	/* out of range */
	if (delta_pg < limit_lo || delta_pg > limit_hi)
		return -ENOEXEC;
	patch_insn(location, mask, RELOC_CBR_ABS(abs_addr) | RELOC_CBR_PAGE(delta_pg));
	return 0;
}

static int apply_r_tachyum_cbranchx_rela(struct module *me, void *location, Elf64_Addr v)
{
	/* insn[21:19] signed pc_rel page, insn[18:18][7:0] abs addr of 8B in 4K page */
	const s64 limit_lo = RELOC_LIM_LO(RELOC_CBRX_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_CBRX_BIT_RANGE);
	const u32 mask = RELOC_CBRX_INSN_ABS_MASK | RELOC_CBRX_INSN_PAGE_MASK;
	const s64 delta_pg = tachyum_relocs_delta_pg((uintptr_t)v, (uintptr_t)location + TACHYUM_INSN_SIZE, RELOC_CBRX_B_ALIGN);
	const u32 abs_addr = tachyum_relocs_abs_addr((uintptr_t)v, RELOC_CBRX_B_ALIGN);
	/* out of range */
	if (delta_pg < limit_lo || delta_pg > limit_hi)
		return -ENOEXEC;
	patch_insn(location + TACHYUM_INSN_SIZE, mask, RELOC_CBRX_INSN_ABS(abs_addr) | RELOC_CBRX_INSN_PAGE(delta_pg));
	patch_ximm(location, RELOC_CBRX_XIMM_PAGE_MASK, RELOC_CBRX_XIMM_PAGE(delta_pg));
	return 0;
}

static int (*reloc_handlers_rela[]) (struct module *me, void *location,
				Elf_Addr v) = {
	[R_TACHYUM_64] = apply_r_tachyum_64_rela,
	[R_TACHYUM_HI36_PCREL] = apply_r_tachyum_h36_pc_rela,
	[R_TACHYUM_HI36_PCREL2] = apply_r_tachyum_h36_pc2_rela,
	[R_TACHYUM_HI36_PCREL4] = apply_r_tachyum_h36_pc4_rela,
	[R_TACHYUM_JUMP] = apply_r_tachyum_jump_rela,
	[R_TACHYUM_JSR] = apply_r_tachyum_jsr_rela,
	[R_TACHYUM_CBRANCH] = apply_r_tachyum_cbranch_rela,
	[R_TACHYUM_CBRANCH_X] = apply_r_tachyum_cbranchx_rela,
	[R_TACHYUM_ADD8] = apply_r_tachyum_add8_rela,
	[R_TACHYUM_ADD16] = apply_r_tachyum_add16_rela,
	[R_TACHYUM_ADD32] = apply_r_tachyum_add32_rela,
	[R_TACHYUM_ADD64] = apply_r_tachyum_add64_rela,
	[R_TACHYUM_SUB8] = apply_r_tachyum_sub8_rela,
	[R_TACHYUM_SUB16] = apply_r_tachyum_sub16_rela,
	[R_TACHYUM_SUB32] = apply_r_tachyum_sub32_rela,
	[R_TACHYUM_SUB64] = apply_r_tachyum_sub64_rela,
	[R_TACHYUM_32_PCREL] = apply_r_tachyum_32_pcrel_rela,
};

/* FIXME: Simplistic relocation */
int apply_relocate_add(Elf_Shdr *sechdrs, const char *strtab,
		       unsigned int symindex, unsigned int relsec,
		       struct module *me)
{
	Elf64_Rela *rel = (void *) sechdrs[relsec].sh_addr;
	int (*handler)(struct module *me, void *location, Elf64_Addr v);
	Elf64_Sym *sym;
	void *location;
	unsigned int i, type;
	Elf64_Addr v;
	int res;

	pr_debug("Applying relocate section %u to %u\n", relsec,
	       sechdrs[relsec].sh_info);

	for (i = 0; i < sechdrs[relsec].sh_size / sizeof(*rel); i++) {

		/* This is where to make the change */
		location = (void *)sechdrs[sechdrs[relsec].sh_info].sh_addr
			+ rel[i].r_offset;
		/* This is the symbol it is referring to */
		sym = (Elf64_Sym *)sechdrs[symindex].sh_addr
			+ ELF_TACHYUM_R_SYM(rel[i].r_info);
		if (IS_ERR_VALUE(sym->st_value)) {
			/* Ignore unresolved weak symbol */
			if (ELF_ST_BIND(sym->st_info) == STB_WEAK)
				continue;
			pr_warn("%s: Unknown symbol %s\n",
				   me->name, strtab + sym->st_name);
			return -ENOENT;
		}

		type = ELF_TACHYUM_R_TYPE(rel[i].r_info);

		if (type < ARRAY_SIZE(reloc_handlers_rela))
			handler = reloc_handlers_rela[type];
		else
			handler = NULL;

		if (!handler) {
			pr_err("%s: Unknown relocation type %u\n",
				me->name, type);
			return -EINVAL;
		}

		v = sym->st_value + rel[i].r_addend;

		res = handler(me, location, v);
		if (res)
			return res;
	}

	return 0;
}
