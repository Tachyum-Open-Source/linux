/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_CACHEINFO_H
#define _ASM_TACHYUM_CACHEINFO_H

#include <linux/cacheinfo.h>

struct tachyum_cacheinfo_ops {
	const struct attribute_group * (*get_priv_group)(struct cacheinfo
							*this_leaf);
};

void tachyum_set_cacheinfo_ops(struct tachyum_cacheinfo_ops *ops);
uintptr_t get_cache_size(u32 level, enum cache_type type);
uintptr_t get_cache_geometry(u32 level, enum cache_type type);

#endif /* _ASM_TACHYUM_CACHEINFO_H */
