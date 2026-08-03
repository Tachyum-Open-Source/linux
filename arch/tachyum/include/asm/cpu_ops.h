/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ASM_CPU_OPS_H
#define __ASM_CPU_OPS_H

struct cpu_operations {
    char *name;
    int (*cpu_start)(unsigned int cpu, struct task_struct *tidle);
#if defined(CONFIG_HOTPLUG_CPU)
    int (*cpu_stop)(unsigned int cpu);
#endif
};

extern const struct cpu_operations *cpu_ops[NR_CPUS];
void cpu_set_ops(int cpuid);

static inline int cpu_ops_start(int cpu, struct task_struct *tidle)
{
	if (cpu_ops[cpu]->cpu_start)
		return cpu_ops[cpu]->cpu_start(cpu, tidle);

	return -EOPNOTSUPP;
}

static inline bool cpu_ops_has_hotplug(unsigned int cpu)
{
#if defined(CONFIG_HOTPLUG_CPU)
	if (cpu_ops[cpu]->cpu_stop)
		return true;
#endif
	return false;
}

#if defined(CONFIG_HOTPLUG_CPU)
static inline int cpu_ops_stop(int cpu)
{
	if (cpu_ops[cpu]->cpu_stop)
		return cpu_ops[cpu]->cpu_stop(cpu);

	return -EOPNOTSUPP;
}
#endif

#endif
