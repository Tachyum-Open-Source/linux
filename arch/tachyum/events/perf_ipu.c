// SPDX-License-Identifier: GPL-2.0
/*
 * Performance events Tachyum architecture
 *
 *  Copyright (C) 2024 Tachyum
 */

#include <linux/kernel.h>
#include <asm/csr.h>
#include <linux/perf_event.h>
#include <linux/init.h>
#include <linux/export.h>
#include <linux/pci.h>
#include <linux/ptrace.h>
#include <linux/syscore_ops.h>
#include <linux/sched/clock.h>
#include <linux/kprobes.h>
#include <linux/hardirq.h>
#include <asm/irq.h>

enum ipu_states {
	IPU_ENABLED	= 0,
	IPU_STARTED	= 1,
	IPU_STOPPING	= 2,
	IPU_STOPPED	= 3,

	IPU_MAX_STATES,
};

struct cpu_perf_ipu {
	struct perf_event	*event;
	unsigned long		state[BITS_TO_LONGS(IPU_MAX_STATES)];
};

struct perf_ipu {
	struct pmu pmu;
	u64 max_period;
	struct cpu_perf_ipu __percpu *pcpu;
};

static struct perf_ipu perf_ipu_fetch;
static struct perf_ipu perf_ipu_exec;

enum {
	TACHYUM_KIPU_ESR_BR_INVALID = 0,
	TACHYUM_KIPU_ESR_BR_COND = 1,
	TACHYUM_KIPU_ESR_BR_JMP = 2,
	TACHYUM_KIPU_ESR_BR_JSR = 3,
	TACHYUM_KIPU_ESR_BR_RET = 4,
	TACHYUM_KIPU_ESR_BR_RSV = 5,
	TACHYUM_KIPU_ESR_BR_IJMP = 6,
	TACHYUM_KIPU_ESR_BR_IJSR = 7
};

static const u64 tachyum_esr_br_to_perf_br[8] = {
		[TACHYUM_KIPU_ESR_BR_INVALID] = PERF_BR_UNKNOWN,
		[TACHYUM_KIPU_ESR_BR_COND] = PERF_BR_COND,
		[TACHYUM_KIPU_ESR_BR_JMP] = PERF_BR_UNCOND,
		[TACHYUM_KIPU_ESR_BR_JSR] = PERF_BR_CALL,
		[TACHYUM_KIPU_ESR_BR_RET] = PERF_BR_RET,
		[TACHYUM_KIPU_ESR_BR_RSV] = PERF_BR_UNKNOWN,
		[TACHYUM_KIPU_ESR_BR_IJMP] = PERF_BR_IND,
		[TACHYUM_KIPU_ESR_BR_IJSR] = PERF_BR_IND_CALL
	};

static struct perf_ipu *get_ipu_pmu(int type)
{
	if (perf_ipu_fetch.pmu.type == type)
		return &perf_ipu_fetch;
	if (perf_ipu_exec.pmu.type == type)
		return &perf_ipu_exec;

	return NULL;
}

/*
 * attr.config is ORed verbatim into the fetch/exec control CSR, so it must be
 * restricted to the event-select fields the PMU exposes via its "format"
 * sysfs attributes. Anything else (MAXCNT, the FE/EE enable, reserved bits)
 * is owned by the driver and a user must not be able to set it.
 */
static u64 ipu_valid_config(const struct perf_ipu *perf_ipu)
{
	if (perf_ipu == &perf_ipu_fetch)
		return TACHYUM_KIPU_FCR_RNDE_MASK  | TACHYUM_KIPU_FCR_CNTMC_MASK |
		       TACHYUM_KIPU_FCR_L3MO_MASK  | TACHYUM_KIPU_FCR_LVL_MASK;

	return TACHYUM_KIPU_ECR_FE_MASK   | TACHYUM_KIPU_ECR_LD_MASK   |
	       TACHYUM_KIPU_ECR_ST_MASK   | TACHYUM_KIPU_ECR_L3MO_MASK |
	       TACHYUM_KIPU_ECR_BRC_MASK  | TACHYUM_KIPU_ECR_BRI_MASK  |
	       TACHYUM_KIPU_ECR_BRD_MASK  | TACHYUM_KIPU_ECR_CNTMC_MASK |
	       TACHYUM_KIPU_ECR_LVL_MASK;
}

int forward_event_to_ipu(struct perf_event *event)
{
	if (!event->attr.precise_ip || event->attr.precise_ip > 2)
		return -EOPNOTSUPP;

	if (!is_sampling_event(event))
		return -EINVAL;

	event->attr.type = perf_ipu_exec.pmu.type;
	//TODO: not implemented yet
	//ipu_branch_hw_config(event);
	return -ENOENT;
}

/*
 * Grouping of IPU events is not possible since IPU can have only
 * one event active at any point in time.
 */
static int validate_group(struct perf_event *event)
{
	struct perf_event *sibling;

	if (event->group_leader == event)
		return 0;

	if (event->group_leader->pmu == event->pmu)
		return -EINVAL;

	for_each_sibling_event(sibling, event->group_leader) {
		if (sibling->pmu == event->pmu)
			return -EINVAL;
	}
	return 0;
}

