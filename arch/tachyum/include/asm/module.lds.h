/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2017 Andes Technology Corporation */
#ifdef CONFIG_MODULE_SECTIONS
SECTIONS {
	.plt (NOLOAD) : { BYTE(0) }
	.init.plt (NOLOAD) : { BYTE(0) }
}
#endif

/*
 * The Tachyum GCC toolchain emits .eh_frame (DWARF CFI) for every module, even
 * with -fno-asynchronous-unwind-tables. The kernel does not use module unwind
 * tables (CONFIG_UNWIND_TABLES is off), and scripts/module.lds.S only discards
 * .eh_frame for the vmlinux link -- so without this it ships in every module as
 * an allocated, relocated (R_TACHYUM_32_PCREL) section. Drop it, matching what
 * arm64 does with its .init.eh_frame corral.
 */
SECTIONS {
	/DISCARD/ : {
		*(.eh_frame)
	}
}
