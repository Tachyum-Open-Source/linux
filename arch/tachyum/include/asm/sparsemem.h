/* SPDX-License-Identifier: GPL-2.0 */

#ifndef _ASM_TACHYUM_SPARSEMEM_H
#define _ASM_TACHYUM_SPARSEMEM_H

#ifdef CONFIG_SPARSEMEM
/* FIXME: 53 bits according to current ISA, might change */
#define MAX_PHYSMEM_BITS	53
/*
 * FIXME: This is a dummy value based on ARM64,
 *        need to confirm proper number of bits with HW guys.
 */
#if CONFIG_TACHYUM_BASE_PAGE == 64
#define SECTION_SIZE_BITS	29
#else
#define SECTION_SIZE_BITS	27
#endif /* CONFIG_TACHYUM_BASE_PAGE == 64 */

#endif /* CONFIG_SPARSEMEM */

#endif /* _ASM_TACHYUM_SPARSEMEM_H */
