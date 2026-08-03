/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 *
 * This file was copied from include/asm-generic/uaccess.h
 */

#ifndef _ASM_TACHYUM_UACCESS_H
#define _ASM_TACHYUM_UACCESS_H

#include <asm/pgtable.h>

/*
 * User space memory access functions
 */
#ifdef CONFIG_MMU
#include <linux/errno.h>
#include <linux/compiler.h>
#include <linux/thread_info.h>
#include <asm/byteorder.h>
#include <asm/extable.h>
#include <asm/asm.h>
#include <asm-generic/access_ok.h>

#if defined(CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE)
#define __enable_user_access()
#define __disable_user_access()
#define __enable_atomic_user_access() csr_kum_enable()
#define __disable_atomic_user_access() csr_kum_disable()
#define __UA_IM "Umr"
#define __UA_OM "=Umr"
#define __UA_INSN "t"
#else
#define __enable_user_access() csr_kum_enable()
#define __disable_user_access() csr_kum_disable()
#define __enable_atomic_user_access() csr_kum_enable()
#define __disable_atomic_user_access() csr_kum_disable()
#define __UA_IM "m"
#define __UA_OM "=m"
#define __UA_INSN ""
#endif

/* Tachyum is always little endian */
#define __MSW	1
#define __LSW	0

#define __nofault_asm_load(insn, __srcp, __tmp, __err)			\
do {									\
	uintptr_t __jump;						\
	__asm__ __volatile__ (						\
		".align 3\n"						\
		"1:\n"							\
		"	" insn "\n"					\
		".align 3\n"						\
		"2:\n"							\
		"	.section .fixup,\"ax\"\n"			\
		".align 3\n"						\
		"3:\n"							\
		"	li %[err], %[errno]\n"				\
		"	la %[jump], :xpcrel36: 2b\n"			\
		"	jmpr %[jump]\n"					\
		"	.previous\n"					\
		"	.section __ex_table,\"a\"\n"			\
		"	.balign " TACHYUM_SZPTR "\n"			\
		"	" TACHYUM_PTR " 1b, 3b\n"				\
		"	.previous"					\
		: [err] "+r" (__err), [jump] "=r" (__jump),		\
		  [tmp] "+r" (__tmp)					\
		: [src] __UA_IM (*(__srcp)), [errno] "i" (-EFAULT));	\
} while (0)

#define __nofault_asm_store(insn, __dstp, __tmp, __err)			\
do {									\
	uintptr_t __jump;						\
	__asm__ __volatile__ (						\
		".align 3\n"						\
		"1:\n"							\
		"	" insn "\n"					\
		".align 3\n"						\
		"2:\n"							\
		"	.section .fixup,\"ax\"\n"			\
		".align 3\n"						\
		"3:\n"							\
		"	li %[err], %[errno]\n"				\
		"	la %[jump], :xpcrel36: 2b\n"			\
		"	jmpr %[jump]\n"					\
		"	.previous\n"					\
		"	.section __ex_table,\"a\"\n"			\
		"	.balign " TACHYUM_SZPTR "\n"			\
		"	" TACHYUM_PTR " 1b, 3b\n"				\
		"	.previous"					\
		: [err] "+r" (__err), [jump] "=r" (__jump),		\
		  [dst] "=Umr" (*(__dstp))				\
		: [tmp] "r" (__tmp), [errno] "i" (-EFAULT));		\
} while (0)

/*
 * The "__xxx" versions of the user access functions do not verify the address
 * space - it must have been done previously with a separate "access_ok()"
 * call.
 */
