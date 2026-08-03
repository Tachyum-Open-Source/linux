/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum, LLC
 */

#ifndef _ASM_TACHYUM_TLB_H
#define _ASM_TACHYUM_TLB_H

#include <linux/swap.h>

struct mmu_gather;

static void tlb_flush(struct mmu_gather *tlb);

/*
 * Required by MMU_GATHER_RCU_TABLE_FREE (selected on SMP): frees a page-table
 * page once the RCU grace period behind the table batch has elapsed, so a
 * lockless GUP-fast walker (which only holds off the free by disabling IRQs)
 * can never observe an already-freed page directory.  Mirrors riscv/arm64.
 */
static inline void __tlb_remove_table(void *table)
{
	free_page_and_swap_cache(table);
}

/*
 * mremap() moving whole PMD/PUD page-table pages (HAVE_MOVE_PMD/PUD) is safe on
 * the plain 4-/5-level modes, but not under CONFIG_PGTABLE_L23_MERGE: there the
 * PMD table is a single 2 MB table whose logical entry is replicated across
 * several hardware "views" (see #414).  Generic move_normal_pmd()/pud() do a
 * bare pmd_clear()+pmd_populate() on one pmd_t*, which would leave stale views,
 * so keep that mode on the safe per-PTE copy path.  Revisit under #498.
 */
#define arch_supports_page_table_move arch_supports_page_table_move
static inline bool arch_supports_page_table_move(void)
{
	if (IS_ENABLED(CONFIG_PGTABLE_L23_MERGE))
		return false;
	return IS_ENABLED(CONFIG_HAVE_MOVE_PMD) ||
		IS_ENABLED(CONFIG_HAVE_MOVE_PUD);
}

#define tlb_flush tlb_flush
#include <asm-generic/tlb.h>

static inline void tlb_flush(struct mmu_gather *tlb)
{
	flush_tlb_mm(tlb->mm);
}

#endif /* _ASM_TACHYUM_TLB_H */
