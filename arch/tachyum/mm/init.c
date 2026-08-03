// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/init.h>
#include <linux/mm.h>
#include <linux/memblock.h>
#include <linux/initrd.h>
#include <linux/swap.h>
#include <linux/sizes.h>
#include <linux/of_fdt.h>
#include <linux/libfdt.h>
#include <linux/set_memory.h>
#include <linux/execmem.h>

#include <asm/fixmap.h>
#include <asm/mmu_context.h>
#include <asm/tlbflush.h>
#include <asm/sections.h>
#include <asm/pgtable.h>
#include <asm/io.h>
#include <asm/numa.h>
#include <asm/setup.h>

#include "../kernel/head.h"

#ifdef CONFIG_TACHYUM_REDUCED_PWL
bool pgtable_l5_enabled __ro_after_init = true;
bool pgtable_l4_enabled __ro_after_init = true;
#endif

u64 tachyum_mmu_opts __ro_after_init = xMMU_MMU_SETTINGS;
EXPORT_SYMBOL(tachyum_mmu_opts);

unsigned long empty_zero_page[PAGE_SIZE / sizeof(unsigned long)] __page_aligned_bss;

EXPORT_SYMBOL(empty_zero_page);

extern char _start[];

/* passed from bootloader prior to jumping to _start */
uintptr_t dtb_early_pa __initdata;
void *dtb_early_va __initdata;

/* symbols created by our linker script */
extern char __injected_dtb_start[];
extern char __injected_dtb_end[];

static void __init zone_sizes_init(void)
{
	unsigned long max_zone_pfns[MAX_NR_ZONES] = { 0, };

#ifdef CONFIG_ZONE_DMA32
	max_zone_pfns[ZONE_DMA32] = PFN_DOWN(min(4UL * SZ_1G,
			(unsigned long) PFN_PHYS(max_low_pfn)));
#endif
	max_zone_pfns[ZONE_NORMAL] = max_low_pfn;

	free_area_init(max_zone_pfns);
}

#if defined(CONFIG_MMU) && defined(CONFIG_DEBUG_VM)
static inline void print_mlk(char *name, unsigned long b, unsigned long t)
{
	pr_notice("%12s : 0x%08lx - 0x%08lx   (%4ld kB)\n", name, b, t, (((t) - (b)) >> 10));
}

static inline void print_mlm(char *name, unsigned long b, unsigned long t)
{
	pr_notice("%12s : 0x%08lx - 0x%08lx   (%4ld MB)\n", name, b, t, (((t) - (b)) >> 20));
}

static void print_vm_layout(void)
{
	pr_notice("Virtual kernel memory layout:\n");
	print_mlk("fixmap",  (unsigned long)FIXADDR_START, (unsigned long)FIXADDR_TOP);
	print_mlm("pci io",  (unsigned long)PCI_IO_START,  (unsigned long)PCI_IO_END);
#if defined(VMEMMAP_START)
	print_mlm("vmemmap", (unsigned long)VMEMMAP_START, (unsigned long)VMEMMAP_END);
#endif
	print_mlm("vmalloc", (unsigned long)VMALLOC_START, (unsigned long)VMALLOC_END);
	print_mlm("lowmem",  (unsigned long)PAGE_OFFSET,   (unsigned long)high_memory);
}
#else
static void print_vm_layout(void) { }
#endif /* CONFIG_DEBUG_VM */

void __init mem_init(void)
{
#ifdef CONFIG_FLATMEM
	BUG_ON(!mem_map);
#endif /* CONFIG_FLATMEM */

	high_memory = (void *)(__va(PFN_PHYS(max_low_pfn)));
	memblock_free_all();

	print_vm_layout();
}

void __init setup_bootmem(void)
{
	phys_addr_t start, dram_end, end = 0;
	phys_addr_t vmlinux_end = __pa_symbol(&_end);
	phys_addr_t vmlinux_start = __pa_symbol(&_start);
	phys_addr_t max_mapped_addr = __pa(~(ulong)0);
	u64 i;

	/* Find the memory region containing the kernel */
	for_each_mem_range(i, &start, &end) {
		phys_addr_t size = end - start;

		if (start <= vmlinux_start && vmlinux_end <= end)
			BUG_ON(size == 0);
	}

	/*
	 * The maximal physical memory size is -PAGE_OFFSET.
	 * Make sure that any memory beyond that is removed as it is
	 * unusable by kernel.
	 */
	memblock_enforce_memory_limit(-PAGE_OFFSET);

	/* Reserve from the start of the kernel to the end of the kernel */
	memblock_reserve(vmlinux_start, vmlinux_end - vmlinux_start);

	dram_end = memblock_end_of_DRAM();

	/*
	 * memblock allocator is not aware of the fact that last 4K bytes of
	 * the addressable memory can not be mapped because of IS_ERR_VALUE
	 * macro. Make sure that last 4k bytes are not usable by memblock
	 * if end of dram is equal to maximum addressable memory.
	 */
	if (max_mapped_addr == (dram_end - 1))
		memblock_set_current_limit(max_mapped_addr - 4096);

	max_pfn = PFN_DOWN(dram_end);
	max_low_pfn = max_pfn;
	set_max_mapnr(max_low_pfn);

	reserve_initrd_mem();

	/*
	 * Avoid using early_init_fdt_reserve_self() since __pa() does
	 * not work for DTB pointers that are fixmap addresses
	 */
	memblock_reserve(dtb_early_pa, fdt_totalsize(dtb_early_va));

	early_init_fdt_scan_reserved_mem();
	memblock_allow_resize();
	memblock_dump_all();
}

#ifdef CONFIG_MMU

unsigned long va_pa_offset;
EXPORT_SYMBOL(va_pa_offset);
unsigned long pfn_base;
EXPORT_SYMBOL(pfn_base);

