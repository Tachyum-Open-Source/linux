/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (C) 2024 Tachyum, Inc
 */

static inline void tachyum_pmu_disable_irq(void)
{
    // XXX why we need to read it?
	// IRQL (seems like the only other field besides EN) is a global parameter,
	// which can be remembered on SW side.
	csr_write(kperfc, csr_read(kperfc) & ~(TACHYUM_xPERFC_PMU_EN_MASK));
}

static inline void tachyum_pmu_enable_irq(void)
{
	csr_write(kperfc, csr_read(kperfc) | TACHYUM_xPERFC_PMU_EN_MASK);
}

static inline void tachyum_ipu_enable_irq(void)
{
	csr_write(kperfc, csr_read(kperfc) | TACHYUM_xPERFC_IPU_EN_MASK);
}

static int tachyum_pmu_starting_cpu(unsigned int cpu)
{
	/* Disable all counters */
	csr_write(kpmgc, 0);

	/* Disable interrupts and reset execution level for fixed counters */
	csr_write(kpmfc, 0);

	/* Reset fixed counters value */
	for (unsigned int ctr = TACHYUM_PMU_FIXED_CTR_0_ID; ctr <= TACHYUM_PMU_FIXED_CTR_LAST; ctr++)
		tachyum_pmu_hw_write_counter(ctr, 0);

	/* Reset configurable counters value */
	for (unsigned int ctr = TACHYUM_PMU_CTR_0_ID; ctr <= TACHYUM_PMU_CTR_LAST; ctr++)
		tachyum_pmu_hw_write_counter(ctr, 0);

	/* Reset counter overflows */
	/* Values in reserved/undefined fields are simply ignored by HW. */
	csr_write(kpmgs,  ~0UL);

	/* Finally reset configurable counters configuration */
	csr_write(kpmec0, 0);
	csr_write(kpmec1, 0);
	csr_write(kpmec2, 0);
	csr_write(kpmec3, 0);

	/* Disable EN, set IRQL for both PMU and IPU*/
	csr_write(kperfc, TACHYUM_IRQL_DEFAULT | (TACHYUM_IRQL_DEFAULT << 32));

	/* FIXME: XXX we probably don't need to enable it just because. Maybe only when PMU is actually runnning? */
	tachyum_pmu_enable_irq();
	tachyum_ipu_enable_irq();
	return 0;
}

static int tachyum_pmu_dying_cpu(unsigned int cpu)
{
	tachyum_pmu_disable_irq();
	return 0;
}

static int tachyum_pmu_init_hotplug(void)
{
	return cpuhp_setup_state(CPUHP_AP_PERF_TACHYUM_ONLINE, "perf/tachyum/pmu:online",
				tachyum_pmu_starting_cpu,
				tachyum_pmu_dying_cpu);
}
