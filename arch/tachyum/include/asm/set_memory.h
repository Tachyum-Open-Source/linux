/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_SET_MEMORY_H
#define _ASM_TACHYUM_SET_MEMORY_H

#include <asm/pgtable.h>

#ifndef __ASSEMBLY__

int set_memory_ro(unsigned long addr, int numpages);
int set_memory_rw(unsigned long addr, int numpages);
int set_memory_x(unsigned long addr, int numpages);
int set_memory_nx(unsigned long addr, int numpages);

int set_direct_map_invalid_noflush(struct page *page);
int set_direct_map_default_noflush(struct page *page);

#endif /* __ASSEMBLY__ */

/* See mm/init.c to match below */
#if CONFIG_TACHYUM_BASE_PAGE == 4
  #ifdef CONFIG_STRICT_KERNEL_RWX
    #define SECTION_SHIFT PMD_SHIFT
  #else
    #define SECTION_SHIFT PAGE_SHIFT
  #endif
  /* if kernel enforces permissions we want to supportm mapping
   * at PMD boundary to use TLB efficiently
   */
  #define MAPPING_ALIGN (_AC(1, UL) << SECTION_SHIFT)
#elif CONFIG_TACHYUM_BASE_PAGE == 64
  /* bump it to 32M when Kconfig seletced that option */
  #define MAPPING_ALIGN SZ_2M
  #define SECTION_SHIFT PAGE_SHIFT
#else
  #error "Unsupported TACHYUM_BASE_PAGE"
#endif
//#endif

#define SECTION_SIZE	(_AC(1, UL) << SECTION_SHIFT)
#define SECTION_ALIGN 	SECTION_SIZE

#endif /* _ASM_TACHYUM_SET_MEMORY_H */
