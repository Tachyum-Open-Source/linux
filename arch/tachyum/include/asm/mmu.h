/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_MMU_H
#define _ASM_TACHYUM_MMU_H

#include <linux/types.h>

#ifndef __ASSEMBLY__

typedef struct {
	void *vdso;
	/*
	 * Full ASID-allocator context: the low TACHYUM_ASID_BITS hold the
	 * hardware ASID written to the kasid CSR, the high bits hold the
	 * allocator generation.  0 means "no context allocated yet".
	 */
	atomic_long_t id;
#ifdef CONFIG_SMP
	/* A local icache flush is needed before user execution can resume. */
	cpumask_t icache_stale_mask;
#endif /* CONFIG_SMP */
} mm_context_t;

/*
 * The kasid CSR ASID field is TACHYUM_KASID_ASID_LEN (20) bits wide; see the
 * BUILD_BUG_ON in arch/tachyum/mm/context.c that ties this to that register
 * definition.  The generation lives in the bits above the ASID.
 */
#define TACHYUM_ASID_BITS	20
#define TACHYUM_ASID_MASK	((1UL << TACHYUM_ASID_BITS) - 1)

#define cntx2asid(cntx)		((cntx) & TACHYUM_ASID_MASK)
#define cntx2version(cntx)	((cntx) & ~TACHYUM_ASID_MASK)

#endif /* __ASSEMBLY__ */

#endif /* _ASM_TACHYUM_MMU_H */
