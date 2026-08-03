/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2018 Tachyum
 */

#include <linux/init.h>
#include <linux/linkage.h>
#include <asm/page.h>

	__PAGE_ALIGNED_DATA

	.globl vdso_start, vdso_end
	.balign PAGE_SIZE
vdso_start:
	.incbin "arch/tachyum/kernel/vdso/vdso.so"
	.balign PAGE_SIZE
vdso_end:

	.previous
