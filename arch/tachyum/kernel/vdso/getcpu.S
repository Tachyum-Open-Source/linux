/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/linkage.h>
#include <asm/unistd.h>
#include <asm/asm.h>

	.text
/* int __vdso_getcpu(unsigned *cpu, unsigned *node, void *unused); */
ENTRY(__vdso_getcpu)
	.cfi_startproc
	/* For now, just do the syscall. */
	li SC7, __NR_getcpu
	kcall
	ret
	.cfi_endproc
ENDPROC(__vdso_getcpu)
