/* SPDX-License-Identifier: GPL-2.0-only WITH Linux-syscall-note */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _UAPI_ASM_TACHYUM_SIGCONTEXT_H
#define _UAPI_ASM_TACHYUM_SIGCONTEXT_H

#include <asm/ptrace.h>

/*
 * Signal context structure
 *
 * This contains the context saved before a signal handler is invoked;
 * it is restored by sys_sigreturn / sys_rt_sigreturn.
 *
 * This must match similar structures in:
 *    sim/tachyum/tachyum-signal.c (gdbsim -- target_sigcontext_t)
 *    linux-user/tachyum/signal.c (QEMU -- struct target_sigcontext)
 *    sysdeps/unix/sysv/linux/tachyum/sys/ucontext.h (GLIBC -- mcontext_t)
 *    src/runtime/defs_linux_tachyum.go (GO -- sigcontext struct)
 */
struct sigcontext {
        /* XXX - Since user_pt_regs is identical to the second struct in this union,
         *       do we need the union?
         */
	union {
		struct user_pt_regs sc_regs;
		struct {
			unsigned long regs[32];
			unsigned long pc;
			unsigned long rsp;
			unsigned long sigaltstack_use_flag;
			unsigned long rwra;
		};
	};

	struct user_fpsimd_state sc_fpregs;
	struct tachyum_predicate_regs predicate;
} __attribute__((__aligned__(16)));

#endif /* _UAPI_ASM_TACHYUM_SIGCONTEXT_H */