/*
 * NOTE: Current settings allow to cover virtual addresses in range
 * (PAGE_OFFSET - 512M, PAGE_OFFSET - 512M) at early stage.
 * Fixmaps and kernel code (_start, _end) *must* fit into this area.
 * TODO: Need to re-arrange order of memory regions to allow configurable sizes
 */
#define MAX_EARLY_MAPPING_SIZE	SZ_128M

#if ((MAX_EARLY_MAPPING_SIZE) < (PW_LVL_SIZE(PMD_MAX_SHIFT)))
#define NUM_EARLY_PTES		1UL
#endif

#if ((MAX_EARLY_MAPPING_SIZE) < (PW_LVL_SIZE(PUD_MAX_SHIFT)))
#define NUM_EARLY_PMDS		1UL
#else
#define NUM_EARLY_PMDS		((MAX_EARLY_MAPPING_SIZE + PUD_SIZE - 1) / PUD_SIZE)
#endif

#if ((defined(P4D_MAX_SHIFT) && ((MAX_EARLY_MAPPING_SIZE) < (PW_LVL_SIZE(P4D_MAX_SHIFT)))) || \
	(!defined(P4D_MAX_SHIFT) && ((MAX_EARLY_MAPPING_SIZE) < (PW_LVL_SIZE(PGDIR_MAX_SHIFT)))))
#define NUM_EARLY_PUDS		1UL
#else
#error Should not happend
#endif

#if ((MAX_EARLY_MAPPING_SIZE) < (PW_LVL_SIZE(PGDIR_MAX_SHIFT)))
#define NUM_EARLY_P4DS		1UL
#else
#error Should not happend
#endif

enum init_behavior {
	EARLY_BEHAVIOR,
	FIXMAP_BEHAVIOR,
	ALLOC_BEHAVIOR,
};

static enum init_behavior use_behavior = EARLY_BEHAVIOR;

/* Use for swapper task */
pgd_t swapper_pg_dir[EARLY_PTRS_PER_PGDIR] __page_aligned_bss;

/*
 * Empty user page table for KUMMU whenever no user mm is active (boot,
 * secondary bringup): a kernel-mode access to a user address then takes
 * a clean page fault instead of walking whatever reset left in the
 * register.  Must stay all-zero.
 */
pgd_t reserved_pg_dir[EARLY_PTRS_PER_PGDIR] __page_aligned_bss;

static const pgprot_t protection_map[16] = {
	[VM_NONE]					= PAGE_NONE,
	[VM_READ]					= PAGE_READ,
	[VM_WRITE]					= PAGE_COPY,
	[VM_WRITE | VM_READ]				= PAGE_COPY,
	[VM_EXEC]					= PAGE_EXEC,
	[VM_EXEC | VM_READ]				= PAGE_READ_EXEC,
	[VM_EXEC | VM_WRITE]				= PAGE_COPY_EXEC,
	[VM_EXEC | VM_WRITE | VM_READ]			= PAGE_COPY_READ_EXEC,
	[VM_SHARED]					= PAGE_NONE,
	[VM_SHARED | VM_READ]				= PAGE_READ,
	[VM_SHARED | VM_WRITE]				= PAGE_SHARED,
	[VM_SHARED | VM_WRITE | VM_READ]		= PAGE_SHARED,
	[VM_SHARED | VM_EXEC]				= PAGE_EXEC,
	[VM_SHARED | VM_EXEC | VM_READ]			= PAGE_READ_EXEC,
	[VM_SHARED | VM_EXEC | VM_WRITE]		= PAGE_SHARED_EXEC,
	[VM_SHARED | VM_EXEC | VM_WRITE | VM_READ]	= PAGE_SHARED_EXEC
};
DECLARE_VM_GET_PAGE_PROT

pte_t fixmap_pte[PTRS_PER_PTE] __page_aligned_bss;
#if defined(CONFIG_PGTABLE_L23_MERGE)
pmd_t fixmap_pmd[PTRS_PER_PMD] __initdata __aligned(SZ_2M);
#else
pmd_t fixmap_pmd[PTRS_PER_PMD] __initdata __aligned(PAGE_SIZE);
#endif

/* Use only until 'setup_vm_final'  */
#if defined(NUM_EARLY_PTES)
pte_t early_pte[PTRS_PER_PTE * NUM_EARLY_PTES] __initdata __aligned(PAGE_SIZE);
#endif
#if defined(CONFIG_PGTABLE_L23_MERGE)
pmd_t early_pmd[PTRS_PER_PMD * NUM_EARLY_PMDS] __initdata __aligned(SZ_2M);
#else
pmd_t early_pmd[PTRS_PER_PMD * NUM_EARLY_PMDS] __initdata __aligned(PAGE_SIZE);
#endif
#if (CONFIG_PGTABLE_LEVELS > 3)
pud_t early_pud[PTRS_PER_PUD * NUM_EARLY_PUDS] __initdata __aligned(PAGE_SIZE);
#endif
#if (CONFIG_PGTABLE_LEVELS > 4)
p4d_t early_p4d[PTRS_PER_P4D * NUM_EARLY_P4DS] __initdata __aligned(PAGE_SIZE);
#endif
pgd_t early_pg_dir[EARLY_PTRS_PER_PGDIR] __initdata __aligned(PAGE_SIZE);

#if defined(CONFIG_PGTABLE_L23_MERGE)
/*
 * NOTE:
 *   Number of all FIXMAP entries (512) should fits into single 4K basepage.
 *   Mapping whole 2M PMD space means to use all 512 FIXMAP entries just for PMD.
 *   Spliting the 2M space into 4K views allow to use a single FIXMAP_PMD entry.
 */
static inline uintptr_t pmd_view(uintptr_t base, uintptr_t va)
{
	uintptr_t pmd_idx = pmd_index(va);
	return base + ((pmd_idx / (PTRS_PER_PTE)) << (PAGE_SHIFT));
}
#else
static inline uintptr_t pmd_view(uintptr_t base, uintptr_t va)
{
	return base;
}
#endif

