/*
 * Copyright (C) 2018 Tachyum, Inc
 *
 *   This program is free software; you can redistribute it and/or
 *   modify it under the terms of the GNU General Public License
 *   as published by the Free Software Foundation, version 2.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 */

#include <asm/thread_info.h>
#include <asm/asm-offsets.h>
#include <asm/asm.h>
#include <linux/init.h>
#include <linux/linkage.h>
#include <asm/thread_info.h>
#include <asm/page.h>
#include <asm/csr.h>
#include <asm/image.h>
#include <asm/early_boot.h>

#include "efi-header.S"

#if PAGE_OFFSET & 0xFFFFFFFF
#error Range lower than 4G is not supported by assembly
#endif

#if defined(CONFIG_TACHYUM_INSPECT_EARLY_BOOT_CHECK)
#define EARLY_BOOT_CHECKPOINT(val, reg)				\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, val, reg)		\
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, '|', reg)
#define EARLY_BOOT_CHECKPOINT_NL(reg)				\
	EARLY_BOOT_PRINT_NL(EARLY_BOOT_UART, reg)
#else
#define EARLY_BOOT_CHECKPOINT(val, reg)
#define EARLY_BOOT_CHECKPOINT_NL(reg)
#endif

#define GET_COREID(out_r)					\
	mfsb out_r, kcore;					\
	extr out_r, out_r, TACHYUM_xCORE_VCORE_SHIFT, TACHYUM_xCORE_VCORE_LEN;

/* NOTE: expecting '__init_begin' is placed at the begining of the image */
#define RELOCATION_OFS(out_r, tmp_r)				\
	la out_r, :xpcrel36: _start;				\
	lu32i tmp_r, `-(PAGE_OFFSET >> 32);			\
	add out_r, out_r, tmp_r

#define RELOCATE_ADDR(addr_r, relofs_r)				\
	sub addr_r, addr_r, relofs_r

#define SETUP_KMMU(addr_r, tmp_r)					\
	la tmp_r, :xpcrel36:tachyum_mmu_opts;				\
	shr addr_r, addr_r, 12;						\
	ldl tmp_r, [tmp_r];						\
	dep tmp_r, addr_r, TACHYUM_xMMU_PA_SHIFT, TACHYUM_xMMU_PA_LEN;	\
	mtsb kmmu, tmp_r

#define SETUP_KGCR(temp_r, val_im)				\
	li temp_r, `(val_im);					\
	mtsb kgcr, temp_r;

#define WRITE_KMMU_REG(inp_r)					\
	mtsb kmmu, inp_r;

#define SET_IVT_ADDR(addr_r)					\
	mtsb kivt, addr_r;

#define REG_SET(sp_r, tmp_r, mask)				\
	mfsb tmp_r, sp_r;					\
	or tmp_r, tmp_r, (mask);				\
	mtsb sp_r, tmp_r;					\

#define REG_CLR(sp_r, tmp_r, mask)				\
	mfsb tmp_r, sp_r;					\
	and tmp_r, tmp_r, ~(mask);				\
	mtsb sp_r, tmp_r;					\

#define KGCR_SET(tmp_r, mask)	REG_SET(kgcr, tmp_r, mask)
#define KGCR_CLR(tmp_r, mask)	REG_CLR(kgcr, tmp_r, mask)


__HEAD
SYM_FUNC_START(_start)
	/*
	 * Image header expected by Linux boot-loaders. The image header data
	 * structure is described in asm/image.h.
	 * Do not modify it without modifying the structure and all bootloaders
	 * that expects this header format!!
	 */
#ifdef CONFIG_EFI
	.ascii	"MZ"			// Magic "MZ" signature for PE/COFF (reqired by EFI)
	.skip	2			// skip (16 bits)
	jmp	_do_far_jmp
#else
	jmp	_do_far_jmp
	.long	0			// reserved
#endif
	.quad	0			// Image load offset from start of RAM
	.quad	_end - _start		// Effective size of kernel image
	.quad	__HEAD_FLAGS		// Informative flags
	.quad	0			// reserved
	.quad	0			// reserved
	.quad	0			// reserved
	.long	TACHYUM_IMAGE_MAGIC	// Magic number
#ifdef CONFIG_EFI
	.long	pe_header - _start	// Offset to the PE header

pe_header:
	__EFI_PE_HEADER
#else
	.long	0			// reserved
#endif

_start_kernel_ofs:
    /* offset to _start_kernel from loading base of the whole image */
    .dword _start_kernel-PAGE_OFFSET

.align 3
_do_far_jmp:
    ldl T0, [:xpcrel36:_start_kernel_ofs]
    /* T1 will have actual base of image as loaded in memory */
    la T1, :xpcrel36: _start
    add T0, T0, T1
    /* T0 has absolute address of _start_kernel */
    jmpr T0

