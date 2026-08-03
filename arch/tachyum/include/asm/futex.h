/* SPDX-License-Identifier: GPL-2.0 */

#ifndef _ASM_FUTEX_H
#define _ASM_FUTEX_H

#include <linux/futex.h>
#include <linux/uaccess.h>
#include <linux/errno.h>
#include <asm/asm.h>

#if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)

#define __futex_atomic_op(insn, ret, oldval, uaddr, oparg, rpt)	\
{								\
	uintptr_t tmp;						\
	__enable_atomic_user_access();				\
	__asm__ __volatile__ (					\
	".align 3					\n"	\
	"1:	lldw %[ov], %[u]			\n"	\
	".section __ex_table,\"a\"			\n"	\
	"	.balign " TACHYUM_SZPTR "			\n"	\
	"	" TACHYUM_PTR " 1b, 3f			\n"	\
	".previous					\n"	\
	"	" insn "				\n"	\
	"2:	stcw %[repeat], %[u], %[t]		\n"	\
	".section __ex_table,\"a\"			\n"	\
	"	.balign " TACHYUM_SZPTR "			\n"	\
	"	" TACHYUM_PTR " 2b, 3f			\n"	\
	".previous					\n"	\
	".section .fixup,\"ax\"				\n"	\
	"	.align 3				\n"	\
	"3:	li %[r], %[e]				\n"	\
	"	li %[repeat], 0				\n"	\
	"	jmp 4f					\n"	\
	".previous					\n"	\
	"	.align 3				\n"	\
	"4:						\n"	\
	: [r] "+r" (ret), [ov] "=&r" (oldval),			\
	  [u] "+m" (*uaddr), [t] "=&r" (tmp),			\
	  [repeat] "=&r" (rpt)					\
	: [op] "r" (oparg), [e] "i" (-EFAULT)			\
	: "memory");						\
	__disable_atomic_user_access();				\
}

static inline int
arch_futex_atomic_op_inuser(int op, int oparg, int *oval, u32 __user *uaddr)
{
	int oldval = 0, ret = 0, rpt = 0;

	if (!access_ok(uaddr, sizeof(u32)))
		return -EFAULT;

	switch (op) {
	case FUTEX_OP_SET:
		do {
			__futex_atomic_op("mov %[t], %[op]",
					ret, oldval, uaddr, oparg, rpt);
		} while (rpt);
		break;
	case FUTEX_OP_ADD:
		do {
			__futex_atomic_op("add %z[t], %w[ov], %w[op]",
					ret, oldval, uaddr, oparg, rpt);
		} while (rpt);
		break;
	case FUTEX_OP_OR:
		do {
			__futex_atomic_op("or %z[t], %w[ov], %w[op]",
					ret, oldval, uaddr, oparg, rpt);
		} while (rpt);
		break;
	case FUTEX_OP_ANDN:
		do {
			__futex_atomic_op("ann %z[t], %w[ov], %w[op]",
					ret, oldval, uaddr, oparg, rpt);
		} while (rpt);
		break;
	case FUTEX_OP_XOR:
		do {
			__futex_atomic_op("xor %z[t], %w[ov], %w[op]",
					ret, oldval, uaddr, oparg, rpt);
		} while (rpt);
		break;
	default:
		ret = -ENOSYS;
	}

	if (!ret)
		*oval = oldval;

	return ret;
}

static inline int
futex_atomic_cmpxchg_inatomic(u32 *uval, u32 __user *uaddr,
			      u32 expected, u32 new_val)
{
	int ret = 0, rpt = 0;
	u32 old_val;

	if (!access_ok(uaddr, sizeof(u32)))
		return -EFAULT;

	__enable_atomic_user_access();
	__asm__ __volatile__ (					\
	".align 3					\n"	\
	"1:	lldw %[ov], %[u]			\n"	\
	".section __ex_table,\"a\"			\n"	\
	"	.balign " TACHYUM_SZPTR "			\n"	\
	"	" TACHYUM_PTR " 1b, 3f			\n"	\
	".previous					\n"	\
	"	bne %w[ov], %w[exp], 4f			\n"	\
	"2:	stcw %[rpt], %[u], %[nv]		\n"	\
	"	bne %[rpt], 0, 1b			\n"	\
	".section __ex_table,\"a\"			\n"	\
	"	.balign " TACHYUM_SZPTR "			\n"	\
	"	" TACHYUM_PTR " 2b, 3f			\n"	\
	".previous					\n"	\
	".section .fixup,\"ax\"				\n"	\
	"	.align 3				\n"	\
	"3:	li %[r], %[e]				\n"	\
	"	jmp 4f					\n"	\
	".previous					\n"	\
	"	.align 3				\n"	\
	"4:						\n"	\
	: [r] "+r" (ret), [ov] "=&r" (old_val), [u] "+m" (*uaddr), [rpt] "=&r" (rpt)
	: [exp] "r" (expected), [nv] "r" (new_val), [e] "i" (-EFAULT)
	: "memory");
	__disable_atomic_user_access();

	*uval = old_val;
	return ret;
}

