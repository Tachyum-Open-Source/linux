/* SPDX-License-Identifier: GPL-2.0 */

#ifndef _ASM_TACHYUM_IMAGE_H
#define _ASM_TACHYUM_IMAGE_H

#define TACHYUM_IMAGE_MAGIC	 0x48434154 /* 'TACH' in reverse order (little endian) */

/* Optional flags */
#define __HEAD_FLAGS		0

#ifndef __ASSEMBLY__
/**
 * struct tachyum_image_header - tachyum kernel image header
 * See Documentation/tachyum/boot.rst for details
 *
 * @code0:		Executable code or "MZ" for EFI
 * @code1:		Executable code
 * @text_offset:	Image load offset (little endian)
 * @image_size:		Effective Image size (little endian)
 * @flags:		kernel flags (little endian)
 * @res2:		reserved
 * @res3:		reserved
 * @res4:		reserved
 * @magic:		Magic number (little endian)
 * @res5:		reserved, or alternatively used for PE COFF offset (pe_header)
 *
 * The intention is for this header format to be shared between multiple
 * architectures to avoid a proliferation of image header formats.
 */

struct tachyum_image_header {
	u32 code0;
	u32 code1;
	u64 text_offset;
	u64 image_size;
	u64 flags;
	u64 res2;
	u64 res3;
	u64 res4;
	u32 magic;
	u32 res5;
};
#endif /* __ASSEMBLY__ */
#endif /* _ASM_TACHYUM_IMAGE_H */
