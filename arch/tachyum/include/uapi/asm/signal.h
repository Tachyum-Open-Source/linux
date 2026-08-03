// SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note
/*
 * Copyright (C) 2020 Tachyum, Inc.
 */

#ifndef _UAPI_ASM_TACHYUM_SIGNAL_H
#define _UAPI_ASM_TACHYUM_SIGNAL_H

/* Same value need to be used by libc */
#define SA_RESTORER  0x04000000
#define __ARCH_HAS_SA_RESTORER

#define MINSIGSTKSZ     8192
#define SIGSTKSZ        16384

#include <asm-generic/signal.h>

#endif /* _UAPI_ASM_TACHYUM_SIGNAL_H */
