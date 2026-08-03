/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum, Inc.
 */

#include <linux/syscalls.h>
#include <asm/unistd.h>
#include <asm/mman.h>

static long tachyum_sys_mmap(unsigned long addr, unsigned long len,
			   unsigned long prot, unsigned long flags,
			   unsigned long fd, off_t offset,
			   unsigned long page_shift_offset)
{
	if (unlikely(offset & (~PAGE_MASK >> page_shift_offset)))
		return -EINVAL;
	return ksys_mmap_pgoff(addr, len, prot, flags, fd,
			       offset >> (PAGE_SHIFT - page_shift_offset));
}

SYSCALL_DEFINE6(mmap, unsigned long, addr, unsigned long, len,
	unsigned long, prot, unsigned long, flags,
	unsigned long, fd, off_t, offset)
{
	return tachyum_sys_mmap(addr, len, prot, flags, fd, offset, 0);
}
