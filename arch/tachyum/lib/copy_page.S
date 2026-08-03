/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright 2021 Tachyum, Inc */
#include <linux/linkage.h>
#include <asm/asm.h>
#include <linux/export.h>

#if 1
/* Use nontemporal ops to preserve cache */
#define GET(ra, rb, x) ldnl ra, [A1+x*16] ; ldnl rb, [A1+x*16+8]
#define PUT(ra, rb, x) stnl [A0+x*16], ra ; stnl [A0+x*16+8], rb
#else
#define GET(ra, rb, x) ldl ra, [A1+x*16] ; ldl rb, [A1+x*16+8]
#define PUT(ra, rb, x) stl [A0+x*16], ra ; stl [A0+x*16+8], rb
#endif

#define CACHE_SIZE 128

/*
 * copy a page.
 * %A0	- dst
 * %A1	- src
 * %A2	- size
 */
SYM_FUNC_START(__copy_page)
	add	A3, A0, A2

/* iterate by L2 cache-line size
   interleave with stores */
.align 4
.Lloop:
	GET(T0, T1, 0)
	GET(T2, T3, 1)
	  PUT(T0, T1, 0)
	GET(T4, A5, 2)
	  PUT(T2, T3, 1)
	GET(A6, A7, 3)
	  PUT(T4, A5, 2)
	GET(T0, T1, 4)
	  PUT(A6, A7, 3)
	GET(T2, T3, 5)
	  PUT(T0, T1, 4)
	GET(T4, A5, 6)
	  PUT(T2, T3, 5)
	GET(A6, A7, 7)
	  PUT(T4, A5, 6)
	  PUT(A6, A7, 7)

	add	A0, CACHE_SIZE
	add	A1, CACHE_SIZE
	blo	A0, A3, .Lloop
	/* Order the nontemporal (stnl) stores before any subsequent
	 * store that publishes this page (e.g. a PTE write). */
	fence
	ret
SYM_FUNC_END(__copy_page)
EXPORT_SYMBOL(__copy_page)