SYM_FUNC_END(_start)

__INIT
.align 4
SYM_FUNC_START(_start_kernel)
	/* Passing bootargs in R24/A0, R25/A1 */
	/* Mask all interrupts */
	di T0

#if defined(CONFIG_TACHYUM_INSPECT_UPTIME)
	mfsb T0, kinst
	la T1, :xpcrel36:tachyum_start_count
	stl [T1], T0
	mfsb T0, ktime
	la T1, :xpcrel36:tachyum_start_time
	stl [T1], T0
#endif

	EARLY_BOOT_CHECKPOINT('A', T3) // Loader works correctly

#if !defined(CONFIG_BUILTIN_DTB_NO)
	/* Do not use qemu prepared .dtb */
	li A1, 0
#elif (CONFIG_DTB_FIXED_ADDR != 0)
	li A1, `(CONFIG_DTB_FIXED_ADDR)
#endif

	/* Init what firmware should have probably initited at power up */
	li	T0, 0
	mts	kasid, T0
	mts	fcsr, T0
	/* End SPR init */

	/* Skip if already running at KERN_LVL */
	mfs T0, csr
	and T0, T0, TACHYUM_xCSR_CPL_MASK
#if defined(CONFIG_TACHYUM_CHECK_HYPV_BOOT)
	beq T0, TACHYUM_HYPV_LVL, 2f
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'N', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'O', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, ' ', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'H', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'Y', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'P', T1)
	EARLY_BOOT_PRINT_CHR(EARLY_BOOT_UART, 'V', T1)
	li T1, TACHYUM_KRESET_POWER_OFF
	mtsb kreset, T1
	.align 3
	1:
		jmp 1b
	.align 3
	2:
#endif
	beq T0, TACHYUM_KERN_LVL, .Lkernel_priv

#if defined(CONFIG_LOWER_TO_KERN_CPL)
	li T2, 0
	mts hsvr, T2 /* Exception delivery to native kernel */
	mts hgid, T2
	mts htimeofs, T2
	/* Switch from HYP_LVL to KERN_LVL on rfi */
	la T0, [:xpcrel36:.Lkernel_priv]
	mts hip, T0
	li T1, TACHYUM_xCSR_CPL_DEPS(TACHYUM_KERN_LVL)
	mts hcsr, T1
	rfi
#else
	/* Enable register redirection | exception delivery to native hypervisor */
	li T2, TACHYUM_xSVR_KHR_DEPS(1) | TACHYUM_xSVR_HPR_DEPS(1)
	mts hsvr, T2
	li T2, 0
	mts hgid, T2
	mts htimeofs, T2
#endif

.align 3
.Lkernel_priv:
	/* Disable all possible sources of interruption */
	li T0, 0
	mts ktimec, T0
	mts kperfc, T0
	mts kicmcr, T0
	// mts kierrc, T0 // not implemented yet
	// mts kitcr, T0 // not implemented yet
	mts kie0cr, T0 // temporary controls kuart0 interrupt
	mts kie1cr, T0 // temporary controls kuart1 interrupt
	mts kipicr, T0

	/* Set pending IRQ bitmap to default state */
	mts kirqp0, T0
	mts kirqp1, T0
	mts kirqp2, T0
	bis T0, T0, 63
	mts kirqp3, T0

	/* Set default IRQ threshold priority */
	li T0, TACHYUM_xIRQLM_IRQLM_DEPS(TACHYUM_IRQL_IDLE)
	mts kirqlm, T0

	/* Set memory attributes - according to indices in 'pgtable-bits.h' */
	/* Invalid memory - using as assertion to check that all PTEs are correctly created */
	li T0, TACHYUM_xMAR_A0_DEPS(TACHYUM_MARi_NORMAL_INV)
	li T1, TACHYUM_xMAR_A1_DEPS(TACHYUM_MARi_NORMAL_WBC_NT)
	li T2, `TACHYUM_xMAR_A2_DEPS(TACHYUM_MARi_NORMAL_WTC_NT)
	li T3, `TACHYUM_xMAR_A3_DEPS(TACHYUM_MARi_NORMAL_NCACHE)
	lu32i T4, (TACHYUM_xMAR_A4_DEPS(TACHYUM_MARi_DEV_NGATH_NREORDER_NEWACK) >> 32)
	or T0, T1, T0
	or T2, T3, T2
	or T0, T2, T0
	or T0, T4, T0
	mtsb kmar, T0

	mfs T1, csr
	and T1, T1, TACHYUM_xCSR_CPL_MASK
	/* Backup to X-registers on nested exception */
	bis T1, T1, TACHYUM_xCSR_XI_SHIFT
	mts kdcsr, T1
	/* Backup/Restore to/from X-registers on unhandled nested exception */
	bis T1, T1, TACHYUM_xCSR_XO_SHIFT
	mts kxdcsr, T1

#if TACHYUM_NOT_IMPLEMENTED
	/* Enable when adding RSP support for kernel */
	la T0, :xpcrel36: (init_thread_union + PAGE_SIZE)
	mtsb rsp, T0
#endif

#if TACHYUM_NOT_IMPLEMENTED
	/*
	 * Disable FPU to detect illegal usage of
	 * floating point in kernel space
	 */
	/*TODO: Update when FPU spec is complete*/
	mfsb T0, csr
	or T0, T0, `SR_FS
	mtsb csr, T0
