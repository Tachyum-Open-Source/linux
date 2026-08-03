/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum,Inc
 */

#ifndef _ASM_TACHYUM_PROCESSOR_H
#define _ASM_TACHYUM_PROCESSOR_H

#include <linux/const.h>

#include <vdso/processor.h>

#include <asm/hw_breakpoint.h>
#include <asm/ptrace.h>

/* register indexes in sreg */
#define TACHYUM_SREG_FP  0
#define TACHYUM_SREG_S0  1
#define TACHYUM_SREG_S1  2
#define TACHYUM_SREG_S2  3
#define TACHYUM_SREG_S3  4
#define TACHYUM_SREG_S4  5
#define TACHYUM_SREG_S5  6
#define TACHYUM_SREG_S6  7
#define TACHYUM_SREG_S7  8
#define TACHYUM_SREG_S8  9
#define TACHYUM_SREG_S9  10
#define TACHYUM_SREG_S10 11
#define TACHYUM_SREG_S11 12
#define TACHYUM_SREG_S12 13
#define TACHYUM_SREG_S13 14
#define TACHYUM_SREG_S14 15

/*
 * This decides where the kernel will search for a free chunk of vm
 * space during mmap's.
 */
#define TASK_UNMAPPED_BASE	PAGE_ALIGN(TASK_SIZE >> 1)

#define STACK_TOP		TASK_SIZE
#define STACK_TOP_MAX		STACK_TOP
#define STACK_ALIGN		16

#ifndef __ASSEMBLY__

struct task_struct;
struct pt_regs;

/* CPU-specific state of a task */
struct thread_struct {
	/* Userspace regs */
	unsigned long sp;	/* Kernel mode stack */
	/* Callee-saved registers */
	unsigned long ra;
	unsigned long rsp;	/* register window stack */
	unsigned long sreg[16];	/* sreg[0]: frame pointer */
	unsigned long stack_top;
	unsigned long max_stack_size;
	/* we would access vrf in thread struct with VLDA so we need 128B alignment */
	struct user_fpsimd_state *fstate __attribute__ ((aligned(128)));
	struct tachyum_predicate_regs *predicate; /* has to be after fstate due to offsets */
	struct tachyum_hwdebug_regs hwdebug;

	/* Hardware breakpoints pinned to this task. */
	struct perf_event *hbp_break[TACHYUM_MAX_HW_BP];
	struct perf_event *hbp_watch[TACHYUM_MAX_HW_WP];
};

#define INIT_THREAD {					\
	.sp = sizeof(init_stack) + (long)&init_stack,	\
}

#define task_pt_regs(tsk)						\
	((struct pt_regs *)(task_stack_page(tsk) + THREAD_SIZE \
			    - ALIGN(sizeof(struct pt_regs), STACK_ALIGN)))

#define KSTK_EIP(tsk)		(task_pt_regs(tsk)->pc)
#define KSTK_ESP(tsk)		(task_pt_regs(tsk)->regs[TACHYUM_SP])

/* Do necessary setup to start up a newly executed thread. */
extern void start_thread(struct pt_regs *regs,
			unsigned long pc, unsigned long sp);

unsigned long __get_wchan(struct task_struct *p);

static inline void wait_for_interrupt(void)
{
	__asm__ __volatile__ ("wfi");
}

struct device_node;
int tachyum_of_processor_cpuid(struct device_node *node);
int tachyum_find_cpu_id_by_phandle(struct device_node *node);
int tachyum_cpuid_from_hwid(unsigned long hwid);

extern void tachyum_fill_hwcap(void);

#endif /* __ASSEMBLY__ */

#endif /* _ASM_TACHYUM_PROCESSOR_H */
