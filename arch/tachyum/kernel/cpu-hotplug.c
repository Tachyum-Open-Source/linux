// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Western Digital Corporation or its affiliates.
 */

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/err.h>
#include <linux/irq.h>
#include <linux/cpu.h>
#include <linux/sched/hotplug.h>
#include <asm/numa.h>
#include <asm/irq.h>
#include <asm/cpu_ops.h>

bool cpu_has_hotplug(unsigned int cpu)
{
	return cpu_ops_has_hotplug(cpu);
}

/*
 * __cpu_disable runs on the processor to be shutdown.
 */
int __cpu_disable(void)
{
	int ret = 0;
	unsigned int cpu = smp_processor_id();

	if (!cpu_ops_has_hotplug(cpu)) {
		return -EOPNOTSUPP;
	}

	remove_cpu_topology(cpu);
	numa_remove_cpu(cpu);
	set_cpu_online(cpu, false);
	//TODO: RiscV disables also IPI
	irq_migrate_all_off_this_cpu();

	return ret;
}

#ifdef CONFIG_HOTPLUG_CPU

#ifdef CONFIG_HOTPLUG_CORE_SYNC_DEAD
/*
 * Called on the thread which is asking for a CPU to be shutdown.
 */
void arch_cpuhp_cleanup_dead_cpu(unsigned int cpu)
{
	pr_notice("CPU%u: off\n", cpu);
}
#endif

/*
 * Called from the idle thread for the CPU which has been shutdown.
 */
void arch_cpu_idle_dead(void)
{
	idle_task_exit();

	cpuhp_ap_report_dead();
	cpu_ops_stop(smp_processor_id());

	/* Shall not get to this point */
	BUG();
}
#endif
