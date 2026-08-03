/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __ASM_SYNC_BITOPS_H__
#define __ASM_SYNC_BITOPS_H__

#include <asm/bitops.h>

/* sync_bitops functions are equivalent to the SMP implementation of the
 * original functions, independently from CONFIG_SMP being defined.
 *
 * We need them because _set_bit etc are not SMP safe if !CONFIG_SMP. But
 * under Xen you might be communicating with a completely external entity
 * who might be on another CPU (e.g. two uniprocessor guests communicating
 * via event channels and grant tables). So we need a variant of the bit
 * ops which are SMP safe even on a UP kernel.
 */

#if 0
#define sync_set_bit(nr, p)		_set_bit(nr, p)
#define sync_clear_bit(nr, p)		_clear_bit(nr, p)
#define sync_change_bit(nr, p)		_change_bit(nr, p)
#define sync_test_and_set_bit(nr, p)	_test_and_set_bit(nr, p)
#define sync_test_and_clear_bit(nr, p)	_test_and_clear_bit(nr, p)
#define sync_test_and_change_bit(nr, p)	_test_and_change_bit(nr, p)
#define sync_test_bit(nr, addr)		test_bit(nr, addr)
#define arch_sync_cmpxchg		arch_cmpxchg
#endif

/* NOTE: check NR for 63 max */


static inline void sync_set_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    //arch_atomic64_or(mask, addr);
    *addr |= mask;
}

/* TODO: verify */
static inline void sync_clear_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    //arch_atomic64_andnot(mask, addr);
    *addr &= mask;
}

static inline void sync_change_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    //arch_atomic64_xor(mask, addr);
    *addr ^= mask;
}

/* fixme */
static inline bool sync_test_and_set_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    volatile unsigned long old = *addr;
    *addr = old | mask;
    return (old & mask) != 0;
}


static inline int sync_test_and_clear_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    volatile unsigned long old = *addr;
    *addr = old & ~mask;
    return (old & mask) != 0;
}


static inline int sync_test_and_change_bit(long nr, volatile unsigned long *addr)
{
    unsigned long mask = (1UL << nr);
    volatile unsigned long old = *addr;
    *addr = old ^ mask;
    return (old & mask) != 0;
}

#define sync_test_bit(nr, addr) test_bit(nr, addr)
#define arch_sync_cmpxchg		arch_cmpxchg


#endif
