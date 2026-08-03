/* SPDX-License-Identifier: GPL-2.0 */

#ifndef _ASM_TACHYUM_MMIOWB_H
#define _ASM_TACHYUM_MMIOWB_H

#define mmiowb()	__asm__ __volatile__ ("fence" : : : "memory");

#include <asm-generic/mmiowb.h>

#endif	/* ASM_TACHYUM_MMIOWB_H */
