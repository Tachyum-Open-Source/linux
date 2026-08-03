// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/err.h>
#include <linux/hugetlb.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include <linux/kvm_host.h>
#include <linux/sched/signal.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/purge.h>

void kvm_arch_mmu_enable_log_dirty_pt_masked(struct kvm *kvm,
					     struct kvm_memory_slot *slot,
					     gfn_t gfn_offset,
					     unsigned long mask)
{
	BUG_ON(0);
}

void kvm_arch_sync_dirty_log(struct kvm *kvm, struct kvm_memory_slot *memslot)
{
	BUG_ON(0);
}

void kvm_arch_flush_remote_tlbs_memslot(struct kvm *kvm,
					const struct kvm_memory_slot *memslot)
{
	BUG_ON(0);
}

void kvm_arch_free_memslot(struct kvm *kvm, struct kvm_memory_slot *free)
{
}

void kvm_arch_memslots_updated(struct kvm *kvm, u64 gen)
{
	BUG_ON(0);
}

/* Stage-2 walkers, defined next to the fault path they mirror. */
static void kvm_stage2_unmap_range(struct kvm *kvm, gpa_t start, u64 size);
static void kvm_stage2_free_tree(struct kvm *kvm, bool free_pgd);

void kvm_arch_flush_shadow_all(struct kvm *kvm)
{
	spin_lock(&kvm->mmu_lock);
	kvm_stage2_free_tree(kvm, false);
	spin_unlock(&kvm->mmu_lock);
}

void kvm_arch_flush_shadow_memslot(struct kvm *kvm,
				   struct kvm_memory_slot *slot)
{
	spin_lock(&kvm->mmu_lock);
	kvm_stage2_unmap_range(kvm, slot->base_gfn << PAGE_SHIFT,
			       slot->npages << PAGE_SHIFT);
	spin_unlock(&kvm->mmu_lock);
}

void kvm_arch_commit_memory_region(struct kvm *kvm,
				struct kvm_memory_slot *old,
				const struct kvm_memory_slot *new,
				enum kvm_mr_change change)
{
	/*
	 * At this point memslot has been committed and there is an
	 * allocated dirty_bitmap[], dirty pages will be tracked while the
	 * memory slot is write protected.
	 */
	if (change != KVM_MR_DELETE && new->flags & KVM_MEM_LOG_DIRTY_PAGES) {
		/*
		 * If we're with initial-all-set, we don't need to write
		 * protect any pages because they're all reported as dirty.
		 * Huge pages and normal pages will be write protect gradually.
		 */

		if (!kvm_dirty_log_manual_protect_and_init_set(kvm)) {
					BUG_ON(0);
#if 0
			kvm_mmu_wp_memory_region(kvm, new->id);
#endif
		}

	}
}

int kvm_arch_prepare_memory_region(struct kvm *kvm,
				const struct kvm_memory_slot *old,
				struct kvm_memory_slot *new,
				enum kvm_mr_change change)
{
	/* generic code */
	hva_t hva = new->userspace_addr;
	hva_t reg_end = hva + (new->npages << PAGE_SHIFT);
	bool writable = !(new->flags & KVM_MEM_READONLY);
	int ret = 0;
	gpa_t base_gpa = new->base_gfn << PAGE_SHIFT;

	if (change != KVM_MR_CREATE && change != KVM_MR_MOVE &&
			change != KVM_MR_FLAGS_ONLY)
		return 0;

	//TODO: verify memory range of 2.nd stage
	/*
	 * Prevent userspace from creating a memory region outside of the IPA
	 * space addressable by the KVM guest IPA space.
	 */
	// if (memslot->base_gfn + memslot->npages >=
	//     (4 * 1024 * 1024 >> PAGE_SHIFT))
	// 	return -EFAULT;

	mmap_read_lock(current->mm);