static int perf_ipu_init(struct perf_event *event)
{
	struct hw_perf_event *hwc = &event->hw;
	struct perf_ipu *perf_ipu;
	u64 config;
	int ret;

	perf_ipu = get_ipu_pmu(event->attr.type);
	if (!perf_ipu)
		return -ENOENT;

	config = event->attr.config;

	if (event->pmu != &perf_ipu->pmu)
		return -ENOENT;

	/* Reject config bits outside the exposed event-select fields. */
	if (config & ~ipu_valid_config(perf_ipu))
		return -EINVAL;

	ret = validate_group(event);
	if (ret)
		return ret;

	if (!hwc->sample_period) {
		pr_info("%s - sample period not provided\n", __func__);
		return -EINVAL;
	}

	/*
	 * hwc->sample_period, ->last_period and ->period_left were already
	 * initialized by the perf core in perf_event_alloc(). Do NOT overwrite
	 * them with attr.sample_period here: for frequency-mode events
	 * (attr.freq set) attr.sample_period aliases attr.sample_freq in a
	 * union, and the core has seeded sample_period to 1 for the frequency
	 * feedback loop to adjust -- clobbering it would turn the requested
	 * frequency into the initial period.
	 */
	hwc->config = config;
	return 0;
}

static int
perf_event_set_period(struct hw_perf_event *hwc, u64 min, u64 max, u64 *hw_period)
{
	s64 left = local64_read(&hwc->period_left);
	s64 period = hwc->sample_period;
	int overflow = 0;

	/*
	 * If we are way outside a reasonable range then just skip forward:
	 */
	if (unlikely(left <= -period)) {
		left = period;
		local64_set(&hwc->period_left, left);
		hwc->last_period = period;
		overflow = 1;
	}

	if (unlikely(left < (s64)min)) {
		left += period;
		local64_set(&hwc->period_left, left);
		hwc->last_period = period;
		overflow = 1;
	}

	/*
	 * If the hw period that triggers the sw overflow is too short
	 * we might hit the irq handler. This biases the results.
	 * Thus we shorten the next-to-last period and set the last
	 * period to the max period.
	 */
	if (left > max) {
		left -= max;
		if (left > max)
			left = max;
		else if (left < min)
			left = min;
	}

	*hw_period = (u64)left;
	return overflow;
}

static int perf_ipu_set_period(struct perf_ipu *perf_ipu,
			       struct hw_perf_event *hwc, u64 *period)
{
	int overflow = perf_event_set_period(hwc, 1 << 8, perf_ipu->max_period, period);
	local64_set(&hwc->prev_count, 0);
	return overflow;
}

static void perf_ipu_event_update(struct perf_ipu *perf_ipu, struct perf_event *event,
					struct hw_perf_event *hwc)
{
	uint64_t prev_raw_count, new_raw_count, oldval;
	int64_t delta;

	do {
		prev_raw_count = local64_read(&hwc->prev_count);
		if (perf_ipu == &perf_ipu_fetch)
			new_raw_count = TACHYUM_KIPU_FSR_CNT_EXTR(csr_read(kipu_fsr)) << 8;
		if (perf_ipu == &perf_ipu_exec)
			new_raw_count = TACHYUM_KIPU_ESR_CNT_EXTR(csr_read(kipu_esr)) << 8;
		oldval = local64_cmpxchg(&hwc->prev_count, prev_raw_count, new_raw_count);
	} while (oldval != prev_raw_count);

	delta = new_raw_count - prev_raw_count;
	if (delta < 0)
		pr_info("%s overflow! prev=%llu next=%llu delta=%d\n", __func__, prev_raw_count, new_raw_count, (int)delta);
	delta &= perf_ipu->max_period;

	local64_add(delta, &event->count);
	local64_sub(delta, &hwc->period_left);
}


static inline void perf_ipu_enable_event(struct perf_ipu *perf_ipu,
					 struct hw_perf_event *hwc, u64 period)
{
	if (perf_ipu == &perf_ipu_fetch) {
		csr_write(kipu_fcr, TACHYUM_KIPU_FCR_MAXCNT_DEPS(period >> 8) |
			TACHYUM_KIPU_FCR_FE_DEPS(1) | hwc->config);
	} else if (perf_ipu == &perf_ipu_exec) {
		csr_write(kipu_ecr, TACHYUM_KIPU_ECR_MAXCNT_DEPS(period >> 8) |
			TACHYUM_KIPU_ECR_EE_DEPS(1) | hwc->config);
	}
}

static inline void perf_ipu_disable_event(struct perf_ipu *perf_ipu,
					  struct hw_perf_event *hwc)
{
	if (perf_ipu == &perf_ipu_fetch)
		csr_write(kipu_fcr, TACHYUM_KIPU_FCR_FE_DEPS(0));
	if (perf_ipu == &perf_ipu_exec)
		csr_write(kipu_ecr, TACHYUM_KIPU_ECR_EE_DEPS(0));
}

/*
 * We cannot restore the ipu pmu state, so we always needs to update
 * the event while stopping it and then reset the state when starting
 * again. Thus, ignoring PERF_EF_RELOAD and PERF_EF_UPDATE flags in
 * perf_ipu_start()/perf_ipu_stop() and instead always do it.
 */
