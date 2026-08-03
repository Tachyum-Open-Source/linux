#ifndef _ASM_TACHYUM_PGTABLE_P4D_H
#define _ASM_TACHYUM_PGTABLE_P4D_H

#ifndef __ASSEMBLY__

#ifndef __PAGETABLE_P4D_FOLDED
/* P4D level */
typedef struct {
	unsigned long p4d;
} p4d_t;

#define PTRS_PER_P4D  (PAGE_SIZE / sizeof(p4d_t))

#define p4d_ERROR(e) \
	pr_err("%s:%d: bad p4d %016lx.\n", __FILE__, __LINE__, p4d_val(e))

#define p4d_index(addr) (((addr) >> P4D_SHIFT) & (PTRS_PER_P4D - 1))

#define p4d_val(x) ((x).p4d)
#define __p4d(x) ((p4d_t) { (x) })
#endif /* __PAGETABLE_P4D_FOLDED */

static inline p4d_t pfn_p4d(unsigned long pfn, pgprot_t prot)
{
	return __p4d((pfn << _PAGE_PFN_SHIFT) | pgprot_val(prot));
}

static inline unsigned long _p4d_pfn(p4d_t p4d)
{
	return (p4d_val(p4d) >> _PAGE_PFN_SHIFT);
}

static inline int p4d_present(p4d_t p4d)
{
	if (pgtable_l4_enabled)
		return (p4d_val(p4d) & _PAGE_PRESENT);
	return 1;
}

static inline int native_p4d_none(p4d_t p4d)
{
	if (pgtable_l4_enabled)
		return (p4d_val(p4d) == 0);
	return 0;
}

static inline int p4d_none(p4d_t p4d)
{
	if (pgtable_l4_enabled)
		return native_p4d_none(p4d);
	return 0;
}

static inline int p4d_bad(p4d_t p4d)
{
	if (pgtable_l4_enabled)
		return !p4d_present(p4d);
	return 0;
}

static inline void set_p4d(p4d_t *p4dp, p4d_t p4d)
{
	if (pgtable_l4_enabled)
		WRITE_ONCE(*p4dp, p4d);
	else
		set_pud((pud_t *)p4dp, (pud_t){ p4d_val(p4d) });
}

static inline void p4d_clear(p4d_t *p4dp)
{
	if (pgtable_l4_enabled)
		set_p4d(p4dp, __p4d(0));
}

static inline unsigned long p4d_page_vaddr(p4d_t p4d)
{
	return (unsigned long)pfn_to_virt(p4d_val(p4d) >> _PAGE_PFN_SHIFT);
}

static inline pud_t *p4d_pgtable(p4d_t p4d)
{
	if (pgtable_l4_enabled)
		return (pud_t *)pfn_to_virt(p4d_val(p4d) >> _PAGE_PFN_SHIFT);

	return (pud_t*)pud_pgtable((pud_t){ p4d_val(p4d) });
}

static inline struct page *p4d_page(p4d_t p4d)
{
	return pfn_to_page(p4d_val(p4d) >> _PAGE_PFN_SHIFT);
}

#define pud_offset pud_offset
static inline pud_t *pud_offset(p4d_t *p4d, unsigned long addr)
{
	if (pgtable_l4_enabled)
		return (pud_t *)p4d_page_vaddr(*p4d) + pud_index(addr);

	return (pud_t *)p4d;
}

#endif /* __ASSEMBLY__ */
#endif /* _ASM_TACHYUM_PGTABLE_P4D_H */
