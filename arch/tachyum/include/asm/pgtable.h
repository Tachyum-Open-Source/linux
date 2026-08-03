/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_PGTABLE_H
#define _ASM_TACHYUM_PGTABLE_H

#ifndef __ASSEMBLY__
#include <linux/mmzone.h>
#include <asm/pgtable-bits.h>
#include <asm/csr.h>
#include <asm/page.h>
#include <linux/mm_types.h>
#include <linux/const.h>
#include <linux/sizes.h>

// only because of 'inc_cpu_stat'
#include <asm/hardirq.h>

#define VA_VALID_MASK   ((1ul << VA_BITS) - 1)

/* MODULES */
#define MODULES_VSIZE   (SZ_128M)
#define MODULES_END     (PAGE_OFFSET - 1)
#define MODULES_VADDR   (PAGE_OFFSET - MODULES_VSIZE)

#if defined(CONFIG_BPF_JIT)
/* JIT */
#define BPF_JIT_REGION_SIZE     (SZ_64M)
#define BPF_JIT_REGION_START    (BPF_JIT_REGION_END - BPF_JIT_REGION_SIZE)
#define BPF_JIT_REGION_END      (MODULES_VADDR)
/* VMALLOC is expected below the Kernel code */
#define VMALLOC_SIZE    ((KERN_VIRT_SIZE >> 1) - MODULES_VSIZE - BPF_JIT_REGION_SIZE)
#define VMALLOC_END     (BPF_JIT_REGION_START - 1)
#define VMALLOC_START   (BPF_JIT_REGION_START - VMALLOC_SIZE)
#else
/* VMALLOC is expected below the Kernel code */
#define VMALLOC_SIZE    ((KERN_VIRT_SIZE >> 1) - MODULES_VSIZE)
#define VMALLOC_END     (MODULES_VADDR - 1)
#define VMALLOC_START   (MODULES_VADDR - VMALLOC_SIZE)
#endif

#if defined(CONFIG_SPARSEMEM_VMEMMAP)

/* VMEMMAP */
#define VMEMMAP_SHIFT   (VA_BITS - PAGE_SHIFT - 1 + STRUCT_PAGE_MAX_SHIFT)
#define VMEMMAP_SIZE    BIT(VMEMMAP_SHIFT)
#define VMEMMAP_END     (VMALLOC_START - 1)
#define VMEMMAP_START   (VMALLOC_START - VMEMMAP_SIZE)
#define vmemmap         ((struct page *)VMEMMAP_START)

/* PCI_IO is mapped below VMEMMAP, required by PCI_IOBASE */
#define PCI_IO_SIZE     SZ_16M
#define PCI_IO_END      VMEMMAP_START
#define PCI_IO_START    (PCI_IO_END - PCI_IO_SIZE)

#else /* CONFIG_SPARSEMEM_VMEMMAP */

/* PCI_IO is mapped below VMALLOC, required by PCI_IOBASE */
#define PCI_IO_SIZE     SZ_16M
#define PCI_IO_END      VMALLOC_START
#define PCI_IO_START    (PCI_IO_END - PCI_IO_SIZE)

#endif /* !CONFIG_SPARSEMEM_VMEMMAP */

/* FIXADDR is placed below PCI_IO */
#define FIXADDR_SIZE    (__end_of_fixed_addresses * PAGE_SIZE)
#define FIXADDR_TOP     (PCI_IO_START)
#define FIXADDR_START   (FIXADDR_TOP - FIXADDR_SIZE)

/* Range of KUMMU top level */
#define TASK_SIZE (PGDIR_SIZE * PTRS_PER_PGDIR)

#ifdef CONFIG_TACHYUM_PTE_STATS
#define T_PTE_IS_LEAF(raw)	(((TACHYUM_PTE_S_MASK | TACHYUM_PTE_VALID_MASK) & (raw)) == (TACHYUM_PTE_S_MASK | TACHYUM_PTE_VALID_MASK))
#define T_PTE_IS_CLEAR(raw)	((raw) == 0UL)
#define T_PTE_IS_SWAP(raw)	(((TACHYUM_PTE_VALID_MASK | _PAGE_SWP_EXCLUSIVE) & (raw)) == (_PAGE_SWP_EXCLUSIVE))
#define T_PTE_IS_TABLE(raw)	(((TACHYUM_PTE_S_MASK | TACHYUM_PTE_VALID_MASK) & (raw)) == (TACHYUM_PTE_VALID_MASK))

