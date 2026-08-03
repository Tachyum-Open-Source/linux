/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/init.h>
#include <linux/seq_file.h>
#include <linux/of.h>
#include <linux/delay.h>
#include <linux/cpu.h>
#include <asm/smp.h>

/*
 * Returns the Tachyum CPU ID of the given device tree node, or -ENODEV if the node
 * isn't an enabled and valid cpu_hw node.
 */
int tachyum_of_processor_cpuid(struct device_node *node)
{
	u32 tachyum_cpu_id;

	if (!of_device_is_compatible(node, "tachyum")) {
		pr_warn("Found incompatible CPU\n");
		return -ENODEV;
	}

	if (of_property_read_u32(node, "reg", &tachyum_cpu_id)) {
		pr_warn("Found CPU without tachyum_cpu_id ID\n");
		return -ENODEV;
	}

	if (!of_device_is_available(node)) {
		pr_info("CPU with tachyum_cpu_id=%d is not available\n", tachyum_cpu_id);
		return -ENODEV;
	}

	return tachyum_cpu_id;
}

int tachyum_find_cpu_id_by_phandle(struct device_node *node)
{
	for (; node; node = node->parent) {
		if (of_device_is_compatible(node, "tachyum"))
			return tachyum_of_processor_cpuid(node);
	}
	return -1;
}

/*
 * Translate a Tachyum hardware CPU id (device-tree "reg" / cpu_hwid) into the
 * Linux logical CPU id.  Per-cpu data and cpumasks are indexed by the logical
 * id, but the device tree and the IPI/TIC hardware address CPUs by hardware id,
 * so DT-parsing code must translate before touching per-cpu state.  Returns -1
 * if no possible logical CPU owns that hardware id.
 */
int tachyum_cpuid_from_hwid(unsigned long hwid)
{
	int cpu;

	for_each_possible_cpu(cpu)
		if (cpuid_to_cpu_hwid_map(cpu) == hwid)
			return cpu;
	return -1;
}

#ifdef CONFIG_PROC_FS

static void *c_start(struct seq_file *m, loff_t *pos)
{
	*pos = cpumask_next(*pos - 1, cpu_online_mask);
	if ((*pos) < nr_cpu_ids)
		return (void *)(uintptr_t)(1 + *pos);
	return NULL;
}

static void *c_next(struct seq_file *m, void *v, loff_t *pos)
{
	(*pos)++;
	return c_start(m, pos);
}

static void c_stop(struct seq_file *m, void *v)
{
}

static int c_show(struct seq_file *m, void *v)
{
	unsigned long cpu_id = (unsigned long)v - 1;
	struct device_node *node = of_get_cpu_node(cpuid_to_cpu_hwid_map(cpu_id),
						   NULL);
	const char *compat;

	seq_printf(m, "processor\t: %lu\n", cpu_id);
	seq_printf(m, "cpu_hwid\t: %lu\n", cpuid_to_cpu_hwid_map(cpu_id));
	if (!of_property_read_string(node, "compatible", &compat)
	    && strcmp(compat, "tachyum"))
		seq_printf(m, "uarch\t\t: %s\n", compat);
	seq_printf(m, "BogoMIPS\t: %lu.%02lu\n",
		loops_per_jiffy / (500000UL/HZ),
		loops_per_jiffy / (5000UL/HZ) % 100);
	seq_puts(m, "Features\t:");
	// TODO list features
	seq_puts(m, "\n");
	seq_printf(m, "CPU architecture: Prodigy v1\n");

	seq_puts(m, "\n");
	of_node_put(node);

	return 0;
}

const struct seq_operations cpuinfo_op = {
	.start	= c_start,
	.next	= c_next,
	.stop	= c_stop,
	.show	= c_show
};

#endif /* CONFIG_PROC_FS */
