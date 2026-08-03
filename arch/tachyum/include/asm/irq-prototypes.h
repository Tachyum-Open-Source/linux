/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_IRQ_PROTOTYPES_H
#define _ASM_TACHYUM_IRQ_PROTOTYPES_H

// NOTE: This is temporary solution, local IRQ / NMI logic need complete rework
extern void tachyum_do_IRQ(struct pt_regs *regs, u64 isr);
extern void tachyum_do_NMI(struct pt_regs *regs, u64 isr);

#endif /* _ASM_TACHYUM_IRQ_PROTOTYPES_H */
