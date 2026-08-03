/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2020 Tachyum, Inc
 */

#include <linux/linkage.h>

#include <asm/asm.h>
#include <asm/csr.h>
#include <asm/asm-offsets.h>
#include <asm/thread_info.h>

#if defined(__TACHYUM_FEATURE_VRF_MEMOPS)
  #define VPUT(base, n) vsta [base + FSTATE_F##n], p0, l##n
  #define VGET(base, n) vlda l##n, p0, [base + FSTATE_F##n]
  /* VRF path uses no scratch vector: nothing to preserve. */
  #define VPUT_SCRATCH_SAVE(base)
  #define VPUT_SCRATCH_RESTORE(base)
  #define VGET_SCRATCH_SAVE(base)
  #define VGET_SCRATCH_RESTORE(base)
#else
    /* NOTE: Using T2 as scratch register */
    #define VPUT_I(base, n, m) vxtr T2, l##n, (m); stl [base + FSTATE_F##n + (m)*8], T2;
    #define VGET_I(base, n, m) ldl T2, [base + FSTATE_F##n + (m)*8]; vins l##n, T2, (m);
    /* NOTE: V0/D0 as scratch register */
    #define VPUT_F(base, n, m) vshre l0, m0, l##n, (m); fst [base + FSTATE_F##n + (m)*8], d0;
    /* NOTE: V31/D31 as scratch register */
    #define VGET_F(base, n, m) fld d31, [base + FSTATE_F##n + (m)*8]; vins l##n, l31, (m);
    #define VPUTF(base, n) \
      VPUT_F(base, n, 0); VPUT_F(base, n, 1); VPUT_F(base, n, 2); VPUT_F(base, n, 3); \
      VPUT_F(base, n, 4); VPUT_F(base, n, 5); VPUT_F(base, n, 6); VPUT_F(base, n, 7); \
      VPUT_F(base, n, 8); VPUT_F(base, n, 9); VPUT_F(base, n, 10); VPUT_F(base, n, 11); \
      VPUT_F(base, n, 12); VPUT_F(base, n, 13); VPUT_F(base, n, 14); VPUT_F(base, n, 15);
    #define VGETF(base, n) \
      VGET_F(base, n, 0); VGET_F(base, n, 1); VGET_F(base, n, 2); VGET_F(base, n, 3); \
      VGET_F(base, n, 4); VGET_F(base, n, 5); VGET_F(base, n, 6); VGET_F(base, n, 7); \
      VGET_F(base, n, 8); VGET_F(base, n, 9); VGET_F(base, n, 10); VGET_F(base, n, 11); \
      VGET_F(base, n, 12); VGET_F(base, n, 13); VGET_F(base, n, 14); VGET_F(base, n, 15);
    #define VPUTI(base, n) \
      VPUT_I(base, n, 0); VPUT_I(base, n, 1); VPUT_I(base, n, 2); VPUT_I(base, n, 3); \
      VPUT_I(base, n, 4); VPUT_I(base, n, 5); VPUT_I(base, n, 6); VPUT_I(base, n, 7); \
      VPUT_I(base, n, 8); VPUT_I(base, n, 9); VPUT_I(base, n, 10); VPUT_I(base, n, 11); \
      VPUT_I(base, n, 12); VPUT_I(base, n, 13); VPUT_I(base, n, 14); VPUT_I(base, n, 15);
    #define VGETI(base, n) \
      VGET_I(base, n, 0); VGET_I(base, n, 1); VGET_I(base, n, 2); VGET_I(base, n, 3); \
      VGET_I(base, n, 4); VGET_I(base, n, 5); VGET_I(base, n, 6); VGET_I(base, n, 7); \
      VGET_I(base, n, 8); VGET_I(base, n, 9); VGET_I(base, n, 10); VGET_I(base, n, 11); \
      VGET_I(base, n, 12); VGET_I(base, n, 13); VGET_I(base, n, 14); VGET_I(base, n, 15);
    #define VGET(base, n)   \
      .if ((n) == 31);      \
        VGETI(base, n)      \
      .else;                \
        VGETF(base, n)      \
      .endif;
    /* Need to restore V0 using GPR at the end */
    #define VPUT(base, n)   \
      .if ((n) == 0);       \
        VPUTI(base, n)      \
      .elseif  ((n) == 31); \
        VPUTF(base, n)      \
        VGETI(base, 0)      \
      .else;                \
        VPUTF(base, n)      \
      .endif;
    /*
     * Partial save/restore operate on a register run (V8..V11) that does not
     * include reg 0 or reg 31, so unlike the full VPUT/VGET sequences they never
     * stash/reload the V0 (VPUT_F) and V31 (VGET_F) scratch registers. Bracket
     * those runs with an explicit round-trip through the F0/F31 fstate slots to
     * preserve the caller's live V0/V31. The stored value equals the current
     * live register, so overwriting the slot is harmless: the only reader of
     * F0/F31 is a full restore, always preceded by a full save/complement that
     * rewrites both slots.
     */
    #define VPUT_SCRATCH_SAVE(base)    VPUTI(base, 0)
    #define VPUT_SCRATCH_RESTORE(base) VGETI(base, 0)
    #define VGET_SCRATCH_SAVE(base)    VPUTI(base, 31)
    #define VGET_SCRATCH_RESTORE(base) VGETI(base, 31)
