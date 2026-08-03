/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_IRQ_H
#define _ASM_TACHYUM_IRQ_H

#define NR_IRQS         0

/* TODO: FIXME: Dummy value for now */
#define TACHYUM_IPI_VECTOR	0xFE

void tachyum_clock_irq(struct pt_regs *regs);
void tachyum_handle_ipi(struct pt_regs *regs);
void tachyum_ipi_raise_irq(u64 cpu);
void tachyum_set_error_handler(void (*handler)(struct pt_regs*, u64));
void tachyum_set_wdt_handler(void (*handler)(struct pt_regs*, u64));
void tachyum_perf_pmc_irq(struct pt_regs *regs);
void tachyum_perf_ipu_irq(struct pt_regs *regs);

/* Required for XEN support */
static inline int nr_legacy_irqs(void)
{
	return 0;
}

extern void (*tachyum_virt_callback)(struct pt_regs *regs, u64 isr);

#include <asm-generic/irq.h>

#endif /* _ASM_TACHYUM_IRQ_H */
