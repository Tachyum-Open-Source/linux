/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_TIMEX_H
#define _ASM_TACHYUM_TIMEX_H

/* TODO: FIXME - determine how to read the clock for tachyum processor */

#include <asm/param.h>
#include <asm/csr.h>

typedef unsigned long cycles_t;

static inline cycles_t get_cycles_inline(void)
{
	return csr_read(ktime);
}
#define get_cycles get_cycles_inline
//#define get_cycles() arch_timer_read_counter()

static inline uint64_t get_cycles64(void)
{
        return get_cycles();
}

#define ARCH_HAS_READ_CURRENT_TIMER

static inline int read_current_timer(unsigned long *timer_val)
{
	*timer_val = get_cycles();
	return 0;
}

#endif /* _ASM_TACHYUM_TIMEX_H */
