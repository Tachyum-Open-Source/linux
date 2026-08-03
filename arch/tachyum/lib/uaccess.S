/* SPDX-License-Identifier: GPL-2.0-only */
/* Copyright 2021 Tachyum, Inc */

#include <linux/linkage.h>
#include <asm/asm.h>
#include <asm/csr.h>

.altmacro

.macro ld_uaccess do_fix, op_fix, op_nofix, reg, addr, off, lbl
.if \do_fix
	LOCAL _epc
_epc:
	\op_fix \reg, [\addr + \off]
	.section __ex_table,"a"
	.balign TACHYUM_SZPTR
	TACHYUM_PTR _epc, \lbl
	.previous
.else
	\op_nofix \reg, [\addr + \off]
.endif
.endm

.macro st_uaccess do_fix, op_fix, op_nofix, reg, addr, off, lbl
.if \do_fix
	LOCAL _epc
_epc:
	\op_fix [\addr + \off], \reg
	.section __ex_table,"a"
	.balign TACHYUM_SZPTR
	TACHYUM_PTR _epc, \lbl
	.previous
.else
	\op_nofix [\addr + \off], \reg
.endif
.endm

/*
 * NOTE: CSRS/CSRC macros use internaly T0, T1
 * The CSRS/CSRC should be used only at
 * the beginning/end of functions.
 */
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
#define T_ZERO			T2
#else
#define T_CSR_REG		T2
#endif
#define T_END_REG		A3
#define T_ALN_START_REG		T0
#define T_ALN_END_REG		T1

/*
 * CSR read and set: OLD contains the previous value
 */
#define CSRS(CSR, OLD, VAL)	\
	di T0;			\
	mfsb OLD, CSR;		\
	or T1, OLD, VAL;	\
	mtsb CSR, T1;		\
	ei T0;

/*
 * CSR read and clear: OLD contains the previous value
 */
#define CSRC(CSR, OLD, VAL)	\
	di T0;			\
	mfsb OLD, CSR;		\
	and T1, OLD, ~(VAL);	\
	mtsb CSR, T1;		\
	ei T0;