static void perf_ipu_start(struct perf_event *event, int flags)
{
	struct hw_perf_event *hwc = &event->hw;
	struct perf_ipu *perf_ipu = container_of(event->pmu, struct perf_ipu, pmu);
	struct cpu_perf_ipu *pcpu = this_cpu_ptr(perf_ipu->pcpu);
	u64 period;

	if (WARN_ON_ONCE(!(hwc->state & PERF_HES_STOPPED)))
		return;

	WARN_ON_ONCE(!(hwc->state & PERF_HES_UPTODATE));
	hwc->state = 0;

	perf_ipu_set_period(perf_ipu, hwc, &period);

	/*
	 * Set STARTED before enabling the hardware, such that a subsequent IRQ
	 * must observe it.
	 */
	set_bit(IPU_STARTED,    pcpu->state);
	clear_bit(IPU_STOPPING, pcpu->state);
	perf_ipu_enable_event(perf_ipu, hwc, period);

	perf_event_update_userpage(event);
}

static void perf_ipu_stop(struct perf_event *event, int flags)
{
	struct hw_perf_event *hwc = &event->hw;
	struct perf_ipu *perf_ipu = container_of(event->pmu, struct perf_ipu, pmu);
	struct cpu_perf_ipu *pcpu = this_cpu_ptr(perf_ipu->pcpu);
	int stopping;

	if (test_and_set_bit(IPU_STOPPING, pcpu->state))
		return;

	stopping = test_bit(IPU_STARTED, pcpu->state);

	if (!stopping && (hwc->state & PERF_HES_UPTODATE))
		return;

	if (stopping) {
		/*
		 * Set STOPPED before disabling the hardware, such that it
		 * must be visible to IRQs the moment we clear the EN bit,
		 * at which point we can generate an !VALID sample which
		 * we need to consume.
		 */
		set_bit(IPU_STOPPED, pcpu->state);
		perf_ipu_disable_event(perf_ipu, hwc);
		/*
		 * Clear STARTED after disabling the hardware; if it were
		 * cleared before an IRQ hitting after the clear but before
		 * clearing the EN bit might think it a spurious IRQ and not
		 * handle it.
		 *
		 * Clearing it after, however, creates the problem of the IRQ
		 * handler seeing STARTED but not having a valid sample.
		 */
		clear_bit(IPU_STARTED, pcpu->state);
		WARN_ON_ONCE(hwc->state & PERF_HES_STOPPED);
		hwc->state |= PERF_HES_STOPPED;
	}

	if (hwc->state & PERF_HES_UPTODATE)
		return;

	/*
	 * Clear valid bit to not count rollovers on update, rollovers
	 * are only updated in the irq handler.
	 */

	perf_ipu_event_update(perf_ipu, event, hwc);
	hwc->state |= PERF_HES_UPTODATE;
}

static int perf_ipu_add(struct perf_event *event, int flags)
{
	struct perf_ipu *perf_ipu = container_of(event->pmu, struct perf_ipu, pmu);
	struct cpu_perf_ipu *pcpu = this_cpu_ptr(perf_ipu->pcpu);

	if (test_and_set_bit(IPU_ENABLED, pcpu->state))
		return -ENOSPC;

	event->hw.state = PERF_HES_UPTODATE | PERF_HES_STOPPED;

	pcpu->event = event;

	if (flags & PERF_EF_START)
		perf_ipu_start(event, PERF_EF_RELOAD);

	return 0;
}

static void perf_ipu_del(struct perf_event *event, int flags)
{
	struct perf_ipu *perf_ipu = container_of(event->pmu, struct perf_ipu, pmu);
	struct cpu_perf_ipu *pcpu = this_cpu_ptr(perf_ipu->pcpu);

	if (!test_and_clear_bit(IPU_ENABLED, pcpu->state))
		return;

	perf_ipu_stop(event, PERF_EF_UPDATE);

	pcpu->event = NULL;

	perf_event_update_userpage(event);
}

static void perf_ipu_read(struct perf_event *event)
{
}

/* cli configuration attributes */
static_assert(TACHYUM_KIPU_FCR_RNDE_SHIFT == 57 && TACHYUM_KIPU_FCR_RNDE_LEN == 1);
static_assert(TACHYUM_KIPU_FCR_CNTMC_SHIFT == 58 && TACHYUM_KIPU_FCR_CNTMC_LEN == 1);
static_assert(TACHYUM_KIPU_FCR_L3MO_SHIFT == 59 && TACHYUM_KIPU_FCR_L3MO_LEN == 1);
static_assert(TACHYUM_KIPU_FCR_LVL_SHIFT == 60 && TACHYUM_KIPU_FCR_LVL_LEN == 4);

PMU_FORMAT_ATTR(fcr_rnde, "config:57");
PMU_FORMAT_ATTR(fcr_cntmc, "config:58");
PMU_FORMAT_ATTR(fcr_l3mo, "config:59");
PMU_FORMAT_ATTR(fcr_lvl, "config:60-63");

/* ipu fetch */
static struct attribute *fetch_attrs[] = {
	&format_attr_fcr_rnde.attr,
	&format_attr_fcr_cntmc.attr,
	&format_attr_fcr_l3mo.attr,
	&format_attr_fcr_lvl.attr,
	NULL
};

static struct attribute_group group_fetch_attr = {
	.name = "format",
	.attrs = fetch_attrs
};

static struct attribute *attrs_empty[] = {
	NULL,
};

