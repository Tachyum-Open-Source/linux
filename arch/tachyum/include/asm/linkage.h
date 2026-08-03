/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_LINKAGE_H
#define _ASM_TACHYUM_LINKAGE_H

#define __ALIGN		.balign 16
#define __ALIGN_STR	".balign 16"

#define __ALIGN_2K	.align 11

/* Each IVT entry is 2K */
#ifndef ENTRY_IVT
#define ENTRY_IVT(name) SYM_ENTRY(name, SYM_L_GLOBAL, __ALIGN_2K)
#endif

#endif /* _ASM_TACHYUM_LINKAGE_H */
