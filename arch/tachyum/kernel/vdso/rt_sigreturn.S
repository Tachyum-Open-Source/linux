/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/linkage.h>
#include <asm/unistd.h>
#include <asm/asm.h>

	.text
ENTRY(__vdso_rt_sigreturn)
	.cfi_startproc
	.cfi_signal_frame
	li SC7, __NR_rt_sigreturn
	kcall
	.cfi_endproc
ENDPROC(__vdso_rt_sigreturn)
