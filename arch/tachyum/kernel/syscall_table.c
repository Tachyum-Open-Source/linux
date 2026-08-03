/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/linkage.h>
#include <linux/syscalls.h>
#include <asm/syscall.h>

#include <asm-generic/syscalls.h>

/* Tachyum has no compat ABI, so compat entries collapse to the native one. */
#define __SYSCALL_WITH_COMPAT(nr, native, compat)	__SYSCALL(nr, native)

#undef __SYSCALL
#define __SYSCALL(nr, call)	[nr] = (syscall_t)(call),

asmlinkage const syscall_t sys_call_table[__NR_syscalls] ____cacheline_aligned = {
	[0 ... __NR_syscalls - 1] = (syscall_t)sys_ni_syscall,
#include <asm/syscall_table_64.h>
};