#endif

#if defined(__TACHYUM_FEATURE_PRF_MEMOPS)
  #define PST(base, n) pst [base + PREDICATE_P##n], p##n
  #define PLD(base, n) pld p##n, [base + PREDICATE_P##n]
#else
  /* NOTE: Using T2 as scratch register */
  #define PST_I(base, n, m) pxtr T2, p##n, m; stl [base + PREDICATE_P##n + (m)*8], T2;
  #define PLD_I(base, n, m) ldl T2, [base + PREDICATE_P##n + (m)*8]; pins p##n, T2, (m);

  #define PST(base, n) PST_I(base, n, 0); PST_I(base, n, 1);
  #define PLD(base, n) PLD_I(base, n, 0); PLD_I(base, n, 1);
#endif

SYM_FUNC_START(__fstate_save)
	mfs T3, fcsr
	ldl T0, [A0 + TASK_THREAD_FSTATE]
	VPUT(T0, 0)
	VPUT(T0, 1)
	VPUT(T0, 2)
	VPUT(T0, 3)
	VPUT(T0, 4)
	VPUT(T0, 5)
	VPUT(T0, 6)
	VPUT(T0, 7)
	VPUT(T0, 8)
	VPUT(T0, 9)
	VPUT(T0, 10)
	VPUT(T0, 11)
	VPUT(T0, 12)
	VPUT(T0, 13)
	VPUT(T0, 14)
	VPUT(T0, 15)
	VPUT(T0, 16)
	VPUT(T0, 17)
	VPUT(T0, 18)
	VPUT(T0, 19)
	VPUT(T0, 20)
	VPUT(T0, 21)
	VPUT(T0, 22)
	VPUT(T0, 23)
	VPUT(T0, 24)
	VPUT(T0, 25)
	VPUT(T0, 26)
	VPUT(T0, 27)
	VPUT(T0, 28)
	VPUT(T0, 29)
	VPUT(T0, 30)
	VPUT(T0, 31)
	ldl T1, [A0 + TASK_THREAD_PREDICATE]
	PST(T1, 1)
	PST(T1, 2)
	PST(T1, 3)
	PST(T1, 4)
	PST(T1, 5)
	PST(T1, 6)
	PST(T1, 7)
	stl [T0 + FSTATE_FCSR], T3
	ret
SYM_FUNC_END(__fstate_save)

SYM_FUNC_START(__fstate_restore)
	ldl T0, [A0 + TASK_THREAD_FSTATE]
	VGET(T0, 0)
	VGET(T0, 1)
	VGET(T0, 2)
	VGET(T0, 3)
	VGET(T0, 4)
	VGET(T0, 5)
	VGET(T0, 6)
	VGET(T0, 7)
	VGET(T0, 8)
	VGET(T0, 9)
	VGET(T0, 10)
	VGET(T0, 11)
	VGET(T0, 12)
	VGET(T0, 13)
	VGET(T0, 14)
	VGET(T0, 15)
	VGET(T0, 16)
	VGET(T0, 17)
	VGET(T0, 18)
	VGET(T0, 19)
	VGET(T0, 20)
	VGET(T0, 21)
	VGET(T0, 22)
	VGET(T0, 23)
	VGET(T0, 24)
	VGET(T0, 25)
	VGET(T0, 26)
	VGET(T0, 27)
	VGET(T0, 28)
	VGET(T0, 29)
	VGET(T0, 30)
	VGET(T0, 31)
	ldl T1, [A0 + TASK_THREAD_PREDICATE]
	PLD(T1, 1)
	PLD(T1, 2)
	PLD(T1, 3)
	PLD(T1, 4)
	PLD(T1, 5)
	PLD(T1, 6)
	PLD(T1, 7)
	ldl T3, [T0 + FSTATE_FCSR]
	mts fcsr, T3
	ret