void __set_fixmap(enum fixed_addresses idx, phys_addr_t phys, pgprot_t prot)
{
	unsigned long addr = __fix_to_virt(idx);
	pte_t *ptep;
	u64 pte_idx;

	BUG_ON(idx <= FIX_HOLE || idx >= __end_of_fixed_addresses);

	pte_idx = pte_index(addr);
	ptep = &fixmap_pte[pte_idx];

	if (pgprot_val(prot))
		set_pte(ptep, pfn_pte(phys >> PAGE_SHIFT, prot));
	else
		pte_clear(&init_mm, addr, ptep);
	local_flush_tlb_page(addr);
}

static phys_addr_t __init alloc_pte_tbl(uintptr_t va)
{
	u64 pte_num;
	u64 vaddr;
	(void)pte_num;

	if (use_behavior == FIXMAP_BEHAVIOR) {
		vaddr = memblock_phys_alloc(PAGE_SIZE, PAGE_SIZE);
		BUG_ON(!vaddr);
		return vaddr;
	}

	if (use_behavior == ALLOC_BEHAVIOR) {
		vaddr = __get_free_page(GFP_KERNEL);
		BUG_ON(!vaddr);
		return __pa(vaddr);
	}

#if defined(NUM_EARLY_PTES)
	if  (use_behavior == EARLY_BEHAVIOR) {
		pte_num = (va - PAGE_OFFSET) >> (PMD_SHIFT);
		BUG_ON(pte_num >= NUM_EARLY_PTES);
		return (uintptr_t)&early_pte[pte_num * PTRS_PER_PTE];
	}
#endif

	BUG_ON(1);
	return 0;
}

static void __init create_pte_mapping(pte_t *ptep,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	uintptr_t pte_idx = pte_index(va);

	BUG_ON(sz != PAGE_SIZE);

	if (pte_none(ptep[pte_idx]))
		ptep[pte_idx] = pfn_pte(PFN_DOWN(pa), prot);
}

static pte_t *__init get_pte_virt(phys_addr_t pa)
{
	switch (use_behavior) {
	case EARLY_BEHAVIOR:
		return (pte_t *)((uintptr_t)pa);
	case FIXMAP_BEHAVIOR:
		clear_fixmap(FIX_PTE);
		return (pte_t *)set_fixmap_offset(FIX_PTE, pa);
	case ALLOC_BEHAVIOR:
		return (pte_t *) __va(pa);
	default:
		BUG_ON(1);
		return NULL;
	}
}

static void __init create_pmd_mapping(pmd_t *pmdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pte_t *ptep;
	phys_addr_t pte_phys;
	uintptr_t pmd_index = pmd_index(va);
#if defined(CONFIG_PGTABLE_L23_MERGE)
	// narrow down to index in 4K view
	pmd_index = pmd_index & 0x1FF;
#endif

	if (sz == PMD_SIZE) {
		if (native_pmd_none(pmdp[pmd_index]))
			pmdp[pmd_index] = pfn_pmd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pmd_none(pmdp[pmd_index])) {
		pte_phys = alloc_pte_tbl(va);
		pmdp[pmd_index] = pfn_pmd(PFN_DOWN(pte_phys), PAGE_TABLE);
		ptep = get_pte_virt(pte_phys);
		clear_page(ptep);
	} else {
		pte_phys = PFN_PHYS(_pmd_pfn(pmdp[pmd_index]));
		ptep = get_pte_virt(pte_phys);
	}
	create_pte_mapping(ptep, va, pa, sz, prot);
}

static pmd_t *__init get_pmd_virt(phys_addr_t pa)
{
	switch (use_behavior) {
	case EARLY_BEHAVIOR:
		return (pmd_t *)((uintptr_t)pa);
	case FIXMAP_BEHAVIOR:
		clear_fixmap(FIX_PMD);
		return (pmd_t *)set_fixmap_offset(FIX_PMD, pa);
	case ALLOC_BEHAVIOR:
		return (pmd_t *)__va(pa);
	default:
		BUG_ON(1);
		return NULL;
	}
}

static phys_addr_t __init alloc_pmd_tbl(uintptr_t va)
{
	u64 pmd_num;
	u64 vaddr;

	switch (use_behavior) {
	case EARLY_BEHAVIOR:
		pmd_num = (va - PAGE_OFFSET) >> (PUD_SHIFT);
		BUG_ON(pmd_num >= NUM_EARLY_PMDS);
		return (uintptr_t)&early_pmd[pmd_num * PTRS_PER_PMD];
	case ALLOC_BEHAVIOR:
#if defined(CONFIG_PGTABLE_L23_MERGE)
		// request 512 (1 << 9) 4K pages
		vaddr = __get_free_pages(GFP_KERNEL, 9);
#else
		vaddr = __get_free_page(GFP_KERNEL);
#endif
		BUG_ON(!vaddr);
		return __pa(vaddr);
	case FIXMAP_BEHAVIOR:
#if defined(CONFIG_PGTABLE_L23_MERGE)
		vaddr = memblock_phys_alloc(SZ_2M, SZ_2M);
#else
		vaddr = memblock_phys_alloc(PAGE_SIZE, PAGE_SIZE);
#endif
		BUG_ON(!vaddr);
		return vaddr;
	default:
		BUG_ON(1);
		return 0;
	}
}

/*
 * Zero a freshly allocated PMD table.  With CONFIG_PGTABLE_L23_MERGE the
 * merged L2/L3 table spans SZ_2M (512 base pages), but the FIXMAP window and
 * clear_page() each cover only a single 4K "view" at a time, so walk every
 * view.  Without the merge the table is a single page and the loop runs once.
 *
 * Do not clear at early stage: the same static physical table is used to
 * translate the -(PMD_SIZE / 2), +(PMD_SIZE / 2) addresses (and BSS is already
 * zero).
 */
