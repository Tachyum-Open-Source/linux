/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Copyright (C) 2021 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_ATOMIC_H
#define _ASM_TACHYUM_ATOMIC_H

#include <asm/cmpxchg.h>

/*
 * The Tachyum ISA encodes memory ordering directly in the atomic instructions,
 * so every value-returning op is provided in all four Linux ordering variants
 * (relaxed / acquire / release / full) rather than being built from a relaxed
 * op wrapped in smp_mb() fences. Ordering is selected by the a (acquire) and r
 * (release) suffix bits, matching the xchg/cax variants in cmpxchg.h and the
 * asubarw unlock in spinlock.h. This fixes the previously under-ordered
 * fully-ordered ops (#368) and the missing fetch_andnot ordering (#370).
 *
 * Void RMW ops carry no ordering requirement and stay relaxed.
 */

/* Map the four ordering variants onto (acquire-load, release-store) suffixes. */
#define ATOMIC64_FETCH_OPS(name, tok)                                         \
	ATOMIC64_FETCH_OP(name, tok, _relaxed,  ,  ,        )                  \
	ATOMIC64_FETCH_OP(name, tok, _acquire, a,  , "memory")                 \
	ATOMIC64_FETCH_OP(name, tok, _release,  , r, "memory")                 \
	ATOMIC64_FETCH_OP(name, tok,         , a, r, "memory")

#if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)

  /*
   * SIMPLE (load-locked / store-conditional) path. The whole
   * LL -> ALU -> SC sequence is kept in a single asm block (as in cmpxchg.h)
   * so nothing between the load-locked and the store-conditional can clear the
   * reservation. Ordering comes from the lld/stc suffixes:
   *
   *   relaxed  lldl  ... stcl      acquire  lldal ... stcl
   *   release  lldl  ... strcl     full     lldal ... strcl
   */

  #define ATOMIC64_OP(name, alu)                                             \
  static __always_inline void arch_atomic64_##name(s64 i, atomic64_t *v)     \
  {                                                                          \
      s64 tmp;                                                              \
      u32 fail;                                                             \
      __asm__ __volatile__(                                                 \
          ".align 3\n"                                                      \
          "1:\t lldl\t %[tmp], %[v]\n"                                      \
          "\t " #alu "\t %[tmp], %[tmp], %[i]\n"                            \
          "\t stcl\t %[fail], %[v], %[tmp]\n"                               \
          "\t bne\t %w[fail], 0, 1b\n"                                      \
          : [tmp] "=&r"(tmp), [fail] "=&r"(fail), [v] "+Umr"(*v)            \
          : [i] "r"(i)                                                      \
          :);                                                               \
  }

  #define ATOMIC64_FETCH_OP(name, alu, order, mb_ld, mb_st, cl...)          \
  static __always_inline s64                                               \
  arch_atomic64_fetch_##name##order(s64 i, atomic64_t *v)                  \
  {                                                                        \
      s64 ret, tmp;                                                        \
      u32 fail;                                                            \
      __asm__ __volatile__(                                                \
          ".align 3\n"                                                     \
          "1:\t lld" #mb_ld "l\t %[ret], %[v]\n"                           \
          "\t " #alu "\t %[tmp], %[ret], %[i]\n"                           \
          "\t st" #mb_st "cl\t %[fail], %[v], %[tmp]\n"                     \
          "\t bne\t %w[fail], 0, 1b\n"                                      \
          : [ret] "=&r"(ret), [tmp] "=&r"(tmp), [fail] "=&r"(fail),         \
            [v] "+Umr"(*v)                                                  \
          : [i] "r"(i)                                                      \
          : cl);                                                            \
      return ret;                                                          \
  }

  ATOMIC64_OP(add,    add)
  ATOMIC64_OP(sub,    sub)
  ATOMIC64_OP(or,     or)
  ATOMIC64_OP(xor,    xor)
  ATOMIC64_OP(and,    and)
  ATOMIC64_OP(andnot, ann)

  ATOMIC64_FETCH_OPS(add,    add)
  ATOMIC64_FETCH_OPS(sub,    sub)
  ATOMIC64_FETCH_OPS(and,    and)
  ATOMIC64_FETCH_OPS(or,     or)
  ATOMIC64_FETCH_OPS(xor,    xor)
  ATOMIC64_FETCH_OPS(andnot, ann)

  #undef ATOMIC64_OP
  #undef ATOMIC64_FETCH_OP

/* defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS) */
#else

  /*
   * ADVANCED path: single-instruction atomics. Ordering is encoded in the
   * mnemonic suffix (a = acquire, r = release, ar = full):
   *
   *   relaxed  aaddl    acquire  aaddal
   *   release  aaddrl   full     aaddarl
   */

  #define ATOMIC64_OP(name, instr)                                          \
  static __always_inline void arch_atomic64_##name(s64 i, atomic64_t *v)    \
  {                                                                         \
      __asm__ __volatile__(                                                 \
          #instr "l\t r0, %0, %1 \n\t"                                      \
          : "=Umr"(*v)                                                      \
          : "r"(i)                                                          \
          :);                                                               \
  }

  #define ATOMIC64_FETCH_OP(name, instr, order, mb_ld, mb_st, cl...)        \
  static __always_inline s64                                               \
  arch_atomic64_fetch_##name##order(s64 i, atomic64_t *v)                  \
  {                                                                        \
      s64 ret;                                                             \
      __asm__ __volatile__(                                                \
          #instr #mb_ld #mb_st "l\t %0, %1, %2 \n\t"                       \
          : "=r"(ret), "=Umr"(*v)                                          \
          : "r"(i)                                                          \
          : cl);                                                            \
      return ret;                                                          \
  }

  ATOMIC64_OP(add,    aadd)
  ATOMIC64_OP(sub,    asub)
  ATOMIC64_OP(or,     aor)
  ATOMIC64_OP(xor,    axor)
  ATOMIC64_OP(and,    aand)
  ATOMIC64_OP(andnot, aann)

  ATOMIC64_FETCH_OPS(add,    aadd)
  ATOMIC64_FETCH_OPS(sub,    asub)
  ATOMIC64_FETCH_OPS(and,    aand)
  ATOMIC64_FETCH_OPS(or,     aor)
  ATOMIC64_FETCH_OPS(xor,    axor)
  ATOMIC64_FETCH_OPS(andnot, aann)

  #undef ATOMIC64_OP
  #undef ATOMIC64_FETCH_OP

