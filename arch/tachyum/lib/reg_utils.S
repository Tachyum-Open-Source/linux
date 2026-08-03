/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright 2021 Tachyum, Inc. */

#include <linux/linkage.h>
#include <asm/asm.h>

#define SET_F(idx, mem)		\
.align 3;			\
	fld f##idx, [mem];	\
	ret;

#define GET_F(idx, mem)		\
.align 3;			\
	fst [mem], f##idx;	\
	ret;

#define SET_D(idx, mem)		\
.align 3;			\
	fld d##idx, [mem];	\
	ret;

#define GET_D(idx, mem)		\
.align 3;			\
	fst [mem], d##idx;	\
	ret;

/*
 * Set 'float' register from memory
 *
 * Parameters:
 *	A0 - register number
 *	A1 - memory
 */
SYM_FUNC_START(set_float_reg)
	/* The table has 32 8-byte entries; mask the index so a bogus
	 * register number cannot jump past the table. */
	and A0, A0, 31
	la T0, :xpcrel36: set_float_tlb
	shl T1, A0, 3
	add T0, T1, T0
	jmpr T0
.align 3
set_float_tlb:
	SET_F(0, A1)
	SET_F(1, A1)
	SET_F(2, A1)
	SET_F(3, A1)
	SET_F(4, A1)
	SET_F(5, A1)
	SET_F(6, A1)
	SET_F(7, A1)
	SET_F(8, A1)
	SET_F(9, A1)
	SET_F(10, A1)
	SET_F(11, A1)
	SET_F(12, A1)
	SET_F(13, A1)
	SET_F(14, A1)
	SET_F(15, A1)
	SET_F(16, A1)
	SET_F(17, A1)
	SET_F(18, A1)
	SET_F(19, A1)
	SET_F(20, A1)
	SET_F(21, A1)
	SET_F(22, A1)
	SET_F(23, A1)
	SET_F(24, A1)
	SET_F(25, A1)
	SET_F(26, A1)
	SET_F(27, A1)
	SET_F(28, A1)
	SET_F(29, A1)
	SET_F(30, A1)
	SET_F(31, A1)
SYM_FUNC_END(set_float_reg)

/*
 * Get 'float' register to memory
 *
 * Parameters:
 *	A0 - register number
 *	A1 - memory
 */
SYM_FUNC_START(get_float_reg)
	/* The table has 32 8-byte entries; mask the index so a bogus
	 * register number cannot jump past the table. */
	and A0, A0, 31
	la T0, :xpcrel36: get_float_tlb
	shl T1, A0, 3
	add T0, T1, T0
	jmpr T0
.align 3
get_float_tlb:
	GET_F(0, A1)
	GET_F(1, A1)
	GET_F(2, A1)
	GET_F(3, A1)
	GET_F(4, A1)
	GET_F(5, A1)
	GET_F(6, A1)
	GET_F(7, A1)
	GET_F(8, A1)
	GET_F(9, A1)
	GET_F(10, A1)
	GET_F(11, A1)
	GET_F(12, A1)
	GET_F(13, A1)
	GET_F(14, A1)
	GET_F(15, A1)
	GET_F(16, A1)
	GET_F(17, A1)
	GET_F(18, A1)
	GET_F(19, A1)
	GET_F(20, A1)
	GET_F(21, A1)
	GET_F(22, A1)
	GET_F(23, A1)
	GET_F(24, A1)
	GET_F(25, A1)
	GET_F(26, A1)
	GET_F(27, A1)
	GET_F(28, A1)
	GET_F(29, A1)
	GET_F(30, A1)
	GET_F(31, A1)
SYM_FUNC_END(get_float_reg)

/*
 * Set 'double' register from memory
 *
 * Parameters:
 *	A0 - register number
 *	A1 - memory
 */
SYM_FUNC_START(set_double_reg)
	/* The table has 32 8-byte entries; mask the index so a bogus
	 * register number cannot jump past the table. */
	and A0, A0, 31
	la T0, :xpcrel36: set_double_tlb
	shl T1, A0, 3
	add T0, T1, T0
	jmpr T0
.align 3
set_double_tlb:
	SET_D(0, A1)
	SET_D(1, A1)
	SET_D(2, A1)
	SET_D(3, A1)
	SET_D(4, A1)
	SET_D(5, A1)
	SET_D(6, A1)
	SET_D(7, A1)
	SET_D(8, A1)
	SET_D(9, A1)
	SET_D(10, A1)
	SET_D(11, A1)
	SET_D(12, A1)
	SET_D(13, A1)
	SET_D(14, A1)
	SET_D(15, A1)
	SET_D(16, A1)
	SET_D(17, A1)
	SET_D(18, A1)
	SET_D(19, A1)
	SET_D(20, A1)
	SET_D(21, A1)
	SET_D(22, A1)
	SET_D(23, A1)
	SET_D(24, A1)
	SET_D(25, A1)
	SET_D(26, A1)
	SET_D(27, A1)
	SET_D(28, A1)
	SET_D(29, A1)
	SET_D(30, A1)
	SET_D(31, A1)
SYM_FUNC_END(set_double_reg)

/*
 * Get 'double' register to memory
 *
 * Parameters:
 *	A0 - register number
 *	A1 - memory
 */
SYM_FUNC_START(get_double_reg)
	/* The table has 32 8-byte entries; mask the index so a bogus
	 * register number cannot jump past the table. */
	and A0, A0, 31
	la T0, :xpcrel36: get_double_tlb
	shl T1, A0, 3
	add T0, T1, T0
	jmpr T0
.align 3
get_double_tlb:
	GET_D(0, A1)
	GET_D(1, A1)
	GET_D(2, A1)
	GET_D(3, A1)
	GET_D(4, A1)
	GET_D(5, A1)
	GET_D(6, A1)
	GET_D(7, A1)
	GET_D(8, A1)
	GET_D(9, A1)
	GET_D(10, A1)
	GET_D(11, A1)
	GET_D(12, A1)
	GET_D(13, A1)
	GET_D(14, A1)
	GET_D(15, A1)
	GET_D(16, A1)
	GET_D(17, A1)
	GET_D(18, A1)
	GET_D(19, A1)
	GET_D(20, A1)
	GET_D(21, A1)
	GET_D(22, A1)
	GET_D(23, A1)
	GET_D(24, A1)
	GET_D(25, A1)
	GET_D(26, A1)
	GET_D(27, A1)
	GET_D(28, A1)
	GET_D(29, A1)
	GET_D(30, A1)
	GET_D(31, A1)
SYM_FUNC_END(get_double_reg)
