/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_PGALLOC_H
#define _ASM_TACHYUM_PGALLOC_H

#include <linux/mm.h>
#include <asm/tlb.h>

#define __HAVE_ARCH_PMD_FREE
#define __HAVE_ARCH_PGD_FREE
#define __HAVE_ARCH_PUD_FREE
#define __HAVE_ARCH_PUD_ALLOC_ONE
#define __HAVE_ARCH_PMD_ALLOC_ONE
#include <asm-generic/pgalloc.h>	/* for pte_{alloc,free}_one */

#if (CONFIG_PGTABLE_LEVELS == 5)

static inline void pud_free(struct mm_struct *mm, pud_t *pud)
{
	if (pgtable_l4_enabled)
		__pud_free(mm, pud);
}

static inline void pud_populate(struct mm_struct *mm, pud_t *pud, pmd_t *pmd)
{
	unsigned long pfn = virt_to_pfn(pmd);

	set_pud(pud, __pud((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

static inline pud_t *pud_alloc_one(struct mm_struct *mm, unsigned long addr)
{
	return (pud_t *)__get_free_page(GFP_KERNEL | __GFP_RETRY_MAYFAIL | __GFP_ZERO);
}

/*
 * Free page-table pages through the mmu_gather batch so the page is only
 * reclaimed after tlb_finish_mmu() has flushed the TLB.  With
 * MMU_GATHER_RCU_TABLE_FREE (selected on SMP) the batch is freed via RCU,
 * which also serialises against lockless GUP-fast walkers.  Freeing the
 * page immediately here would let it be reallocated while other CPUs still
 * hold cached walks / are traversing it (page-table use-after-free).
 */
#define __pud_free_tlb(tlb, pud, addr)					\
do {									\
	if (pgtable_l4_enabled)						\
		tlb_remove_ptdesc((tlb), virt_to_ptdesc(pud));		\
} while (0)

static inline void p4d_populate(struct mm_struct *mm, p4d_t *p4d, pud_t *pud)
{
	unsigned long pfn = virt_to_pfn(pud);

	set_p4d(p4d, __p4d((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

static inline void p4d_free(struct mm_struct *mm, p4d_t *p4d)
{
	free_page((unsigned long)p4d);
}

static inline p4d_t *p4d_alloc_one(struct mm_struct *mm, unsigned long addr)
{
	return (p4d_t *)__get_free_page(GFP_KERNEL | __GFP_RETRY_MAYFAIL | __GFP_ZERO);
}

#define __p4d_free_tlb(tlb, p4d, addr)  tlb_remove_ptdesc((tlb), virt_to_ptdesc(p4d))

static inline void pgd_populate(struct mm_struct *mm, pgd_t *pgd, p4d_t *p4d)
{
	unsigned long pfn = virt_to_pfn(p4d);

	set_pgd(pgd, __pgd((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

#elif (CONFIG_PGTABLE_LEVELS == 4)

static inline void pud_free(struct mm_struct *mm, pud_t *pud)
{
	if (pgtable_l4_enabled)
		__pud_free(mm, pud);
}

static inline void pud_populate(struct mm_struct *mm, pud_t *pud, pmd_t *pmd)
{
	unsigned long pfn = virt_to_pfn(pmd);

#if defined(CONFIG_PGTABLE_L23_MERGE)
	set_pud(pud, __pud((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE_PUD));
#else
	set_pud(pud, __pud((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
#endif
}

static inline pud_t *pud_alloc_one(struct mm_struct *mm, unsigned long addr)
{
	return (pud_t *)__get_free_page(GFP_KERNEL | __GFP_RETRY_MAYFAIL | __GFP_ZERO);
}

/*
 * Free page-table pages through the mmu_gather batch so the page is only
 * reclaimed after tlb_finish_mmu() has flushed the TLB.  With
 * MMU_GATHER_RCU_TABLE_FREE (selected on SMP) the batch is freed via RCU,
 * which also serialises against lockless GUP-fast walkers.  Freeing the
 * page immediately here would let it be reallocated while other CPUs still
 * hold cached walks / are traversing it (page-table use-after-free).
 */
#define __pud_free_tlb(tlb, pud, addr)					\
do {									\
	if (pgtable_l4_enabled)						\
		tlb_remove_ptdesc((tlb), virt_to_ptdesc(pud));		\
} while (0)

static inline void p4d_populate(struct mm_struct *mm, p4d_t *p4d, pud_t *pud)
{
	unsigned long pfn = virt_to_pfn(pud);

	set_p4d(p4d, __p4d((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

#elif (CONFIG_PGTABLE_LEVELS == 3)

static inline void pud_populate(struct mm_struct *mm, pud_t *pud, pmd_t *pmd)
{
	unsigned long pfn = virt_to_pfn(pmd);

	set_pud(pud, __pud((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

#endif

/*
 * A PMD table spans PTRS_PER_PMD entries.  With CONFIG_PGTABLE_L23_MERGE the
 * L2/L3 levels are merged, so the table is SZ_2M and needs a high-order,
 * compound allocation; otherwise it is a single page.  Deriving the order
 * from the table size keeps alloc and free in sync for every base-page size.
 */
#define PMD_TABLE_ORDER		get_order(PTRS_PER_PMD * sizeof(pmd_t))

static inline pmd_t *pmd_alloc_one(struct mm_struct *mm, unsigned long addr)
{
	struct ptdesc *ptdesc;

	ptdesc = pagetable_alloc(GFP_KERNEL | __GFP_RETRY_MAYFAIL | __GFP_ZERO,
				 PMD_TABLE_ORDER);
	if (!ptdesc)
		return NULL;
	if (!pagetable_pmd_ctor(ptdesc)) {
		pagetable_free(ptdesc);
		return NULL;
	}
	return ptdesc_address(ptdesc);
}

static inline void pmd_free(struct mm_struct *mm, pmd_t *pmd)
{
	struct ptdesc *ptdesc = virt_to_ptdesc(pmd);

	pagetable_pmd_dtor(ptdesc);
	pagetable_free(ptdesc);
}

#define __pmd_free_tlb(tlb, pmd, addr)				\
do {								\
	pagetable_pmd_dtor(virt_to_ptdesc(pmd));		\
	tlb_remove_ptdesc((tlb), virt_to_ptdesc(pmd));		\
} while (0)

static inline void pgd_free(struct mm_struct *mm, pgd_t *pgd)
{
	free_page((unsigned long)pgd);
}

static inline void pmd_populate(struct mm_struct *mm, pmd_t *pmd, pgtable_t pte)
{
	unsigned long pfn = virt_to_pfn(page_address(pte));

	set_pmd(pmd, __pmd((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

static inline pgd_t *pgd_alloc(struct mm_struct *mm)
{
	pgd_t *pgd = (pgd_t *)__get_free_page(GFP_KERNEL);
	if (likely(pgd != NULL))
		clear_page(pgd);
	return pgd;
}

static inline void pmd_populate_kernel(struct mm_struct *mm, pmd_t *pmd, pte_t *pte)
{
	unsigned long pfn = virt_to_pfn(pte);

	set_pmd(pmd, __pmd((pfn << _PAGE_PFN_SHIFT) | _PAGE_TABLE));
}

#define __pte_free_tlb(tlb, pte, buf)				\
do {								\
	pagetable_pte_dtor(page_ptdesc(pte));			\
	tlb_remove_ptdesc((tlb), page_ptdesc(pte));		\
} while (0)

#endif /* _ASM_TACHYUM_PGALLOC_H */
