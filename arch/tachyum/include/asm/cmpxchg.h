/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Copyright (C) 2020 Tachyum, Inc.
 *
 * Compare/Exchange support
 */

#ifndef _ASM_TACHYUM_CMPXCHG_H
#define _ASM_TACHYUM_CMPXCHG_H

#include <asm/asm.h>
#include <linux/build_bug.h>
#include <asm/barrier.h>

#if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)

  #define __XCHG_CASE(sfx, name, sz, mb_ld, mb_st, cl...)                   \
  static __always_inline                                                    \
  u##sz __xchg_case_##name##sz(volatile void *ptr,                          \
                                   u##sz newval)                            \
  {                                                                         \
      u##sz old;                                                            \
      u32   fail;                                                           \
      do {                                                                  \
        asm volatile(                                                       \
          "lld" #mb_ld #sfx "\t %[oldr], %[v];"                             \
          "st" #mb_st "c" #sfx "\t %[f], %[v], %[newr];"                    \
          : [oldr] "=&r" (old), [f] "=&r" (fail), [v] "+Umr" (*(u##sz*)ptr) \
          : [newr] "r" (newval)                                             \
          : cl);                                                            \
      } while (fail);                                                       \
      return old;                                                           \
  }

#else

  #define __XCHG_CASE(sfx, name, sz, mb_ld, mb_st, cl...)                  \
  static __always_inline                                                   \
  u##sz __xchg_case_##name##sz(volatile void *ptr,                         \
                                   u##sz newval)                           \
  {                                                                        \
      u##sz old;                                                           \
                                                                           \
      asm volatile(                                                        \
          "xchg" #mb_ld #mb_st #sfx "\t%[oldr], %[v], %[newr]"             \
          : [oldr] "=r" (old), [v] "+Umr" (*(u##sz*)ptr)                   \
          : [newr] "r" (newval)                                            \
          : cl);                                                           \
      return old;                                                          \
  }

#endif

__XCHG_CASE(b,     ,  8,  ,  ,         )
__XCHG_CASE(h,     , 16,  ,  ,         )
__XCHG_CASE(w,     , 32,  ,  ,         )
__XCHG_CASE(l,     , 64,  ,  ,         )
__XCHG_CASE(b, acq_,  8, a,  , "memory")
__XCHG_CASE(h, acq_, 16, a,  , "memory")
__XCHG_CASE(w, acq_, 32, a,  , "memory")
__XCHG_CASE(l, acq_, 64, a,  , "memory")
__XCHG_CASE(b, rel_,  8,  , r, "memory")
__XCHG_CASE(h, rel_, 16,  , r, "memory")
__XCHG_CASE(w, rel_, 32,  , r, "memory")
__XCHG_CASE(l, rel_, 64,  , r, "memory")
__XCHG_CASE(b,  mb_,  8, a, r, "memory")
__XCHG_CASE(h,  mb_, 16, a, r, "memory")
__XCHG_CASE(w,  mb_, 32, a, r, "memory")
__XCHG_CASE(l,  mb_, 64, a, r, "memory")

#undef __XCHG_CASE


#define __XCHG_GEN(memorder)                               \
static __always_inline                                     \
unsigned long __xchg##memorder(volatile void *ptr,         \
                               unsigned long new,          \
                               unsigned int size)          \
{                                                          \
    switch (size) {                                        \
    case 1:  return __xchg_case##memorder##_8(ptr,  new);  \
    case 2:  return __xchg_case##memorder##_16(ptr, new);  \
    case 4:  return __xchg_case##memorder##_32(ptr, new);  \
    case 8:  return __xchg_case##memorder##_64(ptr, new);  \
    default: BUILD_BUG();                                  \
    }                                                      \
    unreachable();                                         \
}

__XCHG_GEN()
__XCHG_GEN(_acq)
__XCHG_GEN(_rel)
__XCHG_GEN(_mb)

#undef __XCHG_GEN


#define __xchg_wrapper(memorder, ptr, newval)                      \
  ({                                                               \
     __typeof__(*(ptr)) __ret;                                     \
     __ret = (__typeof__(*(ptr)))                                  \
     __xchg##memorder((ptr),                                       \
                      (unsigned long)(newval), sizeof(*(ptr)));    \
     __ret;                                                        \
  })


/* xchg */
#define arch_xchg_relaxed(...)    __xchg_wrapper(    , __VA_ARGS__)
#define arch_xchg_acquire(...)    __xchg_wrapper(_acq, __VA_ARGS__)
#define arch_xchg_release(...)    __xchg_wrapper(_rel, __VA_ARGS__)
#define arch_xchg(...)            __xchg_wrapper( _mb, __VA_ARGS__)
#define arch_xchg_local           arch_xchg_relaxed

/* xchg64 */
#define arch_xchg64_relaxed      arch_xchg_relaxed
#define arch_xchg64_acquire      arch_xchg_acquire
#define arch_xchg64_release      arch_xchg_release
#define arch_xchg64              arch_xchg
#define arch_xchg64_local        arch_xchg_local


#if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)

  #define __CMPXCHG_CASE_bh(w, sfx, name, sz, mb_ld, mb_st, cl...)          \
  static __always_inline                                                    \
  u##sz __cmpxchg_case_##name##sz(volatile void *ptr,                       \
                                  u##sz expected, u##sz newval)             \
  {                                                                         \
      u##sz old;                                                            \
      u32   fail;                                                           \
                                                                            \
      asm volatile(                                                         \
          /* Zero-extend the incoming compare value: the bne below       */ \
          /* compares 32-bit views (%w), while lld"sfx" already           */ \
          /* zero-extends the loaded byte/halfword.  Without this, stale  */ \
          /* upper bits in %w[expr] would spuriously mismatch.            */ \
          "zx" #sfx " %[expr], %w[expr];"                                    \
          ".align 3;"                                                       \
          "1:;"                                                             \
          "lld" #mb_ld #sfx "\t %[oldr], %[v];"                             \
          "bne" "\t %" #w "[oldr], %" #w "[expr], 2f;"                      \
          "st" #mb_st "c" #sfx "\t %[f], %[v], %[newr];"                    \
          "bne" "\t %w[f], 0, 1b;"                                          \
          ".align 3;"                                                       \
          "2:;"                                                             \
          : [oldr] "=&r" (old), [f] "=&r" (fail),                           \
            [v] "+Umr" (*(u##sz*)ptr), [expr] "+&r" (expected)              \
          : [newr] "r" (newval)                                             \
          : cl);                                                            \
      return old;                                                           \
  }

  #define __CMPXCHG_CASE_wl(w, sfx, name, sz, mb_ld, mb_st, cl...)          \
  static __always_inline                                                    \
  u##sz __cmpxchg_case_##name##sz(volatile void *ptr,                       \
                                  u##sz expected, u##sz newval)             \
  {                                                                         \
      u##sz old;                                                            \
      u32   fail;                                                           \
                                                                            \
      asm volatile(                                                         \
          ".align 3;"                                                       \
          "1:;"                                                             \
          "lld" #mb_ld #sfx "\t %[oldr], %[v];"                             \
          "bne" "\t %" #w "[oldr], %" #w "[expr], 2f;"                      \
          "st" #mb_st "c" #sfx "\t %[f], %[v], %[newr];"                    \
          "bne" "\t %w[f], 0, 1b;"                                          \
          ".align 3;"                                                       \
          "2:;"                                                             \
          : [oldr] "=&r" (old), [f] "=&r" (fail), [v] "+Umr" (*(u##sz*)ptr) \
          : [expr] "r" (expected), [newr] "r" (newval)                      \
          : cl);                                                            \
      return old;                                                           \
  }

#else

  #define __CMPXCHG_CASE(w, sfx, name, sz, mb_ld, mb_st, cl...)            \
  static __always_inline                                                   \
  u##sz __cmpxchg_case_##name##sz(volatile void *ptr,                      \
                                   u##sz expected,                         \
                                   u##sz newval)                           \
  {                                                                        \
      u##sz old;                                                           \
                                                                           \
      asm volatile(                                                        \
          "cax" #mb_ld #mb_st #sfx "\t%[oldr], %[v], %[newr], %[expr]"     \
          : [oldr] "=r" (old), [v] "+Umr" (*(u##sz*)ptr)                   \
          : [expr] "r" (expected), [newr] "r" (newval)                     \
          : cl);                                                           \
      return old;                                                          \
  }

  #define __CMPXCHG_CASE_bh __CMPXCHG_CASE
  #define __CMPXCHG_CASE_wl __CMPXCHG_CASE

#endif

__CMPXCHG_CASE_bh(w, b,     ,  8,  ,  ,         )
__CMPXCHG_CASE_bh(w, h,     , 16,  ,  ,         )
__CMPXCHG_CASE_wl(w, w,     , 32,  ,  ,         )
__CMPXCHG_CASE_wl( , l,     , 64,  ,  ,         )
__CMPXCHG_CASE_bh(w, b, acq_,  8, a,  , "memory")
__CMPXCHG_CASE_bh(w, h, acq_, 16, a,  , "memory")
__CMPXCHG_CASE_wl(w, w, acq_, 32, a,  , "memory")
__CMPXCHG_CASE_wl( , l, acq_, 64, a,  , "memory")
__CMPXCHG_CASE_bh(w, b, rel_,  8,  , r, "memory")
__CMPXCHG_CASE_bh(w, h, rel_, 16,  , r, "memory")
__CMPXCHG_CASE_wl(w, w, rel_, 32,  , r, "memory")
__CMPXCHG_CASE_wl( , l, rel_, 64,  , r, "memory")
__CMPXCHG_CASE_bh(w, b,  mb_,  8, a, r, "memory")
__CMPXCHG_CASE_bh(w, h,  mb_, 16, a, r, "memory")
__CMPXCHG_CASE_wl(w, w,  mb_, 32, a, r, "memory")
__CMPXCHG_CASE_wl( , l,  mb_, 64, a, r, "memory")

#undef __CMPXCHG_CASE


#define __CMPXCHG_GEN(memorder)                                              \
static __always_inline                                                       \
unsigned long __cmpxchg##memorder(volatile void *ptr,                        \
                                  unsigned long expected,                    \
                                  unsigned long new,                         \
                                  unsigned int size)                         \
{                                                                            \
    switch (size) {                                                          \
    case 1:  return __cmpxchg_case##memorder##_8(ptr,   (u8)expected, new);  \
    case 2:  return __cmpxchg_case##memorder##_16(ptr, (u16)expected, new);  \
    case 4:  return __cmpxchg_case##memorder##_32(ptr, (u32)expected, new);  \
    case 8:  return __cmpxchg_case##memorder##_64(ptr, (u64)expected, new);  \
    default: BUILD_BUG();                                                    \
    }                                                                        \
    unreachable();                                                           \
}

__CMPXCHG_GEN()
__CMPXCHG_GEN(_acq)
__CMPXCHG_GEN(_rel)
__CMPXCHG_GEN(_mb)

#undef __CMPXCHG_GEN


#define __cmpxchg_wrapper(memorder, ptr, expected, newval)         \
  ({                                                               \
     __typeof__(*(ptr)) __ret;                                     \
     __ret = (__typeof__(*(ptr)))                                  \
     __cmpxchg##memorder((ptr), (unsigned long)(expected),         \
                         (unsigned long)(newval), sizeof(*(ptr))); \
     __ret;                                                        \
  })


/* cmpxchg */
#define arch_cmpxchg_relaxed(...)    __cmpxchg_wrapper(    , __VA_ARGS__)
#define arch_cmpxchg_acquire(...)    __cmpxchg_wrapper(_acq, __VA_ARGS__)
#define arch_cmpxchg_release(...)    __cmpxchg_wrapper(_rel, __VA_ARGS__)
#define arch_cmpxchg(...)            __cmpxchg_wrapper( _mb, __VA_ARGS__)
#define arch_cmpxchg_local           arch_cmpxchg_relaxed

/* cmpxchg64 */
#define arch_cmpxchg64_relaxed      arch_cmpxchg_relaxed
#define arch_cmpxchg64_acquire      arch_cmpxchg_acquire
#define arch_cmpxchg64_release      arch_cmpxchg_release
#define arch_cmpxchg64              arch_cmpxchg
#define arch_cmpxchg64_local        arch_cmpxchg_local

#endif /* _ASM_TACHYUM_CMPXCHG_H */
