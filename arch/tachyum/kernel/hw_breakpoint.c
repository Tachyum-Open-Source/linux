// SPDX-License-Identifier: GPL-2.0-only
/*
 * HW_breakpoint: a unified kernel/user-space hardware breakpoint facility,
 * using the CPU's debug registers.
 *
 * Copyright (C) 2024 Tachyum
 */

#define pr_fmt(fmt) "hw-breakpoint: " fmt

#include <linux/cpu_pm.h>
#include <linux/errno.h>
#include <linux/hw_breakpoint.h>
#include <linux/kprobes.h>
#include <linux/perf_event.h>
#include <linux/ptrace.h>
#include <linux/smp.h>
#include <linux/uaccess.h>

#include <asm/current.h>
#include <asm/hw_breakpoint.h>

/* Breakpoint currently in use for each BRP. */
static DEFINE_PER_CPU(struct perf_event *, bp_on_reg[TACHYUM_MAX_HW_BP]);

/* Watchpoint currently in use for each WRP. */
static DEFINE_PER_CPU(struct perf_event *, wp_on_reg[TACHYUM_MAX_HW_WP]);

int hw_breakpoint_slots(int type)
{
	/*
	 * We can be called early, so don't rely on
	 * our static variables being initialised.
	 */
	switch (type) {
	case TYPE_INST:
		return TACHYUM_MAX_HW_BP;
	case TYPE_DATA:
		return TACHYUM_MAX_HW_WP;
	default:
		pr_warn("unknown slot type: %d\n", type);
		return 0;
	}
}


/* Write only the breakpoint address special register, without touching the
 * in-memory shadow copy. Used both by write_kbpt() and by the lazy restore
 * path in hw_breakpoint_restore().
 */
static void write_kbpt_csr(int n, u64 val)
{
	switch (n) {
	case 0: csr_write(kbpt0, val); break;
	case 1: csr_write(kbpt1, val); break;
	case 2: csr_write(kbpt2, val); break;
	case 3: csr_write(kbpt3, val); break;
	default:
		pr_warn("attempt to write to unknown breakpoint register %d\n", n);
	}
}
NOKPROBE_SYMBOL(write_kbpt_csr);

static void write_kbpt(struct task_struct *target, int n, u64 val)
{
	// hw breakpoint address is aligned at 4 bytes as instructions
	val = val & ~0x3UL;
	write_kbpt_csr(n, val);
	if (n >= 0 && n < TACHYUM_MAX_HW_BP)
		target->thread.hwdebug.dbg_regs[n] = val;
}
NOKPROBE_SYMBOL(write_kbpt);

static void write_kbpctr(struct task_struct *target, u64 val)
{
	csr_write(kbpctr, val);
	target->thread.hwdebug.dbg_regs[4] = val;
}
NOKPROBE_SYMBOL(write_kbpctr);

/* Write only the watchpoint address special register, without touching the
 * in-memory shadow copy. Used both by write_kwpt() and by the lazy restore
 * path in hw_breakpoint_restore().
 */
static void write_kwpt_csr(int n, u64 val)
{
	switch (n) {
	case 0: csr_write(kwpt0, val); break;
	case 1: csr_write(kwpt1, val); break;
	case 2: csr_write(kwpt2, val); break;
	case 3: csr_write(kwpt3, val); break;
	default:
		pr_warn("attempt to write to unknown watchpoint register %d\n", n);
	}
}
NOKPROBE_SYMBOL(write_kwpt_csr);

static void write_kwpt(struct task_struct *target, int n, u64 val)
{
	write_kwpt_csr(n, val);
	if (n >= 0 && n < TACHYUM_MAX_HW_WP)
		target->thread.hwdebug.dbg_regs[5 + n] = val;
}
NOKPROBE_SYMBOL(write_kwpt);

static void write_kwpctr(struct task_struct *target, u64 val)
{
	csr_write(kwpctr, val);
	target->thread.hwdebug.dbg_regs[9] = val;
}
NOKPROBE_SYMBOL(write_kwpctr);

enum hw_breakpoint_ops {
	HW_BREAKPOINT_INSTALL,
	HW_BREAKPOINT_UNINSTALL,
};

/* Constants to enable/disable hw breakpoints in control reg.
   On the index 0, there is the value to enable/disable HW breakpoint 0.
 */
