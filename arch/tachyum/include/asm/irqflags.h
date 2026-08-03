/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */


#ifndef _ASM_TACHYUM_IRQFLAGS_H
#define _ASM_TACHYUM_IRQFLAGS_H

#include <asm/processor.h>
#include <asm/csr.h>

/* unconditionally enable interrupts */
static inline void arch_local_irq_enable(void)
{
	csr_ei(TACHYUM_xCSR_IE_MASK);
}

/* unconditionally disable interrupts */
static inline void arch_local_irq_disable(void)
{
	csr_di();
}

/* get status and disable interrupts */
static inline unsigned long arch_local_irq_save(void)
{
	return csr_di();
}

/* read interrupt enabled status */
static inline unsigned long arch_local_save_flags(void)
{
	return csr_read(csr);
}

/* test flags */
static inline int arch_irqs_disabled_flags(unsigned long flags)
{
	return !(flags & TACHYUM_xCSR_IE_MASK);
}

/* test hardware interrupt enable bit */
static inline int arch_irqs_disabled(void)
{
	return arch_irqs_disabled_flags(arch_local_save_flags());
}

/* set interrupt enabled status */
static inline void arch_local_irq_restore(unsigned long flags)
{
	csr_ei(flags);
}

#endif /* _ASM_TACHYUM_IRQFLAGS_H */