.macro just_copy to_user=0, from_user=0
#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	/* Enable access to user memory */
	CSRS(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#endif
	add T_END_REG, A1, A2
	/* Use word-oriented copy only if low-order bits match */
	and T_ALN_START_REG, A0, SZREG-1
	and T_ALN_END_REG, A1, SZREG-1
	bne T_ALN_START_REG, T_ALN_END_REG, 2f
	add T_ALN_START_REG, A1, SZREG-1
	and T_ALN_END_REG, T_END_REG, ~(SZREG-1)
	and T_ALN_START_REG, T_ALN_START_REG, ~(SZREG-1)
	/*
	 * T_END_REG: terminal address of source region
	 * T_ALN_START_REG: lowest XLEN-aligned address in source
	 * T_ALN_END_REG: highest XLEN-aligned address in source
	 */
	bhs T_ALN_START_REG, T_ALN_END_REG, 2f
	blo A1, T_ALN_START_REG, 4f

.align 3
1:
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	ld_uaccess \from_user, ldtl, ldl, T2, A1, 0, 10f
	st_uaccess \to_user, sttl, stl, T2, A0, 0, 10f
#else
	ld_uaccess \from_user, ldl, ldl, T2, A1, 0, 10f
	st_uaccess \to_user, stl, stl, T2, A0, 0, 10f
#endif
	add A1, A1, SZREG
	add A0, A0, SZREG
	blo A1, T_ALN_END_REG, 1b

.align 3
2:
	blo A1, T_END_REG, 5f

.align 3
3:
#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	/* Disable access to user memory */
	CSRC(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#endif
	li A0, 0
	ret

.align 3
4: /* Edge case: unalignment */
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	ld_uaccess \from_user, ldtb, ldb, T2, A1, 0, 10f
	st_uaccess \to_user, sttb, stb, T2, A0, 0, 10f
#else
	ld_uaccess \from_user, ldb, ldb, T2, A1, 0, 10f
	st_uaccess \to_user, stb, stb, T2, A0, 0, 10f
#endif
	add A1, A1, 1
	add A0, A0, 1
	blo A1, T_ALN_START_REG, 4b
	jmp 1b

.align 3
5: /* Edge case: remainder */
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	ld_uaccess \from_user, ldtb, ldb, T2, A1, 0, 10f
	st_uaccess \to_user, sttb, stb, T2, A0, 0, 10f
#else
	ld_uaccess \from_user, ldb, ldb, T2, A1, 0, 10f
	st_uaccess \to_user, stb, stb, T2, A0, 0, 10f
#endif
	add A1, A1, 1
	add A0, A0, 1
	blo A1, T_END_REG, 5b
	jmp 3b
.endm

/* args: A0 - to, A1 - from, A2 - n */
SYM_FUNC_START(__asm_copy_to_user)
just_copy 1 0
SYM_FUNC_END(__asm_copy_to_user)

/* args: A0 - to, A1 - from, A2 - n */
SYM_FUNC_START(__asm_copy_from_user)
just_copy 0 1
SYM_FUNC_END(__asm_copy_from_user)


/* args: A0 - addr, A1 - n */
SYM_FUNC_START(__clear_user)

#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	/* Enable access to user memory */
	CSRS(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#else
	li T_ZERO, 0
#endif

	add T_END_REG, A0, A1
	add T_ALN_START_REG, A0, SZREG-1
	and T_ALN_END_REG, T_END_REG, ~(SZREG-1)
	and T_ALN_START_REG, T_ALN_START_REG, ~(SZREG-1)
	/*
	 * T_END_REG: terminal address of target region
	 * T_ALN_START_REG: lowest doubleword-aligned address in target region
	 * T_ALN_END_REG: highest doubleword-aligned address in target region
	 */
	bhs T_ALN_START_REG, T_ALN_END_REG, 2f
	blo A0, T_ALN_START_REG, 4f

.align 3
1:
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	st_uaccess 1, sttl, stl, T_ZERO, A0, 0, 11f
#else
	st_uaccess 1, stl, stl, 0, A0, 0, 11f
#endif
	add A0, A0, SZREG
	blo A0, T_ALN_END_REG, 1b
.align 3
2:
	blo A0, T_END_REG, 5f

.align 3
3:
#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	/* Disable access to user memory */
	CSRC(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#endif
	li A0, 0
	ret

.align 4
4: /* Edge case: unalignment */
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	st_uaccess 1, sttb, stb, T_ZERO, A0, 0, 11f
#else
	st_uaccess 1, stb, stb, 0, A0, 0, 11f
#endif
	add A0, A0, 1
	blo A0, T_ALN_START_REG, 4b
	jmp 1b
.align 3
5: /* Edge case: remainder */
#ifdef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	st_uaccess 1, sttb, stb, T_ZERO, A0, 0, 11f
#else
	st_uaccess 1, stb, stb, 0, A0, 0, 11f
#endif
	add A0, A0, 1
	blo A0, T_END_REG, 5b
	jmp 3b
SYM_FUNC_END(__clear_user)

	.section .fixup,"ax"
	.balign 4
	/* Fixup code for __copy_user(10) and __clear_user(11) */

.align 4
10:
#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	/* Disable access to user memory */
	CSRC(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#endif
	/* Return bytes not copied: source end minus current source position */
	sub A0, T_END_REG, A1
	ret

.align 4
11:
#ifndef CONFIG_ARCH_USE_UNPRIVILEGE_LOAD_STORE
	CSRC(csr, T_CSR_REG, TACHYUM_xCSR_KUM_MASK)
#endif
	/* Return bytes not cleared: target end minus current target position */
	sub A0, T_END_REG, A0
	ret
	.previous