#define __get_user_asm(insn, x, ptr, __err)				\
do {									\
	uintptr_t __tmp;						\
	__typeof__(x) __x;						\
	__asm__ __volatile__ (						\
		".align 3\n"						\
		"1:\n"							\
		"	" insn "\n"					\
		".align 3\n"						\
		"2:\n"							\
		"	.section .fixup,\"ax\"\n"			\
		".align 3\n"						\
		"3:\n"							\
		"	li %[err], %[errno]\n"				\
		"	li %[val], 0\n"					\
		"	la %[jump], :xpcrel36: 2b\n"			\
		"	jmpr %[jump]\n"					\
		"	.previous\n"					\
		"	.section __ex_table,\"a\"\n"			\
		"	.balign " TACHYUM_SZPTR "\n"			\
		"	" TACHYUM_PTR " 1b, 3b\n"				\
		"	.previous"					\
		: [err] "+r" (__err), [val] "=&r" (__x),		\
		  [jump] "=r" (__tmp)					\
		: [src] __UA_IM (*(ptr)), [errno]"i" (-EFAULT));	\
	(x) = __x;							\
} while (0)

#define __get_user_nocheck(x, __gu_ptr, __gu_err)			\
({									\
	__get_user_asm("ld" __UA_INSN "%U[val] %[val], %[src]",		\
			(x), __gu_ptr, __gu_err);			\
})

#define __get_kernel_nocheck(x, __gk_ptr, __gk_err)			\
({									\
	__get_user_asm("ld%U[val] %[val], %[src]",			\
			(x), __gk_ptr, __gk_err);			\
})

/**
 * __get_user: - Get a simple variable from user space, with less checking.
 * @x:   Variable to store result.
 * @ptr: Source address, in user space.
 *
 * Context: User context only.  This function may sleep.
 *
 * This macro copies a single simple variable from user space to kernel
 * space.  It supports simple types like char and int, but not larger
 * data types like structures or arrays.
 *
 * @ptr must have pointer-to-simple-variable type, and the result of
 * dereferencing @ptr must be assignable to @x without a cast.
 *
 * Caller must check the pointer with access_ok() before calling this
 * function.
 *
 * Returns zero on success, or -EFAULT on error.
 * On error, the variable @x is set to zero.
 */
#define __get_user(x, ptr)					\
({								\
	register long __gu_err = 0;				\
	const __typeof__(*(ptr)) __user *__gu_ptr = (ptr);	\
								\
	__chk_user_ptr(__gu_ptr);				\
								\
	__enable_user_access();					\
	__get_user_nocheck((x), __gu_ptr, __gu_err);		\
	__disable_user_access();				\
								\
	__gu_err;						\
})

/**
 * get_user: - Get a simple variable from user space.
 * @x:   Variable to store result.
 * @ptr: Source address, in user space.
 *
 * Context: User context only.  This function may sleep.
 *
 * This macro copies a single simple variable from user space to kernel
 * space.  It supports simple types like char and int, but not larger
 * data types like structures or arrays.
 *
 * @ptr must have pointer-to-simple-variable type, and the result of
 * dereferencing @ptr must be assignable to @x without a cast.
 *
 * Returns zero on success, or -EFAULT on error.
 * On error, the variable @x is set to zero.
 */
#define get_user(x, ptr)					\
({								\
	const __typeof__(*(ptr)) __user *__p = (ptr);		\
	might_fault();						\
	access_ok(__p, sizeof(*__p)) ?				\
		__get_user((x), __p) :				\
		((x) = 0, -EFAULT);				\
})

#define __put_user_asm(insn, x, ptr, __err)				\
do {									\
	uintptr_t __tmp;						\
	__typeof__(*(ptr)) __x = x;					\
	__asm__ __volatile__ (						\
		".align 3\n"						\
		"1:\n"							\
		"	" insn "\n"					\
		".align 3\n"						\
		"2:\n"							\
		"	.section .fixup,\"ax\"\n"			\
		".align 3\n"						\
		"3:\n"							\
		"	li %[err], %[errno]\n"				\
		"	la %[jump], :xpcrel36: 2b\n"			\
		"	jmpr %[jump]\n"					\
		"	.previous\n"					\
		"	.section __ex_table,\"a\"\n"			\
		"	.balign " TACHYUM_SZPTR "\n"			\
		"	" TACHYUM_PTR " 1b, 3b\n"				\
		"	.previous"					\
		: [err] "+r" (__err), [jump] "=r" (__tmp),		\
		  [dst] __UA_OM (*(ptr))				\
		: [val] "r" (__x), [errno] "i" (-EFAULT));		\
} while (0)