	/*
	 * A memory region could potentially cover multiple VMAs, and
	 * any holes between them, so iterate over all of them to find
	 * out if we can map any of them right now.
	 *
	 *     +--------------------------------------------+
	 * +---------------+----------------+   +----------------+
	 * |   : VMA 1     |      VMA 2     |   |    VMA 3  :    |
	 * +---------------+----------------+   +----------------+
	 *     |               memory region                |
	 *     +--------------------------------------------+
	 */
	do {
		struct vm_area_struct *vma = find_vma(current->mm, hva);
		hva_t vm_start, vm_end;

		if (!vma || vma->vm_start >= reg_end)
			break;

		/*
		 * Mapping a read-only VMA is only allowed if the
		 * memory region is configured as read-only.
		 */
		if (writable && !(vma->vm_flags & VM_WRITE)) {
			ret = -EPERM;
			break;
		}

		/* Take the intersection of this VMA with the memory region */
		vm_start = max(hva, vma->vm_start);
		vm_end = min(reg_end, vma->vm_end);

		if (vma->vm_flags & VM_PFNMAP) {
			gpa_t gpa = base_gpa +
				    (vm_start - new->userspace_addr);
			phys_addr_t pa;
			(void)gpa;

			pa = (phys_addr_t)vma->vm_pgoff << PAGE_SHIFT;
			pa += vm_start - vma->vm_start;

			/* IO region dirty page logging not allowed */
			if (new->flags & KVM_MEM_LOG_DIRTY_PAGES) {
				ret = -EINVAL;
				goto out;
			}

#if 0 // TODO
			ret = stage2_ioremap(kvm, gpa, pa,
					     vm_end - vm_start, writable);
			if (ret)
				break;
#endif
		}
		hva = vm_end;
	} while (hva < reg_end);

	if (change == KVM_MR_FLAGS_ONLY)
		goto out;

#if 0
	spin_lock(&kvm->mmu_lock);
	if (ret)
		stage2_unmap_range(kvm, mem->guest_phys_addr,
				   mem->memory_size, false);
	spin_unlock(&kvm->mmu_lock);
#endif

out:
	mmap_read_unlock(current->mm);
	return ret;
}

int kvm_unmap_hva_range(struct kvm *kvm, unsigned long start,
			unsigned long end, unsigned int flags)
{
	BUG_ON(0);

	if (!kvm->arch.pgd)
		return 0;

	return 0;
}

int kvm_set_spte_hva(struct kvm *kvm, unsigned long hva, pte_t pte)
{
	BUG_ON(0);

	if (!kvm->arch.pgd)
		return 0;

	return 0;
}

int kvm_age_hva(struct kvm *kvm, unsigned long start, unsigned long end)
{
	BUG_ON(0);

	if (!kvm->arch.pgd)
		return 0;

	return 0;
}

int kvm_test_age_hva(struct kvm *kvm, unsigned long hva)
{
	BUG_ON(0);

	if (!kvm->arch.pgd)
		return 0;

	return 0;
}

/*
 * Order of the stage-2 PGD allocation; kept next to the allocator so that
 * kvm_tachyum_stage2_free_pgd() cannot fall out of sync with it.
 */
#define KVM_STAGE2_PGD_ORDER	1

int kvm_tachyum_stage2_alloc_pgd(struct kvm *kvm)
{
	struct page *pgd_page;

	if (kvm->arch.pgd != NULL) {
		kvm_err("kvm_arch already initialized?\n");
		return -EINVAL;
	}

	pgd_page = alloc_pages(GFP_KERNEL | __GFP_ZERO, KVM_STAGE2_PGD_ORDER);
	if (!pgd_page)
		return -ENOMEM;
	kvm->arch.pgd = page_to_virt(pgd_page);
	kvm->arch.pgd_phys = page_to_phys(pgd_page);

	return 0;
}

/* PTE */
static inline pte_t *kvm_pte_offset(pmd_t *pmd, u64 address)
{
	return (pte_t *)pmd_page_vaddr(*pmd) + pte_index(address);
}

