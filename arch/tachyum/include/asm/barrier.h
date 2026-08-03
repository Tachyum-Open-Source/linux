/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Based on arch/arm/include/asm/barrier.h
 *
 * Copyright (C) 2020 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_BARRIER_H
#define _ASM_TACHYUM_BARRIER_H

#ifndef __ASSEMBLY__

#define nop()		__asm__ __volatile__ ("nop")

#define TACHYUM_MB(f) \
	__asm__ __volatile__ (#f : : : "memory")

#define mb()	TACHYUM_MB(fence)
#define rmb()	TACHYUM_MB(rb)
#define wmb()	TACHYUM_MB(wb)

/* These barriers do not need to enforce ordering on devices, just memory. */
#define __smp_mb()	TACHYUM_MB(fence)
#define __smp_rmb()	TACHYUM_MB(rb)
#define __smp_wmb()	TACHYUM_MB(wb)

#define __smp_store_release(p, v)			\
do {							\
	compiletime_assert_atomic_type(*p);		\
	TACHYUM_MB(fence);				\
	WRITE_ONCE(*p, v);				\
} while (0)

#define __smp_load_acquire(p)				\
({							\
	typeof(*p) ___p1 = READ_ONCE(*p);		\
	compiletime_assert_atomic_type(*p);		\
	TACHYUM_MB(fence);				\
	___p1;						\
})

#define smp_mb__after_spinlock()	TACHYUM_MB(fence)

#include <asm-generic/barrier.h>

#endif /* __ASSEMBLY__ */

#endif /* _ASM_TACHYUM_BARRIER_H */