#define PGSTAT_OTHER 0
#define PGSTAT_LEAF 1
#define PGSTAT_CLEAR 2
#define PGSTAT_SWAP 3
#define PGSTAT_TABLE 4

static inline u64 pgtable_stat_idx(u64 prev_pte, u64 new_pte)
{
	u64 stat_idx = 0;

	stat_idx |= T_PTE_IS_LEAF(new_pte) ? PGSTAT_LEAF : 0;
	stat_idx |= T_PTE_IS_CLEAR(new_pte) ? PGSTAT_CLEAR : 0;
	stat_idx |= T_PTE_IS_SWAP(new_pte) ? PGSTAT_SWAP : 0;
	stat_idx |= T_PTE_IS_TABLE(new_pte) ? PGSTAT_TABLE : 0;

	stat_idx |= (T_PTE_IS_LEAF(prev_pte) ? PGSTAT_LEAF : 0) << 3;
	stat_idx |= (T_PTE_IS_CLEAR(prev_pte) ? PGSTAT_CLEAR : 0) << 3;
	stat_idx |= (T_PTE_IS_SWAP(prev_pte) ? PGSTAT_SWAP : 0) << 3;
	stat_idx |= (T_PTE_IS_TABLE(prev_pte) ? PGSTAT_TABLE : 0) << 3;

	//NOTE: Don't forget to update 'pw_level'
	BUG_ON(stat_idx >= (5*8));

	return stat_idx;
}
#endif /* CONFIG_TACHYUM_PTE_STATS */

#endif /* !__ASSEMBLY__ */

#include <linux/const.h>

#if CONFIG_PGTABLE_LEVELS == 5
#include <asm/pgtable-5.h>
#elif CONFIG_PGTABLE_LEVELS == 4
#include <asm/pgtable-4.h>
#elif CONFIG_PGTABLE_LEVELS == 3
#include <asm/pgtable-3.h>
#else
#error "Unsupported number of PGTABLE_LEVELS"
#endif


#ifndef __ASSEMBLY__

#define __HAVE_ARCH_FLUSH_PMD_TLB_RANGE
#define flush_pmd_tlb_range(vma, addr, end)	__flush_pmd_tlb_range(vma, addr, end)
#define flush_pud_tlb_range(vma, addr, end)	__flush_pud_tlb_range(vma, addr, end)

/* Number of PGD entries that a user-mode program can use */
#define USER_PTRS_PER_PGD   (TASK_SIZE / PGDIR_SIZE)
#define FIRST_USER_ADDRESS  0

/* Page protection bits */
#define _PAGE_BASE		(_PAGE_LEAF | _PAGE_PRESENT | _PAGE_ACCESSED | _PAGE_ATTR_MEMORY)

#define PAGE_NONE		__pgprot(_PAGE_BASE)
#define PAGE_READ		__pgprot(_PAGE_BASE | _PAGE_READ)
#define PAGE_WRITE		__pgprot(_PAGE_BASE | _PAGE_READ | _PAGE_WRITE)
#define PAGE_EXEC		__pgprot(_PAGE_BASE | _PAGE_EXEC)
#define PAGE_READ_EXEC		__pgprot(_PAGE_BASE | _PAGE_READ | _PAGE_EXEC)
#define PAGE_WRITE_EXEC		__pgprot(_PAGE_BASE | _PAGE_READ |	\
					 _PAGE_EXEC | _PAGE_WRITE)

#define PAGE_COPY		PAGE_READ
#define PAGE_COPY_EXEC		PAGE_EXEC
#define PAGE_COPY_READ_EXEC	PAGE_READ_EXEC
#define PAGE_SHARED		PAGE_WRITE
#define PAGE_SHARED_EXEC	PAGE_WRITE_EXEC