#endif

	/* Get core number into S3 */
	GET_COREID(S3)

#if defined(CONFIG_SMP)
	/* Start core0 as main core */
	beq S3, 0, .Lprimary_start

	/* Boot remaining cores */
	jsr boot_auxiliary
.align	4
#endif

.Lprimary_start:
	/* Clear BSS for flat non-ELF images */
	la T1, :xpcrel36:__bss_start
	la T2, :xpcrel36:__bss_stop
	bge T1, T2, .Lclear_bss_done

	/* Clear BSS. Make loop into single 64B FG.
	 * Prodigy1 can issue 2 stores a cycle */
.align	6
1:
	stl [T1 +  0], 0
	stl [T1 +  8], 0
	stl [T1 + 16], 0
	stl [T1 + 24], 0
	stl [T1 + 32], 0
	stl [T1 + 40], 0
	stl [T1 + 48], 0
	stl [T1 + 56], 0
	add T1, 64
	blt T1, T2, 1b

.align 3
.Lclear_bss_done:

	EARLY_BOOT_CHECKPOINT('B', T3) // BSS clean is OK
	TACHYUM_EARLY_BOOT_ROOTFS_CHECKSUM(T0, T1, T2, T3, T4) // check rootfs

	/* Store primary CPU number */
	stl [:xpcrel36: boot_cpu_hwid], S3

	/* Prepare for 'setup_vm' call to initialize early page tables */
	mov A0, A1
	la sp, :xpcrel36: (init_thread_union + THREAD_SIZE)
	li T0, 0
	mtsb kgcr, T0
	jsr setup_vm
.align 4
	EARLY_BOOT_CHECKPOINT('C', T3) // Creating early page directory is OK

	jsr relocate
.align 4
	EARLY_BOOT_CHECKPOINT('E', T3) // Using early page directory is OK

	/* Set up full exception handler */
	la T0, :xpcrel36: tachyum_ivt
	SET_IVT_ADDR(T0)

	/* Enable ALL IVT entries rather than entry 0 */
	KGCR_SET(T0, TACHYUM_xGCR_IVT_MASK)

	/* Set ktp for exception handling */
	la T0, :xpcrel36: init_task
	mtsb ktp, T0
	mov tp, T0
	la sp, :xpcrel36: (init_thread_union + ASM_THREAD_SIZE)

#if defined(CONFIG_TACHYUM_REG_WIN)
	la T0, :xpcrel36: (init_thread_union + PAGE_SIZE)
	mtsb rsp, T0
#endif

	/* Set primary cpu number for 'init_task' */
	stl [tp + TASK_TI_CPU], S3

	EARLY_BOOT_CHECKPOINT('F', T3) // Checkpoint before parsing dtb

#ifdef CONFIG_KASAN
	jsr kasan_early_init
.align 4
#endif

	/* Start the kernel */
	jsr parse_dtb
.align 4
	EARLY_BOOT_CHECKPOINT('G', T3) // Parsing DTB is OK, starting kernel now
	EARLY_BOOT_CHECKPOINT_NL(T3)

	jmp start_kernel
SYM_FUNC_END(_start_kernel)


/* Relocate return address */
SYM_FUNC_START(relocate)
	/* Get relocation ofs to T0 */
	RELOCATION_OFS(T0, T1)

	/* Relocate by T0 */
	RELOCATE_ADDR(ra, T0)

	/* Relocate temporary ivt_table by T0 */
	la T1, :xpcrel36: trampoline_tmp_ivt
	RELOCATE_ADDR(T1, T0)
	SET_IVT_ADDR(T1)

	la T3, :xpcrel36: early_pg_dir
	SETUP_KMMU(T3, T1)

	SETUP_KGCR(T0, xGCR_MMU_SETTINGS)

	/* assist the HW. make sure no relevant instruction in the fetch group
	 * with MTS. Additionally create one more fetch group with just NOPs */
	ifb
.align 4
	nop
	nop
	nop
	nop

	/* In case MMU was already enabled by firmware we would execute instruction below.
       Otherwise we would get page fault which will get us to the same place. */
	jmp trampoline_tmp_ivt
