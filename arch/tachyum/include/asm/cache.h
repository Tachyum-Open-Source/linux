/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_CACHE_H
#define _ASM_TACHYUM_CACHE_H

#define L1_CACHE_SHIFT		7
#define L1_CACHE_BYTES		(1 << L1_CACHE_SHIFT)

/* Keep at least the cache size to get proper
 * alignement from kmalloc for large objects
 */
#define ARCH_DMA_MINALIGN	L1_CACHE_BYTES

#endif /* _ASM_TACHYUM_CACHE_H */
