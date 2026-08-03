/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023-2024 Tachyum
 */
#ifndef __ASM_HW_BREAKPOINT_H
#define __ASM_HW_BREAKPOINT_H


#ifdef __KERNEL__

/* Breakpoint */
#define TACHYUM_BREAKPOINT_EXECUTE	(0 << 0)

/* Watchpoints */
#define TACHYUM_BREAKPOINT_LOAD		(1 << 0)
#define TACHYUM_BREAKPOINT_STORE	(1 << 1)

struct arch_hw_breakpoint_ctrl {
	u32 __reserved		: 21,
	len					: 8,
	type				: 2,
	enabled				: 1;
};

struct arch_hw_breakpoint {
	u64 address;
	u64 mask;
	struct arch_hw_breakpoint_ctrl ctrl;
};

/* Lengths */
#define TACHYUM_BREAKPOINT_LEN_1    0b00
#define TACHYUM_BREAKPOINT_LEN_2    0b01
#define TACHYUM_BREAKPOINT_LEN_4    0b10
#define TACHYUM_BREAKPOINT_LEN_8    0b11

/*
 * Limits.
 * Changing these will require modifications to the register accessors.
 */
#define TACHYUM_MAX_HW_BP		4
#define TACHYUM_MAX_HW_WP		4


static inline void decode_ctrl_reg(u32 reg, struct arch_hw_breakpoint_ctrl *ctrl)
{
	ctrl->enabled = reg & 0x1;
	reg >>= 1;
	ctrl->type = reg & 0x3;
	reg >>= 2;
	ctrl->len = reg & 0xff;
}


struct task_struct;
struct notifier_block;
struct perf_event;
struct perf_event_attr;
struct pt_regs;

extern int arch_bp_generic_fields(struct arch_hw_breakpoint_ctrl ctrl,
				  int *gen_len, int *gen_type, int *offset);
extern int arch_check_bp_in_kernelspace(struct arch_hw_breakpoint *hw);
extern int hw_breakpoint_arch_parse(struct perf_event *bp,
				    const struct perf_event_attr *attr,
				    struct arch_hw_breakpoint *hw);
extern int hw_breakpoint_exceptions_notify(struct notifier_block *unused,
					   unsigned long val, void *data);

extern int arch_install_hw_breakpoint(struct perf_event *bp);
extern void arch_uninstall_hw_breakpoint(struct perf_event *bp);
extern int hw_breakpoint_slots(int type);
extern void hw_breakpoint_pmu_read(struct perf_event *bp);

int breakpoint_handler(struct pt_regs *regs);
int watchpoint_handler(struct pt_regs *regs, u64 status);

#ifdef CONFIG_HAVE_HW_BREAKPOINT
extern void ptrace_hw_copy_thread(struct task_struct *task);
extern void hw_breakpoint_thread_switch(struct task_struct *next);
extern void hw_breakpoint_restore(struct task_struct *next);
#else
static inline void ptrace_hw_copy_thread(struct task_struct *task)
{
}
static inline void hw_breakpoint_thread_switch(struct task_struct *next)
{
}
static inline void hw_breakpoint_restore(struct task_struct *next)
{
}
#endif


#endif	/* __KERNEL__ */
#endif	/* __ASM_BREAKPOINT_H */
