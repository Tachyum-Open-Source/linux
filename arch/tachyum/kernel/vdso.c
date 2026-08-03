/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */
#include <linux/elf.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/binfmts.h>
#include <linux/err.h>

#include <asm/vdso.h>

extern char vdso_start[], vdso_end[];

static unsigned int vdso_pages;
static struct page **vdso_pagelist;

static int vdso_mremap(const struct vm_special_mapping *sm,
		       struct vm_area_struct *vma)
{
	current->mm->context.vdso = (void*)vma->vm_start;
	return 0;
}

enum tachyum_map {
	TACHYUM_VDSO_DATA,
	TACHYUM_VDSO_CODE,
};

static struct vm_special_mapping vdso_mapping[] = {
	[TACHYUM_VDSO_DATA] = {
		.name = "[vdso_data]",
		//.mremap = vdso_mremap,
	},
	[TACHYUM_VDSO_CODE] = {
		.name = "[vdso]",
		.mremap = vdso_mremap,
	}
};

/*
 * The vDSO data page.
 */
static union {
	struct vdso_data	data;
	u8			page[__VVAR_SIZE];
} vdso_data_store __page_aligned_data;
struct vdso_data *vdso_data = &vdso_data_store.data;

static int __init vdso_init(void)
{
	struct page *pg;
	unsigned int page_i = 0, data_i;

	vdso_pages = (vdso_end - vdso_start) >> PAGE_SHIFT;
	/* code pages + data pages + two null pages */
	vdso_pagelist =
		kcalloc(vdso_pages + __VVAR_PAGES, sizeof(struct page *), GFP_KERNEL);
	if (unlikely(vdso_pagelist == NULL)) {
		pr_err("vdso: pagelist allocation failed\n");
		return -ENOMEM;
	}

	if (vdso_pages) {
		vdso_mapping[TACHYUM_VDSO_CODE].pages = &vdso_pagelist[page_i];
		for (; page_i < vdso_pages; page_i++) {
			pg = virt_to_page(vdso_start + (page_i << PAGE_SHIFT));
			vdso_pagelist[page_i] = pg;
		}
	}

	if (__VVAR_PAGES) {
		vdso_mapping[TACHYUM_VDSO_DATA].pages = &vdso_pagelist[page_i];
		for (data_i = 0; data_i < (__VVAR_PAGES); data_i++, page_i++) {
			pg = virt_to_page(vdso_data_store.page + (data_i << PAGE_SHIFT));
			vdso_pagelist[page_i] = pg;
		}
	}

	return 0;
}
arch_initcall(vdso_init);

static int __setup_additional_pages(
	struct mm_struct *mm,
	struct linux_binprm *bprm,
	int uses_interp)
{
	unsigned long vdso_base, vdso_len;
	void *ret;

	BUILD_BUG_ON((__VVAR_SIZE) != (__VVAR_PAGES << PAGE_SHIFT));

	vdso_len = (vdso_pages + __VVAR_PAGES) << PAGE_SHIFT;

	vdso_base = get_unmapped_area(NULL, 0, vdso_len, 0, 0);
	if (IS_ERR_VALUE(vdso_base)) {
		ret = ERR_PTR(vdso_base);
		goto end;
	}

	/*
	 * Map in oder: 'vdso_data' then 'vdso'. If 'vdso' mapping fails, we
	 * cannot free 'vdso_data' - but it won't cause any issues on userland,
	 * which is what would happen using opposite order.
	 */
	ret = _install_special_mapping(mm, vdso_base, __VVAR_SIZE,
		(VM_READ | VM_MAYREAD), &vdso_mapping[TACHYUM_VDSO_DATA]);

	if (IS_ERR(ret)) {
		goto end;
	}

	ret = _install_special_mapping(mm, vdso_base + __VVAR_SIZE,
		vdso_pages << PAGE_SHIFT,
		VM_READ | VM_EXEC | VM_MAYREAD | VM_MAYWRITE | VM_MAYEXEC,
		&vdso_mapping[TACHYUM_VDSO_CODE]);

	if (IS_ERR(ret)) {
		goto end;
	}

	mm->context.vdso = (void *)vdso_base + __VVAR_SIZE;
	return 0;

end:
	mm->context.vdso = NULL;
	return PTR_ERR(ret);
}

int arch_setup_additional_pages(struct linux_binprm *bprm,
	int uses_interp)
{
	struct mm_struct *mm = current->mm;
	int ret;

	if (mmap_write_lock_killable(mm))
		return -EINTR;

	ret = __setup_additional_pages(mm, bprm, uses_interp);
	mmap_write_unlock(mm);

	return ret;
}