#else

#define __futex_atomic_op(insn, ret, oldval, uaddr, oparg)	\
{								\
	uintptr_t tmp;						\
	__enable_atomic_user_access();				\
	__asm__ __volatile__ (					\
	".align 3					\n"	\
	"1:	" insn "				\n"	\
	".align 3					\n"	\
	"2:	.section .fixup,\"ax\"			\n"	\
	".align 3					\n"	\
	"3:	li %[r],%[e]				\n"	\
	"	la %[t], :xpcrel36: 2b			\n"	\
	"	jmpr %[t]				\n"	\
	"	.previous				\n"	\
	"	.section __ex_table,\"a\"		\n"	\
	"	.balign " TACHYUM_SZPTR "			\n"	\
	"	" TACHYUM_PTR " 1b, 3b			\n"	\
	"	.previous				\n"	\
	: [r] "+r" (ret), [ov] "=&r" (oldval),			\
	  [u] "+m" (*uaddr), [t] "=&r" (tmp)			\
	: [op] "r" (oparg), [e] "i" (-EFAULT)			\
	: "memory");						\
	__disable_atomic_user_access();				\
}

static inline int
arch_futex_atomic_op_inuser(int op, int oparg, int *oval, u32 __user *uaddr)
{
	int oldval = 0, ret = 0;

	if (!access_ok(uaddr, sizeof(u32)))
		return -EFAULT;

	switch (op) {
	case FUTEX_OP_SET:
		__futex_atomic_op("xchgw %[ov], %[u], %[op]",
				  ret, oldval, uaddr, oparg);
		break;
	case FUTEX_OP_ADD:
		__futex_atomic_op("aaddw %[ov], %[u], %[op]",
				  ret, oldval, uaddr, oparg);
		break;
	case FUTEX_OP_OR:
		__futex_atomic_op("aorw %[ov], %[u], %[op]",
				  ret, oldval, uaddr, oparg);
		break;
	case FUTEX_OP_ANDN:
		__futex_atomic_op("aannw %[ov], %[u], %[op]",
				  ret, oldval, uaddr, oparg);
		break;
	case FUTEX_OP_XOR:
		__futex_atomic_op("axorw %[ov], %[u], %[op]",
				  ret, oldval, uaddr, oparg);
		break;
	default:
		ret = -ENOSYS;
	}

	if (!ret)
		*oval = oldval;

	return ret;
}

static inline int
futex_atomic_cmpxchg_inatomic(u32 *uval, u32 __user *uaddr,
			      u32 expected, u32 new_val)
{
	int ret = 0;
	u32 old_val;

	if (!access_ok(uaddr, sizeof(u32)))
		return -EFAULT;

	__enable_atomic_user_access();
	__asm__ __volatile__ (
	".align 3					\n"
	"1:	caxw %[ov],%[u],%[nv],%[exp]		\n"
	"2:						\n"
	"	.section .fixup,\"ax\"			\n"
	".align 3					\n"
	"3:	li %[r],%[e]				\n"
	"	jmp 2b					\n"
	"	.previous				\n"
	"	.section __ex_table,\"a\"		\n"
	"	.balign " TACHYUM_SZPTR "			\n"
	"	" TACHYUM_PTR " 1b, 3b			\n"
	"	.previous				\n"
	: [r] "+r" (ret), [ov] "=&r" (old_val), [u] "+m" (*uaddr)
	: [exp] "r" (expected), [nv] "r" (new_val), [e] "i" (-EFAULT)
	: "memory");
	__disable_atomic_user_access();

	*uval = old_val;
	return ret;
}

#endif

#endif /* _ASM_FUTEX_H */
