/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#define RO_EXCEPTION_TABLE_ALIGN	16

/* physical address passed from build environment */
#ifndef TACHYUM_MEM_BASE
  #define TACHYUM_MEM_BASE 0
#endif

#define LOAD_OFFSET (PAGE_OFFSET - TACHYUM_MEM_BASE)

#define RUNTIME_DISCARD_EXIT

#include <asm/vmlinux.lds.h>
#include <asm/page.h>
#include <asm/cache.h>
#include <asm/thread_info.h>
#include <asm/set_memory.h>
#include <linux/sizes.h>
#include "image-vars.h"

OUTPUT_ARCH(tachyum)
ENTRY(_start_lma)

jiffies = jiffies_64;

/*
 * The size of the PE/COFF section that covers the kernel image, which
 * runs from _stext to _edata, must be a round multiple of the PE/COFF
 * FileAlignment, which we set to its minimum value of 0x200. '_stext'
 * itself is 4 KB aligned, so padding out _edata to a 0x200 aligned
 * boundary should be sufficient.
 */
PECOFF_FILE_ALIGNMENT = 0x200;

#ifdef CONFIG_EFI
    /* Use SZ_4K instead of PAGE_SIZE as EFI not benefiting from 64k pages
     * because it works while MMU is still not enabled
     */
	PECOFF_SECTION_ALIGNMENT = SZ_4K;
#define PECOFF_EDATA_PADDING	\
	.pecoff_edata_padding : { BYTE(0); . = ALIGN(PECOFF_FILE_ALIGNMENT); }
#else
#define PECOFF_EDATA_PADDING
#endif

SECTIONS
{
	DISCARDS
	/DISCARD/ : {
		*(.interp .dynamic)
		*(.dynsym .dynstr .hash .gnu.hash)
	}

	_start_lma = TACHYUM_MEM_BASE;

	. = PAGE_OFFSET;
	_start = .;
	HEAD_TEXT_SECTION

	. = ALIGN(MAPPING_ALIGN);

	_text = .;
	_stext = .;
	.text : {
		TEXT_TEXT
		SCHED_TEXT
		LOCK_TEXT
		KPROBES_TEXT
		ENTRY_TEXT
		IRQENTRY_TEXT
		SOFTIRQENTRY_TEXT
		*(.fixup)
		. = ALIGN(16);
		*(.got)			/* Global offset table		*/
		_etext = .;			/* End of text section */
	}

	/*
	 * Make sure that the .got.plt is either completely empty or it
	 * contains only the lazy dispatch entries.
	 */
	.got.plt : { *(.got.plt) }
	/* This is tmp fix, instead of 'SIZEOF(.got.plt) == 0x18' we check if the section is not too large */
	ASSERT(SIZEOF(.got.plt) == 0 || SIZEOF(.got.plt) <= 0x200,
	       "Unexpected GOT/PLT entries detected!")

#ifdef CONFIG_EFI
	. = ALIGN(PECOFF_SECTION_ALIGNMENT);
	__pecoff_text_end = .;
#endif


	. = ALIGN(MAPPING_ALIGN);
	RO_DATA(SECTION_ALIGN)

	. = ALIGN(MAPPING_ALIGN);
	/* Start of data section */
	_data = .;
	_sdata = .;
	RW_DATA(L1_CACHE_BYTES, PAGE_SIZE, THREAD_SIZE)

#ifdef CONFIG_EFI
	. = ALIGN(PECOFF_SECTION_ALIGNMENT);
	PECOFF_EDATA_PADDING
	__pecoff_data_raw_size = ABSOLUTE(. - __pecoff_text_end);
#endif

	_edata = .;
	/* End of data section */

	/*
	 * head.S clears [__bss_start, __bss_stop) before the IVT is set up,
	 * in 64-byte groups of 8-byte stores with no edge handling. Both
	 * bounds must be 64-byte aligned or the very first store traps
	 * v_unalgn and the CPU vectors through a garbage IVT (#513).
	 */
	BSS_SECTION(64, 16, 64)

#ifdef CONFIG_EFI
	. = ALIGN(PECOFF_SECTION_ALIGNMENT);
	__pecoff_data_virt_size = ABSOLUTE(. - __pecoff_text_end);
#endif

	/* Init code and data - will be freed after init */
	. = ALIGN(PAGE_SIZE);
	__init_begin = .;

#ifdef CONFIG_SMP
	PERCPU_SECTION(L1_CACHE_BYTES)
#endif

	INIT_TEXT_SECTION(PAGE_SIZE)

	__exittext_begin = .;
	.exit.text : {
		EXIT_TEXT
	}
	__exittext_end = .;
	__inittext_end = .;

	__initdata_begin = .;

	.exit.data : {
		EXIT_DATA
	}
	/*
	 * The Initramfs code lives in this section, and as such can create problems for
	 * the linker as it relates to PC relative instructions. If this section is
	 * moved up in this file, then the linker may have to navigate around it to
	 * resolve calls in in sections above and below it.
	 * Thus, its probably a good idea to leave it here.
	 */
	INIT_DATA_SECTION(L1_CACHE_BYTES)

	.rela.dyn : ALIGN(8) {
		*(.rela .rela*)
	}

	__rela_offset	= ABSOLUTE(ADDR(.rela.dyn) - LOAD_OFFSET);
	__rela_size	= SIZEOF(.rela.dyn);

	. = ALIGN(PAGE_SIZE);
	__initdata_end = .;
	__init_end = .;
	/* __init_begin __init_end must be page aligned for free_initmem */

#if 0 && defined(CONFIG_INITRAMFS_SOURCE)
	/* placehold for post-processing injected FDT */
	. = ALIGN(PAGE_SIZE);
	__injected_dtb_start = .;
	.injected.dtb : AT(ADDR(.injected.dtb) - LOAD_OFFSET) { LONG(0) }
	__injected_dtb_end = .;

	/* placehold for post-processing injected RAM based initrd */
	. = ALIGN(PAGE_SIZE);
	__injected_initrd_start = .;
	.injected.initrd : AT(ADDR(.injected.initrd) - LOAD_OFFSET) { LONG(0) }
	__injected_initrd_end = .;
#endif

#ifdef CONFIG_EFI
	. = ALIGN(PECOFF_SECTION_ALIGNMENT);
	PECOFF_EDATA_PADDING
	__pecoff_idata_raw_size = ABSOLUTE(. - __init_begin);
#endif

	_end = .;

	STABS_DEBUG
	DWARF_DEBUG
	ELF_DETAILS

	/*
	 * Sections that should stay zero sized, which is safer to
	 * explicitly check instead of blindly discarding.
	 */
	.plt : {
		*(.plt) *(.plt.*) *(.iplt) *(.igot .igot.plt)
	}
	ASSERT(SIZEOF(.plt) == 0, "Unexpected run-time procedure linkages detected!")

	.data.rel.ro : { *(.data.rel.ro) }
	ASSERT(SIZEOF(.data.rel.ro) == 0, "Unexpected RELRO detected!")
}