#if defined(CONFIG_TACHYUM_CLEAR_KERNEL_MA_PTE)
#define _PAGE_KERNEL_BASE	(_PAGE_READ \
				| _PAGE_WRITE \
				| _PAGE_PRESENT \
				| _PAGE_LEAF)
#else
#define _PAGE_KERNEL_BASE	(_PAGE_READ \
				| _PAGE_WRITE \
				| _PAGE_PRESENT \
				| _PAGE_ACCESSED \
				| _PAGE_DIRTY \
				| _PAGE_LEAF)
#endif

#define PAGE_KERNEL		__pgprot(_PAGE_KERNEL_BASE | _PAGE_READ | _PAGE_WRITE | _PAGE_ATTR_MEMORY)
#define PAGE_KERNEL_READ	__pgprot(_PAGE_KERNEL_BASE | _PAGE_READ | _PAGE_ATTR_MEMORY)
#define PAGE_KERNEL_EXEC	__pgprot(_PAGE_KERNEL_BASE | _PAGE_READ | _PAGE_WRITE | _PAGE_EXEC | _PAGE_ATTR_MEMORY)
#define PAGE_KERNEL_READ_EXEC	__pgprot(_PAGE_KERNEL_BASE | _PAGE_READ | _PAGE_EXEC | _PAGE_ATTR_MEMORY)
#define _PAGE_IO		__pgprot(_PAGE_KERNEL_BASE | _PAGE_READ | _PAGE_WRITE | _PAGE_ATTR_IO)

#define PAGE_TABLE		__pgprot(_PAGE_TABLE)
#if defined(CONFIG_PGTABLE_L23_MERGE)
#define PAGE_TABLE_PUD		__pgprot(_PAGE_TABLE_PUD)
#endif

/*
 * Override the memory attribute so driver/userspace MMIO mapped through
 * remap_pfn_range() (PCI resource mmap, /dev/mem, DRM, framebuffers, ...)
 * gets an uncached mapping instead of the default write-back one.  Without
 * these the generic no-op fallbacks in <linux/pgtable.h> leave such mappings
 * cacheable, causing lost/reordered device accesses.
 *
 * pgprot_noncached() -> DEVICE (strongly ordered MMIO, same attr as ioremap);
 * pgprot_device() falls back to pgprot_noncached().
 * pgprot_writecombine() -> UNCACHEABLE (allows write combining, e.g. for
 * framebuffers).
 */
#define pgprot_noncached pgprot_noncached
static inline pgprot_t pgprot_noncached(pgprot_t _prot)
{
	unsigned long prot = pgprot_val(_prot);

	prot &= ~_PAGE_ATTR_MASK;
	prot |= _PAGE_ATTR_IO;

	return __pgprot(prot);
}

#define pgprot_writecombine pgprot_writecombine
static inline pgprot_t pgprot_writecombine(pgprot_t _prot)
{
	unsigned long prot = pgprot_val(_prot);

	prot &= ~_PAGE_ATTR_MASK;
	prot |= _PAGE_ATTR_WC;

	return __pgprot(prot);
}

extern pgd_t swapper_pg_dir[];
extern pgd_t reserved_pg_dir[];

/* MAP_PRIVATE permissions: xwr (copy-on-write) */
#define __P000	PAGE_NONE
#define __P001	PAGE_READ
#define __P010	PAGE_COPY
#define __P011	PAGE_COPY
#define __P100	PAGE_EXEC
#define __P101	PAGE_READ_EXEC
#define __P110	PAGE_COPY_EXEC
#define __P111	PAGE_COPY_READ_EXEC

/* MAP_SHARED permissions: xwr */
#define __S000	PAGE_NONE
#define __S001	PAGE_READ
#define __S010	PAGE_SHARED
#define __S011	PAGE_SHARED
#define __S100	PAGE_EXEC
#define __S101	PAGE_READ_EXEC
#define __S110	PAGE_SHARED_EXEC
#define __S111	PAGE_SHARED_EXEC

#define PTRS_PER_PTE  (PAGE_SIZE / sizeof(pte_t))