static const uint64_t ENABLE_BP_VALUES[TACHYUM_MAX_HW_BP] = { 1ULL << 7, 1ULL << 15, 1ULL << 23 , 1ULL << 31 };
static const uint64_t DISABLE_BP_VALUES[TACHYUM_MAX_HW_BP] = { ~(1ULL << 7), ~(1ULL << 15), ~(1ULL << 23) , ~(1ULL << 31) };

static inline u64 encode_bpctr_reg(u64 val, unsigned id, bool enable)
{
	if (enable) {
		val |= ENABLE_BP_VALUES[id];
	}
	else {
		val &= DISABLE_BP_VALUES[id];
	}
	return val;
}

/* Constants for setting watchpoint control reg */
static const uint LENGTH_BITS_OFFSET[TACHYUM_MAX_HW_WP] = { 0, 8, 16, 24 };
static const uint64_t LENGTH_BITS_CLEAR_MASK[TACHYUM_MAX_HW_WP] = { ~0x7ULL, ~(0x7ULL << 8), ~(0x7ULL << 16), ~(0x7ULL << 24) };
static const uint64_t WATCH_READ_BIT[TACHYUM_MAX_HW_WP]  =  { 1ULL << 6, 1ULL << 14, 1ULL << 22, 1ULL << 30 };
static const uint64_t WATCH_WRITE_BIT[TACHYUM_MAX_HW_WP] =  { 1ULL << 7, 1ULL << 15, 1ULL << 23, 1ULL << 31 };

static inline u64 encode_wpctr_reg(u64 val, unsigned id, const struct arch_hw_breakpoint *info, bool enable)
{
	// the cleanup as the first step
	val &= ~WATCH_READ_BIT[id];
	val &= ~WATCH_WRITE_BIT[id];
	val &= LENGTH_BITS_CLEAR_MASK[id];

	if (enable) {
		if (info->ctrl.type & TACHYUM_BREAKPOINT_STORE)
            val |= WATCH_WRITE_BIT[id];
        if (info->ctrl.type & TACHYUM_BREAKPOINT_LOAD)
            val |= WATCH_READ_BIT[id];
		// len encoding also works as cotrol value, 1 watched byte - value 0,
		// 2 bytes bytes - value 1, ...
        val |= (info->ctrl.len << LENGTH_BITS_OFFSET[id]);
	}

	return val;
}

/**
 * hw_breakpoint_slot_setup - Find and setup a perf slot according to
 *			      operations
 *
 * @slots: pointer to array of slots
 * @max_slots: max number of slots
 * @bp: perf_event to setup
 * @ops: operation to be carried out on the slot
 *
 * Return:
 *	slot index on success
 *	-ENOSPC if no slot is available/matches
 *	-EINVAL on wrong operations parameter
 */
static int hw_breakpoint_slot_setup(struct perf_event **slots, int max_slots,
				    struct perf_event *bp,
				    enum hw_breakpoint_ops ops)
{
	int i;
	struct perf_event **slot;

	for (i = 0; i < max_slots; ++i) {
		slot = &slots[i];
		switch (ops) {
		case HW_BREAKPOINT_INSTALL:
			if (!*slot) {
				*slot = bp;
				return i;
			}
			break;
		case HW_BREAKPOINT_UNINSTALL:
			if (*slot == bp) {
				*slot = NULL;
				return i;
			}
			break;
		default:
			pr_warn_once("Unhandled hw breakpoint ops %d\n", ops);
			return -EINVAL;
		}
	}
	return -ENOSPC;
}

static int hw_breakpoint_control(struct perf_event *bp,
				 enum hw_breakpoint_ops ops)
{
	struct arch_hw_breakpoint *info = counter_arch_bp(bp);
	struct perf_event **slots;
	int i, max_slots;
	u64 ctrl;
	bool is_breakpoint = false;

	if (info->ctrl.type == TACHYUM_BREAKPOINT_EXECUTE) {
		/* Breakpoint */
		is_breakpoint = true;
		slots = this_cpu_ptr(bp_on_reg);
		max_slots = TACHYUM_MAX_HW_BP;
	} else {
		/* Watchpoint */
		slots = this_cpu_ptr(wp_on_reg);;
		max_slots = TACHYUM_MAX_HW_WP;
	}

	i = hw_breakpoint_slot_setup(slots, max_slots, bp, ops);

	if (WARN_ONCE(i < 0, "Can't find any breakpoint slot"))
		return i;

	struct task_struct *target = bp->owner;
	if (!target) {
		target = get_current();
	}