static void __init clear_pmd_table(phys_addr_t pmd_phys)
{
	unsigned int view, nr_views = (PTRS_PER_PMD * sizeof(pmd_t)) >> PAGE_SHIFT;

	if (use_behavior == EARLY_BEHAVIOR)
		return;

	for (view = 0; view < nr_views; view++)
		clear_page(get_pmd_virt(pmd_phys + ((phys_addr_t)view << PAGE_SHIFT)));
}

#if (CONFIG_PGTABLE_LEVELS > 3)
static void __init create_pud_mapping(pud_t *pudp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pmd_t *pmdp;
	phys_addr_t pmd_phys;
	uintptr_t pud_index = pud_index(va);

	if (sz == PUD_SIZE) {
		if (native_pud_none(pudp[pud_index]))
#if defined(CONFIG_PGTABLE_L23_MERGE)
			pudp[pud_index] = pfn_pud(PFN_DOWN(pa), PAGE_TABLE_PUD);
#else
			pudp[pud_index] = pfn_pud(PFN_DOWN(pa), PAGE_TABLE);
#endif
		return;
	}
	if (native_pud_none(pudp[pud_index])) {
		pmd_phys = alloc_pmd_tbl(va);
		clear_pmd_table(pmd_phys);
#if defined(CONFIG_PGTABLE_L23_MERGE)
		pudp[pud_index] = pfn_pud(PFN_DOWN(pmd_phys), PAGE_TABLE_PUD);
#else
		pudp[pud_index] = pfn_pud(PFN_DOWN(pmd_phys), PAGE_TABLE);
#endif
		pmd_phys = pmd_view(pmd_phys, va);
		pmdp = get_pmd_virt(pmd_phys);
	} else {
		pmd_phys = PFN_PHYS(_pud_pfn(pudp[pud_index]));
		pmd_phys = pmd_view(pmd_phys, va);
		pmdp = get_pmd_virt(pmd_phys);
	}
	create_pmd_mapping(pmdp, va, pa, sz, prot);
}

pud_t *__init get_pud_virt(phys_addr_t pa);
pud_t *__init get_pud_virt(phys_addr_t pa)
{
	switch (use_behavior) {
	case EARLY_BEHAVIOR:
		return (pud_t *)((uintptr_t)pa);
	case FIXMAP_BEHAVIOR:
		clear_fixmap(FIX_PUD);
		return (pud_t *)set_fixmap_offset(FIX_PUD, pa);
	case ALLOC_BEHAVIOR:
		return (pud_t *) __va(pa);
	default:
		BUG_ON(1);
		return NULL;
	}
}

static phys_addr_t __init alloc_pud_tbl(uintptr_t va)
{
	uintptr_t pud_num;
	u64 vaddr;

	switch (use_behavior) {
	case ALLOC_BEHAVIOR:
		vaddr = __get_free_page(GFP_KERNEL);
		BUG_ON(!vaddr);
		return __pa(vaddr);
	case FIXMAP_BEHAVIOR:
		vaddr = memblock_phys_alloc(PAGE_SIZE, PAGE_SIZE);
		BUG_ON(!vaddr);
		return vaddr;
	case EARLY_BEHAVIOR:
#if (CONFIG_PGTABLE_LEVELS > 4)
		pud_num = (va - PAGE_OFFSET) >> (P4D_SHIFT);
#else
		pud_num = (va - PAGE_OFFSET) >> (PGDIR_SHIFT);
#endif
		BUG_ON(pud_num >= NUM_EARLY_PUDS);
		return (uintptr_t)&early_pud[pud_num * PTRS_PER_PUD];
	default:
		BUG_ON(1);
		return 0;
	}
}

/*
 * Do not clear at early stage, same physical table is used to
 * translate -(PUD_SIZE / 2), +(PUD_SIZE / 2) addresses
 */
static void clear_pud_tbl(pud_t *pudp)
{
	if (use_behavior != EARLY_BEHAVIOR)
		clear_page(pudp);
}
#endif

#if (CONFIG_PGTABLE_LEVELS > 4)
static void __init create_p4d_mapping(p4d_t *p4dp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pud_t *pudp;
	phys_addr_t pud_phys;
	uintptr_t p4d_index = p4d_index(va);

	if (sz == P4D_SIZE) {
		if (native_p4d_none(p4dp[p4d_index]))
			p4dp[p4d_index] = pfn_p4d(PFN_DOWN(pa), prot);
		return;
	}
	if (native_p4d_none(p4dp[p4d_index])) {
		pud_phys = alloc_pud_tbl(va);
		p4dp[p4d_index] = pfn_p4d(PFN_DOWN(pud_phys), PAGE_TABLE);
		pudp = get_pud_virt(pud_phys);
		clear_pud_tbl(pudp);
	} else {
		pud_phys = PFN_PHYS(_p4d_pfn(p4dp[p4d_index]));
		pudp = get_pud_virt(pud_phys);
	}
	create_pud_mapping(pudp, va, pa, sz, prot);
}

p4d_t *__init get_p4d_virt(phys_addr_t pa);
p4d_t *__init get_p4d_virt(phys_addr_t pa)
{
	switch (use_behavior) {
	case EARLY_BEHAVIOR:
		return (p4d_t *)((uintptr_t)pa);
	case FIXMAP_BEHAVIOR:
		clear_fixmap(FIX_P4D);
		return (p4d_t *)set_fixmap_offset(FIX_P4D, pa);
	case ALLOC_BEHAVIOR:
		return (p4d_t *)__va(pa);
	default:
		BUG_ON(1);
		return NULL;
	}
}