static inline int __kvm_pte_alloc(struct kvm *kvm, pmd_t *pmd,
		unsigned long address)
{
	unsigned long newp;

	newp = get_zeroed_page(GFP_KERNEL_ACCOUNT);
	if (!newp)
		return -ENOMEM;

	set_pmd(pmd, pfn_pmd(phys_to_pfn(__pa(newp)), __pgprot(_PAGE_TABLE)));
	return 0;
}

static inline pte_t *kvm_pte_alloc(struct kvm *kvm, pmd_t *pmd,
		unsigned long address)
{
	return (unlikely(pmd_none(*pmd)) && __kvm_pte_alloc(kvm, pmd, address)) ?
		NULL : kvm_pte_offset(pmd, address);
}

/* PMD */
static inline pmd_t *kvm_pmd_offset(pud_t *pud, u64 address)
{
	return (pmd_t *)pud_pgtable(*pud) + pmd_index(address);
}

static inline int __kvm_pmd_alloc(struct kvm *kvm, pud_t *pud,
		unsigned long address)
{
	unsigned long newp;

	newp = get_zeroed_page(GFP_KERNEL_ACCOUNT);
	if (!newp)
		return -ENOMEM;

	set_pud(pud, pfn_pud(phys_to_pfn(__pa(newp)), __pgprot(_PAGE_TABLE)));
	return 0;
}

static inline pmd_t *kvm_pmd_alloc(struct kvm *kvm, pud_t *pud,
		unsigned long address)
{
	return (unlikely(pud_none(*pud)) && __kvm_pmd_alloc(kvm, pud, address)) ?
		NULL : kvm_pmd_offset(pud, address);
}

/* PUD */
static inline pud_t *kvm_pud_offset(p4d_t *p4d, u64 address)
{
	return (pud_t *)p4d_pgtable(*p4d) + pud_index(address);
}

static inline int __kvm_pud_alloc(struct kvm *kvm, p4d_t *p4d,
		unsigned long address)
{
	unsigned long newp;

	newp = get_zeroed_page(GFP_KERNEL_ACCOUNT);
	if (!newp)
		return -ENOMEM;

	set_p4d(p4d, pfn_p4d(phys_to_pfn(__pa(newp)), __pgprot(_PAGE_TABLE)));
	return 0;
}

static inline pud_t *kvm_pud_alloc(struct kvm *kvm, p4d_t *p4d,
		unsigned long address)
{
	return (unlikely(p4d_none(*p4d)) && __kvm_pud_alloc(kvm, p4d, address)) ?
		NULL : kvm_pud_offset(p4d, address);
}

/* P4D */
static inline p4d_t *kvm_p4d_offset(pgd_t *pgd, u64 address)
{
	return (p4d_t *)pgd_page_vaddr(*pgd) + p4d_index(address);
	//BUG_ON(1);
	//FIXME for 64K pages
	return (p4d_t*)pgd;
}

static inline int __kvm_p4d_alloc(struct kvm *kvm, pgd_t *pgd,
		unsigned long address)
{
	unsigned long newp;

	newp = get_zeroed_page(GFP_KERNEL_ACCOUNT);
	if (!newp)
		return -ENOMEM;

	set_pgd(pgd, pfn_pgd(phys_to_pfn(__pa(newp)), __pgprot(_PAGE_TABLE)));
	return 0;
}

static inline p4d_t *kvm_p4d_alloc(struct kvm *kvm, pgd_t *pgd,
		unsigned long address)
{
	return (unlikely(pgd_none(*pgd)) && __kvm_p4d_alloc(kvm, pgd, address)) ?
		NULL : kvm_p4d_offset(pgd, address);
}

/* PGD */
static inline pgd_t *kvm_pgd_offset(struct kvm *kvm, u64 address)
{
	return (kvm->arch.pgd + pgd_index(address));
}

void tachyum_kvm_trap_me(void);

/*
 * Give back the host page reference owned by a stage-2 entry.  Stage-2 leaves
 * map guest memory obtained from gfn_to_pfn_prot(); kvm_release_pfn_*() itself
 * filters out error and non-refcounted pfns, so nothing else has to be checked
 * here.  The guest may have written through any writable mapping.
 */
