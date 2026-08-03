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

#ifndef _ASM_TACHYUM_FSTATE_H
#define _ASM_TACHYUM_FSTATE_H

#include <asm/processor.h>
#include <asm/ptrace.h>
#include <asm/csr.h>
#include <linux/slab.h>
#include <asm/thread_info.h>

extern void __fstate_save(struct task_struct *save_to);
extern void __fstate_restore(struct task_struct *restore_from);

extern void __fstate_restore_partial(struct task_struct *restore_from);
extern void __fstate_save_partial(struct task_struct *save_to);
extern void __fstate_save_complement(struct task_struct *save_to);

#define TASK_HAS_FSTATE(task)	(((task)->thread.fstate != NULL) && \
				 ((task)->thread.predicate != NULL))

static inline void fstate_clean(struct pt_regs *regs)
{
	regs->kcsr &= ~TACHYUM_xCSR_VW_MASK;
}

static inline void fstate_save(struct task_struct *task,
			       struct pt_regs *regs)
{
	// TODO v0, v1, p1 are saved always
	// TODO what about fcsr?
//	if (regs->kcsr & TACHYUM_xCSR_VW_MASK) {
	BUG_ON(!TASK_HAS_FSTATE(task));
	__fstate_save(task);
//	fstate_clean(regs);
//	}
}

static inline void fstate_restore(struct task_struct *task,
				  struct pt_regs *regs)
{
	// TODO v0, v1, p1 are restored always
	// TODO once there is save of v2-v31 regs, restore action
	// has to be done everytime until end of task life
	BUG_ON(!TASK_HAS_FSTATE(task));
	__fstate_restore(task);
}


static inline void fstate_restore_partial(struct task_struct *task,
				  struct pt_regs *regs)
{
	// TODO v0, v1, p1 are restored always
	// TODO once there is save of v2-v31 regs, restore action
	// has to be done everytime until end of task life
	BUG_ON(!TASK_HAS_FSTATE(task));
	__fstate_restore_partial(task);
}

static inline void fstate_save_partial(struct task_struct *task,
			       struct pt_regs *regs)
{
	// TODO v0, v1, p1 are saved always
	// TODO what about fcsr?
//	if (regs->kcsr & TACHYUM_xCSR_VW_MASK) {
	BUG_ON(!TASK_HAS_FSTATE(task));
	__fstate_save_partial(task);
//	fstate_clean(regs);
//	}
}

static inline void fstate_save_complement(struct task_struct *task,
			       struct pt_regs *regs)
{
	// TODO v0, v1, p1 are saved always
	// TODO what about fcsr?
//	if (regs->kcsr & TACHYUM_xCSR_VW_MASK) {
	BUG_ON(!TASK_HAS_FSTATE(task));
	__fstate_save_complement(task);
//	fstate_clean(regs);
//	}
}

static inline void __switch_to_aux(struct task_struct *prev,
				   struct task_struct *next)
{
	if (TASK_HAS_FSTATE(prev)) {
#ifdef CONFIG_KERNEL_MODE_VPU_VER1
		if (prev->thread_info.flags & _TIF_PARTIAL_VECT) {
			fstate_save_complement(prev, task_pt_regs(prev));
			/* Atomic: remote CPUs set other TIF bits on this word. */
			clear_tsk_thread_flag(prev, TIF_PARTIAL_VECT);
		}
		else
			fstate_save(prev, task_pt_regs(prev));
#else
		fstate_save(prev, task_pt_regs(prev));
#endif
	}

	if (TASK_HAS_FSTATE(next))
		fstate_restore(next, task_pt_regs(next));
}

static inline void fstate_alloc_ctx(struct task_struct *task)
{
	BUG_ON(task->thread.fstate != NULL);
	task->thread.fstate = kzalloc(sizeof(*task->thread.fstate), GFP_KERNEL);
	BUG_ON(task->thread.fstate == NULL);
	BUG_ON(task->thread.predicate != NULL);
	task->thread.predicate = kzalloc(sizeof(*task->thread.predicate), GFP_KERNEL);
	BUG_ON(task->thread.predicate == NULL);
}

static inline void fstate_null_ctx(struct task_struct *task)
{
	task->thread.fstate = NULL;
	task->thread.predicate = NULL;
}

static inline void fstate_copy_ctx(struct task_struct *dst, struct task_struct *src)
{
	BUG_ON(!TASK_HAS_FSTATE(src));
	BUG_ON(!TASK_HAS_FSTATE(dst));
	*dst->thread.fstate = *src->thread.fstate;
	*dst->thread.predicate = *src->thread.predicate;
}

static inline void fstate_free_ctx(struct task_struct *task)
{
	BUG_ON(!TASK_HAS_FSTATE(task));
	kfree(task->thread.fstate);
	kfree(task->thread.predicate);
	fstate_null_ctx(task);
}

#ifdef CONFIG_KERNEL_MODE_VPU_VER1
extern void enable_kernel_vectors(void);
extern void disable_kernel_vectors(void);
#else
static inline void enable_kernel_vectors(void) {}
static inline void disable_kernel_vectors(void) {}
#endif

#endif /* _ASM_TACHYUM_FSTATE_H */