static struct attribute_group empty_caps_group = {
	.name = "caps",
	.attrs = attrs_empty,
};

static const struct attribute_group *fetch_attr_groups[] = {
	&group_fetch_attr,
	&empty_caps_group,
	NULL,
};

static struct perf_ipu perf_ipu_fetch = {
	.pmu = {
		.task_ctx_nr	= perf_hw_context,
		.event_init	= perf_ipu_init,
		.add		= perf_ipu_add,
		.del		= perf_ipu_del,
		.start		= perf_ipu_start,
		.stop		= perf_ipu_stop,
		.read		= perf_ipu_read,
		.capabilities	= PERF_PMU_CAP_NO_EXCLUDE,
	},
	.max_period		= 0xFFFFFF00
};

/* ipu exec */
static_assert(TACHYUM_KIPU_ECR_FE_SHIFT == 49 && TACHYUM_KIPU_ECR_FE_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_LD_SHIFT == 50 && TACHYUM_KIPU_ECR_LD_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_ST_SHIFT == 51 && TACHYUM_KIPU_ECR_ST_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_L3MO_SHIFT == 52 && TACHYUM_KIPU_ECR_L3MO_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_BRC_SHIFT == 53 && TACHYUM_KIPU_ECR_BRC_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_BRI_SHIFT == 54 && TACHYUM_KIPU_ECR_BRI_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_BRD_SHIFT == 55 && TACHYUM_KIPU_ECR_BRD_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_CNTMC_SHIFT == 58 && TACHYUM_KIPU_ECR_CNTMC_LEN == 1);
static_assert(TACHYUM_KIPU_ECR_LVL_SHIFT == 60 && TACHYUM_KIPU_ECR_LVL_LEN == 4);

PMU_FORMAT_ATTR(ecr_fe, "config:49");
PMU_FORMAT_ATTR(ecr_ld, "config:50");
PMU_FORMAT_ATTR(ecr_st, "config:51");
PMU_FORMAT_ATTR(ecr_l3mo, "config:52");
PMU_FORMAT_ATTR(ecr_brc, "config:53");
PMU_FORMAT_ATTR(ecr_bri, "config:54");
PMU_FORMAT_ATTR(ecr_brd, "config:55");
PMU_FORMAT_ATTR(ecr_cntmc, "config:58");
PMU_FORMAT_ATTR(ecr_lvl, "config:60-63");

static struct attribute *exec_attrs[] = {
	&format_attr_ecr_fe.attr,
	&format_attr_ecr_ld.attr,
	&format_attr_ecr_st.attr,
	&format_attr_ecr_l3mo.attr,
	&format_attr_ecr_brc.attr,
	&format_attr_ecr_bri.attr,
	&format_attr_ecr_brd.attr,
	&format_attr_ecr_cntmc.attr,
	&format_attr_ecr_lvl.attr,
	NULL
};

static struct attribute_group group_exec_attr = {
	.name = "format",
	.attrs = exec_attrs
};

static const struct attribute_group *exec_attr_groups[] = {
	&group_exec_attr,
	&empty_caps_group,
	NULL,
};

static struct perf_ipu perf_ipu_exec = {
	.pmu = {
		.task_ctx_nr	= perf_hw_context,
		.event_init	= perf_ipu_init,
		.add		= perf_ipu_add,
		.del		= perf_ipu_del,
		.start		= perf_ipu_start,
		.stop		= perf_ipu_stop,
		.read		= perf_ipu_read,
		.capabilities	= PERF_PMU_CAP_NO_EXCLUDE,
	},
	.max_period		= 0xFFFFFF00
};

static void append_raw_value(u64 **p, const char *name, uint64_t value)
{
	u8 *key = (u8 *)*p;

	**p = 0;
	for (int i=0; i<7 && name[i]; i++)
		key[i] = name[i];
	(*p)++;
	**p = value;
	(*p)++;
}

/**
 * Get a page size according to value of PGSZ in KIPU_ESR
 */
static u64 get_page_size(u32 val)
{
	// base page  000    001         010   011    100        101        110        111
	// 4KB        4KB    64KB (res)  2MB   1GB    reserved   reserved   reserved   reserved
	// 64KB       64KB   2MB         32MB  512MB  16GB (res) reserved   reserved   reserved
#if CONFIG_TACHYUM_BASE_PAGE == 4
	if (val == 0)
		return SZ_4K;
	else if (val == 1)
		return SZ_64K;
	else if (val == 2)
		return SZ_2M;
	else if (val == 3)
		return SZ_1G;
#elif CONFIG_TACHYUM_BASE_PAGE == 64
	if (val == 0)
		return SZ_64K;
	else if (val == 1)
		return SZ_2M;
	else if (val == 2)
		return SZ_32M;
	else if (val == 3)
		return SZ_512M;
	else if (val == 4)
		return SZ_16G;
#else
#error "Unsupported TACHYUM_BASE_PAGE"
#endif
	return 0;
}

