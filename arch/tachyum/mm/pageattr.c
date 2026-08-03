// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */
#include <linux/pagewalk.h>
#include <linux/pgtable.h>
#include <linux/mm.h>
#include <linux/gfp.h>
#include <asm/tlbflush.h>
#include <asm/bitops.h>
#include <asm/set_memory.h>

struct pageattr_masks {
	pgprot_t set_mask;
	pgprot_t clear_mask;
};

static unsigned long set_pageattr_masks(unsigned long val, struct mm_walk *walk)
{
	struct pageattr_masks *masks = walk->private;
	unsigned long new_val = val;

	new_val &= ~(pgprot_val(masks->clear_mask));
	new_val |= (pgprot_val(masks->set_mask));

	return new_val;
}

static int pageattr_pgd_entry(pgd_t *pgd, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	pgd_t val = READ_ONCE(*pgd);

	if (pgd_leaf(val)) {
		val = __pgd(set_pageattr_masks(pgd_val(val), walk));
		set_pgd(pgd, val);
	}

	return 0;
}

static int pageattr_p4d_entry(p4d_t *p4d, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	p4d_t val = READ_ONCE(*p4d);

	if (p4d_leaf(val)) {
		val = __p4d(set_pageattr_masks(p4d_val(val), walk));
		set_p4d(p4d, val);
	}

	return 0;
}

static int pageattr_pud_entry(pud_t *pud, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	pud_t val = READ_ONCE(*pud);

	if (pud_leaf(val)) {
		val = __pud(set_pageattr_masks(pud_val(val), walk));
		set_pud(pud, val);
	}

	return 0;
}

static int pageattr_pmd_entry(pmd_t *pmd, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	pmd_t val = READ_ONCE(*pmd);

	if (pmd_leaf(val)) {
		val = __pmd(set_pageattr_masks(pmd_val(val), walk));
		set_pmd(pmd, val);
	}

	return 0;
}

static int pageattr_pte_entry(pte_t *pte, unsigned long addr,
			      unsigned long next, struct mm_walk *walk)
{
	pte_t val = READ_ONCE(*pte);

	val = __pte(set_pageattr_masks(pte_val(val), walk));
	set_pte(pte, val);

	return 0;
}

static int pageattr_pte_hole(unsigned long addr, unsigned long next,
			     int depth, struct mm_walk *walk)
{
	/* Nothing to do here */
	return 0;
}

static const struct mm_walk_ops pageattr_ops = {
	.pgd_entry = pageattr_pgd_entry,
	.p4d_entry = pageattr_p4d_entry,
	.pud_entry = pageattr_pud_entry,
	.pmd_entry = pageattr_pmd_entry,
	.pte_entry = pageattr_pte_entry,
	.pte_hole = pageattr_pte_hole,
};

/*
 * The linear/direct map is populated with 1G (PUD) and 2M (PMD) huge leaves
 * (see arch/tachyum/mm/init.c). Changing the attributes of a sub-range of such
 * a leaf -- e.g. set_direct_map_{invalid,default}_noflush() acting on a single
 * page, as called from vfree() of VM_FLUSH_RESET_PERMS module/BPF text -- must
 * split the enclosing huge leaf first. Otherwise the pageattr walk rewrites the
 * whole huge entry and corrupts every other page it maps (the entire 2M/1G),
 * which faults later when those pages are accessed or freed. Mirrors the riscv
 * split_linear_mapping() idiom. Splitting a range that is already page-mapped
 * (e.g. vmalloc, whose PMDs/PUDs are tables, not leaves) is a no-op.
 *
 * The all-flag prot lives in the low PAGE_SHIFT bits (VALID..S..MAI, all < 12/16
 * on tachyum), so `val & ~PAGE_MASK` preserves them (including the _PAGE_LEAF/S
 * bit) for the split child leaves; the pfn is `val >> _PAGE_PFN_SHIFT`.
 */
#if !defined(CONFIG_PGTABLE_L23_MERGE)
static int __split_linear_mapping_pmd(pud_t *pudp, unsigned long vaddr,
				      unsigned long end)
{
	pmd_t *pmdp = pmd_offset(pudp, vaddr);
	unsigned long next;

	do {
		next = pmd_addr_end(vaddr, end);

		/* The range fully covers this PMD slot -- no split needed. */
		if (next - vaddr >= PMD_SIZE &&
		    vaddr <= (vaddr & PMD_MASK) && end >= next)
			continue;

		if (pmd_leaf(READ_ONCE(*pmdp))) {
			struct page *pte_page;
			unsigned long pfn = _pmd_pfn(READ_ONCE(*pmdp));
			pgprot_t prot = __pgprot(pmd_val(READ_ONCE(*pmdp)) & ~PAGE_MASK);
			pte_t *ptep_new;
			int i;

			pte_page = alloc_page(GFP_KERNEL);
			if (!pte_page)
				return -ENOMEM;

			ptep_new = (pte_t *)page_address(pte_page);
			for (i = 0; i < PTRS_PER_PTE; ++i, ++ptep_new)
				set_pte(ptep_new, pfn_pte(pfn + i, prot));

			smp_wmb();

			set_pmd(pmdp, pfn_pmd(page_to_pfn(pte_page), PAGE_TABLE));
		}
	} while (pmdp++, vaddr = next, vaddr != end);

	return 0;
}