static void kvm_stage2_put_pfn(pte_t pte)
{
	if (pte_write(pte))
		kvm_release_pfn_dirty(pte_pfn(pte));
	else
		kvm_release_pfn_clean(pte_pfn(pte));
}

void fix_guest_memory2(struct kvm *kvm, u64 fault_addr, kvm_pfn_t hfn, pgprot_t gprot, bool should_create, bool writeable)
{
	pgd_t *pgd; p4d_t *p4d; pud_t *pud; pmd_t *pmd; pte_t *pte;
	u64 req_addr;
	pte_t old;

	spin_lock(&kvm->mmu_lock);
	req_addr = (fault_addr >> PAGE_SHIFT) << PAGE_SHIFT;
	pgd = kvm_pgd_offset(kvm, req_addr);
	p4d = kvm_p4d_alloc(kvm, pgd, req_addr);
	pud = p4d ? kvm_pud_alloc(kvm, p4d, req_addr) : NULL;
	pmd = pud ? kvm_pmd_alloc(kvm, pud, req_addr) : NULL;
	pte = pmd ? kvm_pte_alloc(kvm, pmd, req_addr) : NULL;
	if (!pte) {
		/*
		 * Out of memory somewhere down the table walk: no entry is
		 * going to own @hfn, so hand its reference back instead of
		 * walking into the NULL the failing level returned.
		 */
		spin_unlock(&kvm->mmu_lock);
		kvm_release_pfn_clean(hfn);
		return;
	}

	/* Set default memory attribute */
	gprot = __pgprot(pgprot_val(gprot) | _PAGE_ATTR_MEMORY);

	old = *pte;
	if (!should_create && pte_none(old)) {
		BUG_ON(1);
		/* Nothing took ownership of @hfn, so give the reference back. */
		kvm_release_pfn_clean(hfn);
	} else {
		set_pte(pte, pfn_pte(hfn, gprot));

		/*
		 * Every present stage-2 PTE owns exactly one reference on the
		 * host pfn it maps.  The reference gfn_to_pfn_prot() just took
		 * for @hfn is handed over to the entry installed above, so the
		 * one owned by the entry it replaced has to be dropped -- also
		 * when both map the same pfn (a read fault followed by a write
		 * fault on the same page), otherwise every refault pins the
		 * page once more and nothing ever balances it.
		 */
		if (!pte_none(old))
			kvm_stage2_put_pfn(old);
	}

	spin_unlock(&kvm->mmu_lock);
}

/*
 * Stage-2 unmap and teardown.
 *
 * The fault path above builds the stage-2 tables out of plain zeroed pages
 * (one page per table, see __kvm_p4d_alloc() and friends) and only ever
 * installs leaves at PTE level.  The walkers below mirror that layout: they
 * reach the entries through the very same accessors, drop the page reference
 * owned by every leaf they clear and, on teardown, free the table pages.
 *
 * Tables are walked over a page worth of entries rather than over PTRS_PER_*:
 * the allocation size is what bounds the entries the fault path can ever have
 * written, and the two disagree once a level spans more than one page
 * (CONFIG_PGTABLE_L23_MERGE).
 *
 * Entries are tested with native_*_none() throughout: the folding-aware
 * pgd_none()/p4d_none()/pud_none() report "never none" for a level that is
 * folded away, while the fault path allocates a table at every level
 * unconditionally.  A zero entry means there is nothing below it, in any
 * configuration.
 */
#define KVM_STAGE2_ENTRIES(type)	(PAGE_SIZE / sizeof(type))

/* GPA range covered by the stage-2 PGD, matching kvm_pgd_offset(). */
#define KVM_STAGE2_SIZE			(PGDIR_SIZE * PTRS_PER_PGDIR)

static void stage2_clear_pte(pte_t *ptep)
{
	pte_t pte = *ptep;

	set_pte(ptep, __pte(0));
	kvm_stage2_put_pfn(pte);
}

