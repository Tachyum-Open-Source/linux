// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/sched.h>
#include <linux/sched/debug.h>
#include <linux/sched/signal.h>
#include <linux/signal.h>
#include <linux/kdebug.h>
#include <linux/uaccess.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/irq.h>
#include <linux/context_tracking.h>
#include <linux/hardirq.h>
#include <linux/cpu.h>

#include <asm/processor.h>
#include <asm/ptrace.h>
#include <asm/csr.h>
#include <asm/insn.h>
#include <asm/bug.h>
#include <asm/asm-prototypes.h>
#include <asm/kprobes.h>
#include <asm/purge.h>

int show_unhandled_signals = 1;

static DEFINE_SPINLOCK(die_lock);

/*
 * NOTE: This portion of code is executed for AUX cores to setup interrupt table
 */
void trap_init(void)
{
	/* Set the exception vector address */
	csr_write(kivt, &tachyum_ivt);
	csr_write(kgcr, TACHYUM_xGCR_IVT_MASK | xGCR_MMU_SETTINGS);
}

void die(struct pt_regs *regs, const char *str)
{
	static int die_counter;
	int ret;

	oops_enter();

	spin_lock_irq(&die_lock);
	console_verbose();
	bust_spinlocks(1);

	pr_emerg("%s [#%d]\n", str, ++die_counter);
	print_modules();
	show_regs(regs);

	ret = notify_die(DIE_OOPS, str, regs, 0, TACHYUM_xISR_VECTOR_EXTR(regs->kisr), SIGSEGV);

	bust_spinlocks(0);
	add_taint(TAINT_DIE, LOCKDEP_NOW_UNRELIABLE);
	spin_unlock_irq(&die_lock);
	oops_exit();

	if (in_interrupt())
		panic("Fatal exception in interrupt");
	if (panic_on_oops)
		panic("Fatal exception");
	if (ret != NOTIFY_STOP)
		do_exit(SIGSEGV);
}

#ifdef CONFIG_DEBUG_KERNEL
static void dump_ill_insns(struct pt_regs *regs)
{
	u32 insn, next_insn;

	pr_cont("INSNS: ");
	if (!get_user(insn, (u32*)regs->pc))
		pr_cont("%08x ", insn);
	if (!get_user(next_insn, (u32*)(regs->pc + TACHYUM_INSN_SIZE)))
		pr_cont("%08x ", next_insn);
	pr_cont("\n");
}
#endif

void do_trap(struct pt_regs *regs, int signo, int code, unsigned long addr)
{
	struct task_struct *tsk = current;

	if (show_unhandled_signals && unhandled_signal(tsk, signo)
	    && printk_ratelimit()) {
		pr_info("%s[%d]: unhandled signal %d code 0x%x at 0x" REG_FMT,
			tsk->comm, task_pid_nr(tsk), signo, code, addr);
		print_vma_addr(KERN_CONT " in ", instruction_pointer(regs));
		pr_cont("\n");
		show_regs(regs);

#ifdef CONFIG_DEBUG_KERNEL
		if (signo == SIGILL &&
		    ((code == ILL_ILLOPC) || (code == ILL_ILLTRP))) {
			dump_ill_insns(regs);
		}
#endif
	}

	force_sig_fault(signo, code, (void __user *)addr);
}

static void do_trap_error(struct pt_regs *regs, int signo, int code,
	unsigned long addr, const char *str)
{
	if (user_mode(regs)) {
		do_trap(regs, signo, code, addr);
	} else {
		if (!fixup_exception(regs))
			die(regs, str);
	}
}

/* si_addr: faulting data address (regs->kifa) for data accesses, PC otherwise */
#define DO_ERROR_INFO(name, signo, code, str, addr)             \
void name(struct pt_regs *regs, u64 isr);                       \
asmlinkage void name(struct pt_regs *regs, u64 isr) {           \
	do_trap_error(regs, signo, code, addr, "Oops - " str);  \
}