SYM_FUNC_END(relocate)

#if defined(CONFIG_SMP)
.section .text, "ax"
#endif
.align PAGE_SHIFT
SYM_FUNC_START_LOCAL(trampoline_tmp_ivt)
	EARLY_BOOT_CHECKPOINT('D', T3) // Got exception from MMU
	/* passed critical section */
	mfs T0, csr
	bic T0, T0, TACHYUM_xCSR_XI_SHIFT
	mtsb csr, T0
	/* Set trap vector to spin forever to help debug */
	la T0, :xpcrel36: park_on_tmp_ivt
	SET_IVT_ADDR(T0)
	ret
SYM_FUNC_END(trampoline_tmp_ivt)

.section .text, "ax"
.align PAGE_SHIFT
SYM_FUNC_START(park_on_tmp_ivt)
	// This is on-purpose-infinite loop for cores that:
	//  - misbehave during the boot (interruption that should not happen)
	//  - coreid exceeds CONFIG_NR_CPUS
#if defined(CONFIG_SMP)
	wfi
	jmp park_on_tmp_ivt
#else
EARLY_BOOT_CHECKPOINT('Z', T3) // Unexpected exception
EARLY_BOOT_CHECKPOINT_NL(T1)
EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kifa, T1, T2)
EARLY_BOOT_CHECKPOINT_NL(T1)
EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kip, T1, T2)
EARLY_BOOT_CHECKPOINT_NL(T1)
EARLY_BOOT_PRINT_SPR(EARLY_BOOT_UART, kisr, T1, T2)
.align 3
1:
	wfi
	jmp 1b
#endif
SYM_FUNC_END(park_on_tmp_ivt)

#if defined(CONFIG_SMP)

SYM_FUNC_START(boot_auxiliary)

	/* Get core number, check against max supported cores */
	GET_COREID(T3)
	bge T3, CONFIG_NR_CPUS, park_on_tmp_ivt

	/* Set trap vector to spin forever to help debug */
	la T0, :xpcrel36: park_on_tmp_ivt
	SET_IVT_ADDR(T0)

	/* Enable IPI interrupt WFI */
	lu32i T0, TACHYUM_xIPICR_EN0_MASK >> 32
	mtsb kipicr, T0

	/* T3 is core index, get into proper index of ulong array */
	shl T3, T3, LGREG

.align 3
.Lrepeat_wfi:
	/* At this point all non-IPI-interrupts are disabled */
	/* Waiting for primary core to send ipi msg */
	wfi
.align 3
.Lafter_wfi:
	la T1, :xpcrel36: __cpu_up_stack_pointer
	la T2, :xpcrel36: __cpu_up_task_pointer

	/* Sanity check of sp/swapper addresses */
	ldl sp, [T3 + T1]
	ldl T4, [T3 + T2]
	beq sp, 0, .Lrepeat_wfi
	beq T4, 0, .Lrepeat_wfi
	mtsb ktp, T4
	mov tp, T4
	fence

	/* Calculate relocation offset into T0 */
	RELOCATION_OFS(T0, T1)

	/* Relocate return address by T0 */
	la ra, :xpcrel36: smp_callin
	RELOCATE_ADDR(ra, T0)

	/* Relocate temporary ivt_table by T0 */
	la T1, :xpcrel36: trampoline_tmp_ivt
	RELOCATE_ADDR(T1, T0)

	/* Set ivt_table */
	SET_IVT_ADDR(T1)

	/* Prepare for MMU field */
	la T3, :xpcrel36: swapper_pg_dir
	SETUP_KMMU(T3, T1)

	/* Single IVT with enabled MMU */
	SETUP_KGCR(T0, xGCR_MMU_SETTINGS)
	ifb

	/* In case PA == VA, exception otherwise */
	jmp trampoline_tmp_ivt
SYM_FUNC_END(boot_auxiliary)


/* Caller pass 'va_pa_offset' in A0 */
SYM_FUNC_START(halt_auxiliary)
halt_auxiliary:

	/* Relocate IVT handler from 'va' to 'pa' */
	la T0, :xpcrel36: trampoline_tmp_ivt
	RELOCATE_ADDR(T0, A0)
	SET_IVT_ADDR(T0)

	/* Jump back to NON-MMU */
	la ra, :xpcrel36:boot_auxiliary
	RELOCATE_ADDR(ra, A0)

	/* Single IVT and disable MMU */
	KGCR_CLR(T0, (TACHYUM_xGCR_IVT_MASK | TACHYUM_xGCR_ME_MASK))

	/* In case PA == VA, exception otherwise */
	jmp trampoline_tmp_ivt
SYM_FUNC_END(halt_auxiliary)

#endif
