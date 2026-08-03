/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

/*
 * There is explicitly no include guard here because this file is expected to
 * be included multiple times.
 */

#define __ARCH_WANT_SYS_CLONE

/*
 * Consumed by generic kernel C code (fs/stat.c), not by the syscall table:
 * the table's syscall selection now comes from arch/tachyum/kernel/Makefile.syscalls.
 */
#define __ARCH_WANT_NEW_STAT

#include <uapi/asm/unistd.h>

#define NR_syscalls (__NR_syscalls)
