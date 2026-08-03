// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020 Western Digital Corporation or its affiliates.
 * Copyright (c) 2021 Tachyum, Inc.
 */

#include <linux/errno.h>
#include <linux/mm.h>
#include <linux/of.h>
#include <linux/string.h>
#include <linux/sched.h>
#include <linux/sched/task_stack.h>
#include <asm/cpu_ops.h>
#include <asm/smp.h>
#include <asm/irq.h>

const struct cpu_operations *cpu_ops[NR_CPUS] __ro_after_init;

void *__cpu_up_stack_pointer[NR_CPUS] __section(".data");
void *__cpu_up_task_pointer[NR_CPUS] __section(".data");

static void cpu_update_secondary_bootdata(unsigned int cpu, struct task_struct *tidle)
{
	int cpu_hwid = cpuid_to_cpu_hwid_map(cpu);

	/* Make sure tidle is updated */
	smp_mb();
	WRITE_ONCE(__cpu_up_stack_pointer[cpu_hwid], task_stack_page(tidle) + THREAD_SIZE);
	WRITE_ONCE(__cpu_up_task_pointer[cpu_hwid], tidle);
}

static int wfiwait_cpu_start(unsigned int cpu, struct task_struct *tidle)
{
	cpu_update_secondary_bootdata(cpu, tidle);
	tachyum_ipi_raise_irq(cpu);
	return 0;
}

extern void halt_auxiliary(uint64_t) __attribute__((noreturn));

#if defined(CONFIG_HOTPLUG_CPU)
static int wfiwait_cpu_stop(unsigned int cpu)
{
	/* ensure that timer & tic is dead */
	halt_auxiliary(va_pa_offset);
}
#endif

const struct cpu_operations cpu_ops_wfiwait = {
	.name		= "wfiwait",
	.cpu_start	= wfiwait_cpu_start,
#if defined(CONFIG_HOTPLUG_CPU)
	.cpu_stop	= wfiwait_cpu_stop,
#endif
};

void __init cpu_set_ops(int cpu)
{
	cpu_ops[cpu] = &cpu_ops_wfiwait;
}
