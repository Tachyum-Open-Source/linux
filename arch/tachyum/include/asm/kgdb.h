/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Tachyum KGDB support
 *
 * Copyright (C) 2020 Tachyum Inc.
 */

#ifndef __TACHYUM_KGDB_H
#define __TACHYUM_KGDB_H

#include <asm/insn.h>
#include <linux/ptrace.h>

#ifndef	__ASSEMBLY__

static inline void arch_kgdb_breakpoint(void)
{
    asm ("ebreak");
}

#endif /* !__ASSEMBLY__ */

/*
 * gdb remote protocol expects the following register layout:
 *
 * General purpose regs:
 * r0 - r31 (64b)
 * v0 - v31 (1024b)  // Not included at the moment
 * p0 - p7  (128b)   // Not included at the moment
 * pc       (64b)
 * kcsr     (64b)
 * rsp      (64b)
 * kifa     (64b)
 * kisr     (64b)
 */

#define DBG_REG_PC_OFFSET (32)

/*
 * Break point instruction encoding
 */
#define BREAK_INSTR_SIZE        TACHYUM_INSN_SIZE

#define CACHE_FLUSH_IS_SAFE     1

#define DBG_MAX_REG_NUM		(37)

#define TACHYUM_GP_REG_SIZE 8
#define TACHYUM_FP_REG_SIZE 128
#define TACHYUM_PREDICATE_REG_SIZE 16
#define TACHYUM_SPECIAL_REG_SIZE 8

/*
 * Number of bytes required for gdb_regs buffer.
 */
#define NUMREGBYTES	(32 * TACHYUM_GP_REG_SIZE + 5 * TACHYUM_SPECIAL_REG_SIZE)

/*
 * Size of I/O buffer for gdb packet.
 * considering to hold all register contents, size is set
 */
#define BUFMAX			8192

extern const char tachyum_gdb_stub_feature[64];

#define kgdb_arch_gdb_stub_feature tachyum_gdb_stub_feature

#endif /* __TACHYUM_KGDB_H */