#endif

#undef ATOMIC64_FETCH_OPS

/*
 * 64-bit atomic operations.
 */
#define ATOMIC64_INIT                   ATOMIC_INIT
#define arch_atomic64_read              arch_atomic_read
#define arch_atomic64_set               arch_atomic_set

/* add and sub are the only ops with a *_return interface. */
#define ATOMIC64_OP_RETURN(name, op, order)                                   \
static __always_inline s64                                                    \
arch_atomic64_##name##_return##order(s64 i, atomic64_t *v)                    \
{                                                                             \
	return arch_atomic64_fetch_##name##order(i, v) op i;                   \
}

#define ATOMIC64_OP_RETURNS(name, op)                                         \
	ATOMIC64_OP_RETURN(name, op, _relaxed)                                 \
	ATOMIC64_OP_RETURN(name, op, _acquire)                                 \
	ATOMIC64_OP_RETURN(name, op, _release)                                 \
	ATOMIC64_OP_RETURN(name, op,         )

ATOMIC64_OP_RETURNS(add, +)
ATOMIC64_OP_RETURNS(sub, -)

#undef ATOMIC64_OP_RETURN
#undef ATOMIC64_OP_RETURNS

/*
 * Advertise every arch-provided variant to the fallback layer
 * (atomic-arch-fallback.h) so it uses these natively ordered ops directly
 * instead of bracketing a relaxed op with smp_mb() fences.
 */
#ifndef CONFIG_GENERIC_ATOMIC64

#define arch_atomic64_andnot			arch_atomic64_andnot

#define arch_atomic64_fetch_add_relaxed		arch_atomic64_fetch_add_relaxed
#define arch_atomic64_fetch_add_acquire		arch_atomic64_fetch_add_acquire
#define arch_atomic64_fetch_add_release		arch_atomic64_fetch_add_release
#define arch_atomic64_fetch_add			arch_atomic64_fetch_add

#define arch_atomic64_fetch_sub_relaxed		arch_atomic64_fetch_sub_relaxed
#define arch_atomic64_fetch_sub_acquire		arch_atomic64_fetch_sub_acquire
#define arch_atomic64_fetch_sub_release		arch_atomic64_fetch_sub_release
#define arch_atomic64_fetch_sub			arch_atomic64_fetch_sub

#define arch_atomic64_fetch_and_relaxed		arch_atomic64_fetch_and_relaxed
#define arch_atomic64_fetch_and_acquire		arch_atomic64_fetch_and_acquire
#define arch_atomic64_fetch_and_release		arch_atomic64_fetch_and_release
#define arch_atomic64_fetch_and			arch_atomic64_fetch_and

#define arch_atomic64_fetch_or_relaxed		arch_atomic64_fetch_or_relaxed
#define arch_atomic64_fetch_or_acquire		arch_atomic64_fetch_or_acquire
#define arch_atomic64_fetch_or_release		arch_atomic64_fetch_or_release
#define arch_atomic64_fetch_or			arch_atomic64_fetch_or

#define arch_atomic64_fetch_xor_relaxed		arch_atomic64_fetch_xor_relaxed
#define arch_atomic64_fetch_xor_acquire		arch_atomic64_fetch_xor_acquire
#define arch_atomic64_fetch_xor_release		arch_atomic64_fetch_xor_release
#define arch_atomic64_fetch_xor			arch_atomic64_fetch_xor

#define arch_atomic64_fetch_andnot_relaxed	arch_atomic64_fetch_andnot_relaxed
#define arch_atomic64_fetch_andnot_acquire	arch_atomic64_fetch_andnot_acquire
#define arch_atomic64_fetch_andnot_release	arch_atomic64_fetch_andnot_release
#define arch_atomic64_fetch_andnot		arch_atomic64_fetch_andnot

#define arch_atomic64_add_return_relaxed	arch_atomic64_add_return_relaxed
#define arch_atomic64_add_return_acquire	arch_atomic64_add_return_acquire
#define arch_atomic64_add_return_release	arch_atomic64_add_return_release
#define arch_atomic64_add_return		arch_atomic64_add_return

#define arch_atomic64_sub_return_relaxed	arch_atomic64_sub_return_relaxed
#define arch_atomic64_sub_return_acquire	arch_atomic64_sub_return_acquire
#define arch_atomic64_sub_return_release	arch_atomic64_sub_return_release
#define arch_atomic64_sub_return		arch_atomic64_sub_return

#endif /* !CONFIG_GENERIC_ATOMIC64 */

#include <asm-generic/atomic.h>

#endif /* _ASM_TACHYUM_ATOMIC_H */
