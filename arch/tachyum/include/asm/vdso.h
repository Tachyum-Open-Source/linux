/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_VDSO_H
#define _ASM_TACHYUM_VDSO_H

#include <asm/page.h>
#define __VVAR_PAGES 1
#define __VVAR_SIZE (__VVAR_PAGES << PAGE_SHIFT)

#ifndef __ASSEMBLY__
#include <linux/types.h>

struct vdso_data {
};

/*
 * The VDSO symbols are mapped into Linux so we can just use regular symbol
 * addressing to get their offsets in userspace.  The symbols are mapped at an
 * offset of 0, but since the linker must support setting weak undefined
 * symbols to the absolute address 0 it also happens to support other low
 * addresses even when the code model suggests those low addresses would not
 * otherwise be availiable.
 */
#define VDSO_SYMBOL(base, name)								\
({											\
	extern const char __vdso_##name[];						\
	extern const char __vdso_tachyum_base[];						\
	(void __user *)((unsigned long)(base) + (__vdso_##name - __vdso_tachyum_base));	\
})
#endif /* !__ASSEMBLY__ */

#endif /* _ASM_TACHYUM_VDSO_H */
