/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2021 Tachyum, Inc.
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

#ifndef _ASM_TACHYUM_THREAD_INFO_H
#define _ASM_TACHYUM_THREAD_INFO_H

#include <asm/page.h>
#include <linux/const.h>

/* thread information allocation */
// Value 3 means 32KB kernel stack (2^3 pages)
// For register window, we will probably need ifdef this value
#if CONFIG_TACHYUM_BASE_PAGE == 4
#define THREAD_SIZE_ORDER (3)
#elif CONFIG_TACHYUM_BASE_PAGE == 64
#define THREAD_SIZE_ORDER (0)
#endif
#define THREAD_SIZE       (PAGE_SIZE << THREAD_SIZE_ORDER)


#ifndef __ASSEMBLY__

#include <asm/processor.h>
#include <asm/csr.h>

/*
 * low level task data that entry.S needs immediate access to
 * - this struct should fit entirely inside of one cache line
 * - if the members of this struct changes, the assembly constants
 *   in asm-offsets.c must be updated accordingly
 * - thread_info is included in task_struct at an offset of 0.  This means that
 *   tp points to both thread_info and task_struct.
 */
struct thread_info {
    unsigned long   flags;          /* low level flags */
    /*
     * These stack pointers are overwritten on every system call or
     * exception.  SP is also saved to the stack it can be recovered when
     * overwritten.
     */
    long    kernel_sp;    /* Kernel stack pointer */
    long    user_sp;      /* User stack pointer */
    int     cpu;
    int     preempt_count;  /* 0=>preemptible, <0=>BUG */
};

/*
 * macros/functions for gaining access to the thread information structure
 *
 * preempt_count needs to be 1 initially, until the scheduler is functional.
 */
#define INIT_THREAD_INFO(tsk)             \
{                                         \
    .flags          = 0,                  \
    .preempt_count  = INIT_PREEMPT_COUNT, \
}

#endif /* !__ASSEMBLY__ */

/*
 * thread information flags
 * - these are process state flags that various assembly files may need to
 *   access
 * - pending work-to-be-done flags are in lowest half-word
 * - other flags in upper half-word(s)
 */
#define TIF_SIGPENDING          0  /* signal pending */
#define TIF_NEED_RESCHED        1  /* rescheduling necessary */
#define TIF_SYSCALL_TRACE       2  /* syscall trace active */
#define TIF_SYSCALL_AUDIT       3  /* syscall auditing */
#define TIF_SINGLESTEP          4  /* restore singlestep on user mode return */
#define TIF_NOTIFY_RESUME       5  /* callback before returning to user */
#define TIF_RESTORE_SIGMASK     6  /* restore signal mask in do_signal() */
#define TIF_MEMDIE              7  /* is terminating due to OOM killer */
#define TIF_SYSCALL_TRACEPOINT  8  /* syscall tracepoint instrumentation */
#define TIF_NOTIFY_SIGNAL       9  /* signal notifications exist */
#define TIF_SECCOMP             10 /* syscall secure computing */
#define TIF_UPROBE              11 /* uprobe breakpoint or singlestep */
#define TIF_PARTIAL_VECT        20 /* partialy saved vectors */

#define _TIF_SIGPENDING         (1 << TIF_SIGPENDING)
#define _TIF_NEED_RESCHED       (1 << TIF_NEED_RESCHED)
#define _TIF_SYSCALL_TRACE      (1 << TIF_SYSCALL_TRACE)
#define _TIF_SYSCALL_AUDIT      (1 << TIF_SYSCALL_AUDIT)
#define _TIF_SINGLESTEP         (1 << TIF_SINGLESTEP)
#define _TIF_NOTIFY_RESUME      (1 << TIF_NOTIFY_RESUME)
#define _TIF_SYSCALL_TRACEPOINT (1 << TIF_SYSCALL_TRACEPOINT)
#define _TIF_NOTIFY_SIGNAL      (1 << TIF_NOTIFY_SIGNAL)
#define _TIF_SECCOMP            (1 << TIF_SECCOMP)
#define _TIF_UPROBE             (1 << TIF_UPROBE)
#define _TIF_PARTIAL_VECT       (1UL << TIF_PARTIAL_VECT)

#define _TIF_WORK_MASK  \
	(_TIF_NOTIFY_RESUME | _TIF_SIGPENDING | _TIF_NEED_RESCHED | \
	 _TIF_NOTIFY_SIGNAL | _TIF_UPROBE)

#define _TIF_SYSCALL_WORK \
	(_TIF_SYSCALL_TRACE | _TIF_SYSCALL_AUDIT | _TIF_SYSCALL_TRACEPOINT | \
	 _TIF_SECCOMP)

#define thread_saved_ra(tsk)	((unsigned long)(tsk->thread.ra))
#define thread_saved_sp(tsk)	((unsigned long)(tsk->thread.sp))
#define thread_saved_fp(tsk)	((unsigned long)(tsk->thread.sreg[TACHYUM_SREG_FP]))

#endif /* _ASM_TACHYUM_THREAD_INFO_H */