/*
 * ZERO_PAGE is a global shared page that is always zero,
 * used for zero-mapped memory areas, etc.
 */
extern unsigned long empty_zero_page[PAGE_SIZE / sizeof(unsigned long)];
#define ZERO_PAGE(vaddr)	(virt_to_page(empty_zero_page))



/* Commit new configuration to MMU hardware */
static inline void update_mmu_cache(struct vm_area_struct *vma,
	unsigned long address, pte_t *ptep)
{
}

/* Commit new configuration to MMU hardware */
static inline void update_mmu_cache_range(struct vm_fault *vmf,
		struct vm_area_struct *vma, unsigned long address,
		pte_t *ptep, unsigned int nr)
{
	//TODO: check me
#if 0
	while (nr--)
		local_flush_tlb_page(address + nr * PAGE_SIZE);
#endif
}
#define update_mmu_cache(vma, addr, ptep) \
	update_mmu_cache_range(NULL, vma, addr, ptep, 1)

#define __HAVE_ARCH_PTE_SAME
static inline int pte_same(pte_t pte_a, pte_t pte_b)
{
	return pte_val(pte_a) == pte_val(pte_b);
}

/*
 * Certain architectures need to do special things when PTEs within
 * a page table are directly modified.  Thus, the following hook is
 * made available.
 */
static inline void set_pte(pte_t *ptep, pte_t pteval)
{
#ifdef CONFIG_TACHYUM_PTE_STATS
	u64 stat_idx = 0;
	stat_idx = pgtable_stat_idx(ptep->pte, pteval.pte);
	inc_cpu_stat(pw_level[0].data[stat_idx]);
#endif

	WRITE_ONCE(*ptep, pteval);
}

void flush_icache_pte(pte_t pte);

static inline void __set_pte_at(struct mm_struct *mm,
	unsigned long addr, pte_t *ptep, pte_t pteval)
{
	set_pte(ptep, pteval);
}

/* Raw single-entry PTE read; the public ptep_get() may gather cont A/D. */
static inline pte_t __ptep_get(pte_t *ptep)
{
	return READ_ONCE(*ptep);
}

static inline void __pte_clear(struct mm_struct *mm,
	unsigned long addr, pte_t *ptep)
{
	__set_pte_at(mm, addr, ptep, __pte(0));
}

static inline void set_pmd_at(struct mm_struct *mm,
	unsigned long addr, pmd_t *pmdp, pmd_t pmdval)
{
	set_pmd(pmdp, pmdval);
}

static inline void set_pud_at(struct mm_struct *mm,
	unsigned long addr, pud_t *pudp, pud_t pudval)
{
	set_pud(pudp, pudval);
}

static inline pte_t __ptep_get_and_clear(struct mm_struct *mm,
				       unsigned long address, pte_t *ptep)
{
	return __pte(atomic_long_xchg((atomic_long_t *)ptep, 0));
}

static inline void __ptep_set_wrprotect(struct mm_struct *mm,
				      unsigned long address, pte_t *ptep)
{
	atomic_long_and(~(unsigned long)_PAGE_WRITE, (atomic_long_t *)ptep);
}

/*
 * Raw single-entry-loop batch ops.  These never unfold a cont block, so
 * callers that operate on a whole (or already-unfolded) range use them
 * directly; the public wrappers below add the cont-block handling.
 */
static inline void __clear_full_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr, int full)
{
	for (;;) {
		__ptep_get_and_clear(mm, addr, ptep);
		if (--nr == 0)
			break;
		ptep++;
		addr += PAGE_SIZE;
	}
}

static inline pte_t __get_and_clear_full_ptes(struct mm_struct *mm,
				unsigned long addr, pte_t *ptep,
				unsigned int nr, int full)
{
	pte_t pte, tmp_pte;

	pte = __ptep_get_and_clear(mm, addr, ptep);
	while (--nr) {
		ptep++;
		addr += PAGE_SIZE;
		tmp_pte = __ptep_get_and_clear(mm, addr, ptep);
		if (pte_dirty(tmp_pte))
			pte = pte_mkdirty(pte);
		if (pte_young(tmp_pte))
			pte = pte_mkyoung(pte);
	}
	return pte;
}