static phys_addr_t __init alloc_p4d_tbl(uintptr_t va)
{
	uintptr_t p4d_num;
	u64 vaddr;

	switch (use_behavior) {
	case ALLOC_BEHAVIOR:
		vaddr = __get_free_page(GFP_KERNEL);
		BUG_ON(!vaddr);
		return __pa(vaddr);
	case FIXMAP_BEHAVIOR:
		vaddr = memblock_phys_alloc(PAGE_SIZE, PAGE_SIZE);
		BUG_ON(!vaddr);
		return vaddr;
	case EARLY_BEHAVIOR:
		p4d_num = (va - PAGE_OFFSET) >> (PGDIR_SHIFT);
		BUG_ON(p4d_num >= NUM_EARLY_P4DS);
		return (uintptr_t)&early_p4d[p4d_num * PTRS_PER_P4D];
	default:
		BUG_ON(1);
		return 0;
	}
}

/*
 * Do not clear at early stage, same physical table is used to
 * translate -(P4D_SIZE / 2), +(P4D_SIZE / 2) addresses
 */
static void clear_p4d_tbl(p4d_t *p4dp)
{
	if (use_behavior != EARLY_BEHAVIOR)
		clear_page(p4dp);
}

#endif

#if (CONFIG_PGTABLE_LEVELS == 5)
static void __init create_pgd_to_p4d_mapping(pgd_t *pgdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	p4d_t *p4dp;
	phys_addr_t p4d_phys;
	uintptr_t pgd_index = pgd_index(va);

	if (sz == PGDIR_SIZE) {
		if (native_pgd_none(pgdp[pgd_index]))
			pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pgd_none(pgdp[pgd_index])) {
		p4d_phys = alloc_p4d_tbl(va);
		pgdp[pgd_index] = pfn_pgd(PFN_DOWN(p4d_phys), PAGE_TABLE);
		p4dp = get_p4d_virt(p4d_phys);
		clear_p4d_tbl(p4dp);
	} else {
		p4d_phys = PFN_PHYS(_pgd_pfn(pgdp[pgd_index]));
		p4dp = get_p4d_virt(p4d_phys);
	}
	create_p4d_mapping(p4dp, va, pa, sz, prot);
}

static void __init create_pgd_to_pud_mapping(pgd_t *pgdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pud_t *pudp;
	phys_addr_t pud_phys;
	uintptr_t pgd_index = pgd_index(va);

	if (sz == PGDIR_SIZE) {
		if (native_pgd_none(pgdp[pgd_index]))
			pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pgd_none(pgdp[pgd_index])) {
		pud_phys = alloc_pud_tbl(va);
		pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pud_phys), PAGE_TABLE);
		pudp = get_pud_virt(pud_phys);
		clear_pud_tbl(pudp);
	} else {
		pud_phys = PFN_PHYS(_pgd_pfn(pgdp[pgd_index]));
		pudp = get_pud_virt(pud_phys);
	}
	create_pud_mapping(pudp, va, pa, sz, prot);
}

void __init create_pgd_mapping(pgd_t *pgdp,
	uintptr_t va, phys_addr_t pa,
	phys_addr_t sz, pgprot_t prot)
{
	if (pgtable_l5_enabled)
		create_pgd_to_p4d_mapping(pgdp, va, pa, sz, prot);
	else
		create_pgd_to_pud_mapping(pgdp, va, pa, sz, prot);
}

#elif (CONFIG_PGTABLE_LEVELS == 4)
static void __init create_pgd_to_pud_mapping(pgd_t *pgdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pud_t *pudp;
	phys_addr_t pud_phys;
	uintptr_t pgd_index = pgd_index(va);

	if (sz == PGDIR_SIZE) {
		if (native_pgd_none(pgdp[pgd_index]))
			pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pgd_none(pgdp[pgd_index])) {
		pud_phys = alloc_pud_tbl(va);
		pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pud_phys), PAGE_TABLE);
		pudp = get_pud_virt(pud_phys);
		clear_pud_tbl(pudp);
	} else {
		pud_phys = PFN_PHYS(_pgd_pfn(pgdp[pgd_index]));
		pudp = get_pud_virt(pud_phys);
	}
	create_pud_mapping(pudp, va, pa, sz, prot);
}

static void __init create_pgd_to_pmd_mapping(pgd_t *pgdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pmd_t *pmdp;
	phys_addr_t pmd_phys;
	uintptr_t pgd_index = pgd_index(va);

	if (sz == PGDIR_SIZE) {
		if (native_pgd_none(pgdp[pgd_index]))
			pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pgd_none(pgdp[pgd_index])) {
		pmd_phys = alloc_pmd_tbl(va);
		clear_pmd_table(pmd_phys);
		pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pmd_phys), PAGE_TABLE);
		pmdp = get_pmd_virt(pmd_phys);
	} else {
		pmd_phys = PFN_PHYS(_pgd_pfn(pgdp[pgd_index]));
		pmdp = get_pmd_virt(pmd_phys);
	}
	create_pmd_mapping(pmdp, va, pa, sz, prot);
}

void __init create_pgd_mapping(pgd_t *pgdp,
	uintptr_t va, phys_addr_t pa,
	phys_addr_t sz, pgprot_t prot)
{
	if (pgtable_l4_enabled)
		create_pgd_to_pud_mapping(pgdp, va, pa, sz, prot);
	else
		create_pgd_to_pmd_mapping(pgdp, va, pa, sz, prot);
}

