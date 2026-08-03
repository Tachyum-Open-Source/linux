/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef	__ASM_PATCHING_H
#define	__ASM_PATCHING_H

#include <linux/types.h>

int tachyum_insn_write_nosync(void *addr, const char *insn, size_t len);
int tachyum_insn_write(void *addr, const char *insn, size_t len);
int tachyum_insn_read(void *addr, char *insn, size_t len);


// TODO: redundant
int patch_text_nosync(void *addr, const void *insns, size_t len);
int patch_text(void *addr, const void *insns, size_t len);
int patch_text_set_nosync(void *addr, u8 c, size_t len);

#endif	/* __ASM_PATCHING_H */