static inline void __wrprotect_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr)
{
	for (;;) {
		__ptep_set_wrprotect(mm, addr, ptep);
		if (--nr == 0)
			break;
		ptep++;
		addr += PAGE_SIZE;
	}
}

static inline void __clear_young_dirty_pte(struct vm_area_struct *vma,
				unsigned long addr, pte_t *ptep,
				pte_t pte, cydp_t flags)
{
	if (flags & CYDP_CLEAR_YOUNG)
		pte = pte_mkold(pte);
	if (flags & CYDP_CLEAR_DIRTY)
		pte = pte_mkclean(pte);
	set_pte(ptep, pte);
}

static inline void __clear_young_dirty_ptes(struct vm_area_struct *vma,
				unsigned long addr, pte_t *ptep,
				unsigned int nr, cydp_t flags)
{
	for (;;) {
		__clear_young_dirty_pte(vma, addr, ptep, __ptep_get(ptep), flags);
		if (--nr == 0)
			break;
		ptep++;
		addr += PAGE_SIZE;
	}
}

/* Included here, not at the top: page_table_check.h's stubs reference pmd_t/
 * pud_t, which only become defined once the pgtable-{3,4,5}.h level headers
 * above have been pulled in.
 */
#include <linux/page_table_check.h>

#ifdef CONFIG_TRANSPARENT_HUGEPAGE
static inline int pmd_trans_huge(pmd_t pmd)
{
	return pmd_present(pmd) && (pmd_val(pmd) & _PAGE_LEAF);
}

#define __HAVE_ARCH_PMDP_SET_WRPROTECT
static inline void pmdp_set_wrprotect(struct mm_struct *mm,
				      unsigned long address, pmd_t *pmdp)
{
	/* A pmd is never part of a cont-PTE block, so no unfold is needed. */
	__ptep_set_wrprotect(mm, address, (pte_t *)pmdp);
}

#define pmdp_establish pmdp_establish
static inline pmd_t pmdp_establish(struct vm_area_struct *vma,
		unsigned long address, pmd_t *pmdp, pmd_t pmd)
{
	return __pmd(xchg_relaxed(&pmd_val(*pmdp), pmd_val(pmd)));
}

/*
 * The generic pmdp_huge_get_and_clear does a non-atomic read-then-clear,
 * which races the HW page-table walker and can drop a dirty bit it sets on
 * the huge pmd between the read and the store.  Zap the entry with an atomic
 * xchg instead, mirroring the atomic PTE variant (__ptep_get_and_clear).
 */
#define __HAVE_ARCH_PMDP_HUGE_GET_AND_CLEAR
static inline pmd_t pmdp_huge_get_and_clear(struct mm_struct *mm,
					    unsigned long address, pmd_t *pmdp)
{
	pmd_t pmd = __pmd(atomic_long_xchg((atomic_long_t *)pmdp, 0));

	page_table_check_pmd_clear(mm, pmd);

	return pmd;
}
#endif /* CONFIG_TRANSPARENT_HUGEPAGE */

/*
 * Encode and decode a swap entry
 *
 * Format of swap PTE:
 *	bit             0:	_PAGE_PRESENT (zero)
 *	bit             1:	exclusive marker
 *	bits       2 to 6:	reserved, must be zero
 *	bits      7 to 11:	swap type
 *	bits 12 to XLEN-1:	swap offset
 *
 * Bits 2..6 are kept zero on purpose: bit 6 is _PAGE_LEAF, which
 * pmd_present() tests to keep an invalidated huge pmd present. If the swap
 * type occupied bit 6 (as it did when it spanned bits 2..6), a swap/migration
 * pmd with a high type number would be misreported as present.
 */
#define __SWP_TYPE_SHIFT	7
#define __SWP_TYPE_BITS		5
#define __SWP_TYPE_MASK		((1UL << __SWP_TYPE_BITS) - 1)
#define __SWP_OFFSET_SHIFT	(__SWP_TYPE_BITS + __SWP_TYPE_SHIFT)