#elif (CONFIG_PGTABLE_LEVELS == 3)
void __init create_pgd_mapping(pgd_t *pgdp,
				      uintptr_t va, phys_addr_t pa,
				      phys_addr_t sz, pgprot_t prot)
{
	pmd_t *pmdp;
	phys_addr_t pmd_phys;
	uintptr_t pgd_index = pgd_index(va);

	if (sz == PGDIR_SIZE) {
		if (native_pgd_none(pgdp[pgd_index]))
			pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pa), prot);
		return;
	}
	if (native_pgd_none(pgdp[pgd_index])) {
		pmd_phys = alloc_pmd_tbl(va);
		clear_pmd_table(pmd_phys);
		pgdp[pgd_index] = pfn_pgd(PFN_DOWN(pmd_phys), PAGE_TABLE);
		pmdp = get_pmd_virt(pmd_phys);
	} else {
		pmd_phys = PFN_PHYS(_pgd_pfn(pgdp[pgd_index]));
		pmdp = get_pmd_virt(pmd_phys);
	}
	create_pmd_mapping(pmdp, va, pa, sz, prot);
}
#else
#error "Unsupported PGTABLE_LEVELS"
#endif

#define VA_MASK(addr, size) ((addr) & ((size) - 1))

static uintptr_t __init best_map_size(phys_addr_t base, phys_addr_t size)
{
	/*
	 * TODO: update if multiple translation modes are added. 57 bit address
	 * translation mode supports leaves at levels: 3 (PUD), 2 (PMD), 1 (PTE)
	 * See set_memory.h to match code below
	 */
#if defined(CONFIG_ARCH_HAS_STRICT_KERNEL_RWX)
	const u64 sizes[] = {SECTION_SIZE, 0};
#else
	const u64 sizes[] = {PUD_SIZE, PMD_SIZE, 0};
#endif
	uintptr_t map_size = PAGE_SIZE;
	unsigned int i;

	/* choose the best fitting size */
	for (i = 0; sizes[i] != 0; i++) {
		if (!VA_MASK(base, sizes[i]) && !VA_MASK(size, sizes[i])) {
			map_size = sizes[i];
			break;
		}
	}

	return map_size;
}

static char early_cmdline[COMMAND_LINE_SIZE];

static char *get_early_cmdline(uintptr_t dtb_pa)
{
	const char *fdt_cmdline = NULL;
	unsigned int fdt_cmdline_size = 0;
	int chosen_node;

	if (!IS_ENABLED(CONFIG_CMDLINE_FORCE)) {
		chosen_node = fdt_path_offset((void *)dtb_pa, "/chosen");
		if (chosen_node >= 0) {
			fdt_cmdline = fdt_getprop((void *)dtb_pa, chosen_node,
						  "bootargs", NULL);
			if (fdt_cmdline) {
				fdt_cmdline_size = strlen(fdt_cmdline);
				strscpy(early_cmdline, fdt_cmdline,
					COMMAND_LINE_SIZE);
			}
		}
	}

	if (IS_ENABLED(CONFIG_CMDLINE_EXTEND) ||
	    IS_ENABLED(CONFIG_CMDLINE_FORCE) ||
	    fdt_cmdline_size == 0 /* CONFIG_CMDLINE_FALLBACK */) {
		strlcat(early_cmdline, CONFIG_CMDLINE, COMMAND_LINE_SIZE);
	}

	return early_cmdline;
}

#if IS_ENABLED(CONFIG_TACHYUM_REDUCED_PWL)
static void __init disable_pgtable_l5(void);
static void __init disable_pgtable_l4(void);
static void __init parse_mmu_opts(uintptr_t dtb_pa)
{
	char *cmdline = get_early_cmdline(dtb_pa);

#ifdef xMMU_MMU_PWL4_SETTINGS
	if (cmdline != NULL && (strstr(cmdline, "no5lvl")))
		disable_pgtable_l5();
#endif
#ifdef xMMU_MMU_PWL3_SETTINGS
	if (cmdline != NULL && (strstr(cmdline, "no4lvl")))
		disable_pgtable_l4();
#endif
}
#endif

/*
 * setup_vm() is called from head.S with MMU-off.
 *
 * Following requirements should be honoured for setup_vm() to work
 * correctly:
 * 1) It should use PC-relative addressing for accessing kernel symbols.
 *    To achieve this we always use GCC cmodel=medany.
 * 2) The compiler instrumentation for FTRACE will not work for setup_vm()
 *    so disable compiler instrumentation when FTRACE is enabled.
 *
 * Currently, the above requirements are honoured by using custom CFLAGS
 * for init.o in mm/Makefile.
 */
