/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Author: Patrick Stählin <me@packi.ch>
 */
#include <linux/linkage.h>

#include <asm/asm.h>
#include <asm/asm-offsets.h>

	.text
	.altmacro

	#define PUT_R(n) stl [sp + PT_R##n], r##n;
	#define GET_R(n) ldl r##n, [sp + PT_R##n];

	#define SAVE_ALL_BASE_REGS \
		           PUT_R(1); \
		PUT_R(2);  PUT_R(3); \
		PUT_R(4);  PUT_R(5); \
		PUT_R(6);  PUT_R(7); \
		PUT_R(8);  PUT_R(9); \
		PUT_R(10); PUT_R(11); \
		PUT_R(12); PUT_R(13); \
		PUT_R(14); PUT_R(15); \
		PUT_R(16); PUT_R(17); \
		PUT_R(18); PUT_R(19); \
		PUT_R(20); PUT_R(21); \
		PUT_R(22); PUT_R(23); \
		PUT_R(24); PUT_R(25); \
		PUT_R(26); PUT_R(27); \
		PUT_R(28); PUT_R(29); \
		PUT_R(30); PUT_R(31);

	#define RESTORE_ALL_BASE_REGS \
		           GET_R(1); \
		GET_R(2);  GET_R(3); \
		GET_R(4);  GET_R(5); \
		GET_R(6);  GET_R(7); \
		GET_R(8);  GET_R(9); \
		GET_R(10); GET_R(11); \
		GET_R(12); GET_R(13); \
		GET_R(14); \
		GET_R(16); GET_R(17); \
		GET_R(18); GET_R(19); \
		GET_R(20); GET_R(21); \
		GET_R(22); GET_R(23); \
		GET_R(24); GET_R(25); \
		GET_R(26); GET_R(27); \
		GET_R(28); GET_R(29); \
		GET_R(30); GET_R(31);

SYM_CODE_START(arch_rethook_trampoline)
	add sp, sp, -(PT_SIZE_ON_STACK)
	SAVE_ALL_BASE_REGS

	mov A0, sp /* pt_regs */

	jsr arch_rethook_trampoline_callback
.align 4

	/* use the result as the return-address */
	mov RA, A0

	RESTORE_ALL_BASE_REGS
	add sp, sp, PT_SIZE_ON_STACK

	ret
SYM_CODE_END(arch_rethook_trampoline)
