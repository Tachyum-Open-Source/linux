// SPDX-License-Identifier: GPL-2.0-only
/*
 * Tachyum Linux
 *
 * Linux architectural port borrowing liberally from similar works of
 * others.  All original copyrights apply as per the original source
 * declaration.
 *
 * Copyright (C) 2010-2011 Jonas Bonn <jonas@southpole.se>
 * Copyright (C) 2023 Tachyum
 *
 * Precise Delay Loops
 */

#include <linux/delay.h>
#include <linux/param.h>
#include <linux/timex.h>
#include <linux/export.h>
#include <asm/processor.h>

void __delay(unsigned long cycles)
{
	cycles_t start = get_cycles();

	while ((get_cycles() - start) < cycles)
		cpu_relax();
}
EXPORT_SYMBOL(__delay);

void __const_udelay(unsigned long xloops)
{
	unsigned long long loops;

	loops = (unsigned long long)xloops * loops_per_jiffy * HZ;

	__delay(loops >> 32);
}
EXPORT_SYMBOL(__const_udelay);

#define UDELAY_MULT	0x10C7UL /* 2**32 / 1000000 (rounded up) */
#define NDELAY_MULT	0x5UL    /* 2**32 / 1000000000 (rounded up) */

/*
 * __const_udelay() computes xloops * loops_per_jiffy * HZ in 64 bits;
 * chunk large delays so the product cannot overflow.
 */
#define MAX_UDELAY_US	2000UL
#define MAX_NDELAY_NS	(MAX_UDELAY_US * 1000UL)

void udelay(unsigned long usecs)
{
	while (unlikely(usecs > MAX_UDELAY_US)) {
		__const_udelay(MAX_UDELAY_US * UDELAY_MULT);
		usecs -= MAX_UDELAY_US;
	}
	__const_udelay(usecs * UDELAY_MULT);
}
EXPORT_SYMBOL(udelay);

void ndelay(unsigned long nsecs)
{
	while (unlikely(nsecs > MAX_NDELAY_NS)) {
		__const_udelay(MAX_NDELAY_NS * NDELAY_MULT);
		nsecs -= MAX_NDELAY_NS;
	}
	__const_udelay(nsecs * NDELAY_MULT);
}
EXPORT_SYMBOL(ndelay);
