#ifndef _ASM_TACHYUM_CONTPTE_H
#define _ASM_TACHYUM_CONTPTE_H

#include <linux/page_table_check.h>
// NOTE: based on Arm64 code

#if defined(CONFIG_TACHYUM_SUPER_PAGE_32M)
#define CONT_PTE_SHIFT		(9 + PAGE_SHIFT)
#else
#define CONT_PTE_SHIFT		(5 + PAGE_SHIFT)
#endif
#define CONT_PTES		(1 << (CONT_PTE_SHIFT - PAGE_SHIFT))
#define CONT_PTE_SIZE		(CONT_PTES * PAGE_SIZE)
#define CONT_PTE_MASK		(~(CONT_PTE_SIZE - 1))

#define pte_cont_addr_end(addr, end)						\
({	unsigned long __boundary = ((addr) + CONT_PTE_SIZE) & CONT_PTE_MASK;	\
	(__boundary - 1 < (end) - 1) ? __boundary : (end);			\
})

//TODO: pgprot_val
#define pte_cont(pte)		(!!(pte_val(pte) & TACHYUM_PTE_C_MASK))
#define pte_valid_cont(pte)	(pte_present(pte) && pte_cont(pte))

// return how many remaining PTEs are part of cluster
#define pte_batch_hint pte_batch_hint
static inline unsigned int pte_batch_hint(pte_t *ptep, pte_t pte)
{
	if (!pte_valid_cont(pte))
		return 1;

	return CONT_PTES - (((unsigned long)ptep / sizeof(pte_t)) & (CONT_PTES - 1));
}

/* __ptep_get() is defined unconditionally in asm/pgtable.h (raw single read). */

static inline pte_t *contpte_align_down(pte_t *ptep)
{
	return PTR_ALIGN_DOWN(ptep, sizeof(*ptep) * CONT_PTES);
}

// RiscV code
static inline void __set_ptes(struct mm_struct *mm, unsigned long addr,
		pte_t *ptep, pte_t pteval, unsigned int nr)
{
	page_table_check_ptes_set(mm, ptep, pteval, nr);

	for (;;) {
		__set_pte_at(mm, addr, ptep, pteval);
		if (--nr == 0)
			break;
		ptep++;
		pte_val(pteval) += 1 << _PAGE_PFN_SHIFT;
	}
}

/* flush_tlb_range() takes a vma, not a mm, and can care about flags */
#define TLB_FLUSH_VMA(mm,flags) { .vm_mm = (mm), .vm_flags = (flags) }


extern void __contpte_try_fold(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, pte_t pte);
extern void __contpte_try_unfold(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, pte_t pte);

static inline pte_t pte_mkcont(pte_t pte)
{
	return __pte(pte_val(pte) | TACHYUM_PTE_C_MASK | _PAGE_LEAF);
}

static inline pte_t pte_mknoncont(pte_t pte)
{
	return __pte(pte_val(pte) & ~TACHYUM_PTE_C_MASK);
}

static __always_inline void contpte_try_fold(struct mm_struct *mm,
				unsigned long addr, pte_t *ptep, pte_t pte)
{
	/*
	 * Only bother trying if both the virtual and physical addresses are
	 * aligned and correspond to the last entry in a contig range. The core
	 * code mostly modifies ranges from low to high, so this is the likely
	 * the last modification in the contig range, so a good time to fold.
	 * We can't fold special mappings, because there is no associated folio.
	 */

	const unsigned long contmask = CONT_PTES - 1;
	bool valign = ((addr >> PAGE_SHIFT) & contmask) == contmask;

	if (unlikely(valign)) {
		bool palign = (pte_pfn(pte) & contmask) == contmask;

		if (unlikely(palign &&
		    pte_present(pte) && !pte_cont(pte) && !pte_special(pte)))
			__contpte_try_fold(mm, addr, ptep, pte);
	}
}

static __always_inline void contpte_try_unfold(struct mm_struct *mm,
				unsigned long addr, pte_t *ptep, pte_t pte)
{
	if (unlikely(pte_valid_cont(pte)))
		__contpte_try_unfold(mm, addr, ptep, pte);
}



void contpte_set_ptes(struct mm_struct *mm, unsigned long addr,
					pte_t *ptep, pte_t pte, unsigned int nr);

#define set_ptes set_ptes
static __always_inline void set_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, pte_t pte, unsigned int nr)
{
	/*
	 * Only strip the C (cont) bit from a *present* mapping: a fresh
	 * mapping starts unfolded and is only re-folded explicitly below.
	 *
	 * A non-present entry (swap/migration/hwpoison marker) must be stored
	 * verbatim.  On Prodigy the C bit is bit 12 (TACHYUM_PTE_C_SHIFT),
	 * which is exactly __SWP_OFFSET_SHIFT -- i.e. bit 0 of the swap
	 * offset.  A migration entry stores its pfn in that offset, so
	 * unconditionally clearing bit 12 would flip an odd pfn to the
	 * neighbouring (even) page.  pfn_swap_entry_folio() would then return
	 * the wrong, unlocked folio and trip
	 * BUG_ON(is_migration_entry(entry) && !folio_test_locked(folio)).
	 *
	 * arm64, from which this contpte code is ported, clears its cont bit
	 * unconditionally too, but there PTE_CONT (bit 52) sits above any real
	 * swap-offset value, so the clear is a no-op on swap entries.  Here it
	 * is not, so gate it on pte_present().
	 */
	if (pte_present(pte))
		pte = pte_mknoncont(pte);

	if (likely(nr == 1)) {
		contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
		__set_ptes(mm, addr, ptep, pte, 1);
		contpte_try_fold(mm, addr, ptep, pte);
	} else {
		contpte_set_ptes(mm, addr, ptep, pte, nr);
	}
}
#define set_pte_at(mm, addr, ptep, pte) set_ptes(mm, addr, ptep, pte, 1)

pte_t contpte_ptep_get(pte_t *ptep, pte_t orig_pte);

void contpte_clear_full_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr, int full);
pte_t contpte_get_and_clear_full_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr, int full);
void contpte_wrprotect_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr);
void contpte_clear_young_dirty_ptes(struct vm_area_struct *vma,
				unsigned long addr, pte_t *ptep,
				unsigned int nr, cydp_t flags);

int contpte_ptep_test_and_clear_young(struct vm_area_struct *vma, unsigned long addr, pte_t *ptep);

int contpte_ptep_clear_flush_young(struct vm_area_struct *vma, unsigned long addr, pte_t *ptep);

int contpte_ptep_set_access_flags(struct vm_area_struct *vma, unsigned long addr, pte_t *ptep, pte_t entry, int dirty);

#endif /* _ASM_TACHYUM_CONTPTE_H */