SYM_FUNC_END(__fstate_restore)

#ifdef CONFIG_KERNEL_MODE_VPU_VER1
SYM_FUNC_START(__fstate_restore_partial)
	ldl T0, [TP + TASK_THREAD_FSTATE]
	VGET_SCRATCH_SAVE(T0)		// stash live V31 (VGET_F scratch)
	VGET(T0, 8)
	VGET(T0, 9)
	VGET(T0, 10)
	VGET(T0, 11)
	VGET_SCRATCH_RESTORE(T0)	// restore live V31
	ldl T1, [TP + TASK_THREAD_PREDICATE]
	PLD(T1, 1)
	ldl T3, [T0 + FSTATE_FCSR]
	mts fcsr, T3
	/*
	 * Atomically clear TIF_PARTIAL_VECT in thread_info.flags. A plain
	 * ldl/bic/stl (or writing back the caller's S0 snapshot) would clobber
	 * TIF bits (SIGPENDING/NEED_RESCHED) that a remote CPU sets on the same
	 * word with an atomic set_bit, dropping a signal/reschedule. Relaxed
	 * ordering is fine: bit 20 guards no other memory.
	 */
#if defined(CONFIG_ARCH_USE_SIMPLE_ATOMICS) || !defined(__TACHYUM_FEATURE_ADV_ATOMICS)
	.align 3
1:	lldl T0, [TP + TASK_TI_FLAGS]
	bic T0, T0, TIF_PARTIAL_VECT
	stcl T1, [TP + TASK_TI_FLAGS], T0
	bne T1, 0, 1b
#else
	li T0, `_TIF_PARTIAL_VECT
	aannl r0, [TP + TASK_TI_FLAGS], T0
#endif
	ret
SYM_FUNC_END(__fstate_restore_partial)

SYM_FUNC_START(__fstate_save_partial)
	mfs T3, fcsr
	ldl T0, [A0 + TASK_THREAD_FSTATE]
	VPUT_SCRATCH_SAVE(T0)		// stash live V0 (VPUT_F scratch)
	VPUT(T0, 8)
	VPUT(T0, 9)
	VPUT(T0, 10)
	VPUT(T0, 11)
	VPUT_SCRATCH_RESTORE(T0)	// restore live V0
	ldl T1, [A0 + TASK_THREAD_PREDICATE]
	PST(T1, 1)
	stl [T0 + FSTATE_FCSR], T3
	ret
SYM_FUNC_END(__fstate_save_partial)

SYM_FUNC_START(__fstate_save_complement)
	ldl T0, [A0 + TASK_THREAD_FSTATE]
	VPUT(T0, 0)
	VPUT(T0, 1)
	VPUT(T0, 2)
	VPUT(T0, 3)
	VPUT(T0, 4)
	VPUT(T0, 5)
	VPUT(T0, 6)
	VPUT(T0, 7)

//	VPUT(T0, 8)
//	VPUT(T0, 9)
//	VPUT(T0, 10)
//	VPUT(T0, 11)

	VPUT(T0, 12)
	VPUT(T0, 13)
	VPUT(T0, 14)
	VPUT(T0, 15)
	VPUT(T0, 16)
	VPUT(T0, 17)
	VPUT(T0, 18)
	VPUT(T0, 19)
	VPUT(T0, 20)
	VPUT(T0, 21)
	VPUT(T0, 22)
	VPUT(T0, 23)
	VPUT(T0, 24)
	VPUT(T0, 25)
	VPUT(T0, 26)
	VPUT(T0, 27)
	VPUT(T0, 28)
	VPUT(T0, 29)
	VPUT(T0, 30)
	VPUT(T0, 31)
	ldl T1, [A0 + TASK_THREAD_PREDICATE]
//	PST(T1, 1)
	PST(T1, 2)
	PST(T1, 3)
	PST(T1, 4)
	PST(T1, 5)
	PST(T1, 6)
	PST(T1, 7)
	ret
SYM_FUNC_END(__fstate_save_complement)
#endif