DO_ERROR_INFO(do_trap_unknown,           SIGILL, ILL_ILLTRP, "unknown exception", regs->pc);
DO_ERROR_INFO(do_trap_insn_misaligned,   SIGBUS, BUS_ADRALN, "instruction address misaligned", regs->pc);
DO_ERROR_INFO(do_trap_insn_fault,        SIGSEGV, SEGV_ACCERR, "instruction access fault", regs->pc);
DO_ERROR_INFO(do_trap_insn_illegal,      SIGILL, ILL_ILLOPC, "illegal instruction", regs->pc);
DO_ERROR_INFO(do_trap_load_misaligned,   SIGBUS, BUS_ADRALN, "load address misaligned", regs->kifa);
DO_ERROR_INFO(do_trap_load_fault,        SIGSEGV, SEGV_MAPERR, "load access fault", regs->kifa);
DO_ERROR_INFO(do_trap_store_misaligned,  SIGBUS, BUS_ADRALN, "store address misaligned", regs->kifa);
DO_ERROR_INFO(do_trap_amo_misaligned,    SIGBUS, BUS_ADRALN, "AMO address misaligned", regs->kifa);
DO_ERROR_INFO(do_trap_store_fault,       SIGSEGV, SEGV_MAPERR, "store (or AMO) access fault", regs->kifa);
DO_ERROR_INFO(do_trap_ecall_u,           SIGILL, ILL_ILLTRP, "environment call from U-mode", regs->pc);
DO_ERROR_INFO(do_trap_ecall_s,           SIGILL, ILL_ILLTRP, "environment call from S-mode", regs->pc);
DO_ERROR_INFO(do_trap_ecall_m,           SIGILL, ILL_ILLTRP, "environment call from M-mode", regs->pc);