static void fill_ipu_fetch_attributes(struct perf_sample_data *data, u64 sample_type, u64 kipu_fsr, u64 address)
{
	if (sample_type & PERF_SAMPLE_ADDR) {
		data->addr = address;
		data->sample_flags |= PERF_SAMPLE_ADDR;
	}

	if ((sample_type & PERF_SAMPLE_PHYS_ADDR) && TACHYUM_KIPU_FSR_PAV_EXTR(kipu_fsr)) {
		data->phys_addr = csr_read(kipu_fpa);
		data->sample_flags |= PERF_SAMPLE_PHYS_ADDR;
	}

	if (sample_type & PERF_SAMPLE_WEIGHT_TYPE) {
		u64 weight = TACHYUM_KIPU_FSR_LAT_EXTR(kipu_fsr);

		if (sample_type & PERF_SAMPLE_WEIGHT)
			data->weight.full = weight;
		else
			data->weight.var1_dw = (u32)weight;
		data->sample_flags |= PERF_SAMPLE_WEIGHT_TYPE;
	}

	if (sample_type & PERF_SAMPLE_DATA_SRC) {
		/*
		 * data_src is uninitialized stack; the code below ORs into
		 * data_src.val, so start from a clean slate. Advertise the
		 * flag here (mirroring the exec path) -- otherwise
		 * perf_prepare_sample() overwrites the value we compute with
		 * PERF_MEM_NA and the whole block is wasted.
		 */
		data->data_src.val = 0;
		data->data_src.mem_op = PERF_MEM_OP_NA;
		data->sample_flags |= PERF_SAMPLE_DATA_SRC;

		/*
		attribute mapping:

		NIPM -> fetch aborted due to NIP Mispredict
		======
		TLB translation: (TODO: we are mapping itlb access to dtlb attribute!)
		  ITLBM = 0 -> iTLB cache hit, set PERF_MEM_TLB_HIT | PERF_MEM_TLB_L1, done
		          1 -> iTLB cache miss, continue // set PERF_MEM_TLB_MISS | PERF_MEM_TLB_L1, continue
		  TLBM  = 0 -> main TLB hit, set PERF_MEM_TLB_HIT | PERF_MEM_TLB_L2, done
		          1 -> main TLB miss, set PERF_MEM_TLB_MISS | PERF_MEM_TLB_L2
		======
		DRAM access:
		  ICM = 0 -> instruction cache hit, PERF_MEM_S(LVL, L1) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L1);
		      = 1 -> instruction cache miss, continue
		  L2M = 0 -> L2 cache hit, PERF_MEM_S(LVL, L2) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L2);
		      = 1 -> L2 cache miss, continue
		  L3M = 0 -> L3 cache hit, PERF_MEM_S(LVL, L2) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L2);
		      = 1 -> L3 cache miss, request data from dram, PERF_MEM_S(LVL, L2) | PERF_MEM_S(LVLNUM, L2);
		*/

		if (!TACHYUM_KIPU_FSR_NIPM_EXTR(kipu_fsr)) {
			// fetch aborted
			data->data_src.mem_dtlb = PERF_MEM_TLB_NA;
			data->data_src.val |= PERF_MEM_S(LVL, NA) | PERF_MEM_S(LVLNUM, NA);
			return;
		}

		if (!TACHYUM_KIPU_FSR_ITLBM_EXTR(kipu_fsr)) {
			/* hit in iTLBM */
			data->data_src.mem_dtlb = PERF_MEM_TLB_L1 | PERF_MEM_TLB_HIT;
		} else if (!TACHYUM_KIPU_FSR_TLBM_EXTR(kipu_fsr)) {
			/* hit in main TLBM */
			data->data_src.mem_dtlb = PERF_MEM_TLB_L2 | PERF_MEM_TLB_HIT;
		} else {
			data->data_src.mem_dtlb = PERF_MEM_TLB_L2 | PERF_MEM_TLB_MISS;
		}

		if (!TACHYUM_KIPU_FSR_ICM_EXTR(kipu_fsr)) {
			/* instruction cache (L1) cache hit */
			data->data_src.val |= PERF_MEM_S(LVL, L1) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L1);
		} else if (!TACHYUM_KIPU_FSR_L2M_EXTR(kipu_fsr)) {
			/* instruction cache (L2) cache hit */
			data->data_src.val |= PERF_MEM_S(LVL, L2) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L2);
		} else if (!TACHYUM_KIPU_FSR_L3M_EXTR(kipu_fsr)) {
			/* instruction cache (L3) cache hit */
			data->data_src.val |= PERF_MEM_S(LVL, L3) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L3);
		} else {
			/* L3 cache miss, request data from dram */
			data->data_src.val |= PERF_MEM_S(LVL, L3) | PERF_MEM_S(LVLNUM, L3);
		}
	}

	if (sample_type & PERF_SAMPLE_CODE_PAGE_SIZE) {
		if (TACHYUM_KIPU_FSR_FC_EXTR(kipu_fsr))
			data->code_page_size = get_page_size(TACHYUM_KIPU_FSR_PGSZ_EXTR(kipu_fsr));
		else
			data->code_page_size = 0;
		data->sample_flags |= PERF_SAMPLE_CODE_PAGE_SIZE;
	}
}

