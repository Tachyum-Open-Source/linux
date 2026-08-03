// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Tachyum, Inc.
 */

#include <linux/irqchip.h>
#include <linux/of_irq.h>
#include <linux/cpuhotplug.h>

struct ipi_handler {
	u16 ipi_node;
	u16 ipi_cpu;
};

static DEFINE_PER_CPU(struct ipi_handler, ipi_handlers);

extern int tic_find_cpu_id(struct device_node *node);

static int ipi_dying_cpu(unsigned int cpu)
{
	return 0;
}

static void tachyum_ipi_enable(void)
{
	u64 kipicr = TACHYUM_xIPICR_IRQL0_DEPS(TACHYUM_IRQL_DEFAULT) |
		TACHYUM_xIPICR_IRQL1_DEPS(TACHYUM_IRQL_DEFAULT) |
		TACHYUM_xIPICR_IRQL2_DEPS(TACHYUM_IRQL_DEFAULT) |
		TACHYUM_xIPICR_IRQL3_DEPS(TACHYUM_IRQL_DEFAULT) |
		TACHYUM_xIPICR_EN0_DEPS(1) |
		TACHYUM_xIPICR_EN1_DEPS(1) |
		TACHYUM_xIPICR_EN2_DEPS(1) |
		TACHYUM_xIPICR_EN3_DEPS(1);
	csr_write(kipicr, kipicr);
}

static int ipi_starting_cpu(unsigned int cpu)
{
	/* Enable all to check if it works */
	tachyum_ipi_enable();

	return 0;
}

static u64 ipi_cpuhp_done = 0;

static int __init tachyum_ipi_init(struct device_node *node, struct device_node *parent)
{
	struct ipi_handler *handler;
	struct device_node *np;
	u32 cpu_of, ipi;

	if (of_property_read_u32(node, "reg", &ipi)) {
		pr_warn("Found IPI without IPI ID\n");
		return -ENODEV;
	}

	for (cpu_of = 0; (np = of_parse_phandle(node, "cpus", cpu_of)) != NULL; cpu_of++) {
		int hwid = tachyum_find_cpu_id_by_phandle(np);
		int cpu_id = hwid < 0 ? -1 : tachyum_cpuid_from_hwid(hwid);

		of_node_put(np);

		/*
		 * ipi_handlers is a per-cpu array indexed by the Linux logical
		 * CPU id (that is what tachyum_ipi_raise_irq() passes in), so
		 * translate the device-tree hardware id before storing.  Guard
		 * against a malformed DT that yields no valid CPU.
		 */
		if (cpu_id < 0) {
			pr_warn("IPI %u: no logical CPU for hwid %d, skipping\n", ipi, hwid);
			continue;
		}
		handler = per_cpu_ptr(&ipi_handlers, cpu_id);
		handler->ipi_node = ipi;
		handler->ipi_cpu = cpu_of;
	}

	if (WARN_ON(!cpu_of)) {
		pr_warn("No CPUs assign to IPI\n");
		return -EINVAL;
	}

	if (!ipi_cpuhp_done) {
		cpuhp_setup_state(CPUHP_AP_IRQ_TACHYUM_IPI_STARTING, "irqchip/tachyum/ipi:starting",
			ipi_starting_cpu, ipi_dying_cpu);
		ipi_cpuhp_done = 1;
	}

	return 0;
}

void tachyum_ipi_raise_irq(u64 cpu)
{
	struct ipi_handler *ipi_handler = per_cpu_ptr(&ipi_handlers, cpu);
	u64 type = 0;
	u64 recipient = TACHYUM_IPI_RA_NUMA_DEPS(ipi_handler->ipi_node) |
			TACHYUM_IPI_RA_CORE_DEPS(ipi_handler->ipi_cpu);

	__asm("ipi %0, %1" :: "r"(recipient), "r"(type));
}

static inline void tachyum_ipi_eoi_irq(void)
{
	csr_write(kiend, get_irq_regs()->kisr);
}

void tachyum_handle_ipi(struct pt_regs *regs)
{
#ifdef CONFIG_SMP
	handle_IPI();
#else
	pr_err("Getting IPI message in non SMP build\n");
#endif
	tachyum_ipi_eoi_irq();
}

IRQCHIP_DECLARE(tachyum_ipi, "tachyum,ipi", tachyum_ipi_init);