static void stage2_unmap_ptes(pmd_t *pmd, u64 addr, u64 end)
{
	do {
		pte_t *pte = kvm_pte_offset(pmd, addr);

		if (!pte_none(*pte))
			stage2_clear_pte(pte);
	} while (addr += PAGE_SIZE, addr != end);
}

static void stage2_unmap_pmds(pud_t *pud, u64 addr, u64 end)
{
	u64 next;

	do {
		pmd_t *pmd = kvm_pmd_offset(pud, addr);

		next = pmd_addr_end(addr, end);
		if (!native_pmd_none(*pmd))
			stage2_unmap_ptes(pmd, addr, next);
	} while (addr = next, addr != end);
}

static void stage2_unmap_puds(p4d_t *p4d, u64 addr, u64 end)
{
	u64 next;

	do {
		pud_t *pud = kvm_pud_offset(p4d, addr);

		next = pud_addr_end(addr, end);
		if (!native_pud_none(*pud))
			stage2_unmap_pmds(pud, addr, next);
	} while (addr = next, addr != end);
}

static void stage2_unmap_p4ds(pgd_t *pgd, u64 addr, u64 end)
{
	u64 next;

	do {
		p4d_t *p4d = kvm_p4d_offset(pgd, addr);

		next = p4d_addr_end(addr, end);
		if (!native_p4d_none(*p4d))
			stage2_unmap_puds(p4d, addr, next);
	} while (addr = next, addr != end);
}

/*
 * Drop the stage-2 mappings of a GPA range, releasing the host page reference
 * each of them owns.  Table pages are left in place; they are freed when the
 * VM is torn down.  Must be called with kvm->mmu_lock held.
 */
static void kvm_stage2_unmap_range(struct kvm *kvm, gpa_t start, u64 size)
{
	u64 addr, end, next;

	lockdep_assert_held(&kvm->mmu_lock);

	if (!kvm->arch.pgd)
		return;

	addr = ALIGN_DOWN(start, PAGE_SIZE);
	end = min_t(u64, ALIGN(start + size, PAGE_SIZE), KVM_STAGE2_SIZE);
	if (addr >= end)
		return;

	do {
		pgd_t *pgd = kvm_pgd_offset(kvm, addr);

		next = pgd_addr_end(addr, end);
		if (!native_pgd_none(*pgd))
			stage2_unmap_p4ds(pgd, addr, next);
	} while (addr = next, addr != end);

	purge_guest_global_whole(kvm->arch.gid);
}

static void stage2_free_pte_table(pmd_t *pmd)
{
	pte_t *ptep = kvm_pte_offset(pmd, 0);
	unsigned int i;

	for (i = 0; i < KVM_STAGE2_ENTRIES(pte_t); i++)
		if (!pte_none(ptep[i]))
			stage2_clear_pte(&ptep[i]);

	set_pmd(pmd, __pmd(0));
	free_page((unsigned long)ptep);
}

static void stage2_free_pmd_table(pud_t *pud)
{
	pmd_t *pmdp = kvm_pmd_offset(pud, 0);
	unsigned int i;

	for (i = 0; i < KVM_STAGE2_ENTRIES(pmd_t); i++)
		if (!native_pmd_none(pmdp[i]))
			stage2_free_pte_table(&pmdp[i]);

	set_pud(pud, __pud(0));
	free_page((unsigned long)pmdp);
}

static void stage2_free_pud_table(p4d_t *p4d)
{
	pud_t *pudp = kvm_pud_offset(p4d, 0);
	unsigned int i;

	for (i = 0; i < KVM_STAGE2_ENTRIES(pud_t); i++)
		if (!native_pud_none(pudp[i]))
			stage2_free_pmd_table(&pudp[i]);

	set_p4d(p4d, __p4d(0));
	free_page((unsigned long)pudp);
}

static void stage2_free_p4d_table(pgd_t *pgd)
{
	p4d_t *p4dp = kvm_p4d_offset(pgd, 0);
	unsigned int i;

	for (i = 0; i < KVM_STAGE2_ENTRIES(p4d_t); i++)
		if (!native_p4d_none(p4dp[i]))
			stage2_free_pud_table(&p4dp[i]);

	set_pgd(pgd, __pgd(0));
	free_page((unsigned long)p4dp);
}

