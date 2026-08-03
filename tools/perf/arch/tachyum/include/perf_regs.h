/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2023 Tachyum */

#ifndef ARCH_PERF_REGS_H
#define ARCH_PERF_REGS_H

#include <stdlib.h>
#include <linux/types.h>
#include <asm/perf_regs.h>

#define PERF_REGS_MASK	((1ULL << PERF_REG_TACHYUM_MAX) - 1)
#define PERF_REGS_MAX	PERF_REG_TACHYUM_MAX

#define PERF_SAMPLE_REGS_ABI    PERF_SAMPLE_REGS_ABI_64

#define PERF_REG_IP	PERF_REG_TACHYUM_PC
#define PERF_REG_SP	PERF_REG_TACHYUM_R0

#endif /* ARCH_PERF_REGS_H */