asmlinkage void __init setup_vm(uintptr_t dtb_pa)
{
	uintptr_t va, end_va;
	uintptr_t load_pa = (uintptr_t)(&_start);
	uintptr_t load_sz = (uintptr_t)(&_end) - load_pa;
	uintptr_t map_size = best_map_size(load_pa, MAX_EARLY_MAPPING_SIZE);

	va_pa_offset = PAGE_OFFSET - load_pa;
	pfn_base = PFN_DOWN(load_pa);

#if IS_ENABLED(CONFIG_TACHYUM_REDUCED_PWL)
	if (dtb_pa)
		parse_mmu_opts(dtb_pa);
	else if (&__dtb_start[0] != &__dtb_end[0])
		parse_mmu_opts((uintptr_t)&__dtb_start[0]);
#endif

#if (CONFIG_PGTABLE_LEVELS == 5)
	/* Setup early tables for fixmap PMD. Tables will be destroyed at 'free_reserved_area' */
	create_p4d_mapping(early_p4d, FIXADDR_START,
			   (uintptr_t)early_pud,
			   P4D_SIZE, PAGE_TABLE);
	create_pud_mapping(early_pud, FIXADDR_START,
			   (uintptr_t)fixmap_pmd,
			   PUD_SIZE, PAGE_TABLE);
	create_pmd_mapping(fixmap_pmd, FIXADDR_START,
			   (uintptr_t)fixmap_pte,
			   PMD_SIZE, PAGE_TABLE);
	create_pgd_mapping(early_pg_dir, FIXADDR_START,
				pgtable_l5_enabled ? (uintptr_t)early_p4d : (uintptr_t)early_pud,
				PGDIR_SIZE, PAGE_TABLE);
#elif (CONFIG_PGTABLE_LEVELS == 4)
	/* Setup early tables for fixmap PMD. Tables will be destroyed at 'free_reserved_area' */
	create_pud_mapping(early_pud, FIXADDR_START,
			   (uintptr_t)fixmap_pmd,
			   PUD_SIZE, PAGE_TABLE);
	create_pmd_mapping((pmd_t*)pmd_view((uintptr_t)fixmap_pmd, FIXADDR_START), FIXADDR_START,
			   (uintptr_t)fixmap_pte,
			   PMD_SIZE, PAGE_TABLE);
	create_pgd_mapping(early_pg_dir, FIXADDR_START,
				pgtable_l4_enabled ? (uintptr_t)early_pud : (uintptr_t)fixmap_pmd,
				PGDIR_SIZE, PAGE_TABLE);
#elif (CONFIG_PGTABLE_LEVELS == 3)
	/* Setup early tables for fixmap PMD. Tables will be destroyed at 'free_reserved_area' */
	create_pgd_mapping(early_pg_dir, FIXADDR_START,
			   (uintptr_t)fixmap_pmd,
			   PGDIR_SIZE, PAGE_TABLE);
	create_pmd_mapping(fixmap_pmd, FIXADDR_START,
			   (uintptr_t)fixmap_pte,
			   PMD_SIZE, PAGE_TABLE);
#else
#error Unsupported PGTABLE_LEVELS
#endif

	/*
	 * Setup early PGD covering entire kernel which will allows
	 * us to reach paging_init(). We map all memory banks later
	 * in setup_vm_final() below.
	 */

	end_va = PAGE_OFFSET + load_sz;
	for (va = PAGE_OFFSET; va < end_va &&
		va < PAGE_OFFSET + MAX_EARLY_MAPPING_SIZE; va += map_size)
		create_pgd_mapping(early_pg_dir, va,
				   load_pa + (va - PAGE_OFFSET),
				   map_size, PAGE_KERNEL_EXEC);

	if (dtb_pa) { /* highest priority - passed from bootloader when execution passed to _start */
		/* Create fixed mapping for early FDT parsing */
		end_va = __fix_to_virt(FIX_FDT) + FIX_FDT_SIZE;
		for (va = __fix_to_virt(FIX_FDT); va < end_va; va += PAGE_SIZE)
			create_pte_mapping(fixmap_pte, va,
					   dtb_pa + (va - __fix_to_virt(FIX_FDT)),
					   PAGE_SIZE, PAGE_KERNEL);
		/* Save pointer to DTB for early FDT parsing */
		dtb_early_va = (void *)fix_to_virt(FIX_FDT) + (dtb_pa & ~PAGE_MASK);
		dtb_early_pa = dtb_pa;
#if  0 && defined(CONFIG_INITRAMFS_SOURCE)
	} else if ((__injected_dtb_start + 4) != __injected_dtb_end) {
		/* dummy 4B section left in kernel was later updated by objcopy
		 * Higher priority than compile time one
		 */
		/* Save pointer to DTB for early FDT parsing */
		dtb_early_va = PAGE_OFFSET + (__injected_dtb_start - load_pa);
		dtb_early_pa = (uintptr_t)__injected_dtb_start;
#endif
	} else if (&__dtb_start[0] != &__dtb_end[0]) {
		/* created during kernel compile time */
		/* Save pointer to DTB for early FDT parsing */
		dtb_early_va = PAGE_OFFSET + (__dtb_start - load_pa);
		dtb_early_pa = (uintptr_t)__dtb_start;
	} else {
		/* no FDT at all */
		BUG_ON(1);
	}
}

#ifdef CONFIG_STRICT_KERNEL_RWX
void mark_rodata_ro(void)
{
	unsigned long text_start = (unsigned long)_text;
	unsigned long rodata_start = (unsigned long)__start_rodata;
	unsigned long data_start = (unsigned long)_data;
	unsigned long max_low = (unsigned long)(__va(PFN_PHYS(max_low_pfn)));

	printk(KERN_INFO "Write protecting the kernel read-only data: %lx .. %lx\n", text_start, data_start-1);
	set_memory_ro(text_start, (data_start - text_start) >> PAGE_SHIFT);

	printk(KERN_INFO "Removing EXEC from kernel pages: %lx .. %lx\n", rodata_start, max_low-1);
	set_memory_nx(rodata_start, (max_low - rodata_start) >> PAGE_SHIFT);

	/* XXX consider unmapping text/rodata gap and rodata/data gap */

	/* The W^X check is run by mark_readonly() in init/main.c right after
	 * this returns; there is nothing to call from here.
	 */
}
#endif

/*
 * The kernel executes out of the linear mapping, so the linear map cannot
 * simply be made non-executable wholesale: the ranges holding kernel code
 * have to stay executable in place.  Those are [_text, _etext) and the init
 * text [__init_begin, __init_end); everything else -- rodata, data, and all
 * other RAM -- is mapped PAGE_KERNEL so that the linear-map alias of an
 * arbitrary page is not executable.
 *
 * mark_rodata_ro() narrows this further once init is done, and free_initmem()
 * drops X from the init range as it is released.
 */
static bool __init va_is_kernel_text(uintptr_t va)
{
	return (va >= (uintptr_t)_text && va < PAGE_ALIGN((uintptr_t)_etext)) ||
	       (va >= (uintptr_t)__init_begin && va < (uintptr_t)__init_end);
}

/* Does [va, va + size) touch the kernel image at all? */
static bool __init va_range_hits_kernel(uintptr_t va, uintptr_t size)
{
	return va < (uintptr_t)_end && va + size > (uintptr_t)_text;
}