/*
 * Tear the whole stage-2 tree down: release the host page reference of every
 * mapping and free every table page.  With @free_pgd the root itself goes
 * away as well.  Must be called with kvm->mmu_lock held.
 */
static void kvm_stage2_free_tree(struct kvm *kvm, bool free_pgd)
{
	pgd_t *pgdp = kvm->arch.pgd;
	unsigned long i, nr;

	lockdep_assert_held(&kvm->mmu_lock);

	if (!pgdp)
		return;

	/*
	 * Bound the walk both by what kvm_pgd_offset() can index and by what
	 * was actually allocated for the root.
	 */
	nr = min_t(unsigned long, PTRS_PER_PGDIR,
		   (PAGE_SIZE << KVM_STAGE2_PGD_ORDER) / sizeof(pgd_t));

	for (i = 0; i < nr; i++)
		if (!native_pgd_none(pgdp[i]))
			stage2_free_p4d_table(&pgdp[i]);

	purge_guest_global_whole(kvm->arch.gid);

	if (free_pgd) {
		kvm->arch.pgd = NULL;
		kvm->arch.pgd_phys = 0;
		free_pages((unsigned long)pgdp, KVM_STAGE2_PGD_ORDER);
	}
}

void kvm_tachyum_stage2_free_pgd(struct kvm *kvm)
{
	spin_lock(&kvm->mmu_lock);
	kvm_stage2_free_tree(kvm, true);
	spin_unlock(&kvm->mmu_lock);
}

bool kvm_age_gfn(struct kvm *kvm, struct kvm_gfn_range *range)
{
	return true;
}

/*
 * NOTE: this and the other kvm_*_gfn() handlers are dead code as things
 * stand: KVM_GENERIC_MMU_NOTIFIER is not selected (the KVM_ARCH_WANT_MMU_NOTIFIER
 * define in asm/kvm_host.h is a leftover of the pre-6.12 spelling), so the
 * generic MMU-notifier machinery they belong to is not built at all.  Wiring
 * them up needs more than an unmap: the fault path has to grow the
 * mmu_invalidate_seq retry, otherwise an invalidation racing a fault leaves a
 * stale mapping behind.  Until then every mapped guest page stays pinned for
 * the lifetime of the VM (see fix_guest_memory2()).
 */
bool kvm_unmap_gfn_range(struct kvm *kvm, struct kvm_gfn_range *range)
{
	return false;
}

bool kvm_set_spte_gfn(struct kvm *kvm, struct kvm_gfn_range *range)
{
#if 0
	kvm_pfn_t pfn = pte_pfn(range->pte);
	int ret;

	if (!kvm->arch.mmu.pgt)
		return false;

	WARN_ON(range->end - range->start != 1);

	ret = sanitise_mte_tags(kvm, pfn, PAGE_SIZE);
	if (ret)
		return false;

	/*
	 * We've moved a page around, probably through CoW, so let's treat
	 * it just like a translation fault and the map handler will clean
	 * the cache to the PoC.
	 *
	 * The MMU notifiers will have unmapped a huge PMD before calling
	 * ->change_pte() (which in turn calls kvm_set_spte_gfn()) and
	 * therefore we never need to clear out a huge PMD through this
	 * calling path and a memcache is not required.
	 */
	kvm_pgtable_stage2_map(kvm->arch.mmu.pgt, range->start << PAGE_SHIFT,
			       PAGE_SIZE, __pfn_to_phys(pfn),
			       KVM_PGTABLE_PROT_R, NULL);
#endif

	return false;
}



bool kvm_test_age_gfn(struct kvm *kvm, struct kvm_gfn_range *range)
{
	// if (!kvm->arch.mmu.pgt)
	// 	return false;

	// return kvm_pgtable_stage2_is_young(kvm->arch.mmu.pgt,
	// 				   range->start << PAGE_SHIFT);

	return true;
}