#define __put_user_nocheck(x, __gu_ptr, __gu_err)			\
({									\
	__put_user_asm("st" __UA_INSN "%U[val] %[dst], %[val]",		\
			(x), __gu_ptr, __gu_err);			\
})

#define __put_kernel_nocheck(x, __gk_ptr, __gk_err)			\
({									\
	__put_user_asm("st%U[val] %[dst], %[val]",			\
			(x), __gk_ptr, __gk_err);			\
})

/**
 * __put_user: - Write a simple value into user space, with less checking.
 * @x:   Value to copy to user space.
 * @ptr: Destination address, in user space.
 *
 * Context: User context only.  This function may sleep.
 *
 * This macro copies a single simple value from kernel space to user
 * space.  It supports simple types like char and int, but not larger
 * data types like structures or arrays.
 *
 * @ptr must have pointer-to-simple-variable type, and @x must be assignable
 * to the result of dereferencing @ptr.
 *
 * Caller must check the pointer with access_ok() before calling this
 * function.
 *
 * Returns zero on success, or -EFAULT on error.
 */
#define __put_user(x, ptr)					\
({								\
	register long __pu_err = 0;				\
	__typeof__(*(ptr)) __user *__gu_ptr = (ptr);		\
								\
	__chk_user_ptr(__gu_ptr);				\
								\
	__enable_user_access();					\
	__put_user_nocheck((x), __gu_ptr, __pu_err);		\
	__disable_user_access();				\
								\
	__pu_err;						\
})

/**
 * put_user: - Write a simple value into user space.
 * @x:   Value to copy to user space.
 * @ptr: Destination address, in user space.
 *
 * Context: User context only.  This function may sleep.
 *
 * This macro copies a single simple value from kernel space to user
 * space.  It supports simple types like char and int, but not larger
 * data types like structures or arrays.
 *
 * @ptr must have pointer-to-simple-variable type, and @x must be assignable
 * to the result of dereferencing @ptr.
 *
 * Returns zero on success, or -EFAULT on error.
 */
#define put_user(x, ptr)					\
({								\
	__typeof__(*(ptr)) __user *__p = (ptr);			\
	might_fault();						\
	access_ok(__p, sizeof(*__p)) ?				\
		__put_user((x), __p) :				\
		-EFAULT;					\
})

extern unsigned long __must_check __asm_copy_to_user(void __user *to,
	const void *from, unsigned long n);
extern unsigned long __must_check __asm_copy_from_user(void *to,
	const void __user *from, unsigned long n);

static inline unsigned long
raw_copy_from_user(void *to, const void __user *from, unsigned long n)
{
	return __asm_copy_from_user(to, from, n);
}

static inline unsigned long
raw_copy_to_user(void __user *to, const void *from, unsigned long n)
{
	return __asm_copy_to_user(to, from, n);
}

extern long strncpy_from_user(char *dest, const char __user *src, long count);

extern long __must_check strlen_user(const char __user *str);
extern long __must_check strnlen_user(const char __user *str, long n);

extern
unsigned long __must_check __clear_user(void __user *addr, unsigned long n);

static inline
unsigned long __must_check clear_user(void __user *to, unsigned long n)
{
	might_fault();
	return access_ok(to, n) ?
		__clear_user(to, n) : n;
}

#define HAVE_GET_KERNEL_NOFAULT

#define __get_kernel_nofault(dst, src, type, err_label)				\
do {										\
	long __kr_err = 0;							\
										\
	__get_kernel_nocheck(*((type *)(dst)), (type *)(src), __kr_err);	\
	if (unlikely(__kr_err))							\
		goto err_label;							\
} while (0)

#define __put_kernel_nofault(dst, src, type, err_label)				\
do {										\
	long __kr_err = 0;							\
										\
	__put_kernel_nocheck(*((type *)(src)), (type *)(dst), __kr_err);	\
	if (unlikely(__kr_err))							\
		goto err_label;							\
} while (0)

#else /* CONFIG_MMU */
#include <asm-generic/uaccess.h>
#endif /* CONFIG_MMU */
#endif /* _ASM_TACHYUM_UACCESS_H */