static int __split_linear_mapping_pud(p4d_t *p4dp, unsigned long vaddr,
				      unsigned long end)
{
	pud_t *pudp = pud_offset(p4dp, vaddr);
	unsigned long next;
	int ret;

	do {
		next = pud_addr_end(vaddr, end);

		/* The range fully covers this PUD slot -- no split needed. */
		if (next - vaddr >= PUD_SIZE &&
		    vaddr <= (vaddr & PUD_MASK) && end >= next)
			continue;

		if (pud_leaf(READ_ONCE(*pudp))) {
			struct page *pmd_page;
			unsigned long pfn = _pud_pfn(READ_ONCE(*pudp));
			pgprot_t prot = __pgprot(pud_val(READ_ONCE(*pudp)) & ~PAGE_MASK);
			pmd_t *pmdp_new;
			int i;

			pmd_page = alloc_page(GFP_KERNEL);
			if (!pmd_page)
				return -ENOMEM;

			pmdp_new = (pmd_t *)page_address(pmd_page);
			for (i = 0; i < PTRS_PER_PMD; ++i, ++pmdp_new)
				set_pmd(pmdp_new,
					pfn_pmd(pfn + ((i * PMD_SIZE) >> PAGE_SHIFT), prot));

			smp_wmb();

			set_pud(pudp, pfn_pud(page_to_pfn(pmd_page), PAGE_TABLE));
		}

		ret = __split_linear_mapping_pmd(pudp, vaddr, next);
		if (ret)
			return ret;
	} while (pudp++, vaddr = next, vaddr != end);

	return 0;
}

static int __split_linear_mapping_p4d(pgd_t *pgdp, unsigned long vaddr,
				      unsigned long end)
{
	p4d_t *p4dp = p4d_offset(pgdp, vaddr);
	unsigned long next;
	int ret;

	do {
		next = p4d_addr_end(vaddr, end);
		/* Tachyum never uses P4D (or PGD) leaves for the linear map. */
		ret = __split_linear_mapping_pud(p4dp, vaddr, next);
		if (ret)
			return ret;
	} while (p4dp++, vaddr = next, vaddr != end);

	return 0;
}

static int split_linear_mapping(unsigned long start, unsigned long end)
{
	pgd_t *pgdp = pgd_offset_k(start);
	unsigned long next, vaddr = start;
	int ret;

	do {
		next = pgd_addr_end(vaddr, end);
		ret = __split_linear_mapping_p4d(pgdp, vaddr, next);
		if (ret)
			return ret;
	} while (pgdp++, vaddr = next, vaddr != end);

	return 0;
}
#else
/*
 * CONFIG_PGTABLE_L23_MERGE uses merged 2M L2/L3 tables with per-view indexing
 * (see create_pud/pmd_mapping + pmd_view() in init.c); splitting a huge leaf
 * there needs that view-aware table allocation. Not implemented yet -- that
 * config is not currently built/validated. See #525.
 */
static inline int split_linear_mapping(unsigned long start, unsigned long end)
{
	return 0;
}
#endif /* !CONFIG_PGTABLE_L23_MERGE */

static int __set_memory(unsigned long addr, int numpages, pgprot_t set_mask,
			pgprot_t clear_mask)
{
	int ret;
	unsigned long start = addr;
	unsigned long end = start + PAGE_SIZE * numpages;
	struct pageattr_masks masks = {
		.set_mask = set_mask,
		.clear_mask = clear_mask
	};

	if (!numpages)
		return 0;

	mmap_write_lock(&init_mm);

	/*
	 * Split any huge leaf that the range only partially covers before the
	 * attribute walk, so we touch exactly [start, end) and not the whole
	 * enclosing huge page (see split_linear_mapping() above).
	 */
	ret = split_linear_mapping(start, end);
	if (ret)
		goto unlock;

	ret = walk_page_range_novma(&init_mm, start, end, &pageattr_ops, NULL,
				    &masks);
unlock:
	mmap_write_unlock(&init_mm);

	/*
	 * A split may have replaced a mapping larger than [start, end), so the
	 * stale huge-page translation must be flushed everywhere, not just the
	 * requested range.
	 */
	flush_tlb_all();

	return ret;
}

int set_memory_ro(unsigned long addr, int numpages)
{
	return __set_memory(addr, numpages, __pgprot(_PAGE_READ),
			    __pgprot(_PAGE_WRITE));
}

int set_memory_rw(unsigned long addr, int numpages)
{
	return __set_memory(addr, numpages, __pgprot(_PAGE_READ | _PAGE_WRITE),
			    __pgprot(0));
}

int set_memory_x(unsigned long addr, int numpages)
{
	return __set_memory(addr, numpages, __pgprot(_PAGE_EXEC), __pgprot(0));
}

int set_memory_nx(unsigned long addr, int numpages)
{
	return __set_memory(addr, numpages, __pgprot(0), __pgprot(_PAGE_EXEC));
}

int set_direct_map_invalid_noflush(struct page *page)
{
	return __set_memory((unsigned long)page_address(page), 1,
			    __pgprot(0), __pgprot(_PAGE_PRESENT));
}

int set_direct_map_default_noflush(struct page *page)
{
	return __set_memory((unsigned long)page_address(page), 1,
			    PAGE_KERNEL, __pgprot(_PAGE_EXEC));
}

#ifdef CONFIG_DEBUG_PAGEALLOC
void __kernel_map_pages(struct page *page, int numpages, int enable)
{
	if (!debug_pagealloc_enabled())
		return;

	if (enable)
		__set_memory((unsigned long)page_address(page), numpages,
			     __pgprot(_PAGE_PRESENT), __pgprot(0));
	else
		__set_memory((unsigned long)page_address(page), numpages,
			     __pgprot(0), __pgprot(_PAGE_PRESENT));
}
#endif
