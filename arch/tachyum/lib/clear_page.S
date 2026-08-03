/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright 2021 Tachyum, Inc */
#include <linux/linkage.h>
#include <asm/asm.h>
#include <linux/export.h>

#if 1
/* Use nontemporal store to preserve cache */
#define PUT(x) stnl [A0+x*16], 0 ; stnl [A0+x*16+8], 0
#else
#define PUT(x) stl [A0+x*16], 0 ; stl [A0+x*16+8], 0
#endif

/*
 * Zero a page.
 * %A0	- page start address
 * %A1	- size
 */
SYM_FUNC_START(__clear_page)
#if defined(__TACHYUM_FEATURE_ZCL)
.Lloop:
	# Clean 1K -> 8x cache line
	add A1, -1024
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	zcln A0
	add A0, 128
	bge A1, 1, .Lloop
#else
/* iterate by cache-line size */
.Lloop:
	add	A1, -128
	PUT(0)
	PUT(1)
	PUT(2)
	PUT(3)
	PUT(4)
	PUT(5)
	PUT(6)
	PUT(7)

	add	A0, 128
	bge	A1, 1, .Lloop
#endif
	/* Order the nontemporal (stnl/zcln) stores before any subsequent
	 * store that publishes this page (e.g. a PTE write). */
	fence
	ret
SYM_FUNC_END(__clear_page)
EXPORT_SYMBOL(__clear_page)
