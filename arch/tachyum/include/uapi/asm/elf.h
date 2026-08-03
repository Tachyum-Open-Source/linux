/* SPDX-License-Identifier: GPL-2.0-only WITH Linux-syscall-note */
/*
 * Copyright (C) 2020 Tachyum, Inc.
 */

#ifndef _UAPI_ASM_ELF_H
#define _UAPI_ASM_ELF_H

/* TODO FIXME: We will need to describe the Tachyum relocation types here */
#include <asm/ptrace.h>

/* ELF register definitions */
typedef unsigned long elf_greg_t;
typedef struct user_pt_regs elf_gregset_t;
#define ELF_NGREG (sizeof(elf_gregset_t) / sizeof(elf_greg_t))

/* We don't support f without d, or q.  */
typedef __u64 elf_fpreg_t;
typedef struct user_fpsimd_state elf_fpregset_t;
#define ELF_NFPREG (sizeof(struct user_fpsimd_state) / sizeof(elf_fpreg_t))

#define ELF_NPREDREG (sizeof(struct tachyum_predicate_regs) / sizeof(tachyum_pred_reg_t))

#define ELF_TACHYUM_R_SYM(r_info)		ELF64_R_SYM(r_info)
#define ELF_TACHYUM_R_TYPE(r_info)	ELF64_R_TYPE(r_info)

/*
 * TACHYUM relocation types
 */

/* Relocation types used by the dynamic linker.  */
#define R_TACHYUM_NONE		0
#define R_TACHYUM_32		1
#define R_TACHYUM_64		2
#define R_TACHYUM_RELATIVE	3
#define R_TACHYUM_COPY		4
#define R_TACHYUM_JUMP_SLOT	5
#define R_TACHYUM_TPOFF		6
#define R_TACHYUM_TLS_DTPMOD	7
#define R_TACHYUM_TLS_DTPREL	8

/* Relocation types not used by the dynamic linker.  */
#define R_TACHYUM_8		10
#define R_TACHYUM_16		11
#define R_TACHYUM_ADD8		12
#define R_TACHYUM_ADD16		13
#define R_TACHYUM_ADD32		14
#define R_TACHYUM_ADD64		15
#define R_TACHYUM_SUB8		16
#define R_TACHYUM_SUB16		17
#define R_TACHYUM_SUB32		18
#define R_TACHYUM_SUB64		19
#define R_TACHYUM_32_PCREL	20

#define R_TACHYUM_HI36		21
#define R_TACHYUM_HI36_2	22
#define R_TACHYUM_HI36_4	23
#define R_TACHYUM_HI36_8	24
#define R_TACHYUM_GPREL		25
#define R_TACHYUM_GPREL2	26
#define R_TACHYUM_GPREL4	27
#define R_TACHYUM_GPREL8	28
#define R_TACHYUM_TPREL		29
#define R_TACHYUM_TPREL2	30
#define R_TACHYUM_TPREL4	31
#define R_TACHYUM_TPREL8	32

#define R_TACHYUM_PCREL		33
#define R_TACHYUM_PCREL2	34
#define R_TACHYUM_PCREL4	35
#define R_TACHYUM_HI32_PCREL	36
#define R_TACHYUM_HI36_PCREL	37
#define R_TACHYUM_HI36_PCREL2	38
#define R_TACHYUM_HI36_PCREL4	39
#define R_TACHYUM_HI36_GOT	40
#define R_TACHYUM_HI36_GOT2	41
#define R_TACHYUM_HI36_GOT4	42
#define R_TACHYUM_HI36_GOTTPREL	43
#define R_TACHYUM_GOTTPREL	44
#define R_TACHYUM_HI36_TLS_GD	45
#define R_TACHYUM_TLS_GD	46

#define R_TACHYUM_JSR		47
#define R_TACHYUM_JUMP		48
#define R_TACHYUM_CBRANCH	49
#define R_TACHYUM_CBRANCH_X	50
#define R_TACHYUM_IRELATIVE	51
#define R_TACHYUM_HI36_PCREL8	52

#endif /* _UAPI_ASM_ELF_H */
