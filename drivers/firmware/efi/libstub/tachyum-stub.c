// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Western Digital Corporation or its affiliates.
 */

#include <linux/efi.h>
#include <linux/libfdt.h>

#include <asm/efi.h>
#include <asm/sections.h>

#include "efistub.h"

/*
 * Tachyum requires the kernel image to placed 2 MB aligned base.
 */
#define MIN_KIMG_ALIGN		SZ_2M


typedef void __noreturn (*jump_kernel_func)(unsigned int, unsigned long);

static u32 cpu_hwid;

efi_status_t check_platform_features(void)
{
	cpu_hwid = 0; /* We can only boot CPU 0 */
	/*
	 * The QEMU demo path skips efi_exit_boot_services() (see fdt.c), so the
	 * EFI memory map is never retrieved and priv.runtime_map/count stay
	 * uninitialized. Force novamap so SetVirtualAddressMap() is not invoked
	 * with garbage; the incoming kernel runs without a runtime VA map.
	 */
	efi_novamap = true;
	return EFI_SUCCESS;
}

void __noreturn efi_enter_kernel(unsigned long entrypoint, unsigned long fdt,
				 unsigned long fdt_size)
{
	unsigned long stext_offset = _start_kernel - _start;
	unsigned long kernel_entry = entrypoint + stext_offset;
	jump_kernel_func jump_kernel = (jump_kernel_func)kernel_entry;

	// TODO: temporary solution, should be removed
	*((unsigned long *) TACHYUM_QEMU_BOOT_ADDR) = kernel_entry;

	/*
	 * Jump to real kernel here with following constraints.
	 * 1. MMU should be disabled.
	 * 2. a0 should contain cpu_hwid
	 * 3. a1 should DT address
	 */
	jump_kernel(cpu_hwid, fdt);
}

efi_status_t handle_kernel_image(unsigned long *image_addr,
				 unsigned long *image_size,
				 unsigned long *reserve_addr,
				 unsigned long *reserve_size,
				 efi_loaded_image_t *image,
				 efi_handle_t image_handle)
{
	unsigned long kernel_size = 0;
	unsigned long preferred_addr;
	efi_status_t status;

#if 0
	// generic image (init in text section)
	kernel_size = _edata - _start;
	*image_addr = (unsigned long)_start;
	*image_size = kernel_size + (_end - _edata);
#else
	// tachyum specific image (init after data section)
	kernel_size = __init_end - _start;
	*image_addr = (unsigned long)_start;
	*image_size = kernel_size;
#endif

	preferred_addr = MIN_KIMG_ALIGN;
	status = efi_relocate_kernel(image_addr, kernel_size, *image_size,
				     preferred_addr, MIN_KIMG_ALIGN, 0x0);

	if (status != EFI_SUCCESS) {
		efi_err("Failed to relocate kernel\n");
		*image_size = 0;
	}
	return status;
}
