/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_ASM_H
#define _ASM_TACHYUM_ASM_H

/* Register window */
#define TACHYUM_REGWIN_RA_OF (7)
#define TACHYUM_REGWIN_WIDTH (16)
#define TACHYUM_REGWIN_SIZE (TACHYUM_REGWIN_WIDTH * 8)

#include <asm/abi_flat.h>

#ifdef __ASSEMBLY__
#define __ASM_STR(x)	x
#else
#define __ASM_STR(x)	#x
#endif

#define SZREG		__ASM_STR(8)
#define LGREG		__ASM_STR(3)

#ifdef __ASSEMBLY__
#define TACHYUM_PTR		.dword
#define TACHYUM_SZPTR		8
#define TACHYUM_LGPTR		3
#else
#define TACHYUM_PTR		".dword"
#define TACHYUM_SZPTR		"8"
#define TACHYUM_LGPTR		"3"
#endif

#if (__SIZEOF_INT__ == 4)
#define TACHYUM_INT		__ASM_STR(.word)
#define TACHYUM_SZINT		__ASM_STR(4)
#define TACHYUM_LGINT		__ASM_STR(2)
#else
#error "Unexpected __SIZEOF_INT__"
#endif

#if (__SIZEOF_SHORT__ == 2)
#define TACHYUM_SHORT		__ASM_STR(.hword)
#define TACHYUM_SZSHORT		__ASM_STR(2)
#define TACHYUM_LGSHORT		__ASM_STR(1)
#else
#error "Unexpected __SIZEOF_SHORT__"
#endif

#endif /* _ASM_TACHYUM_ASM_H */