void do_trap_general(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_general(struct pt_regs *regs, u64 isr) {
	u64 order = TACHYUM_xISR_ORDER_EXTR(isr);

	switch (order) {
		case TACHYUM_F_PRIV_D:
			do_trap_error(regs, SIGSEGV, SEGV_ACCERR, regs->pc, "Oops - load/store failed the privilege check");
			break;
		case TACHYUM_F_PRIV_I:
			do_trap_error(regs, SIGSEGV, SEGV_ACCERR, regs->pc, "Oops - instruction access fault");
			break;
		case TACHYUM_F_PRIV_REG:
			do_trap_error(regs, SIGILL, ILL_PRVREG, regs->pc, "Oops - illegal instruction - privileged register");
			break;
		case TACHYUM_F_PRIV_OP:
			do_trap_error(regs, SIGILL, ILL_PRVOPC, regs->pc, "Oops - illegal instruction - privileged opcode");
			break;
		case TACHYUM_F_UADDR_D:
		case TACHYUM_F_UADDR_I:
			do_trap_error(regs, SIGSEGV, SEGV_BNDERR, regs->pc, "Oops - not canonical address");
			break;
		case TACHYUM_F_TLB_CONFL_I:
		case TACHYUM_F_TLB_CONFL_D:
#if IS_ENABLED(CONFIG_TACHYUM_DIE_ON_TLB_CONFLICT)
			die(regs, order == TACHYUM_F_TLB_CONFL_D ? "Oops - dTLB conflict" :  "Oops - iTLB conflict");
#endif
			purge_entire_global();
			break;
		case TACHYUM_T_TRAP0:
		case TACHYUM_T_TRAP1:
		case TACHYUM_T_TRAP2:
		case TACHYUM_T_TRAP3:
		case TACHYUM_T_TRAP4:
		case TACHYUM_T_TRAP5:
		case TACHYUM_T_TRAP6:
		case TACHYUM_T_TRAP7:
		case TACHYUM_T_TRAP8:
		case TACHYUM_T_TRAP9:
		case TACHYUM_T_TRAP10:
		case TACHYUM_T_TRAP11:
		case TACHYUM_T_TRAP12:
		case TACHYUM_T_TRAP13:
		case TACHYUM_T_TRAP14:
		case TACHYUM_T_TRAP15:
		case TACHYUM_T_TRAP16:
		case TACHYUM_T_TRAP17:
		case TACHYUM_T_TRAP18:
		case TACHYUM_T_TRAP19:
		case TACHYUM_T_TRAP20:
		case TACHYUM_T_TRAP21:
		case TACHYUM_T_TRAP22:
		case TACHYUM_T_TRAP23:
		case TACHYUM_T_TRAP24:
		case TACHYUM_T_TRAP25:
		case TACHYUM_T_TRAP26:
		case TACHYUM_T_TRAP27:
		case TACHYUM_T_TRAP28:
		case TACHYUM_T_TRAP29:
		case TACHYUM_T_TRAP30:
		case TACHYUM_T_TRAP31:
			do_trap_error(regs, SIGABRT, order-TACHYUM_T_TRAP0, regs->pc, "trap/ctrap instruction");
			break;
		default:
			do_trap_insn_illegal(regs, isr);
			break;
	}
}

#define TACHYUM_FIXUP_NONPRIV	(0x1)
#define TACHYUM_FIXUP_PRIV 	(0x2)

static const unsigned int fsize_to_bytes[] = { 1, 2, 4, 8 };

int unaligned_enabled __read_mostly;
int no_unaligned_warning __read_mostly = 1;

static int __init noalign_setup(char *access)
{
	/* No argument */
	if (access[0] == 0)
		unaligned_enabled = 1;
	else if (access[0] == '=') {
		/* Argument as mask value 0, 1, 2, 3 */
		unaligned_enabled = access[1] >= '0' && access[1] <= '3' ?
			access[1] - '0' : 1;
	}
	return 1;
}
__setup("noalign", noalign_setup);

extern void set_float_reg(u64 regno, u64 *mem);
extern void get_float_reg(u64 regno, u64 *mem);
extern void set_double_reg(u64 regno, u64 *mem);
extern void get_double_reg(u64 regno, u64 *mem);

#define TACHYUM_IS_KERN_ADDR(x) ((x) >> 63)

enum unaccess {
	UNACCESS_NONE = 0,
	UNACCESS_FORBIDDEN,
	UNACCESS_NONPRIV,
	UNACCESS_PRIV,
};

enum unresult {
	UNRESULT_ACCESS_FAULT = 0,
	UNRESULT_FIXED,
	UNRESULT_WONT_FIX,
};

static inline enum unresult copy_from_unaligned(void* dst, void *src, u8 bytes_nr, enum unaccess unaccess)
{
	if (unaccess == UNACCESS_NONPRIV)
		return 0 == copy_from_user(dst, src, bytes_nr) ? UNRESULT_FIXED : UNRESULT_ACCESS_FAULT;
	if (unaccess == UNACCESS_PRIV)
		return dst == memcpy(dst, src, bytes_nr) ? UNRESULT_FIXED : UNRESULT_ACCESS_FAULT;
	return UNRESULT_WONT_FIX;
}

static inline enum unresult copy_to_unaligned(void* dst, void *src, u8 bytes_nr, enum unaccess unaccess)
{
	if (unaccess == UNACCESS_NONPRIV)
		return 0 == copy_to_user(dst, src, bytes_nr) ? UNRESULT_FIXED : UNRESULT_ACCESS_FAULT;
	if (unaccess == UNACCESS_PRIV)
		return dst == memcpy(dst, src, bytes_nr) ? UNRESULT_FIXED : UNRESULT_ACCESS_FAULT;
	return UNRESULT_WONT_FIX;
}

static inline enum unaccess get_unaligned_access(struct pt_regs *regs, uintptr_t address)
{
	if (user_mode(regs) && (unaligned_enabled & TACHYUM_FIXUP_NONPRIV))
		return TACHYUM_IS_KERN_ADDR(address) ? UNACCESS_FORBIDDEN : UNACCESS_NONPRIV;
	if (!user_mode(regs) && TACHYUM_IS_KERN_ADDR(address) && (unaligned_enabled & TACHYUM_FIXUP_PRIV))
		return UNACCESS_PRIV;
	return UNACCESS_NONE;
}

static enum unresult try_fixup_unaligned(struct pt_regs *regs, unsigned long isr)
{
	u64 fxdata, fdata_type, fdata_size, regno_or_imm, bytes_nr;
	enum unresult fix_result = UNRESULT_WONT_FIX;
	enum unaccess unaccess;
	char buf[TASK_COMM_LEN];

	/*
	 * A user-mode data access to a kernel address is a permission
	 * violation, not an alignment problem. Report it as an access fault
	 * (SIGSEGV) regardless of whether unaligned emulation is enabled:
	 * permission is checked before alignment on every other arch, and
	 * this must be decided ahead of the !unaligned_enabled gate below
	 * (unaligned_enabled defaults off). Otherwise such an access falls
	 * through to do_trap_store_misaligned() and is misreported as
	 * SIGBUS/BUS_ADRALN -- which also kills the process uncatchably with
	 * an Oops-like register dump (e.g. LTP kallsyms; see #529).
	 */
	if (user_mode(regs) && TACHYUM_IS_KERN_ADDR(regs->kifa) &&
	    (isr & (TACHYUM_xISR_R_MASK | TACHYUM_xISR_W_MASK)))
		return UNRESULT_ACCESS_FAULT;

	fdata_size = TACHYUM_xISR_FDS_EXTR(regs->kisr);
	bytes_nr = fdata_size < ARRAY_SIZE(fsize_to_bytes) ? fsize_to_bytes[fdata_size] : 0;

	if (!unaligned_enabled || bytes_nr == 0)
		return UNRESULT_WONT_FIX;

	fdata_type = TACHYUM_xISR_FDT_EXTR(regs->kisr);
	regno_or_imm = TACHYUM_xISR_FDR_EXTR(regs->kisr);

	unaccess = get_unaligned_access(regs, regs->kifa);
	if (unaccess == UNACCESS_FORBIDDEN)
		return UNRESULT_ACCESS_FAULT;
	if (unaccess == UNACCESS_NONE)
		return UNRESULT_WONT_FIX;

	/*TODO FIXME What about atomic RW set? */
	if (isr & TACHYUM_xISR_R_MASK) {
		if (fdata_type == TACHYUM_FDT_SCALAR_INT) {
			fix_result = copy_from_unaligned(&fxdata, (void *)regs->kifa, bytes_nr, unaccess);
			if (fix_result == UNRESULT_FIXED)
				regs->regs[regno_or_imm] = fxdata;
		} else if (fdata_type == TACHYUM_FDT_SCALAR_FP) {
			if (bytes_nr == sizeof(float)) {
				fix_result = copy_from_unaligned(&fxdata, (void *)regs->kifa, bytes_nr, unaccess);
				if (fix_result == UNRESULT_FIXED)
					set_float_reg(regno_or_imm, &fxdata);
			} else if (bytes_nr == sizeof(double)) {
				fix_result = copy_from_unaligned(&fxdata, (void *)regs->kifa, bytes_nr, unaccess);
				if (fix_result == UNRESULT_FIXED)
					set_double_reg(regno_or_imm, &fxdata);
			}
		}
	} else if (isr & TACHYUM_xISR_W_MASK) {
		if (fdata_type == TACHYUM_FDT_SCALAR_INT) {
			fxdata = regs->regs[regno_or_imm];
			fix_result = copy_to_unaligned((void *)regs->kifa, &fxdata, bytes_nr, unaccess);
		} else if (fdata_type == TACHYUM_FDT_IMMEDIATE) {
			fxdata = regno_or_imm;
			fix_result = copy_to_unaligned((void *)regs->kifa, &fxdata, bytes_nr, unaccess);
		} else if (fdata_type == TACHYUM_FDT_SCALAR_FP) {
			if (bytes_nr == sizeof(float)) {
				get_float_reg(regno_or_imm, &fxdata);
				fix_result = copy_to_unaligned((void *)regs->kifa, &fxdata, bytes_nr, unaccess);
			} else if (bytes_nr == sizeof(double)) {
				get_double_reg(regno_or_imm, &fxdata);
				fix_result = copy_to_unaligned((void *)regs->kifa, &fxdata, bytes_nr, unaccess);
			}
		}
	}

	if (fix_result == UNRESULT_FIXED) {
		if (no_unaligned_warning) {
			pr_warn_once("%s(%d) made unaligned access which was emulated"
				" by kernel assist\n. This can degrade application"
				" performance significantly\n. To enable further"
				" logging of such instances, please \n"
				" echo 0 > /proc/sys/kernel/ignore-unaligned-usertrap\n",
				get_task_comm(buf, current), task_pid_nr(current));
		} else {
			/* Add rate limiting if it gets down to it */
			pr_warn("%s(%d): unaligned access to/from 0x%lx by PC: 0x%lx\n",
				get_task_comm(buf, current), task_pid_nr(current),
				regs->kifa, regs->pc);

		}
		regs->pc += TACHYUM_xISR_XIMM_EXTR(regs->kisr) ? TACHYUM_INSN_SIZE << 1 : TACHYUM_INSN_SIZE;
	}

	return fix_result;
}

asmlinkage void do_trap_unaligned_fault(struct pt_regs *regs, u64 isr)
{
	enum unresult fix_result;
	inc_irq_stat(irq_unaligned_count);

	fix_result = try_fixup_unaligned(regs, isr);
	if (fix_result == UNRESULT_FIXED)
		return;

	if (fix_result == UNRESULT_ACCESS_FAULT) {
		/* Report as trap */
		if (isr & TACHYUM_xISR_X_MASK)
			do_trap_insn_fault(regs, isr);
		else if (isr & TACHYUM_xISR_W_MASK)
			do_trap_store_fault(regs, isr);
		else if (isr & TACHYUM_xISR_R_MASK)
			do_trap_load_fault(regs, isr);
		else
			BUG_ON(0);
		return;
	}

	/* Report as trap */
	if (isr & TACHYUM_xISR_X_MASK)
		do_trap_insn_misaligned(regs, isr);
	else if ((isr & (TACHYUM_xISR_R_MASK|TACHYUM_xISR_W_MASK)) == (TACHYUM_xISR_R_MASK|TACHYUM_xISR_W_MASK))
		do_trap_amo_misaligned(regs, isr);
	else if (isr & TACHYUM_xISR_W_MASK)
		do_trap_store_misaligned(regs, isr);
	else if (isr & TACHYUM_xISR_R_MASK)
		do_trap_load_misaligned(regs, isr);
	else
		BUG_ON(0);
}

asmlinkage void do_trap_divide_by_zero(struct pt_regs *regs, u64 isr)
{
	int code;

	if (user_mode(regs)) {
	    /* Integer divide by zero */
	    code = FPE_INTDIV;
	    force_sig_fault(SIGFPE, code, (void __user *)regs->pc);
	} else {
		die(regs, "Kernel BUG - Divide by Zero");
	}
}

asmlinkage void do_trap_floating_point(struct pt_regs *regs, u64 isr)
{
	int signo, code;

	if (user_mode(regs)) {

	    /* Set signo and code to default values */
	    signo = SIGFPE;
	    code = FPE_FLTUNK;

	    /* Normal FP exceptions */
	    if (isr & TACHYUM_xISR_FPV_MASK)
		code = FPE_FLTINV;
	    if (isr & TACHYUM_xISR_FPZ_MASK)
		code = FPE_FLTDIV;
	    if (isr & TACHYUM_xISR_FPO_MASK)
		code = FPE_FLTOVF;
	    if (isr & (TACHYUM_xISR_FPU_MASK|TACHYUM_xISR_FPD_MASK))
		code = FPE_FLTUND;
	    if (isr & TACHYUM_xISR_FPI_MASK)
		code = FPE_FLTRES;

	    force_sig_fault(signo, code, (void __user *)regs->pc);
	} else {
		die(regs, "Kernel BUG - SIGFPE");
	}
}

static bool probe_single_step_handler(struct pt_regs *regs)
{
	bool user = user_mode(regs);

	//TODO: support uprobe
	//return user ? uprobe_single_step_handler(regs) : kprobe_single_step_handler(regs);

	if (!user)
		return kprobe_single_step_handler(regs);

	return false;
}

static bool probe_breakpoint_handler(struct pt_regs *regs)
{
	bool user = user_mode(regs);

	//TODO: support uprobe
	//return user ? uprobe_breakpoint_handler(regs) : kprobe_breakpoint_handler(regs);

	if (!user)
		return kprobe_breakpoint_handler(regs);

	return false;
}

asmlinkage void do_trap_break(struct pt_regs *regs, u64 isr)
{
	/*
	 * On a break trap KIP (saved as regs->pc) points to the instruction
	 * following the 4-byte ebreak, not to the ebreak itself. The kprobe
	 * and kgdb machinery both expect pc to address the break instruction
	 * (as on riscv, where sepc points at the ebreak), so rewind it by one
	 * instruction for kernel-mode breaks before dispatching. Without this
	 * get_kprobe(pc) never matches the armed probe and every kprobe hit
	 * dies as an unhandled "Kernel BUG - BREAK".
	 */
	if (!user_mode(regs))
		regs->pc -= TACHYUM_INSN_SIZE;

	if (probe_single_step_handler(regs))
		return;

	if (probe_breakpoint_handler(regs))
		return;

	if (user_mode(regs)) {
		force_sig_fault(SIGTRAP, TRAP_BRKPT, (void __user *)(regs->pc));
	} else {
#ifdef CONFIG_KGDB
		if (notify_die(DIE_TRAP, "TRAP", regs, 0, 0, SIGTRAP) == NOTIFY_STOP)
			return;
#endif
		if (report_bug(regs->pc, regs) == BUG_TRAP_TYPE_WARN) {
			regs->pc += sizeof(bug_insn_t);
		} else {
			die(regs, "Kernel BUG - BREAK");
		}
	}
}

asmlinkage void do_trap_hwbreak(struct pt_regs *regs, u64 isr)
{
	/*
	 * This trap is triggered by HW breakpoints and data watchpoints.
	 * In case of F_DEBUG both KIP and KIFA has PC address of instruction
	 * In case of T_DEBUG, KIFA only has low 21b of triggerring address
	 * the rest needs to be re-constructed from KDBGST and KWPT0-3
	 */
	/* Fallback for a kdbgst index beyond kwpt3: the low bits from kifa */
	unsigned long __si_addr = regs->kifa;
	if (TACHYUM_xISR_ORDER_EXTR(regs->kisr) == TACHYUM_F_DEBUG_I) {
		__si_addr = regs->kifa;
#ifdef CONFIG_HAVE_HW_BREAKPOINT
		if (breakpoint_handler(regs))
			return;
#endif
	}
	else if (TACHYUM_xISR_ORDER_EXTR(regs->kisr) == TACHYUM_T_DEBUG_D) {

		unsigned long status = csr_read(kdbgst);
		BUG_ON(!status);
		unsigned idx = __builtin_ctzl(status) / 8;
		switch(idx) {
		case 0: __si_addr = csr_read(kwpt0); break;
		case 1: __si_addr = csr_read(kwpt1); break;
		case 2: __si_addr = csr_read(kwpt2); break;
		case 3: __si_addr = csr_read(kwpt3); break;
		}
		__si_addr &= ~0x1ffff;
		__si_addr |= regs->kifa;
#ifdef CONFIG_HAVE_HW_BREAKPOINT
		if (watchpoint_handler(regs, status))
			return;
#endif
	} else
		die(regs, "Kernel BUG - unknown hw breakpoint type");

	/*
	 * A kernel-mode HW breakpoint/watchpoint that no perf event or kgdb
	 * claimed is a genuine bug: perf and kgdb are the only registrars, so
	 * an unhandled kernel trap means the slot state is inconsistent. Report
	 * it (kgdb first) rather than delivering a bogus signal to no task.
	 */
	if (user_mode(regs)) {
		force_sig_fault(SIGTRAP, TRAP_HWBKPT, (void __user *)__si_addr);
	} else {
#ifdef CONFIG_KGDB
		if (notify_die(DIE_TRAP, "TRAP", regs, 0, 0, SIGTRAP) == NOTIFY_STOP)
			return;
#endif
		die(regs, "Kernel BUG - HWBREAK");
	}
}

asmlinkage void do_trap_user_single_step(struct pt_regs *regs, u64 isr)
{
	if (user_mode(regs)) {
		force_sig_fault(SIGTRAP, TRAP_TRACE, (void __user *)(regs->pc));
	} else {
#ifdef CONFIG_KGDB
		if (notify_die(DIE_TRAP, "TRAP", regs, 0, SIGTRAP, SIGTRAP) == NOTIFY_STOP)
			return;
#endif
		die(regs, "Kernel BUG - SINGLESTEP");
	}
}

#ifdef CONFIG_GENERIC_BUG
int is_valid_bugaddr(unsigned long pc)
{
	bug_insn_t insn;

	if (pc < VMALLOC_START)
		return 0;
	if (get_kernel_nofault(insn, (bug_insn_t *)pc))
		return 0;
	return (insn == __BUG_INSN);
}
#endif /* CONFIG_GENERIC_BUG */
