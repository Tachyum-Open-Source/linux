/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2019 Western Digital Corporation or its affiliates.
 */

#ifndef _ASM_TACHYUM_FIXMAP_H
#define _ASM_TACHYUM_FIXMAP_H

#include <linux/kernel.h>
#include <linux/sizes.h>
#include <asm/page.h>
#include <asm/pgtable.h>

/*
 * Here we define all the compile-time 'special' virtual addresses.
 * The point is to have a constant address at compile time, but to
 * set the physical address only in the boot process.
 *
 * These 'compile-time allocated' memory buffers are page-sized. Use
 * set_fixmap(idx,phys) to associate physical memory with fixmap indices.
 */
enum fixed_addresses {
	FIX_HOLE,
#if (CONFIG_TACHYUM_BASE_PAGE == 4)
#define FIX_FDT_SIZE	SZ_1M
#elif (CONFIG_TACHYUM_BASE_PAGE == 64)
/* TODO: analyze why 1M is not enough for 64K base page */
#define FIX_FDT_SIZE	SZ_16M
#else
#error "Unsupported TACHYUM_BASE_PAGE / CONFIG_PGTABLE_LEVELS configuration"
#endif
	FIX_FDT_END,
	FIX_FDT = FIX_FDT_END + FIX_FDT_SIZE / PAGE_SIZE - 1,
#ifdef CONFIG_EFI // TODO: add early_ioremap support
__end_of_permanent_fixed_addresses,

	/*
	 * Temporary boot-time mappings, used by early_ioremap(),
	 * before ioremap() is functional.
	 */
#define NR_FIX_BTMAPS		(SZ_256K / PAGE_SIZE)
#define FIX_BTMAPS_SLOTS	0
#define TOTAL_FIX_BTMAPS	(NR_FIX_BTMAPS * FIX_BTMAPS_SLOTS)

	FIX_BTMAP_END = __end_of_permanent_fixed_addresses,
	FIX_BTMAP_BEGIN = FIX_BTMAP_END + TOTAL_FIX_BTMAPS - 1,
#endif
	/*
	 * Used for kernel page table creation, so unmapped memory may be used
	 * for tables.
	 *
	 * FIX_TEXT_POKE1 must be declared *before* FIX_TEXT_POKE0 so that it
	 * gets the lower fixmap index and therefore the higher virtual address
	 * (fixmap VAs grow downward: __fix_to_virt(idx) = FIXADDR_TOP -
	 * idx*PAGE_SIZE).  __patch_insn_{set,write}() map a cross-page write as
	 * POKE0=addr and POKE1=addr+PAGE_SIZE and then do a single contiguous
	 * memset/copy starting at POKE0, so POKE1 must sit at POKE0+PAGE_SIZE.
	 * With the order reversed the second page's writes fall off the top of
	 * the POKE0 slot into an unmapped fixmap page and fault (see #516).
	 */
	FIX_TEXT_POKE1,
	FIX_TEXT_POKE0,
	FIX_PTE,
	FIX_PMD,
#if (CONFIG_PGTABLE_LEVELS > 3)
	FIX_PUD,
#endif
#if (CONFIG_PGTABLE_LEVELS > 4)
	FIX_P4D,
#endif
	FIX_EARLYCON_MEM_BASE,
	__end_of_fixed_addresses
};

#define MAX_FDT_SIZE		  FIX_FDT_SIZE

#define FIXMAP_PAGE_IO		PAGE_KERNEL

#define __early_set_fixmap	__set_fixmap

#define __late_set_fixmap	__set_fixmap
#define __late_clear_fixmap(idx) __set_fixmap((idx), 0, FIXMAP_PAGE_CLEAR)

extern void __set_fixmap(enum fixed_addresses idx, phys_addr_t phys, pgprot_t prot);

#include <asm-generic/fixmap.h>

#endif /* _ASM_TACHYUM_FIXMAP_H */
