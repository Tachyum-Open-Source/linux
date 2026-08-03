/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2024 Tachyum, Inc
 */

/*
 * CSR modification macros
 */
#define csr_deps_begin(reg) \
	do { \
		old_value = csr_read(reg); \
		new_value = old_value; \
	} while (0)

#define csr_modify(output, TACHYUM_REG_FIELD, value) \
	do { \
		output &= ~TACHYUM_REG_FIELD ## _MASK; \
		output |= TACHYUM_REG_FIELD ## _DEPS(value); \
	} while (0)

#define csr_modify_percpu(var, TACHYUM_REG_FIELD, value) \
	do { \
		__this_cpu_and(var, ~TACHYUM_REG_FIELD ## _MASK); \
		__this_cpu_or(var, TACHYUM_REG_FIELD ## _DEPS(value)); \
	} while (0)

#define csr_deps_modify(reg, TACHYUM_REG_FIELD, value) \
		csr_modify(new_value, TACHYUM_REG_FIELD, value)

#define csr_deps_end(reg) \
	do { \
		if (new_value != old_value) \
			csr_write(reg, new_value); \
	} while (0)

#define csr_deps(reg, TACHYUM_REG_FIELD, value) \
	do { \
		csr_deps_begin(reg); \
		csr_deps_modify(reg, TACHYUM_REG_FIELD, value); \
		csr_deps_end(reg); \
	} while (0)

#define TACHYUM_PMU_FIXED_CTR_0_ID 0
#define TACHYUM_PMU_FIXED_CTR_1_ID 1
#define TACHYUM_PMU_FIXED_CTR_2_ID 2
#define TACHYUM_PMU_FIXED_CTR_LAST TACHYUM_PMU_FIXED_CTR_2_ID

#define TACHYUM_PMU_CTR_0_ID 3
#define TACHYUM_PMU_CTR_1_ID 4
#define TACHYUM_PMU_CTR_2_ID 5
#define TACHYUM_PMU_CTR_3_ID 6
#define TACHYUM_PMU_CTR_LAST TACHYUM_PMU_CTR_3_ID

/*
 * Enabling/disabling whole PMU, PMU should be turned off (no counter enabled)
 * while the configuration is being modified
 */
static inline void tachyum_pmu_hw_unit_enable(bool enable)
{
	struct cpu_hw_events *cpuc = this_cpu_ptr(&cpu_hw_events);

	csr_write(kpmgc, enable ? cpuc->kpmgc : 0);
}

/*
 * Reading/writing counter registers
 */
static inline u64 tachyum_pmu_hw_read_counter(int idx)
{
	switch (idx) {
	case TACHYUM_PMU_FIXED_CTR_0_ID:
		return csr_read(kpmf_ref_clock);
	case TACHYUM_PMU_FIXED_CTR_1_ID:
		return csr_read(kpmf_cpu_cycles);
	case TACHYUM_PMU_FIXED_CTR_2_ID:
		return csr_read(kpmf_instructions);
	case TACHYUM_PMU_CTR_0_ID:
		return csr_read(kpmed0);
	case TACHYUM_PMU_CTR_1_ID:
		return csr_read(kpmed1);
	case TACHYUM_PMU_CTR_2_ID:
		return csr_read(kpmed2);
	case TACHYUM_PMU_CTR_3_ID:
		return csr_read(kpmed3);
	default:
		WARN_ON_ONCE(1);
		return -EINVAL;
	}
}

static inline void tachyum_pmu_hw_write_counter(int idx, u64 val)
{
	WARN_ON_ONCE(val > TACHYUM_COUNTER_MAX_PERIOD);

	switch (idx) {
	case TACHYUM_PMU_FIXED_CTR_0_ID:
		csr_write(kpmf_ref_clock,  val);
		return;
	case TACHYUM_PMU_FIXED_CTR_1_ID:
		csr_write(kpmf_cpu_cycles, val);
		return;
	case TACHYUM_PMU_FIXED_CTR_2_ID:
		csr_write(kpmf_instructions, val);
		return;
	case TACHYUM_PMU_CTR_0_ID:
		csr_write(kpmed0, val);
		return;
	case TACHYUM_PMU_CTR_1_ID:
		csr_write(kpmed1, val);
		return;
	case TACHYUM_PMU_CTR_2_ID:
		csr_write(kpmed2, val);
		return;
	case TACHYUM_PMU_CTR_3_ID:
		csr_write(kpmed3, val);
		return;
	default:
		WARN_ON_ONCE(1);
	}
}


/*
 * Counter configuration - event selection and execution level filtering
 */
static inline void tachyum_pmu_hw_configure(unsigned int idx, unsigned int event_id,
                                            unsigned int execution_filter, bool int_ovf)
{
	uint64_t old_value;
	uint64_t new_value;

	switch (idx) {
	case TACHYUM_PMU_FIXED_CTR_0_ID:
		WARN_ON_ONCE(event_id != ref_time_fixed);
		csr_deps(kpmfc, TACHYUM_KPMFC_INTE0, int_ovf);
		csr_deps(kpmfc, TACHYUM_KPMFC_LVL0,  execution_filter);
		break;
	case TACHYUM_PMU_FIXED_CTR_1_ID:
		WARN_ON_ONCE(event_id != cpu_ticks_fixed);
		csr_deps(kpmfc, TACHYUM_KPMFC_INTE1, int_ovf);
		csr_deps(kpmfc, TACHYUM_KPMFC_LVL1, execution_filter);
		break;
	case TACHYUM_PMU_FIXED_CTR_2_ID:
		WARN_ON_ONCE(event_id != retired_instructions_fixed);
		csr_deps(kpmfc, TACHYUM_KPMFC_INTE2, int_ovf);
		csr_deps(kpmfc, TACHYUM_KPMFC_LVL2, execution_filter);
		break;

	case TACHYUM_PMU_CTR_0_ID:
		csr_deps_begin(kpmec0);
		csr_deps_modify(kpmec0, TACHYUM_xPMEC_LVL,  execution_filter);
		csr_deps_modify(kpmec0, TACHYUM_xPMEC_MS,   TACHYUM_EVENT_ID_MS(event_id));
		csr_deps_modify(kpmec0, TACHYUM_xPMEC_ES,   TACHYUM_EVENT_ID_ES(event_id));
		csr_deps_modify(kpmec0, TACHYUM_xPMEC_INTE, int_ovf);
		csr_deps_end(kpmec0);
		break;
	case TACHYUM_PMU_CTR_1_ID:
		csr_deps_begin(kpmec1);
		csr_deps_modify(kpmec1, TACHYUM_xPMEC_LVL, execution_filter);
		csr_deps_modify(kpmec1, TACHYUM_xPMEC_MS, TACHYUM_EVENT_ID_MS(event_id));
		csr_deps_modify(kpmec1, TACHYUM_xPMEC_ES, TACHYUM_EVENT_ID_ES(event_id));
		csr_deps_modify(kpmec1, TACHYUM_xPMEC_INTE, int_ovf);
		csr_deps_end(kpmec1);
		break;
	case TACHYUM_PMU_CTR_2_ID:
		csr_deps_begin(kpmec2);
		csr_deps_modify(kpmec2, TACHYUM_xPMEC_LVL, execution_filter);
		csr_deps_modify(kpmec2, TACHYUM_xPMEC_MS, TACHYUM_EVENT_ID_MS(event_id));
		csr_deps_modify(kpmec2, TACHYUM_xPMEC_ES, TACHYUM_EVENT_ID_ES(event_id));
		csr_deps_modify(kpmec2, TACHYUM_xPMEC_INTE, int_ovf);
		csr_deps_end(kpmec2);
		break;
	case TACHYUM_PMU_CTR_3_ID:
		csr_deps_begin(kpmec3);
		csr_deps_modify(kpmec3, TACHYUM_xPMEC_LVL, execution_filter);
		csr_deps_modify(kpmec3, TACHYUM_xPMEC_MS, TACHYUM_EVENT_ID_MS(event_id));
		csr_deps_modify(kpmec3, TACHYUM_xPMEC_ES, TACHYUM_EVENT_ID_ES(event_id));
		csr_deps_modify(kpmec3, TACHYUM_xPMEC_INTE, int_ovf);
		csr_deps_end(kpmec3);
		break;
	default:
		WARN_ON_ONCE(1);
	}
}

/*
 * switch enabled/disabled state of a PMU counter
 */
static inline void tachyum_pmu_hw_counter_toggle(int idx, bool enable)
{
	struct cpu_hw_events *cpuc = this_cpu_ptr(&cpu_hw_events);

	switch (idx) {
	case TACHYUM_PMU_FIXED_CTR_0_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_FCEN0, enable);
		break;
	case TACHYUM_PMU_FIXED_CTR_1_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_FCEN1, enable);
		break;
	case TACHYUM_PMU_FIXED_CTR_2_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_FCEN2, enable);
		break;
	case TACHYUM_PMU_CTR_0_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_ECEN0, enable);
		break;
	case TACHYUM_PMU_CTR_1_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_ECEN1, enable);
		break;
	case TACHYUM_PMU_CTR_2_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_ECEN2, enable);
		break;
	case TACHYUM_PMU_CTR_3_ID:
		csr_modify(cpuc->kpmgc, TACHYUM_KPMGC_ECEN3, enable);
		break;
	default:
		WARN_ON_ONCE(1);
	}
}

