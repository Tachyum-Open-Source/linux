/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_SPINLOCK_TYPES_H
#define _ASM_TACHYUM_SPINLOCK_TYPES_H

#ifndef __LINUX_SPINLOCK_TYPES_RAW_H
# error "please don't include this file directly"
#endif

#if defined(CONFIG_ARCH_USE_QUEUED_SPINLOCKS)

#include <asm-generic/qspinlock_types.h>
#include <asm-generic/qrwlock_types.h>

#else

typedef struct {
    volatile unsigned int lock;
} arch_spinlock_t;

#define __ARCH_SPIN_LOCK_UNLOCKED__  0
#define __ARCH_SPIN_LOCK_UNLOCKED    { __ARCH_SPIN_LOCK_UNLOCKED__ }

#define __ARCH_SPIN_LOCK_LOCKED__    1
#define __ARCH_SPIN_LOCK_LOCKED      { __ARCH_SPIN_LOCK_LOCKED__ }

typedef struct {
    volatile unsigned int counter;
} arch_rwlock_t;

/*
 * Unlocked     : 0x0
 * Read lock(s) : 0x1 to 0x7FFF_FFFF  (Multiple Readers increment it)
 * Write lock   : -1, but only if prior value is "unlocked"
 */

#define __ARCH_RW_LOCK_LOCKED__     -1
#define __ARCH_RW_LOCK_UNLOCKED__   0x0
#define __ARCH_RW_LOCK_UNLOCKED     { .counter = __ARCH_RW_LOCK_UNLOCKED__ }

#endif /* !CONFIG_ARCH_USE_QUEUED_SPINLOCKS */

#endif /* _ASM_TACHYUM_SPINLOCK_TYPES_H */
