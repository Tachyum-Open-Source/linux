/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2022 Tachyum, Inc.
 */

#ifndef _EARLY_BOOT_H
#define _EARLY_BOOT_H

#include "asm/cpu_registers.h"

#define EARLY_BOOT_UART kuart0

#define EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, shift_im, t1_r)	\
.align 3;							\
20:;								\
	shr t1_r, val_r, shift_im;				\
	and t1_r, t1_r, 0xF;					\
	bhs t1_r, 10, 21f;					\
	add t1_r, t1_r, '0';					\
	mtsb kuart, t1_r;					\
	jmp 22f;						\
.align 3;							\
21:;								\
	add t1_r, t1_r, 'A' - 10;				\
	mtsb kuart, t1_r;					\
.align 3;							\
22:;

#define EARLY_BOOT_PRINT_SPR(kuart, spr_r, t1_r, t2_r)		\
	mfsb t2_r, spr_r;					\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 60, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 56, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 52, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 48, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 44, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 40, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 36, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 32, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 28, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 24, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 20, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 16, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 12, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 8, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 4, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, t2_r, 0, t1_r)

#define EARLY_BOOT_PRINT_CHR(kuart, val_r, t1_r)		\
	li t1_r, val_r; mtsb kuart, t1_r;

#define EARLY_BOOT_PRINT_C(kuart, t1_r)				\
	mtsb kuart, t1_r;

#define EARLY_BOOT_PRINT_NL(kuart, t1_r)			\
	li t1_r, 13; mtsb kuart, t1_r;				\
	li t1_r, 10; mtsb kuart, t1_r;

#define EARLY_BOOT_PRINT_REG(kuart, val_r, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 60, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 56, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 52, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 48, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 44, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 40, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 36, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 32, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 28, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 24, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 20, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 16, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 12, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 8, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 4, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 0, t1_r)


#define EARLY_BOOT_PRINT_REG48(kuart, val_r, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 44, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 40, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 36, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 32, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 28, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 24, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 20, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 16, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 12, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 8, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 4, t1_r)		\
	EARLY_BOOT_PRINT_NIBBLE(kuart, val_r, 0, t1_r)


#define EARLY_BOOT_PRINT_CSTR(kuart, addr_r, t1_r)		\
.align 3;							\
40:;								\
	ldb t1_r, [addr_r];					\
	blt t1_r, 32, 42f;					\
	bge t1_r, 127, 42f;					\
	add addr_r, addr_r, 1;					\
	mtsb kuart, t1_r;					\
.align 3;							\
41:;								\
	mfsb t1_r, kuart;					\
	extr t1_r, t1_r, TACHYUM_KUART0_WR_SPACE_SHIFT, 		\
		TACHYUM_KUART0_WR_SPACE_LEN; 			\
	beq t1_r, 0, 41b;					\
	jmp 40b;						\
.align 3;							\
42:;

#define EARLY_BOOT_WAIT_FOR_EMPTY_TX(kuart, t1_r)		\
.align 3;							\
50:;								\
	mfsb t1_r, kuart;					\
	extr t1_r, t1_r, TACHYUM_KUART0_WR_SPACE_SHIFT, 		\
		TACHYUM_KUART0_WR_SPACE_LEN; 			\
	bne t1_r, `128, 50b;

#if defined(CONFIG_TACHYUM_INSPECT_EARLY_BOOT_ROOTFS_CHECK)

#define TACHYUM_EARLY_BOOT_ROOTFS_CHECKSUM(t1_r, t2_r, t3_r, t4_r, t5_r)	\
	li t3_r, 0xF;							\
	la t1_r, :xpcrel36:_start;					\
	ann t1_r, t1_r, t3_r;						\
	la t2_r, :xpcrel36:_end;					\
	ann t2_r, t2_r, t3_r;						\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'r', t3_r)		\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, ':', t3_r)		\
	EARLY_BOOT_PRINT_REG(EARLY_BOOT_UART, t1_r, t3_r)		\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, ':', t3_r)		\
	EARLY_BOOT_PRINT_REG(EARLY_BOOT_UART, t2_r, t3_r)		\
	li t3_r, 0;							\
	li t4_r, 0;							\
	li t5_r, 0;							\
.align 3;								\
60:;									\
	beq t1_r, t2_r, 61f;						\
	ldl t3_r, [t1_r];						\
	xor t4_r, t4_r, t3_r;						\
	add t5_r, t5_r, t3_r;						\
	add t1_r, t1_r, 8;						\
	jmp 60b;							\
.align 3;								\
61:;									\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, ':', t3_r)		\
	EARLY_BOOT_PRINT_REG(EARLY_BOOT_UART, t4_r, t3_r) 		\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, ':', t3_r)		\
	EARLY_BOOT_PRINT_REG(EARLY_BOOT_UART, t5_r, t3_r)

#else

#define TACHYUM_EARLY_BOOT_ROOTFS_CHECKSUM(t1_r, t2_r, t3_r, t4_r, t5_r) ;

#endif

#endif /* _EARLY_BOOT_H */
