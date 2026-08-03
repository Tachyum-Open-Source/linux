/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#include <linux/clocksource.h>
#include <linux/delay.h>

unsigned long tachyum_timebase;

void __init time_init(void)
{
	struct device_node *cpu;
	u32 prop;

	cpu = of_find_node_by_path("/cpus");
	if (!cpu || of_property_read_u32(cpu, "timebase-frequency", &prop))
		panic("Tachyum system with no 'timebase-frequency' in DTS\n");
	of_node_put(cpu);
	tachyum_timebase = prop;

	lpj_fine = tachyum_timebase / HZ;
	timer_probe();
}