#define MAX_SWAPFILES_CHECK()	\
	BUILD_BUG_ON(MAX_SWAPFILES_SHIFT > __SWP_TYPE_BITS)

#define __swp_type(x)	(((x).val >> __SWP_TYPE_SHIFT) & __SWP_TYPE_MASK)
#define __swp_offset(x)	((x).val >> __SWP_OFFSET_SHIFT)
//TODO: mask values
#define __swp_entry(type, offset) ((swp_entry_t) \
	{ ((type) << __SWP_TYPE_SHIFT) | ((offset) << __SWP_OFFSET_SHIFT) })

#define __pte_to_swp_entry(pte)	((swp_entry_t) { pte_val(pte) })
#define __swp_entry_to_pte(x)	((pte_t) { (x).val })

static inline int pte_swp_exclusive(pte_t pte)
{
	return pte_val(pte) & _PAGE_SWP_EXCLUSIVE;
}

static inline pte_t pte_swp_mkexclusive(pte_t pte)
{
	return __pte(pte_val(pte) | _PAGE_SWP_EXCLUSIVE);
}

static inline pte_t pte_swp_clear_exclusive(pte_t pte)
{
	return __pte(pte_val(pte) & ~_PAGE_SWP_EXCLUSIVE);
}

#ifdef CONFIG_FLATMEM
#define kern_addr_valid(addr)   (1) /* FIXME */
#endif /* CONFIG_FLATMEM */

extern void *dtb_early_va;
extern void setup_bootmem(void);
extern void paging_init(void);
void create_pgd_mapping(pgd_t *pgdp, uintptr_t va, phys_addr_t pa,
			phys_addr_t sz, pgprot_t prot);

/* TODO: NUMA_5.12*/
extern void misc_mem_init(void);

#ifndef CONFIG_TACHYUM_CONTINUOUS_PAGES
// TODO: copied from generic code to track stats, using '__set_pte_at'
#define set_ptes set_ptes
static inline void set_ptes(struct mm_struct *mm, unsigned long addr,
		pte_t *ptep, pte_t pte, unsigned int nr)
{
//	arch_enter_lazy_mmu_mode();
	for (;;) {
		__set_pte_at(mm, addr, ptep, pte);
		if (--nr == 0)
			break;
		ptep++;
		pte_val(pte) += 1 << _PAGE_PFN_SHIFT;
	}
//	arch_leave_lazy_mmu_mode();
}
#define set_pte_at(mm, addr, ptep, pte) set_ptes(mm, addr, ptep, pte, 1)
#endif

#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)
#include <asm/contpte.h>

/*
 * Public last-level PTE accessors for the contpte config.  A contiguous
 * (cont) block advertises one folded translation across CONT_PTES entries
 * that all carry the C bit.  Any operation that mutates a single entry must
 * first unfold the whole block: otherwise the stale sibling entries keep the
 * folded block-TLB translation alive over the freed hole (use-after-free),
 * and because HW may have set A/D on a different entry than the one read, a
 * single-entry read loses the dirty bit (data loss).  These wrappers unfold
 * (or, for the read, gather A/D across the block) and then defer to the raw
 * single-entry __-ops.  contpte.c uses the raw __-ops internally, so the
 * fold/unfold machinery does not recurse back through these wrappers.
 */
#define ptep_get ptep_get
static inline pte_t ptep_get(pte_t *ptep)
{
	pte_t pte = __ptep_get(ptep);

	if (likely(!pte_valid_cont(pte)))
		return pte;

	return contpte_ptep_get(ptep, pte);
}

#define __HAVE_ARCH_PTEP_GET_AND_CLEAR
static inline pte_t ptep_get_and_clear(struct mm_struct *mm,
				       unsigned long addr, pte_t *ptep)
{
	contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
	return __ptep_get_and_clear(mm, addr, ptep);
}

static inline void pte_clear(struct mm_struct *mm,
			     unsigned long addr, pte_t *ptep)
{
	contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
	__pte_clear(mm, addr, ptep);
}

