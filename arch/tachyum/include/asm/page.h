/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_PAGE_H
#define _ASM_TACHYUM_PAGE_H

#include <linux/pfn.h>
#include <linux/const.h>

#define PW_LVL_SIZE(shift)	(1UL << (shift))

#if CONFIG_TACHYUM_BASE_PAGE == 4
#define PAGE_SHIFT	(12)
#elif CONFIG_TACHYUM_BASE_PAGE == 64
#define PAGE_SHIFT	(16)
#else
#error "Unsupported TACHYUM_BASE_PAGE"
#endif

#define PAGE_SIZE	(_AC(1, UL) << PAGE_SHIFT)
#define PAGE_MASK	(~(PAGE_SIZE - 1))

/* TODO: need review */
#ifdef CONFIG_64BIT
#define HUGE_MAX_HSTATE		2
#else
#define HUGE_MAX_HSTATE		1
#endif

#if defined(CONFIG_TACHYUM_SUPER_PAGE_32M)
#define HPAGE_SHIFT		(PAGE_SHIFT + 9)
#else
#define HPAGE_SHIFT		PMD_SHIFT
#endif

#define HPAGE_SIZE		(_AC(1, UL) << HPAGE_SHIFT)
#define HPAGE_MASK		(~(HPAGE_SIZE - 1))
#define HUGETLB_PAGE_ORDER	(HPAGE_SHIFT - PAGE_SHIFT)

/*
 * PAGE_OFFSET -- the first address of the first page of memory.
 * When not using MMU this corresponds to the first free page in
 * physical memory (aligned on a page boundary).
 */
#define PAGE_OFFSET		_AC(CONFIG_PAGE_OFFSET, UL)

#define KERN_VIRT_SIZE (-PAGE_OFFSET)

#ifndef __ASSEMBLY__

#define PAGE_UP(addr)	(((addr)+((PAGE_SIZE)-1))&(~((PAGE_SIZE)-1)))
#define PAGE_DOWN(addr)	((addr)&(~((PAGE_SIZE)-1)))

/* align addr on a size boundary - adjust address up/down if needed */
#define _ALIGN_UP(addr, size)	(((addr)+((size)-1))&(~((size)-1)))
#define _ALIGN_DOWN(addr, size)	((addr)&(~((size)-1)))

/* align addr on a size boundary - adjust address up if needed */
#define _ALIGN(addr, size)	_ALIGN_UP(addr, size)

#if 0
#define clear_page(pgaddr)	__clear_page((pgaddr), PAGE_SIZE)
#define copy_page(to, from)	__copy_page((to), (from), PAGE_SIZE)

#define clear_user_page(pgaddr, vaddr, page)	__clear_page((pgaddr), PAGE_SIZE)
#define copy_user_page(vto, vfrom, vaddr, topg)	__copy_page((vto), (vfrom), PAGE_SIZE)
#else
#define clear_page(pgaddr)			_clear_page((pgaddr))
#define copy_page(to, from)			_copy_page((to), (from))
#define clear_user_page(pgaddr, vaddr, page)	_clear_user_page((pgaddr))
#define copy_user_page(vto, vfrom, vaddr, topg)	_copy_user_page((vto), (vfrom))

#ifndef __ASSEMBLY__
extern void _clear_page(void *addr);
extern void _copy_page(void *to, void *from);
extern void _clear_user_page(void *addr);
extern void _copy_user_page(void *to, void *from);
#endif
#endif

#ifndef __ASSEMBLY__
#ifdef CONFIG_TACHYUM_REDUCED_PWL
extern bool pgtable_l5_enabled;
extern bool pgtable_l4_enabled;
#else
#define pgtable_l5_enabled ((CONFIG_PGTABLE_LEVELS) >= 5)
#define pgtable_l4_enabled ((CONFIG_PGTABLE_LEVELS) >= 4)
#endif
#endif

/*
 * Use struct definitions to apply C type checking
 */

/* Page Global Directory entry */
typedef struct {
	unsigned long pgd;
} pgd_t;

/* Page Table entry */
typedef struct {
	unsigned long pte;
} pte_t;

typedef struct {
	unsigned long pgprot;
} pgprot_t;

typedef struct page *pgtable_t;

/* Cast page table record c-type to ulong */
#define pte_val(x)	((x).pte)
#define pgd_val(x)	((x).pgd)
#define pgprot_val(x)	((x).pgprot)

/* Cast ulong to page table record c-type */
#define __pte(x)	((pte_t) { (x) })
#define __pgd(x)	((pgd_t) { (x) })
#define __pgprot(x)	((pgprot_t) { (x) })

#define PTE_FMT "%016lx"

extern unsigned long va_pa_offset;
extern unsigned long pfn_base;

extern unsigned long max_low_pfn;
extern unsigned long min_low_pfn;

#define __pa(x)		((unsigned long)(x) - va_pa_offset)
#define __va(x)		((void *)((unsigned long) (x) + va_pa_offset))

#define phys_to_pfn(phys)	(PFN_DOWN(phys))
#define pfn_to_phys(pfn)	(PFN_PHYS(pfn))

#define pfn_to_kaddr(pfn)	__va((pfn) << PAGE_SHIFT)
#define virt_to_pfn(vaddr)	(phys_to_pfn(__pa(vaddr)))
#define pfn_to_virt(pfn)	(__va(pfn_to_phys(pfn)))

#define virt_to_page(vaddr)	(pfn_to_page(virt_to_pfn(vaddr)))
#define page_to_virt(page)	(pfn_to_virt(page_to_pfn(page)))

#define page_to_phys(page)	(pfn_to_phys(page_to_pfn(page)))
#define page_to_bus(page)	(page_to_phys(page))
#define phys_to_page(paddr)	(pfn_to_page(phys_to_pfn(paddr)))

#ifdef CONFIG_FLATMEM
#define pfn_valid(pfn) \
	(((pfn) >= pfn_base) && (((pfn)-pfn_base) < max_mapnr))
#endif

#define ARCH_PFN_OFFSET		(pfn_base)

#endif /* __ASSEMBLY__ */

#define virt_addr_valid(vaddr)	(pfn_valid(virt_to_pfn(vaddr)))

#define VM_DATA_DEFAULT_FLAGS	(VM_READ | VM_WRITE | \
				 VM_MAYREAD | VM_MAYWRITE | VM_MAYEXEC)

#include <asm-generic/memory_model.h>
#include <asm-generic/getorder.h>

#endif /* _ASM_TACHYUM_PAGE_H */