/*
 * set initial value and enable counting
 */
static inline void tachyum_pmu_hw_counter_start(int idx, uint64_t initial_value)
{
	tachyum_pmu_hw_write_counter(idx, initial_value);
	tachyum_pmu_hw_counter_toggle(idx, true);
}

/*
 * Get single numeric representation of which counters have overflowed,
 * overflow bits are cleared after calling this function
 */
static inline int tachyum_pmu_hw_get_overflows(void)
{
	int aux;
	u64 kpmgs = csr_read(kpmgs);

	kpmgs &= TACHYUM_KPMGS_FOVF0_DEPS(1) | TACHYUM_KPMGS_FOVF1_DEPS(1) | TACHYUM_KPMGS_FOVF2_DEPS(1) |
		TACHYUM_KPMGS_EOVF0_DEPS(1) | TACHYUM_KPMGS_EOVF1_DEPS(1) | TACHYUM_KPMGS_EOVF2_DEPS(1) |
		TACHYUM_KPMGS_EOVF3_DEPS(1);

	if (!kpmgs)
		return 0;

	/* RW1R - write 1 to reset - clear all overflows */
	csr_write(kpmgs, kpmgs);

	aux  = TACHYUM_KPMGS_FOVF0_EXTR(kpmgs) << 0;
	aux |= TACHYUM_KPMGS_FOVF1_EXTR(kpmgs) << 1;
	aux |= TACHYUM_KPMGS_FOVF2_EXTR(kpmgs) << 2;

	aux |= TACHYUM_KPMGS_EOVF0_EXTR(kpmgs) << 3;
	aux |= TACHYUM_KPMGS_EOVF1_EXTR(kpmgs) << 4;
	aux |= TACHYUM_KPMGS_EOVF2_EXTR(kpmgs) << 5;
	aux |= TACHYUM_KPMGS_EOVF3_EXTR(kpmgs) << 6;

	return aux;
}

#undef csr_deps_begin
#undef csr_modify
#undef csr_modify_percpu
#undef csr_deps_modify
#undef csr_deps_end
#undef csr_deps