	switch (ops) {
	case HW_BREAKPOINT_INSTALL:
		if (is_breakpoint) {
			/* Setup the address and control registers. */
			write_kbpt(target, i, info->address);
			ctrl = csr_read(kbpctr);
			write_kbpctr(target, encode_bpctr_reg(ctrl, i, true));
		}
		else {
			// watchpoint
			write_kwpt(target, i, info->address);
			ctrl = csr_read(kwpctr);
			write_kwpctr(target, encode_wpctr_reg(ctrl, i, info, true));
		}
		task_pt_regs(target)->kcsr |= TACHYUM_xCSR_DE_MASK;
		set_hw_debug_enabled(task_pt_regs(target));
		break;
	case HW_BREAKPOINT_UNINSTALL:
		if (is_breakpoint) {
			write_kbpt(target, i, 0);
			ctrl = csr_read(kbpctr);
			write_kbpctr(target, encode_bpctr_reg(ctrl, i, false));
		}
		else {
			// watchpoint
			write_kwpt(target, i, 0);
			ctrl = csr_read(kwpctr);
			write_kwpctr(target, encode_wpctr_reg(ctrl, i, info, false));
		}
		break;
	}

	return 0;
}

/*
 * Install a perf counter breakpoint.
 */
int arch_install_hw_breakpoint(struct perf_event *bp)
{
	return hw_breakpoint_control(bp, HW_BREAKPOINT_INSTALL);
}

void arch_uninstall_hw_breakpoint(struct perf_event *bp)
{
	hw_breakpoint_control(bp, HW_BREAKPOINT_UNINSTALL);
}

static int get_hbp_len(u8 hbp_len)
{
	unsigned int len_in_bytes = 0;

	switch (hbp_len) {
	case TACHYUM_BREAKPOINT_LEN_1:
		len_in_bytes = 1;
		break;
	case TACHYUM_BREAKPOINT_LEN_2:
		len_in_bytes = 2;
		break;
	case TACHYUM_BREAKPOINT_LEN_4:
		len_in_bytes = 4;
		break;
	case TACHYUM_BREAKPOINT_LEN_8:
		len_in_bytes = 8;
		break;
	}

	return len_in_bytes;
}

/*
 * Check whether bp virtual address is in kernel space.
 */
int arch_check_bp_in_kernelspace(struct arch_hw_breakpoint *hw)
{
	unsigned int len;
	unsigned long va;

	va = hw->address;
	len = get_hbp_len(hw->ctrl.len);

	return (va >= TASK_SIZE) && ((va + len - 1) >= TASK_SIZE);
}

/*
 * Extract generic type and length encodings from an arch_hw_breakpoint_ctrl.
 * Hopefully this will disappear when ptrace can bypass the conversion
 * to generic breakpoint descriptions.
 */
