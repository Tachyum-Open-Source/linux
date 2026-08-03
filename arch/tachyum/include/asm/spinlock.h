/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_SPINLOCK_H
#define _ASM_TACHYUM_SPINLOCK_H

#include <linux/kernel.h>
#include <asm/current.h>

#include <asm/atomic.h>
#include <asm/vdso/processor.h>

#if defined(CONFIG_ARCH_USE_QUEUED_SPINLOCKS)

#include <asm/qspinlock.h>
#include <asm/qrwlock.h>

#else

/*
 * Simple spin lock operations.  These provide no fairness guarantees.
 */

/* FIXME: Replace this with a ticket lock, like MIPS.
 * OR QUEUED_SPINLOCKS are better anyways?
 */

#define arch_spin_is_locked(x)	(READ_ONCE((x)->lock) != 0)

static inline void arch_spin_unlock(arch_spinlock_t *lock)
{
    smp_store_release(&lock->lock, __ARCH_SPIN_LOCK_UNLOCKED__);
}

static inline int arch_spin_trylock(arch_spinlock_t *lock)
{
    return cmpxchg_acquire(&lock->lock, __ARCH_SPIN_LOCK_UNLOCKED__, __ARCH_SPIN_LOCK_LOCKED__)
           == __ARCH_SPIN_LOCK_UNLOCKED__;
}

static inline void arch_spin_lock(arch_spinlock_t *lock)
{
    for(;;) {
        /* Spin on a plain read first: a cmpxchg attempt on a held lock
         * keeps pulling the line exclusive on every iteration. */
        if (arch_spin_is_locked(lock)) {
            cpu_relax();
            continue;
        }
        if (arch_spin_trylock(lock))
            return;
    }
}

/*
 * Read-write spinlocks, allowing multiple readers but only one writer.
 * Unfair locking as Writers could be starved indefinitely by Reader(s)
 */

static inline void arch_read_lock(arch_rwlock_t *lock)
{
	int val;

	/*
	 * -1 means writer holds the lock exclusively,
     * spin until relased.
	 * Otherwise grant lock to first/subseq reader
	 *
	 * 	while (lock->counter == -1) {}
	 *	lock->counter++;
	 */

	__asm__ __volatile__(
		".align\t3\n"
		"1:\n"
		"	lldaw	%1, %0\n"
		"	beq	%w1,  %[WR_LOCKED], 1b\n"
		"	add	%z1, %w1, 1\n"
		"	strcw	%1, %0, %1\n"
		"	bne	%w1, 0, 1b\n"
		: "+Umr" (lock->counter)
		, "=&r" (val)
		: [WR_LOCKED]	"ir"	(__ARCH_RW_LOCK_LOCKED__)
		: "memory");
}

/* 1 - lock taken successfully */
static inline int arch_read_trylock(arch_rwlock_t *lock)
{
	int got_it = 0;
	int val;

	/*
	 * -1 means writer holds the lock exclusively,
     * spin until relased.
	 * Otherwise grant lock to first/subseq reader
	 *
	 * if (lock->counter == -1)
     *   return 0;
	 * lock->counter++;
     * return 1;
	 */

	__asm__ __volatile__(
		".align\t3\n"
		"1:\n"
		"	lldaw	%1, %0\n"
		"	beq	%w1,  %[WR_LOCKED], 2f\n"
		"	add	%z1, %w1, 1\n"
		"	strcw	%1, %0, %1\n"
		"	bne	%w1, 0, 1b\n"
		"	li	%[got_it], 1		\n"
		".align\t3\n"
		"2:\n"
		: "+Umr" (lock->counter)
		, "=&r" (val)
		, [got_it] "+&r" (got_it)
		: [WR_LOCKED]	"ir"	(__ARCH_RW_LOCK_LOCKED__)
		: "memory");

	return got_it;
}

static inline void arch_write_lock(arch_rwlock_t *lock)
{
	int tmp;
	int locked = __ARCH_RW_LOCK_LOCKED__;

	__asm__ __volatile__(
		".align\t3\n"
		"1:\n"
		"	lldaw	%1, %0\n"
		"	bne	%w1, 0, 1b\n"
		"	strcw	%1, %0, %2\n"
		"	bne	%w1, 0, 1b\n"
		: "+Umr" (lock->counter), "=&r" (tmp)
		: "r" (locked)
        : "memory");
}

static inline int arch_write_trylock(arch_rwlock_t *lock)
{
    return cmpxchg_acquire(&lock->counter, __ARCH_RW_LOCK_UNLOCKED__, __ARCH_RW_LOCK_LOCKED__)
           == __ARCH_RW_LOCK_UNLOCKED__;
}

static inline void arch_read_unlock(arch_rwlock_t *lock)
{
  #if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)
	int tmp, tmp2;

	__asm__ __volatile__(
		".align\t3\n"
		"1:\n"
		"	lldaw	%1, %0\n"
		"	add	%z1, %w1, -1\n"
		"	strcw	%2, %0, %1\n"
		"	bne	%w2, 0, 1b\n"
		: "+Umr" (lock->counter), "=&r" (tmp), "=&r" (tmp2)
		:: "memory");
  #else
	/*
	 * NOTE: It does not actually writes result to R0,
	 * 0 encoding at position DEST2 means it is an INSN with two operands
	 */
	__asm__ __volatile__(
		"\tasubarw\tr0, %0, %1\n"
		: "=Umr" (lock->counter)
		: "r" (1)
		: "memory");
  #endif
}

static inline void arch_write_unlock(arch_rwlock_t *lock)
{
    smp_store_release(&lock->counter, __ARCH_RW_LOCK_UNLOCKED__);
}

#endif /* !CONFIG_ARCH_USE_QUEUED_SPINLOCKS */

#endif /* _ASM_TACHYUM_SPINLOCK_H */