static void
fill_ipu_exec_attributes(struct perf_sample_data *data, u64 sample_type, u64 kipu_emsr)
{
	if ((sample_type & PERF_SAMPLE_ADDR) && TACHYUM_KIPU_EMSR_VAV_EXTR(kipu_emsr)) {
		data->addr = csr_read(kipu_dva);
		data->sample_flags |= PERF_SAMPLE_ADDR;
	}

	if ((sample_type & PERF_SAMPLE_PHYS_ADDR) && TACHYUM_KIPU_EMSR_PAV_EXTR(kipu_emsr)) {
		data->phys_addr = csr_read(kipu_dpa);
		data->sample_flags |= PERF_SAMPLE_PHYS_ADDR;
	}

	if (sample_type & PERF_SAMPLE_DATA_SRC) {
		if (!TACHYUM_KIPU_EMSR_VAV_EXTR(kipu_emsr)) {
			// not valid virtual address - there is no reason to continue
			data->data_src.mem_dtlb = PERF_MEM_TLB_NA;
			data->data_src.mem_op   = PERF_MEM_OP_NA;
			return;
		}
		data->sample_flags |= PERF_SAMPLE_DATA_SRC;

		/* clean base: the levels below are ORed into data_src.val */
		data->data_src.val = 0;

		if (TACHYUM_KIPU_EMSR_LD_EXTR(kipu_emsr))
			data->data_src.mem_op = PERF_MEM_OP_LOAD;
		else if (TACHYUM_KIPU_EMSR_ST_EXTR(kipu_emsr))
			data->data_src.mem_op = PERF_MEM_OP_STORE;
		else
			data->data_src.mem_op = PERF_MEM_OP_NA;

		// XXX support more properties, like Atomic (locked), Uncacheable, IO etc.
		// Also, remote node RAMs in the future

		if (!TACHYUM_KIPU_EMSR_DTLBM_EXTR(kipu_emsr)) {
			/* hit in dTLB */
			data->data_src.mem_dtlb = PERF_MEM_TLB_L1 | PERF_MEM_TLB_HIT;
		} else if (!TACHYUM_KIPU_EMSR_TLBM_EXTR(kipu_emsr)) {
			/* hit in main TLB */
			data->data_src.mem_dtlb = PERF_MEM_TLB_L2 | PERF_MEM_TLB_HIT;
		} else {
			// if me missed on page walk it would be OS handler, but IPU tags only retired instructions
			data->data_src.mem_dtlb = PERF_MEM_TLB_WK | PERF_MEM_TLB_HIT;
		}

		if (!TACHYUM_KIPU_EMSR_DCM_EXTR(kipu_emsr)) {
			/* data cache (L1) cache hit */
			data->data_src.val |= PERF_MEM_S(LVL, L1) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L1);
		} else if (!TACHYUM_KIPU_EMSR_L2M_EXTR(kipu_emsr)) {
			/* L2 cache hit */
			data->data_src.val |= PERF_MEM_S(LVL, L2) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L2);
		} else if (!TACHYUM_KIPU_EMSR_L3M_EXTR(kipu_emsr)) {
			/* L3 cache hit (if presnet in current CPU) */
			data->data_src.val |= PERF_MEM_S(LVL, L3) | PERF_MEM_S(LVL, HIT) | PERF_MEM_S(LVLNUM, L3);
		} else {
			/* L3 cache miss, request data from dram */
			data->data_src.val |= PERF_MEM_S(LVLNUM, RAM);
		}
	}

	/*
	 * Load latency is meaningful only for loads. Test the hardware LD bit
	 * directly rather than data_src.mem_op, which is only populated when
	 * PERF_SAMPLE_DATA_SRC was requested -- reading it otherwise picks up
	 * uninitialized stack.
	 */
	if (TACHYUM_KIPU_EMSR_LD_EXTR(kipu_emsr)) {
		if (sample_type & PERF_SAMPLE_WEIGHT_TYPE) {
			u64 weight = TACHYUM_KIPU_EMSR_LAT_EXTR(kipu_emsr);

			if (sample_type & PERF_SAMPLE_WEIGHT)
				data->weight.full = weight;
			else
				data->weight.var1_dw = (u32)weight;
			data->sample_flags |= PERF_SAMPLE_WEIGHT_TYPE;
		}
	}
}

static void fill_ipu_exec_stack(struct perf_sample_data *data, struct perf_event *event, u64 kipu_esr, u64 address)
{
	if (event->attr.sample_type & PERF_SAMPLE_BRANCH_STACK) {
		struct cpu_hw_events *cpuc = tachyum_this_cpu_hw_events();
		struct perf_branch_entry *br = cpuc->br_entries;
		u64 brtype = TACHYUM_KIPU_ESR_BR_EXTR(kipu_esr);

		if (brtype == TACHYUM_KIPU_ESR_BR_INVALID || brtype == TACHYUM_KIPU_ESR_BR_RSV)
			return;

		cpuc->br_stack.nr = 0;
		cpuc->br_stack.hw_idx = -1;

		/* branching entry */
		perf_clear_branch_entry_bitfields(br);
		br->from = address;
		br->to = csr_read(kipu_brt);

		if (brtype == TACHYUM_KIPU_ESR_BR_COND || brtype == TACHYUM_KIPU_ESR_BR_RET || brtype == TACHYUM_KIPU_ESR_BR_IJMP || brtype == TACHYUM_KIPU_ESR_BR_IJSR)
		{
			br->mispred = TACHYUM_KIPU_ESR_BM_EXTR(kipu_esr);
			br->predicted = !br->mispred;
		}

		br->type = tachyum_esr_br_to_perf_br[brtype & 7];
		/* TODO: cpu should pass speculative execution info (speculative? took right path?) */
		br->spec = PERF_BR_SPEC_NA;
		br++;
		cpuc->br_stack.nr++;

		/* basic block entry - synthetic LBR record for autofdo */
		perf_clear_branch_entry_bitfields(br);
		br->from = csr_read(kipu_pbrt);
		br->to = br->from;
		br->spec = PERF_BR_SPEC_NA;
		br++;
		cpuc->br_stack.nr++;

		if (cpuc->br_stack.nr > 0)
			perf_sample_save_brstack(data, event, (struct perf_branch_stack *)&cpuc->br_stack, NULL);
	}
}

