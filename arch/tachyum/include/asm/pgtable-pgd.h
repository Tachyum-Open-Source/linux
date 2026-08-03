#ifndef _ASM_TACHYUM_PGTABLE_PGD_H
#define _ASM_TACHYUM_PGTABLE_PGD_H

#ifndef __ASSEMBLY__

/* PGDIR level */
#define EARLY_PTRS_PER_PGDIR (PAGE_SIZE / sizeof(pgd_t))
#ifndef PTRS_PER_PGDIR
#define PTRS_PER_PGDIR (EARLY_PTRS_PER_PGDIR)
#endif

#define pgd_ERROR(e) \
	pr_err("%s:%d: bad pgd %016lx.\n", __FILE__, __LINE__, pgd_val(e))

#define pgd_index(addr) (((addr) >> PGDIR_SHIFT) & (PTRS_PER_PGDIR - 1))

static inline pgd_t pfn_pgd(unsigned long pfn, pgprot_t prot)
{
	return __pgd((pfn << _PAGE_PFN_SHIFT) | pgprot_val(prot));
}

static inline unsigned long _pgd_pfn(pgd_t pgd)
{
	return (pgd_val(pgd) >> _PAGE_PFN_SHIFT);
}

static inline int native_pgd_none(pgd_t pgd)
{
	return (pgd_val(pgd) == 0);
}

static inline pgd_t *pgd_offset(const struct mm_struct *mm, unsigned long addr)
{
	return (mm->pgd + pgd_index(addr));
}

#ifndef __PAGETABLE_P4D_FOLDED

static inline int pgd_present(pgd_t pgd)
{
	if (pgtable_l5_enabled)
		return (pgd_val(pgd) & _PAGE_PRESENT);
	return 1;
}

static inline int pgd_none(pgd_t pgd)
{
	if (pgtable_l5_enabled)
		return native_pgd_none(pgd);
	return 0;
}

static inline int pgd_bad(pgd_t pgd)
{
	if (pgtable_l5_enabled)
		return !pgd_present(pgd);
	return 0;
}

static inline void set_pgd(pgd_t *pgdp, pgd_t pgd)
{
	if (pgtable_l5_enabled)
		WRITE_ONCE(*pgdp, pgd);
	else
		set_p4d((p4d_t *)pgdp, (p4d_t){ pgd_val(pgd) });
}

static inline void pgd_clear(pgd_t *pgdp)
{
	if (pgtable_l5_enabled)
		set_pgd(pgdp, __pgd(0));
}

static inline unsigned long pgd_page_vaddr(pgd_t pgd)
{
	return (unsigned long)pfn_to_virt(pgd_val(pgd) >> _PAGE_PFN_SHIFT);
}

static inline struct page *pgd_page(pgd_t pgd)
{
	return pfn_to_page(pgd_val(pgd) >> _PAGE_PFN_SHIFT);
}

#define p4d_offset p4d_offset
static inline p4d_t * p4d_offset(pgd_t *pgd, unsigned long addr)
{
	if (pgtable_l5_enabled)
		return (p4d_t *)pgd_page_vaddr(*pgd) + p4d_index(addr);

	return (p4d_t *)pgd;
}

#endif

#endif /* __ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_PGD_H */
