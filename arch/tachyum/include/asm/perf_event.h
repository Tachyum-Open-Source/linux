/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 Tachyum, Inc.
 *
 */

#ifndef _ASM_TACHYUM_PERF_EVENT_H
#define _ASM_TACHYUM_PERF_EVENT_H

#include <linux/perf_event.h>
#include <linux/ptrace.h>
#include <linux/interrupt.h>

#ifdef CONFIG_TACHYUM_BASE_PMU

#define TACHYUM_FIXED_COUNTERS	3
#define TACHYUM_CONFIGURABLE_COUNTERS	4
#define TACHYUM_COUNTER_MAX_PERIOD	(TACHYUM_xPMED_COUNT_MASK >> TACHYUM_xPMED_COUNT_SHIFT)
#define TACHYUM_EXEC_FILTER_ALL     0b1111
#define TACHYUM_EXEC_FILTER_USER    (BIT(3))
#define TACHYUM_EXEC_FILTER_KERNEL  (BIT(2))
#define TACHYUM_EVENT_ID_MS(v)	((v)>>8)
#define TACHYUM_EVENT_ID_ES(v)	((v)&0xff)
#define TACHYUM_EVENT_ID_MAKE(ms, es)	(((ms)<<8)|(es))
#define TACHYUM_MAX_BR_ENTRIES 8

/* TODO: temporary workaround, getting error: field 'br_stack' has incomplete type */
struct _perf_branch_stack {
	__u64						nr;
	__u64						hw_idx;
	struct perf_branch_entry	entries[];
};

struct cpu_hw_events {
	/* currently enabled events */
	struct perf_event *events[TACHYUM_FIXED_COUNTERS + TACHYUM_CONFIGURABLE_COUNTERS];
	/* vendor-defined PMU data */
	uint64_t kpmgc;
	/* stack */
	struct _perf_branch_stack br_stack;
	struct perf_branch_entry br_entries[TACHYUM_MAX_BR_ENTRIES];
};

struct tachyum_pmu {
	struct pmu	*pmu;

	/* method used to map hw/cache events */
	int		(*map_raw_event)(u64 config);
};
#endif

#ifdef CONFIG_PERF_EVENTS
#undef perf_arch_bpf_user_pt_regs
#define perf_arch_bpf_user_pt_regs(regs) ((bpf_user_pt_regs_t *)regs)

#define perf_arch_fetch_caller_regs(regs, __ip) {				\
	(regs)->pc = (__ip);							\
	(regs)->regs[TACHYUM_FP] = (unsigned long) __builtin_frame_address(0);	\
	(regs)->regs[TACHYUM_SP] = current_stack_pointer;				\
	(regs)->kcsr = TACHYUM_xCSR_CPL_DEPS(TACHYUM_KERN_LVL);			\
}
#endif

extern int forward_event_to_ipu(struct perf_event *event);
struct cpu_hw_events* tachyum_this_cpu_hw_events(void);

#endif /* _ASM_TACHYUM_PERF_EVENT_H */