static int perf_ipu_handle_irq(struct perf_ipu *perf_ipu, struct pt_regs *regs)
{
	struct cpu_perf_ipu *pcpu = this_cpu_ptr(perf_ipu->pcpu);
	struct perf_event *event;
	struct hw_perf_event *hwc;
	struct perf_sample_data data;
	struct perf_raw_record raw;
	u64 raw_status_bytes[32];
	u64 address = 0;
	u64 period = 0;
	u64 local_kipu_fsr, local_kipu_esr, local_kipu_emsr;
	u64 save_pc;

	/* check in which IPU the IRQ originated */
	if (perf_ipu == &perf_ipu_fetch) {
		local_kipu_fsr = csr_read(kipu_fsr);
		if (!(local_kipu_fsr & TACHYUM_KIPU_FSR_FV_MASK))
			return 0;

		address = csr_read(kipu_fva);
	} else if (perf_ipu == &perf_ipu_exec) {
		local_kipu_esr = csr_read(kipu_esr);
		if (!(local_kipu_esr & TACHYUM_KIPU_ESR_EV_MASK))
			return 0;

		local_kipu_emsr = csr_read(kipu_emsr);
		address = csr_read(kipu_eva);
	} else
		pr_info("%s - perf_ipu not set in req handler\n", __func__); // XXX this shoudl most likely be BUG_ON

	if (!pcpu || !pcpu->event) // XXX probably BUG_ON as well
		return 1;

	event = pcpu->event;
	hwc = &event->hw;
	perf_ipu_event_update(perf_ipu, event, hwc);
	perf_sample_data_init(&data, 0, hwc->last_period);

	/* fill perf data attributes */
	if (perf_ipu == &perf_ipu_fetch) {
		fill_ipu_fetch_attributes(&data, event->attr.sample_type, local_kipu_fsr, address);
	} else if (perf_ipu == &perf_ipu_exec) {
		fill_ipu_exec_attributes(&data, event->attr.sample_type, local_kipu_emsr);
		fill_ipu_exec_stack(&data, event, local_kipu_esr, address);
	}

	if (!perf_ipu_set_period(perf_ipu, hwc, &period)) {
		perf_ipu_enable_event(perf_ipu, hwc, period);
		perf_event_update_userpage(event);
		return 1;
	}

	if (event->attr.sample_type & PERF_SAMPLE_RAW) {
		uint64_t *p = raw_status_bytes;

		if (perf_ipu == &perf_ipu_fetch) {
			append_raw_value(&p, "kipufcr", csr_read(kipu_fcr));
			append_raw_value(&p, "kipufsr", local_kipu_fsr);
			append_raw_value(&p, "kipufva", address);
			append_raw_value(&p, "kipufpa", csr_read(kipu_fpa));
		} else if (perf_ipu == &perf_ipu_exec) {
			append_raw_value(&p, "kipuecr",  csr_read(kipu_ecr));
			append_raw_value(&p, "kipuesr",  local_kipu_esr);
			append_raw_value(&p, "kipuemsr", local_kipu_emsr);
			append_raw_value(&p, "kipueva",  address);
			if (local_kipu_emsr & TACHYUM_KIPU_EMSR_VAV_MASK)
				append_raw_value(&p, "kipudva",  csr_read(kipu_dva));
			if (local_kipu_emsr & TACHYUM_KIPU_EMSR_PAV_MASK)
				append_raw_value(&p, "kipudpa",  csr_read(kipu_dpa));
			append_raw_value(&p, "kipubrt",  csr_read(kipu_brt));
			append_raw_value(&p, "pc", regs->pc);
		}

		raw = (struct perf_raw_record){
			.frag = {
				.size = (p - raw_status_bytes) * sizeof(u64),
				.data = &raw_status_bytes,
			},
		};
		perf_sample_save_raw_data(&data, &raw);
	}
	/* override the sample address with kipu_fva / kipu_eva */
	save_pc = regs->pc;
	regs->pc = address;

	if (perf_event_overflow(event, &data, regs))
		perf_ipu_stop(event, 0);
	else
		perf_ipu_enable_event(perf_ipu, hwc, period);
	perf_event_update_userpage(event);

	/* return to original value */
	regs->pc = save_pc;
	return 1;
}

void tachyum_perf_ipu_irq(struct pt_regs *regs)
{
	u64 stamp = sched_clock();

	if (perf_ipu_handle_irq(&perf_ipu_exec, regs)) {
		perf_sample_event_took(sched_clock() - stamp);
		csr_write(kipu_esr, 0);
	} else if (perf_ipu_handle_irq(&perf_ipu_fetch, regs)) {
		perf_sample_event_took(sched_clock() - stamp);
		csr_write(kipu_fsr, 0);
	} else
		pr_info("%s - Unhandled IPU interrupt!\n", __func__);
	csr_write(kiend, regs->kisr);
}
NOKPROBE_SYMBOL(tachyum_perf_ipu_irq);

