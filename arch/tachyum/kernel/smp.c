// SPDX-License-Identifier: GPL-2.0-only
/*
 * SMP initialisation and IPI support
 * Based on arch/arm64/kernel/smp.c
 *
 * Copyright (C) 2012 ARM Ltd.
 * Copyright (C) 2020 Tachyum, Inc
 */

#include <linux/cpu.h>
#include <linux/interrupt.h>
#include <linux/profile.h>
#include <linux/smp.h>
#include <linux/sched.h>
#include <linux/delay.h>
#include <linux/seq_file.h>
#include <linux/hardirq.h>
#include <linux/profile.h>
#include <asm/irq.h>
#include <asm/tlbflush.h>

enum ipi_message_type {
	IPI_RESCHEDULE,
	IPI_CALL_FUNC,
	IPI_CPU_STOP,
#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
	IPI_TLBFLUSH_ALL,
	IPI_TLBFLUSH_KERN,
	IPI_TLBFLUSH_RANGE,
#endif
	IPI_MAX
};

unsigned long __cpuid_to_cpu_hwid_map[NR_CPUS] = {
	[0 ... NR_CPUS-1] = INVALID_CPU_HWID
};

void __init smp_setup_processor_id(void)
{
	cpuid_to_cpu_hwid_map(0) = boot_cpu_hwid;
}

static DEFINE_PER_CPU(atomic64_t, ipi_data);

#ifdef CONFIG_PROFILING
/* Unsupported */
int setup_profiling_timer(unsigned int multiplier)
{
	return -EINVAL;
}
#endif

static void ipi_stop(void)
{
	pr_err("\n\nstopping CPU %d\n", smp_processor_id());
	set_cpu_online(smp_processor_id(), false);
	while (1)
		wait_for_interrupt();
}

#define IPI_MASK(op_id)		(1UL << (op_id))

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
#define IPI_SUPPORTED_MASK	(IPI_MASK(IPI_RESCHEDULE) | IPI_MASK(IPI_CALL_FUNC) | IPI_MASK(IPI_CPU_STOP) | \
				IPI_MASK(IPI_TLBFLUSH_ALL) | IPI_MASK(IPI_TLBFLUSH_KERN) | IPI_MASK(IPI_TLBFLUSH_RANGE))
#else
#define IPI_SUPPORTED_MASK	(IPI_MASK(IPI_RESCHEDULE) | IPI_MASK(IPI_CALL_FUNC) | IPI_MASK(IPI_CPU_STOP))
#endif

void handle_IPI(void)
{
	atomic64_t *ipi_msg = this_cpu_ptr(&ipi_data);

	do {
		register s64 ops = atomic64_xchg(ipi_msg, 0UL);

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
		if (ops & IPI_MASK(IPI_TLBFLUSH_ALL)) {
			inc_irq_stat(ipi_tlb_entire);
			ipi_flush_tlb_all();
		}
		if (ops & IPI_MASK(IPI_TLBFLUSH_KERN)) {
			inc_irq_stat(ipi_tlb_kernel);
			ipi_flush_tlb_kernel_range();
		}
		if (ops & IPI_MASK(IPI_TLBFLUSH_RANGE)) {
			inc_irq_stat(ipi_tlb_user);
			ipi_flush_tlb_user_range();
		}
#endif

		if (ops & IPI_MASK(IPI_RESCHEDULE)) {
			inc_irq_stat(ipi_resched_count);
			scheduler_ipi();
		}
		if (ops & IPI_MASK(IPI_CALL_FUNC)) {
			inc_irq_stat(ipi_call_count);
			generic_smp_call_function_interrupt();
		}
		if (ops & IPI_MASK(IPI_CPU_STOP)) {
			inc_irq_stat(ipi_stop_count);
			ipi_stop();
		}

		if (ops & (~(IPI_SUPPORTED_MASK))) {
			printk(KERN_CRIT "Unknown IPIs: %llu on CPU %d. Valid mask: %lu\n",
				(u64)ops, smp_processor_id(), IPI_SUPPORTED_MASK);
		}
	} while (0);
}

u64 smp_irq_stat_cpu(unsigned int cpu)
{
	u64	sum = per_cpu(irq_stat, cpu).ipi_resched_count;
	sum += per_cpu(irq_stat, cpu).ipi_call_count;
	sum += per_cpu(irq_stat, cpu).ipi_stop_count;

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
	sum += per_cpu(irq_stat, cpu).ipi_tlb_entire;
	sum += per_cpu(irq_stat, cpu).ipi_tlb_kernel;
	sum += per_cpu(irq_stat, cpu).ipi_tlb_user;
#endif

	return sum;
}

