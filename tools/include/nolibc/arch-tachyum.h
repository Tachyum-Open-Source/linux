/* SPDX-License-Identifier: LGPL-2.1 OR MIT */
/*
 * Tachyum specific definitions for NOLIBC
 */

#ifndef _NOLIBC_ARCH_TACHYUM_H
#define _NOLIBC_ARCH_TACHYUM_H

#include "compiler.h"
#include "crt.h"

/* Syscalls for Tachyum:
 *   - stack is 16-byte aligned
 *   - syscall number is passed in a7 (r31)
 *   - arguments are in a0..a5 (r24..r29)
 *   - the system call is performed by executing "kcall"
 *   - syscall return comes in a0 (r24)
 *   - the arguments are cast to long and assigned into the target
 *     registers which are then simply passed as registers to the asm code,
 *     so that we don't have to experience issues with register constraints.
 *
 * GCC accepts only the "rN" spelling (not the ABI names a0/a7) in the
 * register-variable asm() binding, so the ABI registers are named by number:
 * a0=r24, a1=r25, a2=r26, a3=r27, a4=r28, a5=r29, a7=r31.
 */

#define my_syscall0(num)                                                      \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24");                                  \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "=r"(_arg1)                                                 \
		: "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall1(num, arg1)                                                \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall2(num, arg1, arg2)                                          \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
	register long _arg2 __asm__ ("r25") = (long)(arg2);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_arg2),                                                 \
		  "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall3(num, arg1, arg2, arg3)                                    \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
	register long _arg2 __asm__ ("r25") = (long)(arg2);                   \
	register long _arg3 __asm__ ("r26") = (long)(arg3);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_arg2), "r"(_arg3),                                     \
		  "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall4(num, arg1, arg2, arg3, arg4)                              \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
	register long _arg2 __asm__ ("r25") = (long)(arg2);                   \
	register long _arg3 __asm__ ("r26") = (long)(arg3);                   \
	register long _arg4 __asm__ ("r27") = (long)(arg4);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_arg2), "r"(_arg3), "r"(_arg4),                         \
		  "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall5(num, arg1, arg2, arg3, arg4, arg5)                        \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
	register long _arg2 __asm__ ("r25") = (long)(arg2);                   \
	register long _arg3 __asm__ ("r26") = (long)(arg3);                   \
	register long _arg4 __asm__ ("r27") = (long)(arg4);                   \
	register long _arg5 __asm__ ("r28") = (long)(arg5);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_arg2), "r"(_arg3), "r"(_arg4), "r"(_arg5),             \
		  "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

#define my_syscall6(num, arg1, arg2, arg3, arg4, arg5, arg6)                  \
({                                                                            \
	register long _num  __asm__ ("r31") = (num);                          \
	register long _arg1 __asm__ ("r24") = (long)(arg1);                   \
	register long _arg2 __asm__ ("r25") = (long)(arg2);                   \
	register long _arg3 __asm__ ("r26") = (long)(arg3);                   \
	register long _arg4 __asm__ ("r27") = (long)(arg4);                   \
	register long _arg5 __asm__ ("r28") = (long)(arg5);                   \
	register long _arg6 __asm__ ("r29") = (long)(arg6);                   \
									      \
	__asm__ volatile (                                                    \
		"kcall\n\t"                                                   \
		: "+r"(_arg1)                                                 \
		: "r"(_arg2), "r"(_arg3), "r"(_arg4), "r"(_arg5), "r"(_arg6), \
		  "r"(_num)                                                   \
		: "memory"                                                    \
	);                                                                    \
	_arg1;                                                                \
})

/*
 * UVCR VLEN selector, derived from the vector register width the compiler was
 * built for (mirrors glibc's start.S).
 */
#if __TACHYUM_FEATURE_VRF_BITSIZE == 1024
#define _NOLIBC_TACHYUM_UVCR_VLEN 3
#elif __TACHYUM_FEATURE_VRF_BITSIZE == 512
#define _NOLIBC_TACHYUM_UVCR_VLEN 2
#elif __TACHYUM_FEATURE_VRF_BITSIZE == 256
#define _NOLIBC_TACHYUM_UVCR_VLEN 1
#else
#error "Unsupported VLEN"
#endif

/* startup code */
void __attribute__((weak, noreturn)) __nolibc_entrypoint __no_stack_protector _start(void)
{
	__asm__ volatile (
		/*
		 * The kernel does not set up the vector configuration for new
		 * user threads (see arch/tachyum start_thread), so establish
		 * the sub-size predicate masks P1..P3 (1/2, 1/4, 1/8 of the
		 * vector length) and the vector length in UVCR before any
		 * compiler-emitted vector code runs, as glibc's start.S does.
		 */
		"pmask p1, %0\n"
		"pmask p2, %1\n"
		"pmask p3, %2\n"
		"li    r2, %3\n"
		"mts   uvcr, r2\n"
		"mov   r24, sp\n"      /* save stack pointer to a0, as arg1 of _start_c */
		"and   sp, r24, -16\n" /* sp must be 16-byte aligned                    */
		"jsr   _start_c\n"     /* transfer to c runtime                         */
		:
		: "i"(__TACHYUM_FEATURE_VRF_BITSIZE / 8 / 2),
		  "i"(__TACHYUM_FEATURE_VRF_BITSIZE / 8 / 4),
		  "i"(__TACHYUM_FEATURE_VRF_BITSIZE / 8 / 8),
		  "i"(_NOLIBC_TACHYUM_UVCR_VLEN)
		: "r2"
	);
	__nolibc_entrypoint_epilogue();
}

#endif /* _NOLIBC_ARCH_TACHYUM_H */
