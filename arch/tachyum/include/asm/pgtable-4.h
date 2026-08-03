/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum
 */

#ifndef _ASM_TACHYUM_PGTABLE_4_H
#define _ASM_TACHYUM_PGTABLE_4_H

/*
 * The pure-literal address-size macros must be visible to assembly sources
 * and to the linker script (both preprocessed with __ASSEMBLY__ defined):
 * vmlinux.lds.S -> MAPPING_ALIGN -> SECTION_SHIFT -> PMD_SHIFT under
 * CONFIG_STRICT_KERNEL_RWX. Keep them above the __ASSEMBLY__ guard, mirroring
 * pgtable-3.h / pgtable-5.h. The 64K branch's PTRS_PER_PGDIR / VA_BITS /
 * PGDIR_SHIFT use the pgtable_l4_enabled runtime variable, so those (and
 * PGDIR_SIZE, which derives from them) stay inside the guard as C-only.
 */
#if CONFIG_TACHYUM_BASE_PAGE == 4
#if defined(CONFIG_PGTABLE_L23_MERGE)
// Literals, TACHYUM specific
#define VA_SHIFT                (57)
#define L4_SHIFT                (48)
#define L3_SHIFT                (39)
#define L2_SHIFT                (21)
#define L1_SHIFT                (12)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L4_SHIFT)
#define PUD_MAX_SHIFT           (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic
#define VA_BITS                 (VA_SHIFT)
#define PGDIR_SHIFT             (L4_SHIFT)
#define PUD_SHIFT               (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
// Leaf support
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#else
// Literals, TACHYUM specific
#define VA_SHIFT                (48)
#define L4_SHIFT                (39)
#define L3_SHIFT                (30)
#define L2_SHIFT                (21)
#define L1_SHIFT                (12)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L4_SHIFT)
#define PUD_MAX_SHIFT           (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic
#define VA_BITS                 (VA_SHIFT)
#define PGDIR_SHIFT             (L4_SHIFT)
#define PUD_SHIFT               (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
// Leaf support
#define TACHYUM_HAS_LEAF_PUD    (1)
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#endif
#elif CONFIG_TACHYUM_BASE_PAGE == 64
// Literals, TACHYUM specific
#define VA_SHIFT                (62)
#define L4_SHIFT                (55)
#define L3_SHIFT                (42)
#define L2_SHIFT                (29)
#define L1_SHIFT                (16)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L4_SHIFT)
#define PUD_MAX_SHIFT           (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic (pure literals; the pgtable_l4_enabled-dependent defines are C-only,
// see the __ASSEMBLY__ block below)
#define PUD_SHIFT               (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
// Leaf support
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#ifdef CONFIG_TACHYUM_CONTINUOUS_PAGES
  #define TACHYUM_HAS_CONT_PTE  (1)
#endif
#else
#error "Unsupported TACHYUM_BASE_PAGE"
#endif

#define PUD_SIZE                (_AC(1, UL) << PUD_SHIFT)
#define PUD_MASK                (~(PUD_SIZE - 1))

#define PMD_SIZE                (_AC(1, UL) << PMD_SHIFT)
#define PMD_MASK                (~(PMD_SIZE - 1))

#ifndef __ASSEMBLY__

#if CONFIG_TACHYUM_BASE_PAGE == 64
/* pgtable_l4_enabled is a C runtime variable, not an assembler constant */
#define PTRS_PER_PGDIR          ((pgtable_l4_enabled) ? (256) : (PAGE_SIZE / sizeof(pgd_t))) /* 8 bits for last level [55:62] */
#define VA_BITS                 ((pgtable_l4_enabled) ? (VA_SHIFT) : (L4_SHIFT))
#define PGDIR_SHIFT             ((pgtable_l4_enabled) ? (L4_SHIFT) : (L3_SHIFT))
#endif

#define PGDIR_SIZE              (_AC(1, UL) << PGDIR_SHIFT)
#define PGDIR_MASK              (~(PGDIR_SIZE - 1))

#define pud_free pud_free
#define mm_pud_folded  mm_pud_folded

#include <asm-generic/pgtable-nop4d.h>

#include <asm/pgtable-pmd.h>
#include <asm/pgtable-pud.h>
#include <asm/pgtable-p4d.h>
#include <asm/pgtable-pgd.h>
#include <asm/pgtable-pte.h>

static inline bool mm_pud_folded(struct mm_struct *mm)
{
	if (pgtable_l4_enabled)
		return false;

	return true;
}

#endif /* !__ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_4_H */
