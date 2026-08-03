// SPDX-License-Identifier: GPL-2.0

#include <linux/hugetlb.h>
#include <linux/err.h>
#include <asm/tlbflush.h>

/*
 * HugeTLB Support Matrix
 *
 * ----------------------------------------
 * | Page Size | CONT PTE |  PMD  |  PUD  |
 * ----------------------------------------
 * |     4K    |    -     |   2M  |   1G  |
 * |    64K    |  2M/32M  | 512M  |   -   |
 * ----------------------------------------
 */

bool __init arch_hugetlb_valid_size(unsigned long size)
{
	switch (size) {
	#ifdef TACHYUM_HAS_LEAF_PUD
		case PUD_SIZE: return true;
	#endif
	#ifdef TACHYUM_HAS_LEAF_PMD
		case PMD_SIZE: return true;
	#endif
	#ifdef TACHYUM_HAS_CONT_PTE
		case CONT_PTE_SIZE: return true;
	#endif
	}

	return false;
}

static int __init hugetlbpage_init(void)
{
#ifdef TACHYUM_HAS_LEAF_PUD
	hugetlb_add_hstate(PUD_SHIFT - PAGE_SHIFT);
#endif

#ifdef TACHYUM_HAS_LEAF_PMD
	hugetlb_add_hstate(PMD_SHIFT - PAGE_SHIFT);
#endif

#ifdef TACHYUM_HAS_CONT_PTE
	hugetlb_add_hstate(CONT_PTE_SHIFT - PAGE_SHIFT);
#endif

	return 0;
}
arch_initcall(hugetlbpage_init);

#ifndef CONFIG_ARCH_WANT_GENERAL_HUGETLB

pte_t *huge_pte_offset(struct mm_struct *mm, unsigned long addr, unsigned long sz)
{
	pgd_t *pgdp;
	p4d_t *p4dp;
	pud_t *pudp;
	pmd_t *pmdp;

	pgdp = pgd_offset(mm, addr);
	if (!pgd_present(READ_ONCE(*pgdp)))
		return NULL;

	p4dp = p4d_offset(pgdp, addr);
	if (!p4d_present(READ_ONCE(*p4dp)))
		return NULL;

	pudp = pud_offset(p4dp, addr);
#ifdef TACHYUM_HAS_LEAF_PUD
	if (sz == PUD_SIZE)
		/* must be pud huge, non-present or none */
		return (pte_t *)pudp;
#endif
	if (!pud_present(READ_ONCE(*pudp)))
		return NULL;

	pmdp = pmd_offset(pudp, addr);
	if (sz == PMD_SIZE)
		/* must be pmd huge, non-present or none */
		return (pte_t *)pmdp;

	if (!pmd_present(READ_ONCE(*pmdp)))
		return NULL;

#ifdef TACHYUM_HAS_CONT_PTE
	if (sz == CONT_PTE_SIZE)
		return pte_offset_huge(pmdp, addr & CONT_PTE_MASK);
#endif
	return NULL;
}

pte_t *huge_pte_alloc(struct mm_struct *mm, struct vm_area_struct *vma,
		      unsigned long addr, unsigned long sz)
{
	pgd_t *pgdp;
	p4d_t *p4dp;
	pud_t *pudp;
	pmd_t *pmdp;
	pte_t *ptep = NULL;

	pgdp = pgd_offset(mm, addr);
	p4dp = p4d_alloc(mm, pgdp, addr);
	if (!p4dp)
		return NULL;

	pudp = pud_alloc(mm, p4dp, addr);
	if (!pudp)
		return NULL;

#ifdef TACHYUM_HAS_LEAF_PUD
	if (sz == PUD_SIZE)
		return (pte_t *)pudp;
#endif

	pmdp = pmd_alloc(mm, pudp, addr);
	if (!pmdp)
		return NULL;

	if (sz == PMD_SIZE)
		return (pte_t *)pmdp;

#ifdef TACHYUM_HAS_CONT_PTE
	if (sz == CONT_PTE_SIZE)
		ptep = pte_alloc_huge(mm, pmdp, addr & CONT_PTE_MASK);
#endif
	return ptep;
}

#endif /* !CONFIG_ARCH_WANT_GENERAL_HUGETLB */

#ifdef TACHYUM_HAS_CONT_PTE
/*
 * A CONT_PTE_SIZE hugepage is a block of CONT_PTES last-level PTEs that all
 * carry the C bit.  The block must always be operated on as a whole: the
 * public single-entry pte ops would either touch only the first 64K of the
 * hugepage or unfold the block into individual PTEs behind hugetlb's back.
 * The helpers below therefore use the raw __-ops, like contpte.c does.
 *
 * Clear the whole block, gathering access/dirty bits (HW may have set them
 * on any entry) into the returned pte.
 */
static pte_t get_clear_contig(struct mm_struct *mm, unsigned long addr,
			      pte_t *ptep)
{
	pte_t orig_pte = __ptep_get(ptep);
	int i;

	for (i = 0; i < CONT_PTES; i++, addr += PAGE_SIZE, ptep++) {
		pte_t pte = __ptep_get_and_clear(mm, addr, ptep);

		if (pte_dirty(pte))
			orig_pte = pte_mkdirty(orig_pte);

		if (pte_young(pte))
			orig_pte = pte_mkyoung(orig_pte);
	}

	return orig_pte;
}