/*
 * The mm core clears/wrprotects whole runs of a folio at once (zap, fork).
 * Route those through the contpte batch helpers, which unfold at most the
 * partially covered blocks at the ends and then clear/wrprotect the interior
 * raw.  Without these overrides the generic loop would call the single-entry
 * public op per pte, re-unfolding the same cont block on every entry.
 */
#define clear_full_ptes clear_full_ptes
static inline void clear_full_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr, int full)
{
	if (likely(nr == 1)) {
		contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
		__clear_full_ptes(mm, addr, ptep, nr, full);
	} else {
		contpte_clear_full_ptes(mm, addr, ptep, nr, full);
	}
}

#define get_and_clear_full_ptes get_and_clear_full_ptes
static inline pte_t get_and_clear_full_ptes(struct mm_struct *mm,
				unsigned long addr, pte_t *ptep,
				unsigned int nr, int full)
{
	if (likely(nr == 1)) {
		contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
		return __get_and_clear_full_ptes(mm, addr, ptep, nr, full);
	}
	return contpte_get_and_clear_full_ptes(mm, addr, ptep, nr, full);
}

#define wrprotect_ptes wrprotect_ptes
static inline void wrprotect_ptes(struct mm_struct *mm, unsigned long addr,
				pte_t *ptep, unsigned int nr)
{
	if (likely(nr == 1)) {
		contpte_try_unfold(mm, addr, ptep, __ptep_get(ptep));
		__wrprotect_ptes(mm, addr, ptep, nr);
	} else {
		contpte_wrprotect_ptes(mm, addr, ptep, nr);
	}
}

#define __HAVE_ARCH_PTEP_SET_WRPROTECT
static inline void ptep_set_wrprotect(struct mm_struct *mm,
				      unsigned long addr, pte_t *ptep)
{
	wrprotect_ptes(mm, addr, ptep, 1);
}

#define clear_young_dirty_ptes clear_young_dirty_ptes
static inline void clear_young_dirty_ptes(struct vm_area_struct *vma,
				unsigned long addr, pte_t *ptep,
				unsigned int nr, cydp_t flags)
{
	if (likely(nr == 1 && !pte_cont(__ptep_get(ptep))))
		__clear_young_dirty_ptes(vma, addr, ptep, nr, flags);
	else
		contpte_clear_young_dirty_ptes(vma, addr, ptep, nr, flags);
}

#else /* !CONFIG_TACHYUM_CONTINUOUS_PAGES */

/* Without cont blocks the public ops are exactly the raw single-entry ops. */
#define __HAVE_ARCH_PTEP_GET_AND_CLEAR
static inline pte_t ptep_get_and_clear(struct mm_struct *mm,
				       unsigned long addr, pte_t *ptep)
{
	return __ptep_get_and_clear(mm, addr, ptep);
}

static inline void pte_clear(struct mm_struct *mm,
			     unsigned long addr, pte_t *ptep)
{
	__pte_clear(mm, addr, ptep);
}

#define __HAVE_ARCH_PTEP_SET_WRPROTECT
static inline void ptep_set_wrprotect(struct mm_struct *mm,
				      unsigned long addr, pte_t *ptep)
{
	__ptep_set_wrprotect(mm, addr, ptep);
}

/* Without cont blocks the batch ops are exactly the raw single-entry loops. */
#define clear_full_ptes			__clear_full_ptes
#define get_and_clear_full_ptes		__get_and_clear_full_ptes
#define wrprotect_ptes			__wrprotect_ptes
#define clear_young_dirty_ptes		__clear_young_dirty_ptes
#endif /* CONFIG_TACHYUM_CONTINUOUS_PAGES */

/*
 * Raw single-entry young clear.  contpte.c loops this over the CONT_PTES
 * entries of a folded block, so it must NOT dispatch back through the contpte
 * wrapper below -- that would recurse, since every entry of the block still
 * carries the C bit.
 */
static inline int __ptep_test_and_clear_young(struct vm_area_struct *vma,
					      unsigned long address, pte_t *ptep)
{
	if (!pte_young(*ptep))
		return 0;
	return test_and_clear_bit(__bf_shf(_PAGE_ACCESSED), &pte_val(*ptep));
}

