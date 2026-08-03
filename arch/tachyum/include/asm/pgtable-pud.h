
#ifndef _ASM_TACHYUM_PGTABLE_PUD_H
#define _ASM_TACHYUM_PGTABLE_PUD_H

#ifndef __ASSEMBLY__

#ifndef __PAGETABLE_PUD_FOLDED
/* PUD level */
typedef struct {
	unsigned long pud;
} pud_t;

#define PTRS_PER_PUD  (PAGE_SIZE / sizeof(pud_t))

#define pud_ERROR(e) \
	pr_err("%s:%d: bad pud %016lx.\n", __FILE__, __LINE__, pud_val(e))

#define pud_index(addr) (((addr) >> PUD_SHIFT) & (PTRS_PER_PUD - 1))

#define pud_val(x) ((x).pud)
#define __pud(x) ((pud_t) { (x) })
#endif /* __PAGETABLE_PUD_FOLDED */

/* PUD level */

static inline pud_t pfn_pud(unsigned long pfn, pgprot_t prot)
{
	return __pud((pfn << _PAGE_PFN_SHIFT) | pgprot_val(prot));
}

static inline unsigned long _pud_pfn(pud_t pud)
{
	return (pud_val(pud) >> _PAGE_PFN_SHIFT);
}

static inline int pud_present(pud_t pud)
{
	return (pud_val(pud) & _PAGE_PRESENT);
}

static inline int native_pud_none(pud_t pud)
{
	return (pud_val(pud) == 0);
}

static inline int pud_none(pud_t pud)
{
	return native_pud_none(pud);
}

static inline int pud_bad(pud_t pud)
{
	/* A leaf (1G huge) pud is not a table pointer; report it bad. */
	return !pud_present(pud) || (pud_val(pud) & _PAGE_LEAF);
}

static inline void set_pud(pud_t *pudp, pud_t pud)
{
#ifdef CONFIG_TACHYUM_PTE_STATS
	u64 stat_idx = 0;
	stat_idx = pgtable_stat_idx(pud_val(*pudp), pud_val(pud));
	inc_cpu_stat(pw_level[2].data[stat_idx]);
#endif

	WRITE_ONCE(*pudp, pud);
}

static inline void pud_clear(pud_t *pudp)
{
	set_pud(pudp, __pud(0));
}

static inline unsigned long pud_page_vaddr(pud_t pud)
{
	return (unsigned long)pfn_to_virt(pud_val(pud) >> _PAGE_PFN_SHIFT);
}

static inline pmd_t *pud_pgtable(pud_t pud)
{
	return (pmd_t *)pfn_to_virt(pud_val(pud) >> _PAGE_PFN_SHIFT);
}

static inline struct page *pud_page(pud_t pud)
{
	return pfn_to_page(pud_val(pud) >> _PAGE_PFN_SHIFT);
}

#endif /* __ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_PUD_H */