/*
 * Break-before-make: clear the block and purge any translation the HW may
 * hold for it before new entries are installed (same pattern as
 * contpte_convert()).  The purge stride depends on whether the old block
 * was folded.
 */
static pte_t get_clear_contig_flush(struct mm_struct *mm, unsigned long addr,
				    pte_t *ptep)
{
	struct vm_area_struct vma = TLB_FLUSH_VMA(mm, 0);
	bool was_cont = pte_valid_cont(__ptep_get(ptep));
	pte_t orig_pte = get_clear_contig(mm, addr, ptep);

	if (!pte_present(orig_pte))
		return orig_pte;

	if (was_cont)
		__flush_tlb_range(&vma, addr, addr + CONT_PTE_SIZE,
				  CONT_PTE_SIZE, PURGE_SZ_1);
	else
		__flush_tlb_range(&vma, addr, addr + CONT_PTE_SIZE,
				  PAGE_SIZE, PURGE_SZ_0);

	return orig_pte;
}

int huge_ptep_set_access_flags(struct vm_area_struct *vma,
			       unsigned long addr,
			       pte_t *ptep,
			       pte_t pte,
			       int dirty)
{
	struct mm_struct *mm = vma->vm_mm;
	pte_t orig_pte;

	if (!pte_valid_cont(pte))
		return ptep_set_access_flags(vma, addr, ptep, pte, dirty);

	ptep = contpte_align_down(ptep);
	addr = ALIGN_DOWN(addr, CONT_PTE_SIZE);

	orig_pte = get_clear_contig_flush(mm, addr, ptep);

	if (pte_dirty(orig_pte))
		pte = pte_mkdirty(pte);

	if (pte_young(orig_pte))
		pte = pte_mkyoung(pte);

	__set_ptes(mm, addr, ptep, pte, CONT_PTES);

	return 1;
}

pte_t huge_ptep_get_and_clear(struct mm_struct *mm,
			      unsigned long addr,
			      pte_t *ptep)
{
	if (!pte_valid_cont(__ptep_get(ptep)))
		return __ptep_get_and_clear(mm, addr, ptep);

	return get_clear_contig(mm, addr, ptep);
}

void huge_ptep_set_wrprotect(struct mm_struct *mm,
			     unsigned long addr,
			     pte_t *ptep)
{
	pte_t orig_pte;

	if (!pte_valid_cont(__ptep_get(ptep))) {
		__ptep_set_wrprotect(mm, addr, ptep);
		return;
	}

	ptep = contpte_align_down(ptep);
	addr = ALIGN_DOWN(addr, CONT_PTE_SIZE);

	orig_pte = pte_wrprotect(get_clear_contig_flush(mm, addr, ptep));

	__set_ptes(mm, addr, ptep, orig_pte, CONT_PTES);
}

pte_t huge_ptep_clear_flush(struct vm_area_struct *vma,
			    unsigned long addr,
			    pte_t *ptep)
{
	if (!pte_valid_cont(__ptep_get(ptep)))
		return ptep_clear_flush(vma, addr, ptep);

	return get_clear_contig_flush(vma->vm_mm, addr, ptep);
}
#endif /* TACHYUM_HAS_CONT_PTE */

void set_huge_pte_at(struct mm_struct *mm, unsigned long addr,
			    pte_t *ptep, pte_t pte, unsigned long sz)
{
#ifdef TACHYUM_HAS_CONT_PTE
	if (sz == CONT_PTE_SIZE) {
		if (!pte_present(pte)) {
			int i;

			/* migration/poison entry: same value in every slot */
			for (i = 0; i < CONT_PTES; i++, ptep++, addr += PAGE_SIZE)
				__set_pte_at(mm, addr, ptep, pte);
			return;
		}

		get_clear_contig_flush(mm, addr, ptep);
		__set_ptes(mm, addr, ptep, pte_mkcont(pte), CONT_PTES);
		return;
	}
#endif
#ifdef TACHYUM_HAS_LEAF_PMD
	if (sz == PMD_SIZE)
		set_pmd_at(mm, addr, (pmd_t*)ptep, __pmd(pte_val(pte)));
	else
#endif
#ifdef TACHYUM_HAS_LEAF_PUD
	if (sz == PUD_SIZE)
		set_pud_at(mm, addr, (pud_t*)ptep, __pud(pte_val(pte)));
	else
#endif
	//default fallback
	set_pte_at(mm, addr, ptep, pte);
}

void huge_pte_clear(struct mm_struct *mm,
		    unsigned long addr,
		    pte_t *ptep,
		    unsigned long sz)
{
#ifdef TACHYUM_HAS_CONT_PTE
	if (sz == CONT_PTE_SIZE) {
		int i;

		for (i = 0; i < CONT_PTES; i++, ptep++, addr += PAGE_SIZE)
			__pte_clear(mm, addr, ptep);
		return;
	}
#endif
#ifdef TACHYUM_HAS_LEAF_PMD
	if (sz == PMD_SIZE)
		pmd_clear((pmd_t*)ptep);
	else
#endif
#ifdef TACHYUM_HAS_LEAF_PUD
	if (sz == PUD_SIZE)
		pud_clear((pud_t*)ptep);
	else
#endif
	// default fallback
	pte_clear(mm, addr, ptep);
}
