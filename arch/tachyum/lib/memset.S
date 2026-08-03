/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright 2021 Tachyum, Inc. */

#include <linux/linkage.h>
#include <asm/asm.h>

/*
 * Fill in the buffer with character c
 *
 * Parameters:
 *	A0 - buf
 *	A1 - c
 *	A2 - n
 * Returns:
 *	A0 - buf
 */


SYM_FUNC_START(__memset)
SYM_FUNC_START_WEAK(memset)
	mov	T0, A0
	/* c is an int; only its low byte is replicated */
	and	A1, A1, 0xff
	shlor T1, A1, 8, A1
	blt	A2, 4, .L2
	baz	A0, 7, .Lal8
	/*
	 * address is not aligned on 8 byte,
	 * so fill it with single byte stores
	 * until we align
	 */
.align 3
.Lnal:
	add	A2, -1
	stb	[T0], A1
	add	T0, 1
	blt	A2, 4, .L2
	ban	T0, 7, .Lnal
.align 3
.Lal8:
	/*
	 * At this point we are both aligned
	 * and still have bytes to init
	 */
	shlor T1, T1, 16, T1
	shlor T1, T1, 32, T1
	blt	A2, 32, .L16
	/*
	 * at this point we are 8-byte aligned
	 * 32 byte or more in size
	 * fill by 16-byte per clock, 32-byte per loop iteration */
.align 3
.L32:
	add	A2, -32
	stl	[T0+0], T1
	stl	[T0+8], T1
	stl	[T0+16], T1
	stl	[T0+24], T1
	add	T0, 32
	bge	A2, 32,.L32
	blt	A2, 4, .L2
.align 3
.L16:
	blt	A2, 16, .L8
	/* We still have at least 16 bytes to fill */
	stl	[T0+0], T1
	stl	[T0+8], T1
	add	A2, -16
	add	T0, 16
.align 3
.L8:
	blt	A2, 8, .L4
	add	A2, -8
	/* We still have at least 8 bytes to fill */
	stl	[T0+0], T1
	add	T0, 8
.align 3
.L4:
	blt	A2, 4, .L2
	add	A2, -4
	/* We still have at least 4 bytes to fill */
	stw	[T0+0], T1
	add	T0, 4
.align 3
.L2:
	blt	A2, 2, .Llast
	/* We still have at least 2 bytes to fill */
	stb	[T0], T1
	stb	[T0+1], T1
	add	T0, 2
	beq	A2, 2, .Lret
	stb	[T0], T1
	ret
.align 3
.Llast:
	beq	A2, 0, .Lret
	stb	[T0], T1
.align 3
.Lret:
	ret

SYM_FUNC_END(memset)
SYM_FUNC_END(__memset)