#define __HAVE_ARCH_PTEP_TEST_AND_CLEAR_YOUNG
static inline int ptep_test_and_clear_young(struct vm_area_struct *vma, unsigned long address, pte_t *ptep)
{
	/*
	 * MGLRU and DAMON call this hook directly (not via
	 * ptep_clear_flush_young()) on folded cont blocks.  Without the cont
	 * dispatch the young bit would be cleared on a single entry while the
	 * other CONT_PTES-1 siblings keep theirs, aging the block at the wrong
	 * granularity.  Mirror ptep_clear_flush_young() / ptep_set_access_flags().
	 */
#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)
	pte_t orig_pte = __ptep_get(ptep);

	if (unlikely(pte_valid_cont(orig_pte)))
		return contpte_ptep_test_and_clear_young(vma, address, ptep);
#endif

	return __ptep_test_and_clear_young(vma, address, ptep);
}

#define __HAVE_ARCH_PTEP_CLEAR_YOUNG_FLUSH
static inline int ptep_clear_flush_young(struct vm_area_struct *vma,
					 unsigned long address, pte_t *ptep)
{
	/*
	 * This comment is borrowed from x86, but applies equally to Prodigy:
	 *
	 * Clearing the accessed bit without a TLB flush
	 * doesn't cause data corruption. [ It could cause incorrect
	 * page aging and the (mistaken) reclaim of hot pages, but the
	 * chance of that should be relatively low. ]
	 *
	 * So as a performance optimization don't flush the TLB when
	 * clearing the accessed bit, it will eventually be flushed by
	 * a context switch or a VM operation anyway. [ In the rare
	 * event of it not getting flushed for a long time the delay
	 * shouldn't really matter because there's no real memory
	 * pressure for swapout to react to. ]
	 */

#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)
	pte_t orig_pte = __ptep_get(ptep);

	if (unlikely(pte_valid_cont(orig_pte)))
		return contpte_ptep_clear_flush_young(vma, address, ptep);
#endif

	/* Cont blocks handled above; the entry here is known non-cont. */
	return __ptep_test_and_clear_young(vma, address, ptep);
}

#define __HAVE_ARCH_PTEP_SET_ACCESS_FLAGS
static inline int __ptep_set_access_flags(struct vm_area_struct *vma,
					unsigned long address, pte_t *ptep,
					pte_t entry, int dirty)
{
	/*
	 * ptep_set_access_flags() only ever upgrades a live PTE (it adds
	 * WRITE/DIRTY/ACCESSED on a fault, never clears bits), so OR the new
	 * value in with a single atomic RMW rather than a non-atomic
	 * read-then-WRITE_ONCE.  A plain store would drop a DIRTY (or ACCESSED)
	 * bit that the hardware A/D walker set on another CPU between the read
	 * and the store, losing that page's writeback.  arm64 uses a cmpxchg
	 * loop for the same reason; an OR suffices here because the update is
	 * purely additive and the hardware set is itself an atomic RMW.
	 */
	if (!pte_same(__ptep_get(ptep), entry))
		atomic_long_or(pte_val(entry), (atomic_long_t *)ptep);
	/*
	 * update_mmu_cache will unconditionally execute, handling both
	 * the case that the PTE changed and the spurious fault case.
	 */
	return true;
}

static inline int ptep_set_access_flags(struct vm_area_struct *vma,
					unsigned long address, pte_t *ptep,
					pte_t entry, int dirty)
{
#if defined(CONFIG_TACHYUM_CONTINUOUS_PAGES)
	pte_t orig_pte = __ptep_get(ptep);

	if (unlikely(pte_valid_cont(orig_pte)))
		return contpte_ptep_set_access_flags(vma, address, ptep, entry, dirty);
#endif

	return __ptep_set_access_flags(vma, address, ptep, entry, dirty);
}

#endif /* !__ASSEMBLY__ */

#endif /* _ASM_TACHYUM_PGTABLE_H */