int arch_bp_generic_fields(struct arch_hw_breakpoint_ctrl ctrl,
			   int *gen_len, int *gen_type, int *offset)
{
	/* Type */
	switch (ctrl.type) {
	case TACHYUM_BREAKPOINT_EXECUTE:
		*gen_type = HW_BREAKPOINT_X;
		break;
	case TACHYUM_BREAKPOINT_LOAD:
		*gen_type = HW_BREAKPOINT_R;
		break;
	case TACHYUM_BREAKPOINT_STORE:
		*gen_type = HW_BREAKPOINT_W;
		break;
	case TACHYUM_BREAKPOINT_LOAD | TACHYUM_BREAKPOINT_STORE:
		*gen_type = HW_BREAKPOINT_RW;
		break;
	default:
		return -EINVAL;
	}

	if (!ctrl.len)
		return -EINVAL;
	*offset = __ffs(ctrl.len);

	/* Len */
	switch (ctrl.len >> *offset) {
	case TACHYUM_BREAKPOINT_LEN_1:
		*gen_len = HW_BREAKPOINT_LEN_1;
		break;
	case TACHYUM_BREAKPOINT_LEN_2:
		*gen_len = HW_BREAKPOINT_LEN_2;
		break;
	case TACHYUM_BREAKPOINT_LEN_4:
		*gen_len = HW_BREAKPOINT_LEN_4;
		break;
	case TACHYUM_BREAKPOINT_LEN_8:
		*gen_len = HW_BREAKPOINT_LEN_8;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

/*
 * Construct an arch_hw_breakpoint from a perf_event.
 */
static int arch_build_bp_info(struct perf_event *bp,
			      const struct perf_event_attr *attr,
			      struct arch_hw_breakpoint *hw)
{
	/* Type */
	switch (attr->bp_type) {
	case HW_BREAKPOINT_X:
		hw->ctrl.type = TACHYUM_BREAKPOINT_EXECUTE;
		break;
	case HW_BREAKPOINT_R:
		hw->ctrl.type = TACHYUM_BREAKPOINT_LOAD;
		break;
	case HW_BREAKPOINT_W:
		hw->ctrl.type = TACHYUM_BREAKPOINT_STORE;
		break;
	case HW_BREAKPOINT_RW:
		hw->ctrl.type = TACHYUM_BREAKPOINT_LOAD | TACHYUM_BREAKPOINT_STORE;
		break;
	default:
		return -EINVAL;
	}

	/* Len */
	switch (attr->bp_len) {
	case HW_BREAKPOINT_LEN_1:
		hw->ctrl.len = TACHYUM_BREAKPOINT_LEN_1;
		break;
	case HW_BREAKPOINT_LEN_2:
		hw->ctrl.len = TACHYUM_BREAKPOINT_LEN_2;
		break;
	case HW_BREAKPOINT_LEN_4:
		hw->ctrl.len = TACHYUM_BREAKPOINT_LEN_4;
		break;
	case HW_BREAKPOINT_LEN_8:
		hw->ctrl.len = TACHYUM_BREAKPOINT_LEN_8;
		break;
	default:
		return -EINVAL;
	}

	/* Address */
	hw->address = attr->bp_addr;

	/* Enabled? */
	hw->ctrl.enabled = !attr->disabled;

	return 0;
}

/*
 * Validate the arch-specific HW Breakpoint register settings.
 */
int hw_breakpoint_arch_parse(struct perf_event *bp,
			     const struct perf_event_attr *attr,
			     struct arch_hw_breakpoint *hw)
{
	/* Build the arch_hw_breakpoint. */
	return arch_build_bp_info(bp, attr, hw);
}

/**
 * @brief Update debug regs value
 *
 * @param regs
 * @param enable
 * @param type 0 - breakpoint, 1 - watchpoint
 */
static void update_bp_registers(struct pt_regs *regs, int enable, int type)
{
	u64 ctrl;
	int i, max_slots;
	struct perf_event **slots;
	struct arch_hw_breakpoint *info;

	switch (type) {
	case 0:
		slots = this_cpu_ptr(bp_on_reg);
		max_slots = TACHYUM_MAX_HW_BP;
		break;
	case 1:
		slots = this_cpu_ptr(wp_on_reg);
		max_slots = TACHYUM_MAX_HW_WP;
		break;
	default:
		return;
	}

	for (i = 0; i < max_slots; ++i) {
		if (!slots[i])
			continue;

		info = counter_arch_bp(slots[i]);
		if (enable) {
			if ((info->ctrl.type == TACHYUM_BREAKPOINT_EXECUTE) && (type == 0)) {
				ctrl = csr_read(kbpctr);
				csr_write(kbpctr, encode_bpctr_reg(ctrl, i, true));
			} else {
				ctrl = csr_read(kwpctr);
				csr_write(kwpctr, encode_wpctr_reg(ctrl, i, info, true));
			}
			regs->kcsr |= TACHYUM_xCSR_DE_MASK;
		}
		else {
			if ((info->ctrl.type == TACHYUM_BREAKPOINT_EXECUTE) && (type == 0)) {
				ctrl = csr_read(kbpctr);
				csr_write(kbpctr, encode_bpctr_reg(ctrl, i, false));
			} else {
				ctrl = csr_read(kwpctr);
				csr_write(kwpctr, encode_wpctr_reg(ctrl, i, info, false));
			}
		}
	}
}
NOKPROBE_SYMBOL(update_bp_registers);


/*
 * Debug exception handlers.
 */
int breakpoint_handler(struct pt_regs *regs)
{
	int i, bp_count = 0;
	u64 ctrl;
	unsigned long addr = regs->pc & ~0x3UL;
	struct perf_event *bp, **slots;
	struct arch_hw_breakpoint *info;

	slots = this_cpu_ptr(bp_on_reg);
	for (i = 0; i < TACHYUM_MAX_HW_BP; ++i) {
		bp = slots[i];
		if (bp == NULL)
			continue;

		/*
		 * An instruction debug trap carries no fired-slot index in
		 * KDBGST, so identify the breakpoint that fired by matching the
		 * trapping PC against its (4-byte aligned) target address.
		 * Without this every installed breakpoint is reported on every
		 * trap, so with 2+ breakpoints all fire spuriously.
		 */
		info = counter_arch_bp(bp);
		if ((info->address & ~0x3UL) != addr)
			continue;

		perf_bp_event(bp, regs);

		/*
		 * An execute breakpoint is reported before the instruction
		 * retires, so leaving it armed would re-trap forever. Disable
		 * only the breakpoint that fired (not every breakpoint) to let
		 * execution step past it; it is re-armed on the next context
		 * switch by hw_breakpoint_thread_switch().
		 */
		ctrl = csr_read(kbpctr);
		csr_write(kbpctr, encode_bpctr_reg(ctrl, i, false));
		bp_count++;
	}
	return bp_count;
}
NOKPROBE_SYMBOL(breakpoint_handler);

int watchpoint_handler(struct pt_regs *regs, u64 status)
{
	int i, wp_count = 0;
	struct perf_event *wp, **slots;

	slots = this_cpu_ptr(wp_on_reg);
	for (i = 0; i < TACHYUM_MAX_HW_WP; ++i) {
		wp = slots[i];
		if (wp == NULL)
			continue;

		/*
		 * KDBGST (passed in by the caller, which already latched it)
		 * flags which watchpoint(s) actually fired: read hit at bit
		 * WPR0_SHIFT + 8*i, write hit at the next bit up. Only report
		 * the matching watchpoint(s) instead of every installed one.
		 */
		if (!((status >> (TACHYUM_KDBGST_WPR0_SHIFT + 8 * i)) & 0x3))
			continue;

		perf_bp_event(wp, regs);
		// Note: we do not need to disable watchpoint as we do for breakpoint,
		// because it is reported after instruction is executed
		wp_count++;
	}
	return wp_count;
}
NOKPROBE_SYMBOL(watchpoint_handler);


/*
 * Restore the debug special registers for @next on the way into it from
 * __switch_to().
 *
 * Writes to the debug special-register file can serialise, so avoid touching
 * registers we do not need (issue #296). The two control words fully describe
 * which slots are live, so only the address registers of enabled slots have to
 * be reloaded: a disabled slot's address SR is never consulted by HW, so a
 * stale value there is harmless. In the common single-breakpoint case this
 * cuts the restore from 10 SR writes down to 3.
 */
void hw_breakpoint_restore(struct task_struct *next)
{
	u64 *dbg = next->thread.hwdebug.dbg_regs;
	u64 bpctr = dbg[4];
	u64 wpctr = dbg[9];
	int i;

	if (!is_hw_debug_enabled(task_pt_regs(next)))
		return;

	for (i = 0; i < TACHYUM_MAX_HW_BP; ++i)
		if (bpctr & ENABLE_BP_VALUES[i])
			write_kbpt_csr(i, dbg[i]);
	csr_write(kbpctr, bpctr);

	for (i = 0; i < TACHYUM_MAX_HW_WP; ++i)
		if (wpctr & (WATCH_READ_BIT[i] | WATCH_WRITE_BIT[i]))
			write_kwpt_csr(i, dbg[5 + i]);
	csr_write(kwpctr, wpctr);
}
NOKPROBE_SYMBOL(hw_breakpoint_restore);

// TODO: should be called from `__switch_to` if we transform ptrace to use perf events
/*
 * Context-switcher for restoring suspended breakpoints.
 */
void hw_breakpoint_thread_switch(struct task_struct *next)
{
	struct pt_regs *regs = task_pt_regs(next);

	if (test_tsk_thread_flag(next, TIF_SINGLESTEP)) {
		// TODO find out use-case and verify workflow
	} else {
		/* Enable breakpoints */
		update_bp_registers(regs, 1, 0);
		/* Enable watchpoints */
		update_bp_registers(regs, 1, 1);
	}
}

/*
 * One-time initialisation.
 */
static int __init arch_hw_breakpoint_init(void)
{
	return 0;
}
arch_initcall(arch_hw_breakpoint_init);

void hw_breakpoint_pmu_read(struct perf_event *bp)
{
}

/*
 * Dummy function to register with die_notifier.
 */
int hw_breakpoint_exceptions_notify(struct notifier_block *unused,
				    unsigned long val, void *data)
{
	return NOTIFY_DONE;
}
