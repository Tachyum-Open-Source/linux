/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_TACHYUM_PROTOTYPES_H
#define _ASM_TACHYUM_PROTOTYPES_H

#include <linux/ftrace.h>
#include <asm-generic/asm-prototypes.h>

asmlinkage void do_page_fault(struct pt_regs *regs, u64 isr);
asmlinkage void do_IRQ(struct pt_regs *regs, u64 isr);
asmlinkage void do_perf_pmc_IRQ(struct pt_regs *regs, u64 isr);
asmlinkage void do_perf_ipu_IRQ(struct pt_regs *regs, u64 isr);
asmlinkage void do_NMI(struct pt_regs *regs, u64 isr);
asmlinkage void do_MCE(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_unaligned_fault(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_break(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_divide_by_zero(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_hwbreak(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_user_single_step(struct pt_regs *regs, u64 isr);
asmlinkage void do_trap_floating_point(struct pt_regs *regs, u64 isr);

asmlinkage __visible void do_notify_resume(struct pt_regs *regs,
					   unsigned long thread_flags);
__visible void do_syscall_trace_exit(struct pt_regs *regs);
asmlinkage __visible int do_syscall_trace_enter(struct pt_regs *regs);
asmlinkage __visible void do_syscall_trace_exit(struct pt_regs *regs);
#ifdef CONFIG_TACHYUM_VECTORS_STATS
asmlinkage __visible void tachyum_stats_ivt_enter(struct pt_regs *regs);
asmlinkage __visible void tachyum_stats_ivt_exit(struct pt_regs *regs);
#endif
asmlinkage void __init parse_dtb(void);

#endif /* _ASM_TACHYUM_PROTOTYPES_H */
