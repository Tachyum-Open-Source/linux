/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum
 */

#ifndef _ASM_TACHYUM_PGTABLE_3_H
#define _ASM_TACHYUM_PGTABLE_3_H

#if CONFIG_TACHYUM_BASE_PAGE == 4
// Literals, TACHYUM specific
#define VA_SHIFT                (39)
#define L3_SHIFT                (30)
#define L2_SHIFT                (21)
#define L1_SHIFT                (12)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic
#define VA_BITS                 (VA_SHIFT)
#define PGDIR_SHIFT             (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
// Leaf support
#define TACHYUM_HAS_LEAF_PUD    (1)
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#elif CONFIG_TACHYUM_BASE_PAGE == 64
// Literals, TACHYUM specific
#define VA_SHIFT                (55)
#define L3_SHIFT                (42)
#define L2_SHIFT                (29)
#define L1_SHIFT                (16)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic
#define VA_BITS                 (VA_SHIFT)
#define PGDIR_SHIFT             (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#ifdef CONFIG_TACHYUM_CONTINUOUS_PAGES
  #define TACHYUM_HAS_CONT_PTE  (1)
#endif
#else
#error "Unsupported TACHYUM_BASE_PAGE"
#endif

#define PGDIR_SIZE      (_AC(1, UL) << PGDIR_SHIFT)
#define PGDIR_MASK      (~(PGDIR_SIZE - 1))

#define PMD_SIZE        (_AC(1, UL) << PMD_SHIFT)
#define PMD_MASK        (~(PMD_SIZE - 1))

#ifndef __ASSEMBLY__

#include <asm-generic/pgtable-nopud.h>

#include <asm/pgtable-pmd.h>
#include <asm/pgtable-pud.h>
#include <asm/pgtable-pgd.h>
#include <asm/pgtable-pte.h>

#endif /* !__ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_3_H */