void smpstat_show(struct seq_file *p, int prec)
{
	int j;

	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_resched_count);
	seq_printf(p, " IPI Reschedule Events\n");

	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_call_count);
	seq_printf(p, " IPI Function Call Events\n");

	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_stop_count);
	seq_printf(p, " IPI Stop Events\n");

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_tlb_entire);
	seq_printf(p, " IPI TLB flush entire scope\n");

	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_tlb_kernel);
	seq_printf(p, " IPI TLB flush kernel scope\n");

	seq_printf(p, "%*s: ", prec, "IPI");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).ipi_tlb_user);
	seq_printf(p, " IPI TLB flush user scope\n");
#endif
}

static void tachyum_send_ipi(int cpu, int vector, int op, int redirect)
{
	atomic64_t *ipi_msg = per_cpu_ptr(&ipi_data, cpu);

	atomic64_or(IPI_MASK(op), ipi_msg);
	tachyum_ipi_raise_irq(cpu);
}

/*
 * Called with preemption disabled.
 */
static inline void
send_ipi_single(int dest_cpu, int op)
{
	tachyum_send_ipi(dest_cpu, TACHYUM_IPI_VECTOR, op, 0);
}

/*
 * Called with preemption disabled.
 */
static inline void
send_ipi_all_but_self(int op)
{
	unsigned int cpuid, this_cpuid = smp_processor_id();

	for_each_online_cpu(cpuid)
		if (cpuid != this_cpuid)
			send_ipi_single(cpuid, op);
}

/*
 * Called with preemption disabled.
 */
static inline void
send_ipi_all(int op)
{
	unsigned int cpuid;

	for_each_online_cpu(cpuid)
		send_ipi_single(cpuid, op);
}

/*
 * Called with preemption disabled.
 */
static inline void
send_ipi_self(int op)
{
	send_ipi_single(smp_processor_id(), op);
}

/*
 * Called with preemption disabled.
 */
static void send_ipi_mask(const struct cpumask *mask, enum ipi_message_type op)
{
	unsigned int cpuid;

	for_each_cpu(cpuid, mask)
		send_ipi_single(cpuid, op);
}

void arch_send_call_function_single_ipi(int cpu)
{
	send_ipi_single(cpu, IPI_CALL_FUNC);
}

void arch_send_call_function_ipi_mask(struct cpumask *mask)
{
	send_ipi_mask(mask, IPI_CALL_FUNC);
}

/*
 * this function calls the 'stop' function on all other CPUs in the system.
 */
void smp_send_stop(void)
{
	unsigned long timeout;

	if (num_online_cpus() > 1) {
		if (system_state <= SYSTEM_RUNNING)
			pr_crit("SMP: stopping secondary CPUs\n");
		send_ipi_all_but_self(IPI_CPU_STOP);
	}

	/*
	 * Wait up to one second for the other CPUs to stop.  ipi_stop()
	 * marks each stopping CPU offline, so num_online_cpus() drops to 1
	 * once they have all halted.
	 */
	timeout = USEC_PER_SEC;
	while (num_online_cpus() > 1 && timeout--)
		udelay(1);

	if (num_online_cpus() > 1)
		pr_warn("SMP: failed to stop secondary CPUs %*pbl\n",
			cpumask_pr_args(cpu_online_mask));
}

void arch_smp_send_reschedule(int cpu)
{
	send_ipi_single(cpu, IPI_RESCHEDULE);
}
EXPORT_SYMBOL_GPL(arch_smp_send_reschedule);

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
void smp_send_flush_tlb_kernel_range(void)
{
	send_ipi_all_but_self(IPI_TLBFLUSH_KERN);
}
EXPORT_SYMBOL_GPL(smp_send_flush_tlb_kernel_range);

static void send_ipi_mask_but_self(const struct cpumask *mask, enum ipi_message_type op)
{
	unsigned int cpuid, this_cpuid = smp_processor_id();

	for_each_cpu(cpuid, mask)
		if (cpuid != this_cpuid)
			send_ipi_single(cpuid, op);
}

void smp_send_flush_tlb_all(void)
{
	send_ipi_all_but_self(IPI_TLBFLUSH_ALL);
}
EXPORT_SYMBOL_GPL(smp_send_flush_tlb_all);

void smp_send_flush_tlb_user_range(const struct cpumask *mask)
{
	send_ipi_mask_but_self(mask, IPI_TLBFLUSH_RANGE);
}
EXPORT_SYMBOL_GPL(smp_send_flush_tlb_user_range);
#endif
