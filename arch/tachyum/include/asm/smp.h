/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc
 */

#ifndef _ASM_TACHYUM_SMP_H
#define _ASM_TACHYUM_SMP_H

#include <linux/cpumask.h>
#include <linux/irqreturn.h>
#include <linux/thread_info.h>

#define INVALID_CPU_HWID ULONG_MAX

struct seq_file;
extern unsigned long boot_cpu_hwid;

#ifdef CONFIG_SMP

/*
 * Mapping between linux logical cpu index and cpu_hwid.
 */
extern unsigned long __cpuid_to_cpu_hwid_map[NR_CPUS];
#define cpuid_to_cpu_hwid_map(cpu)    __cpuid_to_cpu_hwid_map[cpu]

/* SMP initialization hook for setup_arch */
void __init setup_smp(void);

/* Hook for the generic smp_call_function_many() routine. */
void arch_send_call_function_ipi_mask(struct cpumask *mask);

/* Hook for the generic smp_call_function_single() routine. */
void arch_send_call_function_single_ipi(int cpu);

void __cpuid_to_cpu_hwid_mask(const struct cpumask *in, struct cpumask *out);
void handle_IPI(void);

/* Secondary hart entry */
asmlinkage void smp_callin(void);

/*
 * Obtains the CPU_HWID of the currently executing task.  This relies on
 * THREAD_INFO_IN_TASK, but we define that unconditionally.
 */
#define raw_smp_processor_id() (current_thread_info()->cpu)

#if defined CONFIG_HOTPLUG_CPU
int __cpu_disable(void);
static inline void __cpu_die(unsigned int cpu) { }
#endif /* CONFIG_HOTPLUG_CPU */

void smpstat_show(struct seq_file *p, int prec);
u64 smp_irq_stat_cpu(unsigned int cpu);
#else

static inline void smpstat_show(struct seq_file *p, int prec)
{}

static inline u64 smp_irq_stat_cpu(unsigned int cpu)
{ return 0; }

static inline unsigned long cpuid_to_cpu_hwid_map(int cpu)
{
	return boot_cpu_hwid;
}
#endif /* CONFIG_SMP */

#if defined(CONFIG_HOTPLUG_CPU)
bool cpu_has_hotplug(unsigned int cpu);
#else
static inline bool cpu_has_hotplug(unsigned int cpu)
{
	return false;
}
#endif /* CONFIG_HOTPLUG_CPU */

#if defined(CONFIG_TACHYUM_IPI_TLBFLUSH)
void smp_send_flush_tlb_kernel_range(void);
void smp_send_flush_tlb_all(void);
void smp_send_flush_tlb_user_range(const struct cpumask *mask);
#endif

#endif /* _ASM_TACHYUM_SMP_H */
