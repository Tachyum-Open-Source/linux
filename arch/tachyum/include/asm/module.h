/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2017 Andes Technology Corporation */

#ifndef _ASM_TACHYUM_MODULE_H
#define _ASM_TACHYUM_MODULE_H

#include <asm-generic/module.h>

struct module;
u64 module_emit_plt_entry(struct module *mod, void *location, u64 val);

#ifdef CONFIG_MODULE_SECTIONS
struct mod_section {
	Elf_Shdr *shdr;
	int num_entries;
	int max_entries;
};

struct mod_arch_specific {
	struct mod_section init;
	struct mod_section core;
};

struct plt_entry {
	u32 ximm_la;	/* extended LA */
	u32 insn_la;	/* la r10, pc_rel_addr */
	u32 insn_jmpr;	/* jmpr r10 */
	u32 insn_nop;	/* nop for 8B alignment */
};
#endif /* CONFIG_MODULE_SECTIONS */

#endif /* _ASM_TACHYUM_MODULE_H */
