// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2014-2017 Linaro Ltd. <ard.biesheuvel@linaro.org>
 * Copyright (C) 2018 Andes Technology Corporation <zong@andestech.com>
 */

#include <linux/elf.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <asm/module.h>
#include <asm/relocs.h>
#include <linux/bitfield.h>
#include <linux/bits.h>
#include <linux/moduleloader.h>
#include <asm/asm.h>

/* insn fields */
#define OPC_FIELD_RD GENMASK(22, 18)
#define OPC_FIELD_RA GENMASK(17, 13)

/* insn opcode */
#define OPC_INSN_XIMM 0x08000000
#define OPC_INSN_LA 0x39800000
#define OPC_INSN_JMPR 0x48900000
#define OPC_INSN_NOP 0x00000001

static void module_emit_plt_record(struct plt_entry *record, u64 val)
{
	/* uses scratch register R10 */
	record->ximm_la = OPC_INSN_XIMM | RELOC_H36_XIMM_ADDR(val);
	record->insn_la = OPC_INSN_LA | RELOC_H36_INSN_ADDR(val) | FIELD_PREP(OPC_FIELD_RD, TACHYUM_T0);
	record->insn_jmpr = OPC_INSN_JMPR | FIELD_PREP(OPC_FIELD_RA, TACHYUM_T0);
	record->insn_nop = OPC_INSN_NOP;
}

/* Compare address with value encoded by insn / ximm */
static int cmp_addr_with_h36(const u64 addr, const u32 insn, const u32 ximm)
{
	/* lower bits are in 'insn' */
	return (RELOC_H36_INSN_ADDR(addr) == (insn & RELOC_H36_INSN_ADDR_MASK)) &&
		(RELOC_H36_XIMM_ADDR(addr) == (ximm & RELOC_H36_XIMM_ADDR_MASK));
}

u64 module_emit_plt_entry(struct module *mod, void *location, u64 val)
{
	/*
	 * select plt table
	 * NOTE: ARM64 code uses 'within_module_init(location, mod)' - which I think is wrong.
	 * ARM64 check destination address against module '.init' range,
	 * but, 'module_frob_arch_sections' counts number of plts for 'location' (not a destination).
	 * So any 'core' call fn from 'init' causes the plt allocated in 'init' member,
	 * but is understood in emit function as part of 'core' member. Which in our case triggers BUG_ON.
	 */

	struct mod_section *pltsec = !within_module_init((uintptr_t)location, mod) ? &mod->arch.core : &mod->arch.init;
	struct plt_entry *plts = (struct plt_entry *)pltsec->shdr->sh_addr;
	const s64 limit_lo = RELOC_LIM_LO(RELOC_H36_BIT_RANGE);
	const s64 limit_hi = RELOC_LIM_HI(RELOC_H36_BIT_RANGE);
	s64 delta;
	u32 plt_idx;

	/*
	 * Find an existing plt entry. delta is pc-relative against
	 * plt[i].insn_la; because &plt[i].insn_la grows by sizeof(*plts) per
	 * index, the delta for successive entries always *decreases* by that
	 * stride -- this is plain address arithmetic and does not depend on the
	 * sign of the initial delta.
	 */
	delta = val - (u64)&plts[0].insn_la;
	for (plt_idx = 0; plt_idx < pltsec->num_entries; plt_idx++) {
		if (cmp_addr_with_h36(delta, plts[plt_idx].insn_la, plts[plt_idx].ximm_la))
			return (u64)&plts[plt_idx];
		delta -= sizeof(plts[0]);
	}

	/* new plt entry, delta and idx are evaluated in code above */
	if ((delta < limit_lo) || (delta > limit_hi))
		return 0L;
	module_emit_plt_record(&plts[plt_idx], delta);
	pltsec->num_entries++;

	BUG_ON(pltsec->num_entries > pltsec->max_entries);
	return (u64)&plts[plt_idx];
}

static int is_rela_equal(const Elf_Rela *x, const Elf_Rela *y)
{
	return x->r_info == y->r_info && x->r_addend == y->r_addend;
}

static int duplicate_rela(const Elf_Rela *rela, int idx)
{
	int i;

	for (i = 0; i < idx; i++) {
		if (is_rela_equal(&rela[i], &rela[idx]))
			return true;
	}
	return false;
}

static u32 count_max_entries(Elf_Rela *relas, int num)
{
	unsigned int type, i, plt_num = 0;

	for (i = 0; i < num; i++) {
		type = ELF64_R_TYPE(relas[i].r_info);
		if (type == R_TACHYUM_JUMP || type == R_TACHYUM_JSR) {
			if (!duplicate_rela(relas, i))
				plt_num++;
		}
	}
	return plt_num;
}

int module_frob_arch_sections(Elf_Ehdr *ehdr, Elf_Shdr *sechdrs,
			      char *secstrings, struct module *mod)
{
	u32 core_plts_num = 0, init_plts_num = 0, i;

	/*
	 * Find the empty .plt and .init.plt sections.
	 */
	for (i = 0; i < ehdr->e_shnum; i++) {
		if (!strcmp(secstrings + sechdrs[i].sh_name, ".plt"))
			mod->arch.core.shdr = sechdrs + i;
		else if (!strcmp(secstrings + sechdrs[i].sh_name, ".init.plt"))
			mod->arch.init.shdr = sechdrs + i;
	}

	if (!mod->arch.core.shdr) {
		pr_err("%s: module PLT section(s) missing\n", mod->name);
		return -ENOEXEC;
	}

	if (!mod->arch.init.shdr) {
		pr_err("%s: module INIT.PLT section(s) missing\n", mod->name);
		return -ENOEXEC;
	}

	/* Calculate the maxinum number of entries */
	for (i = 0; i < ehdr->e_shnum; i++) {
		Elf_Rela *relas = (void *)ehdr + sechdrs[i].sh_offset;
		int num_rela = sechdrs[i].sh_size / sizeof(Elf_Rela);
		Elf_Shdr *dst_sec = sechdrs + sechdrs[i].sh_info;

		if (sechdrs[i].sh_type != SHT_RELA)
			continue;

		/* ignore relocations that operate on non-exec sections */
		if (!(dst_sec->sh_flags & SHF_EXECINSTR))
			continue;

		/* count number of plt */
		if (module_init_layout_section(secstrings + dst_sec->sh_name))
			init_plts_num += count_max_entries(relas, num_rela);
		else
			core_plts_num += count_max_entries(relas, num_rela);
	}

	mod->arch.init.shdr->sh_type = SHT_NOBITS;
	mod->arch.init.shdr->sh_flags = SHF_EXECINSTR | SHF_ALLOC;
	mod->arch.init.shdr->sh_addralign = L1_CACHE_BYTES;
	mod->arch.init.shdr->sh_size = (init_plts_num + 1) * sizeof(struct plt_entry);
	mod->arch.init.num_entries = 0;
	mod->arch.init.max_entries = init_plts_num;

	mod->arch.core.shdr->sh_type = SHT_NOBITS;
	mod->arch.core.shdr->sh_flags = SHF_EXECINSTR | SHF_ALLOC;
	mod->arch.core.shdr->sh_addralign = L1_CACHE_BYTES;
	mod->arch.core.shdr->sh_size = (core_plts_num + 1) * sizeof(struct plt_entry);
	mod->arch.core.num_entries = 0;
	mod->arch.core.max_entries = core_plts_num;

	return 0;
}