static void __init setup_vm_final(void)
{
	uintptr_t va, map_size, chunk;
	phys_addr_t pa, start, end;
	struct memblock_region *reg;

	/* Requires at least 3 levels, link to 'fixmap_pte' */
	use_behavior = FIXMAP_BEHAVIOR;
	create_pgd_mapping(swapper_pg_dir, FIXADDR_START, __pa(fixmap_pte), PMD_SIZE, PAGE_TABLE);

	/* Map all memory banks */
	for_each_mem_region(reg) {
		start = reg->base;
		end = start + reg->size;

		if (start >= end)
			break;
		if (memblock_is_nomap(reg))
			continue;
		if (start <= __pa(PAGE_OFFSET) && __pa(PAGE_OFFSET) < end)
			start = __pa(PAGE_OFFSET);

		map_size = best_map_size(start, end - start);
		for (pa = start; pa < end; pa += chunk) {
			va = (uintptr_t)__va(pa);

			/*
			 * Drop to base pages across the kernel image so that
			 * text can stay executable while its neighbours are
			 * not -- and so mark_rodata_ro() finds the range
			 * already split.  Elsewhere keep the large leaves,
			 * but only where they still fit and stay aligned.
			 */
			chunk = map_size;
			if (chunk > PAGE_SIZE &&
			    (!IS_ALIGNED(pa, chunk) || pa + chunk > end ||
			     va_range_hits_kernel(va, chunk)))
				chunk = PAGE_SIZE;

			create_pgd_mapping(swapper_pg_dir, va, pa, chunk,
					   va_is_kernel_text(va) ?
					   PAGE_KERNEL_EXEC : PAGE_KERNEL);
		}
	}

#ifdef CONFIG_KASAN
	kasan_swapper_init();
#endif

#if (CONFIG_PGTABLE_LEVELS == 5)
	/* Clear fixmap PTE and PMD mappings */
	clear_fixmap(FIX_PTE);
	clear_fixmap(FIX_PMD);
	clear_fixmap(FIX_PUD);
	clear_fixmap(FIX_P4D);
#elif (CONFIG_PGTABLE_LEVELS == 4)
	/* Clear fixmap PTE and PMD mappings */
	clear_fixmap(FIX_PTE);
	clear_fixmap(FIX_PMD);
	clear_fixmap(FIX_PUD);
#elif (CONFIG_PGTABLE_LEVELS == 3)
	/* Clear fixmap PTE and PMD mappings */
	clear_fixmap(FIX_PTE);
	clear_fixmap(FIX_PMD);
#else
#error Unsupported PGTABLE_LEVELS
#endif

	use_behavior = ALLOC_BEHAVIOR;

	/* Move to swapper page table */
	csr_write(kmmu, FIELD_PREP(TACHYUM_xMMU_PA_MASK, (__pa(swapper_pg_dir) >> TACHYUM_xMMU_PA_SHIFT)) | tachyum_mmu_opts);
	kummu_set_reserved();

	local_flush_tlb_all();
}
#endif /* CONFIG_MMU */

void __init paging_init(void)
{
	setup_vm_final();
}

void __init misc_mem_init(void)
{
	arch_numa_init();
	sparse_init();
	zone_sizes_init();
}

#ifdef CONFIG_SPARSEMEM_VMEMMAP
int __meminit vmemmap_populate(unsigned long start, unsigned long end, int node,
			       struct vmem_altmap *altmap)
{
	return vmemmap_populate_basepages(start, end, node, NULL);
}
#endif

void free_initmem(void)
{
	unsigned long init_begin = (unsigned long)__init_begin;
	unsigned long init_end = (unsigned long)__init_end;

	/*
	 * The init text is mapped executable by setup_vm_final(); drop X
	 * before the pages go back to the allocator, or they linger as a
	 * writable+executable linear-map alias of ordinary free memory.
	 */
	set_memory_nx(init_begin, (init_end - init_begin) >> PAGE_SHIFT);

	/* opcode with all zeros is ILLOP so it is better poison than
	 * default POISON_FREE_INITMEM
	 */
	free_initmem_default(0);
}

#if defined(CONFIG_EXECMEM)
#if defined(MODULES_VADDR)
static struct execmem_info execmem_info __ro_after_init;

struct execmem_info __init *execmem_arch_setup(void)
{
	execmem_info = (struct execmem_info){
		.ranges = {
			[EXECMEM_DEFAULT] = {
				.start	= MODULES_VADDR,
				.end	= MODULES_END,
				.pgprot	= PAGE_KERNEL,
				.alignment = 1,
			},
			[EXECMEM_KPROBES] = {
				.start	= VMALLOC_START,
				.end	= VMALLOC_END,
				.pgprot	= PAGE_KERNEL_READ_EXEC,
				.alignment = 1,
			},
#if defined(CONFIG_BPF_JIT)
			[EXECMEM_BPF] = {
				.start	= BPF_JIT_REGION_START,
				.end	= BPF_JIT_REGION_END,
				.pgprot	= PAGE_KERNEL,
				.alignment = PAGE_SIZE,
			},
#endif
		},
	};

	return &execmem_info;
}
#endif
#endif

#ifdef CONFIG_TACHYUM_REDUCED_PWL
#ifdef xMMU_MMU_PWL4_SETTINGS
static void __init disable_pgtable_l5(void)
{
	pgtable_l5_enabled = false;
	pgtable_l4_enabled = true;
	tachyum_mmu_opts = xMMU_MMU_PWL4_SETTINGS;
}

static int __init print_no5lvl(char *p)
{
	pr_info("Disabled 5-level paging");
	return 0;
}
early_param("no5lvl", print_no5lvl);
#endif

#ifdef xMMU_MMU_PWL3_SETTINGS
static void __init disable_pgtable_l4(void)
{
	pgtable_l5_enabled = false;
	pgtable_l4_enabled = false;
	tachyum_mmu_opts = xMMU_MMU_PWL3_SETTINGS;
}

static int __init print_no4lvl(char *p)
{
	pr_info("Disabled 4-level paging");
	return 0;
}
early_param("no4lvl", print_no4lvl);
#endif
#endif
