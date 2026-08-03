
#ifndef _ASM_TACHYUM_PGTABLE_PMD_H
#define _ASM_TACHYUM_PGTABLE_PMD_H

#ifndef __ASSEMBLY__

/* PMD level */
typedef struct {
	unsigned long pmd;
} pmd_t;

#if defined(CONFIG_PGTABLE_L23_MERGE)
#define PTRS_PER_PMD  ((SZ_2M) / sizeof(pmd_t))
#else
#define PTRS_PER_PMD  ((PAGE_SIZE) / sizeof(pmd_t))
#endif

#define pmd_ERROR(e) \
	pr_err("%s:%d: bad pmd %016lx.\n", __FILE__, __LINE__, pmd_val(e))

#define pmd_index(addr) (((addr) >> PMD_SHIFT) & (PTRS_PER_PMD - 1))


#define pmd_val(x) ((x).pmd)
#define __pmd(x) ((pmd_t) { (x) })

static inline pmd_t pfn_pmd(unsigned long pfn, pgprot_t prot)
{
	return __pmd((pfn << _PAGE_PFN_SHIFT) | pgprot_val(prot));
}

static inline unsigned long _pmd_pfn(pmd_t pmd)
{
	return (pmd_val(pmd) >> _PAGE_PFN_SHIFT);
}

static inline int pmd_present(pmd_t pmd)
{
	/*
	 * Checking for _PAGE_LEAF is needed too: when a huge pmd is
	 * invalidated (pmd_mkinvalid(), e.g. from pmdp_invalidate() during
	 * a THP split) only the VALID bit is cleared, while _PAGE_LEAF stays
	 * set. Without testing _PAGE_LEAF such a pmd would look non-present,
	 * and a lockless walker (GUP-fast, pagewalk) that sees !pmd_none() &&
	 * !pmd_present() would mis-decode it as a swap/migration entry.
	 * Swap pmds keep bits 2..6 (which include _PAGE_LEAF, bit 6) zero, so
	 * they are still correctly reported as non-present here.
	 */
	return (pmd_val(pmd) & (_PAGE_PRESENT | _PAGE_LEAF));
}

static inline int native_pmd_none(pmd_t pmd)
{
	return (pmd_val(pmd) == 0);
}

static inline int pmd_none(pmd_t pmd)
{
	return native_pmd_none(pmd);
}

static inline int pmd_bad(pmd_t pmd)
{
	/*
	 * A leaf (huge) pmd is not a pointer to a PTE table, so it must be
	 * reported bad: pmd_none_or_clear_bad() and the generic page-table
	 * walkers rely on this to avoid descending into a huge mapping as if
	 * it were a table (cf. riscv/arm64).
	 */
	return !pmd_present(pmd) || (pmd_val(pmd) & _PAGE_LEAF);
}

static inline void set_pmd(pmd_t *pmdp, pmd_t pmd)
{
#ifdef CONFIG_TACHYUM_PTE_STATS
	u64 stat_idx = 0;
	stat_idx = pgtable_stat_idx(pmd_val(*pmdp), pmd_val(pmd));
	inc_cpu_stat(pw_level[1].data[stat_idx]);
#endif

	WRITE_ONCE(*pmdp, pmd);
}

static inline void pmd_clear(pmd_t *pmdp)
{
	set_pmd(pmdp, __pmd(0));
}

static inline unsigned long pmd_page_vaddr(pmd_t pmd)
{
	return (unsigned long)pfn_to_virt(pmd_val(pmd) >> _PAGE_PFN_SHIFT);
}

static inline struct page *pmd_page(pmd_t pmd)
{
	return pfn_to_page(pmd_val(pmd) >> _PAGE_PFN_SHIFT);
}

#endif /* __ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_PMD_H */