static __init int perf_ipu_pmu_init(struct perf_ipu *perf_ipu, char *name)
{
	struct cpu_perf_ipu __percpu *pcpu;
	int ret;

	pcpu = alloc_percpu(struct cpu_perf_ipu);
	if (!pcpu)
		return -ENOMEM;

	perf_ipu->pcpu = pcpu;

	ret = perf_pmu_register(&perf_ipu->pmu, name, -1);
	if (ret) {
		perf_ipu->pcpu = NULL;
		free_percpu(pcpu);
	}

	return ret;
}

static __init int perf_ipu_fetch_init(void)
{
	int ret;

	perf_ipu_fetch.pmu.attr_groups = fetch_attr_groups;
	ret = perf_ipu_pmu_init(&perf_ipu_fetch, "ipu_fetch");
	if (ret)
		return ret;

	perf_ipu_exec.pmu.attr_groups = exec_attr_groups;
	ret = perf_ipu_pmu_init(&perf_ipu_exec, "ipu_exec");
	if (ret) {
		/*
		 * ipu_fetch registered above; perf_ipu_pmu_init() already
		 * released ipu_exec's own resources on failure, so only the
		 * fetch PMU needs rolling back here.
		 */
		perf_pmu_unregister(&perf_ipu_fetch.pmu);
		free_percpu(perf_ipu_fetch.pcpu);
		perf_ipu_fetch.pcpu = NULL;
		return ret;
	}
	return 0;
}

static int ipu_starting_cpu(unsigned int cpu)
{
	return 0;
}

static int ipu_dying_cpu(unsigned int cpu)
{
	return 0;
}

static __init int tachyum_ipu_init(void)
{
	int ret;

	/*
	 * ipu_starting_cpu will be called from core on
	 * all online cpus.
	 */
	ret = cpuhp_setup_state(CPUHP_AP_PERF_TACHYUM_IPU_STARTING,
		"perf/tachyum/ipu:starting",
		ipu_starting_cpu,
		ipu_dying_cpu);
	if (ret)
		return ret;

	/*
	 * perf_ipu_fetch_init() rolls back its own PMU registrations on
	 * failure, so there is nothing to unregister here -- doing so would
	 * unregister a PMU that was never (successfully) registered.
	 */
	ret = perf_ipu_fetch_init();
	if (ret)
		cpuhp_remove_state(CPUHP_AP_PERF_TACHYUM_IPU_STARTING);

	return ret;
}

device_initcall(tachyum_ipu_init);

/* experimental ipu exec branch filtering,
   we have only RET (return), DIR (direct jump/call), IND (indirect jump/call),
   no way to differentiate jump/call

#define LBR_IGNORE 0
#define LBR_NOT_SUPP -1

static const int lbr_select_map[PERF_SAMPLE_BRANCH_MAX_SHIFT] = {
	[PERF_SAMPLE_BRANCH_USER_SHIFT]		= LBR_IGNORE,
	[PERF_SAMPLE_BRANCH_KERNEL_SHIFT]	= LBR_IGNORE,
	[PERF_SAMPLE_BRANCH_HV_SHIFT]		= LBR_IGNORE,
	[PERF_SAMPLE_BRANCH_ANY_SHIFT]		= TACHYUM_KIPU_EBSR_DIR_DEPS(1) | TACHYUM_KIPU_EBSR_IND_DEPS(1) | TACHYUM_KIPU_EBSR_RET_DEPS(1),
	[PERF_SAMPLE_BRANCH_ANY_CALL_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_ANY_RETURN_SHIFT]	= TACHYUM_KIPU_EBSR_RET_DEPS(1),
	[PERF_SAMPLE_BRANCH_IND_CALL_SHIFT]	= TACHYUM_KIPU_EBSR_IND_DEPS(1),
	[PERF_SAMPLE_BRANCH_ABORT_TX_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_IN_TX_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_NO_TX_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_COND_SHIFT]		= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_CALL_STACK_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_IND_JUMP_SHIFT]	= TACHYUM_KIPU_EBSR_IND_DEPS(1),
	[PERF_SAMPLE_BRANCH_CALL_SHIFT]		= TACHYUM_KIPU_EBSR_DIR_DEPS(1),
	[PERF_SAMPLE_BRANCH_NO_FLAGS_SHIFT]	= LBR_NOT_SUPP,
	[PERF_SAMPLE_BRANCH_NO_CYCLES_SHIFT]	= LBR_NOT_SUPP,
};

static int ipu_branch_hw_config(struct perf_event *event)
{
	struct hw_perf_event_extra *reg = &event->hw.branch_reg;
	u64 br_type = event->attr.branch_sample_type;
	u64 mask = 0, v;
	int i;

	reg->reg = mask;
	mask = 0;

	for (i = 0; i < PERF_SAMPLE_BRANCH_MAX_SHIFT; i++) {
		if (!(br_type & BIT_ULL(i)))
			continue;

		v = lbr_select_map[i];
		if (v == -1)
			return -EOPNOTSUPP;

		mask |= v;
	}

	reg->config = mask;
	return 0;
}
*/
