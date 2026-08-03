/* SPDX-License-Identifier: GPL-2.0-only WITH Linux-syscall-note */
/*
 * Copyright (C) 2020 Tachyum, Inc
 */

#ifndef _UAPI_ASM_TACHYUM_PTRACE_H
#define _UAPI_ASM_TACHYUM_PTRACE_H

#ifndef __ASSEMBLY__

#include <linux/types.h>

/*
 * TODO should go to include/uapi/linux/elf.h
 */
#define NT_TACHYUM_HW_DEBUG 0x901
#define NT_TACHYUM_PREDICATE 0x902

/*
 * User-mode register state for core dumps, ptrace, sigcontext
 *
 * This decouples struct pt_regs from the userspace ABI.
 * struct user_pt_regs must form a prefix of struct pt_regs.
 */
struct user_pt_regs {
    unsigned long regs[32];
    unsigned long pc;
    unsigned long rsp;
    unsigned long sigaltstack_use_flag;
    unsigned long rwra;
};

/*
 * Currently we support 1024b as max size of a vector register.
 * The size of vregs must match similar state elsewhere:
 *    sim/tachyum/tachyum-signal.c (gdbsim -- vfpr in target_sigcontext_t)
 *    linux-user/tachyum/signal.c (QEMU -- vfpr in struct target_sigcontext)
 *    src/runtime/defs_linux_tachyum.go (go -- vfpr in sigcontext struct)
 *    sysdeps/unix/sysv/linux/tachyum/sys/ucontext.h (glibc -- vregs in mcontext_t)
*/
typedef struct { __u64 vec[16]; } tachyum_vec_reg_t;

struct user_fpsimd_state {
    tachyum_vec_reg_t vregs[32];
  __u64 fcsr;
  __u64 __reserved[3];
};

/* There are 8 predicate regs p0 - p7.
   But p0 is constant, so we handle only p1 - p7.
   In the structure tachyum_predicate_regs we have space for 8 regs to have good padding.
   Index 0 is blank (just for padding), p1 is stored on index 1, ...
   Max predicate reg size is 256 bits (2K vectors)
*/

/*
 * The size of pregs must match similar state elsewhere:
 *    sim/tachyum/tachyum-signal.c (gdbsim -- predicate in target_sigcontext_t)
 *    linux-user/tachyum/signal.c (QEMU -- predicate in struct target_sigcontext)
 *    src/runtime/defs_linux_tachyum.go (go -- TO BE ADDED)
 *    sysdeps/unix/sysv/linux/tachyum/sys/ucontext.h (glibc -- predicate in mcontext_t)
*/
typedef struct { __u64 pred[2]; } tachyum_pred_reg_t;

// TODO discuss if it should be an item of struct user_fpsimd_state instead of
// separate struct
struct tachyum_predicate_regs {
    tachyum_pred_reg_t pred_regs[8];
};

/* [0 - 3] breakpoints (4)
 * [4]     breakpoint control reg (1)
 * [5 - 8] watchpoints (4)
 * [9]     watchpoint control reg (1)
 */
struct tachyum_hwdebug_regs {
    __u64 dbg_regs[10];
};

#endif /* __ASSEMBLY__ */

#endif /* _UAPI_ASM_TACHYUM_PTRACE_H */
