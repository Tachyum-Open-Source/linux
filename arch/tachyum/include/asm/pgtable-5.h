/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum
 */

#ifndef _ASM_TACHYUM_PGTABLE_5_H
#define _ASM_TACHYUM_PGTABLE_5_H

#if CONFIG_TACHYUM_BASE_PAGE == 4
// Literals, TACHYUM specific
#define VA_SHIFT                (57)
#define L5_SHIFT                (48)
#define L4_SHIFT                (39)
#define L3_SHIFT                (30)
#define L2_SHIFT                (21)
#define L1_SHIFT                (12)
// Early page-directory
#define PGDIR_MAX_SHIFT         (L5_SHIFT)
#define P4D_MAX_SHIFT           (L4_SHIFT)
#define PUD_MAX_SHIFT           (L3_SHIFT)
#define PMD_MAX_SHIFT           (L2_SHIFT)
// Generic
#define VA_BITS                 ((pgtable_l5_enabled) ? (VA_SHIFT) : (L5_SHIFT))
#define PGDIR_SHIFT             ((pgtable_l5_enabled) ? (L5_SHIFT) : (pgtable_l4_enabled) ? (L4_SHIFT) : (L3_SHIFT))
#define P4D_SHIFT               ((pgtable_l4_enabled) ? (L4_SHIFT) : (L3_SHIFT))
#define PUD_SHIFT               (L3_SHIFT)
#define PMD_SHIFT               (L2_SHIFT)
// Leaf support
#define TACHYUM_HAS_LEAF_PUD    (1)
#define TACHYUM_HAS_LEAF_PMD    (1)
#define TACHYUM_HAS_LEAF_PTE    (1)
#else
#error "Unsupported TACHYUM_BASE_PAGE"
#endif

#define PGDIR_SIZE              (_AC(1, UL) << PGDIR_SHIFT)
#define PGDIR_MASK              (~(PGDIR_SIZE - 1))

#define P4D_SIZE                (_AC(1, UL) << P4D_SHIFT)
#define P4D_MASK                (~(P4D_SIZE - 1))

#define PUD_SIZE                (_AC(1, UL) << PUD_SHIFT)
#define PUD_MASK                (~(PUD_SIZE - 1))

#define PMD_SIZE                (_AC(1, UL) << PMD_SHIFT)
#define PMD_MASK                (~(PMD_SIZE - 1))

#ifndef __ASSEMBLY__

#define mm_p4d_folded  mm_p4d_folded
static inline bool mm_p4d_folded(struct mm_struct *mm)
{
	if (pgtable_l5_enabled)
		return false;

	return true;
}

#include <asm/pgtable-pmd.h>
#include <asm/pgtable-pud.h>
#include <asm/pgtable-p4d.h>
#include <asm/pgtable-pgd.h>
#include <asm/pgtable-pte.h>

#endif /* !__ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_5_H */
