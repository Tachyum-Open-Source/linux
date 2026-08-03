/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_TACHYUM_HUGETLB_H
#define _ASM_TACHYUM_HUGETLB_H

#include <asm/page.h>

#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)

/*
 * A CONT_PTE_SIZE hugepage is CONT_PTES last-level PTEs carrying the C bit;
 * PMD/PUD hugepages get _PAGE_LEAF from the prot bits already.
 */
static inline pte_t arch_make_huge_pte(pte_t entry, unsigned int shift, vm_flags_t flags)
{
	if (shift == CONT_PTE_SHIFT)
		entry = pte_mkcont(entry);

	return entry;
}
#define arch_make_huge_pte arch_make_huge_pte

#endif

#define __HAVE_ARCH_HUGE_SET_HUGE_PTE_AT
void set_huge_pte_at(struct mm_struct *mm,
		     unsigned long addr, pte_t *ptep, pte_t pte,
		     unsigned long sz);

#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)
/*
 * These ops get no 'size' argument, so the cont configs must override the
 * single-PTE generic fallbacks with cont-block-aware versions.  In non-cont
 * configs the generic fallbacks are fine: PMD/PUD leaf entries share the
 * PTE format, so the single-entry atomics operate on them correctly.
 */
#define __HAVE_ARCH_HUGE_PTEP_SET_ACCESS_FLAGS
int huge_ptep_set_access_flags(struct vm_area_struct *vma,
			       unsigned long addr, pte_t *ptep,
			       pte_t pte, int dirty);

#define __HAVE_ARCH_HUGE_PTEP_GET_AND_CLEAR
pte_t huge_ptep_get_and_clear(struct mm_struct *mm,
			      unsigned long addr, pte_t *ptep);

#define __HAVE_ARCH_HUGE_PTEP_SET_WRPROTECT
void huge_ptep_set_wrprotect(struct mm_struct *mm,
			     unsigned long addr, pte_t *ptep);

#define __HAVE_ARCH_HUGE_PTEP_CLEAR_FLUSH
pte_t huge_ptep_clear_flush(struct vm_area_struct *vma,
			    unsigned long addr, pte_t *ptep);
#endif

#define __HAVE_ARCH_HUGE_PTE_CLEAR
void huge_pte_clear(struct mm_struct *mm, unsigned long addr,
		    pte_t *ptep, unsigned long sz);

//Note: Not nececessary, won't touch incorrect stats
//#define __HAVE_ARCH_HUGE_PTEP_GET
//pte_t huge_ptep_get(pte_t *ptep);

#define __HAVE_ARCH_FLUSH_HUGETLB_TLB_RANGE
static inline void flush_hugetlb_tlb_range(struct vm_area_struct *vma,
					   unsigned long start,
					   unsigned long end)
{
	switch (huge_page_size(hstate_vma(vma))) {
#ifdef TACHYUM_HAS_LEAF_PUD
		case PUD_SIZE:
			flush_pud_tlb_range(vma, start, end);
			break;
#endif
		case PMD_SIZE:
			flush_pmd_tlb_range(vma, start, end);
			break;
#ifdef CONFIG_TACHYUM_CONTINUOUS_PAGES
		case CONT_PTE_SIZE:
			__flush_tlb_range(vma, start, end,
					  CONT_PTE_SIZE, PURGE_SZ_1);
			break;
#endif
		default:
			flush_tlb_range(vma, start, end);
			break;
	}
	inc_cpu_stat(flush_hugetlb_tlb_range);
}

#include <asm-generic/hugetlb.h>

#endif /* _ASM_TACHYUM_HUGETLB_H */
