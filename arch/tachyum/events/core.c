// SPDX-License-Identifier: GPL-2.0
/*
 * Perf_events support for TACHYUM platforms.
 * Copyright (C) 2021 Tachyum, Inc.
 *
 */

#include <linux/kprobes.h>
#include <linux/kernel.h>
#include <linux/kdebug.h>
#include <linux/mutex.h>
#include <linux/bitmap.h>
#include <linux/irq.h>
#include <linux/perf_event.h>
#include <linux/atomic.h>
#include <linux/of.h>
#include <linux/sched/clock.h>
#include <asm/irq.h>

static const struct tachyum_pmu *tachyum_pmu __read_mostly;
static DEFINE_PER_CPU(struct cpu_hw_events, cpu_hw_events);

#include "perf_source.h"
#include "perf_hw.h"
#include "perf_hotplug.h"

struct cpu_hw_events* tachyum_this_cpu_hw_events(void)
{
	return this_cpu_ptr(&cpu_hw_events);
}

/*
 * Tachyum Prodigy-1 Performance Monitor:
 */
static __read_mostly const int prodigy1_perfmon_event_map[PERF_COUNT_HW_MAX] =
{
	[PERF_COUNT_HW_CPU_CYCLES]		= cpu_ticks_fixed,
	[PERF_COUNT_HW_REF_CPU_CYCLES]		= ref_time_fixed,
	[PERF_COUNT_HW_INSTRUCTIONS]		= retired_instructions_fixed,
	[PERF_COUNT_HW_CACHE_REFERENCES]	= dcache_access,
	[PERF_COUNT_HW_CACHE_MISSES]		= dcache_access_miss,
	[PERF_COUNT_HW_BRANCH_INSTRUCTIONS]	= be_retired_br,
	[PERF_COUNT_HW_BRANCH_MISSES]		= be_retired_br_mispred,
	[PERF_COUNT_HW_STALLED_CYCLES_FRONTEND]	= fe_stall,
	[PERF_COUNT_HW_STALLED_CYCLES_BACKEND]	= be_sch_stall,
};

static int
tachyum_map_hw_event(u64 config)
{
	if (config >= PERF_COUNT_HW_MAX)
		return -EINVAL;

	return prodigy1_perfmon_event_map[config];
}

#define C(_x) PERF_COUNT_HW_CACHE_##_x
static __read_mostly const int tachyum_hw_cache_event_ids_prodigy1
				[PERF_COUNT_HW_CACHE_MAX]
				[PERF_COUNT_HW_CACHE_OP_MAX]
				[PERF_COUNT_HW_CACHE_RESULT_MAX] = {
	[C(L1D)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = dcache_load,
			[C(RESULT_MISS)]   = dcache_load_miss_unique,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = dcache_store,
			[C(RESULT_MISS)]   = dcache_store_miss_unique,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = dcache_pfetch,
			[C(RESULT_MISS)]   = dcache_pfetch_miss,
		},
	},
	[C(L1I)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = fe_icache_accesses,
			[C(RESULT_MISS)]   = fe_icache_miss
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = fe_icache_l2_prefetch,
			[C(RESULT_MISS)]   = fe_icache_prefetch_miss,
		},
	},
	[C(LL)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = l2cache_accesses,
			[C(RESULT_MISS)]   = l2cache_access_misses,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = 0,
			[C(RESULT_MISS)]   = 0,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = 0,
			[C(RESULT_MISS)]   = 0,
		},
	},
	[C(DTLB)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = dcache_load,
			[C(RESULT_MISS)]   = dcache_dtlb_load_c1_miss,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = dcache_store,
			[C(RESULT_MISS)]   = dcache_dtlb_store_c1_miss,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = 0,
			[C(RESULT_MISS)]   = 0,
		},
	},
	[C(ITLB)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = fe_icache_accesses,
			[C(RESULT_MISS)]   = fe_itlb_tlb_request,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
	},
	[C(BPU)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = be_retired_br,
			[C(RESULT_MISS)]   = be_retired_br_mispred,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
	},
	[C(NODE)] = {
		[C(OP_READ)] = {
			[C(RESULT_ACCESS)] = 0,
			[C(RESULT_MISS)]   = 0,
		},
		[C(OP_WRITE)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
		[C(OP_PREFETCH)] = {
			[C(RESULT_ACCESS)] = -1,
			[C(RESULT_MISS)]   = -1,
		},
	},
};

static int tachyum_map_cache_event(u64 config)
{
	u64 cache_id = 0xFF & config;
	u64 op       = 0xFF & (config >> 8);
	u64 result   = 0xFF & (config >> 16);

	if (cache_id >= PERF_COUNT_HW_CACHE_MAX ||
		op >= PERF_COUNT_HW_CACHE_OP_MAX ||
		result >= PERF_COUNT_HW_CACHE_RESULT_MAX)
		return -EINVAL;

	int val = tachyum_hw_cache_event_ids_prodigy1[cache_id][op][result];

	if (val == 0)
		return -ENOENT;
	if (val == -1)
		return -EINVAL;

	return val;
}

static int tachyum_alloc_event(struct cpu_hw_events *cpuc, struct perf_event *event)
{
	struct hw_perf_event *hwc = &event->hw;
	int event_id = hwc->config;
	int i;

	/*
	 * The first three are fixed-function counters: each can only measure
	 * its dedicated event. A fixed-function event must therefore land on
	 * its own counter or fail to schedule -- it must never fall through to
	 * a configurable counter, which would program the fixed event select
	 * onto hardware that cannot count it and silently sample garbage.
	 */
	if (event_id == ref_time_fixed)
		return cpuc->events[0] == NULL ? 0 : -1;
	if (event_id == cpu_ticks_fixed)
		return cpuc->events[1] == NULL ? 1 : -1;
	if (event_id == retired_instructions_fixed)
		return cpuc->events[2] == NULL ? 2 : -1;

	/* next four are configurable counters */
	for (i = 0; i < TACHYUM_CONFIGURABLE_COUNTERS; i++)
		if (cpuc->events[TACHYUM_FIXED_COUNTERS + i] == NULL)
			return TACHYUM_FIXED_COUNTERS + i;

	return -1;
}

static void tachyum_perf_event_update(struct perf_event *event,
					struct hw_perf_event *hwc)
{
	uint64_t prev_raw_count, new_raw_count, oldval;
	int64_t delta;

	do {
		prev_raw_count = local64_read(&hwc->prev_count);
		new_raw_count = tachyum_pmu_hw_read_counter(event->hw.idx);

		/* convert to int64_t */
		if (new_raw_count & (TACHYUM_COUNTER_MAX_PERIOD ^ (TACHYUM_COUNTER_MAX_PERIOD>>1)))
			new_raw_count |= ~TACHYUM_COUNTER_MAX_PERIOD;

		oldval = local64_cmpxchg(&hwc->prev_count, prev_raw_count, new_raw_count);
	} while (oldval != prev_raw_count);

	delta = new_raw_count - prev_raw_count;
	if (delta < 0)
		pr_err("%s PMU: counter overflow", __func__);

	local64_add(delta, &event->count);
	local64_sub(delta, &hwc->period_left);
}

static void tachyum_pmu_read(struct perf_event *event)
{
	tachyum_perf_event_update(event, &event->hw);
}

static int tachyum_pmu_event_set_period(struct perf_event *event)
{
	struct hw_perf_event *hwc = &event->hw;
	s64 left = local64_read(&hwc->period_left);
	s64 period = hwc->sample_period;

	int overflow = 0;
	const uint64_t max_period = TACHYUM_COUNTER_MAX_PERIOD;

	if (unlikely(left <= -period)) {
		/* left underflowed by more than period. */
		left = period;
		local64_set(&hwc->period_left, left);
		hwc->last_period = period;
		overflow = 1;
	} else if (unlikely(left <= 0)) {
		/* left underflowed by less than period. */
		left += period;
		local64_set(&hwc->period_left, left);
		hwc->last_period = period;
		overflow = 1;
	}

	/*
	 * Limit the maximum period to prevent the counter value
	 * from overtaking the one we are about to program. In
	 * effect we are reducing max_period to account for
	 * interrupt latency (and we are being very conservative).
	 */
	if (left > (max_period >> 1))
		left = (max_period >> 1);

	local64_set(&hwc->prev_count, (u64)-left);
	tachyum_pmu_hw_write_counter(event->hw.idx, ((u64)-left) & max_period);
	perf_event_update_userpage(event);

	return overflow;
}

static void tachyum_pmu_start(struct perf_event *event, int flags)
{
	struct hw_perf_event *hwc = &event->hw;
	int idx = hwc->idx;
	uint64_t max_period = TACHYUM_COUNTER_MAX_PERIOD;
	u64 init_val;

	if (WARN_ON_ONCE(idx == -1))
		return;

	if (WARN_ON_ONCE(!(event->hw.state & PERF_HES_STOPPED)))
		return;

	if (flags & PERF_EF_RELOAD)
		WARN_ON_ONCE(!(hwc->state & PERF_HES_UPTODATE));

	hwc->state = 0;
	tachyum_pmu_event_set_period(event);

	init_val = local64_read(&hwc->prev_count) & max_period;
	tachyum_pmu_hw_counter_start(idx, init_val);
	/* interrupts are enabled in initial configuration */
	perf_event_update_userpage(event);
}

static void tachyum_pmu_stop(struct perf_event *event, int flags)
{
	struct hw_perf_event *hwc = &event->hw;

	/*
	 * stop() is idempotent: the throttle path stops the counter from the
	 * overflow IRQ, and a subsequent del() then stops it again while it is
	 * still PERF_HES_STOPPED. That is legitimate, so just no-op.
	 */
	if (!(hwc->state & PERF_HES_STOPPED)) {
		tachyum_pmu_hw_counter_toggle(hwc->idx, false);
		hwc->state |= PERF_HES_STOPPED;

		if ((flags & PERF_EF_UPDATE) &&
			!(event->hw.state & PERF_HES_UPTODATE)) {
			tachyum_perf_event_update(event, &event->hw);
			event->hw.state |= PERF_HES_UPTODATE;
		}
	}
}

static int tachyum_pmu_execution_filter(struct perf_event *event)
{
	int execution_filter = TACHYUM_EXEC_FILTER_ALL;

	if (event->attr.exclude_user)
		execution_filter ^= TACHYUM_EXEC_FILTER_USER;
	if (event->attr.exclude_kernel)
		execution_filter ^= TACHYUM_EXEC_FILTER_KERNEL;

	return execution_filter;
}

static int tachyum_pmu_add(struct perf_event *event, int flags)
{
	struct cpu_hw_events *cpuc = this_cpu_ptr(&cpu_hw_events);
	struct hw_perf_event *hwc = &event->hw;

	int idx = tachyum_alloc_event(cpuc, event);

	if (idx == -1)
		return -ENOSPC;

	hwc->idx = idx;
	cpuc->events[idx] = event;
	tachyum_pmu_hw_configure(idx, hwc->config, tachyum_pmu_execution_filter(event), true);

	if (is_sampling_event(event)) {
		/* Mimic full counter overflow as other arches do */
		tachyum_pmu_hw_write_counter(idx, TACHYUM_COUNTER_MAX_PERIOD);
	}
	local64_set(&hwc->prev_count, 0);

	hwc->state = PERF_HES_UPTODATE | PERF_HES_STOPPED;

	if (flags & PERF_EF_START)
		tachyum_pmu->pmu->start(event, PERF_EF_RELOAD);

	perf_event_update_userpage(event);
	return 0;
}

static void tachyum_pmu_del(struct perf_event *event, int flags)
{
	struct cpu_hw_events *cpuc = this_cpu_ptr(&cpu_hw_events);
	struct hw_perf_event *hwc = &event->hw;

	cpuc->events[hwc->idx] = NULL;
	tachyum_pmu->pmu->stop(event, PERF_EF_UPDATE);
	perf_event_update_userpage(event);
}

static void perf_pmu_irq_handler(struct pt_regs *regs)
{
	struct perf_sample_data data;
	struct perf_event *event;
	struct hw_perf_event *hwc;
	struct cpu_hw_events *cpuc = this_cpu_ptr(&cpu_hw_events);
	unsigned long overflows = tachyum_pmu_hw_get_overflows();
	int i;

	for_each_set_bit(i, &overflows, TACHYUM_CONFIGURABLE_COUNTERS + TACHYUM_FIXED_COUNTERS) {
		event = cpuc->events[i];
		if (!event) {
			/* ISR call is delayed and the event was already stopped */
			continue;
		}

		hwc = &event->hw;

		tachyum_perf_event_update(event, hwc);

		perf_sample_data_init(&data, 0, hwc->last_period);

		/*
		 * The base PMU is a pure counting PMU with no data-address
		 * capture, so it cannot provide PERF_SAMPLE_ADDR/PHYS_ADDR
		 * (the sampled instruction pointer is already delivered via
		 * regs to perf_event_overflow()). Leave those unset and let
		 * the perf core default them; assigning regs->pc to data.addr
		 * was both semantically wrong and a no-op, since the flag was
		 * never advertised and perf_prepare_sample() overwrites it.
		 */

		if (tachyum_pmu_event_set_period(event)) {
			if (perf_event_overflow(event, &data, regs)) {
				tachyum_pmu_stop(event, 0);
				/*
				 * Unlike the scheduler paths, this stop() is not
				 * bracketed by pmu_disable()/pmu_enable(), so the
				 * cleared enable bit lives only in the per-cpu
				 * kpmgc shadow. Push the shadow to hardware now;
				 * otherwise the throttled counter keeps counting
				 * with INTE set and immediately re-interrupts,
				 * defeating the interrupt-storm protection. The
				 * PMU unit is enabled here (the IRQ fired while
				 * counting), so kpmgc == shadow for the other
				 * counters and only this counter gets disabled.
				 */
				tachyum_pmu_hw_unit_enable(true);
			}
		}
	}
}

static int
tachyum_pmu_event_init(struct perf_event *event)
{
	struct perf_event_attr *attr = &event->attr;
	struct hw_perf_event *hwc = &event->hw;
	int code;

	if (event->attr.precise_ip)
		return forward_event_to_ipu(event);

	/*
	 * idx is set to -1 because the index of a general event should not be
	 * decided until binding to some counter in pmu->add().
	 */
	hwc->idx = -1;

	if (attr->sample_type & PERF_SAMPLE_BRANCH_STACK) {
		pr_warn("tachyum PMU does not support PERF_SAMPLE_BRANCH_STACK\n");
		return -EINVAL;
	}

	switch (attr->type) {
	case PERF_TYPE_HARDWARE:
		code = tachyum_map_hw_event(attr->config);
		break;
	case PERF_TYPE_HW_CACHE:
		code = tachyum_map_cache_event(attr->config);
		break;
	case PERF_TYPE_RAW:
		code = tachyum_pmu->map_raw_event(attr->config);
		break;
	default:
		return -ENOENT;
	}

	if (code == 0)
		return -ENOENT;
	if (code == -1)
		return -EINVAL;
	if (code < 0)
		return code;

	hwc->config = code;

	if (!is_sampling_event(event)) {
		/*
		 * For non-sampling runs, limit the sample_period to half
		 * of the counter width. That way, the new counter value
		 * is far less likely to overtake the previous one unless
		 * you have some serious IRQ latency issues.
		 */
		hwc->sample_period = TACHYUM_COUNTER_MAX_PERIOD >> 1;
		hwc->last_period = hwc->sample_period;
		local64_set(&hwc->period_left, hwc->sample_period);
	}
	return 0;
}

static void tachyum_pmu_enable(struct pmu *c)
{
	tachyum_pmu_hw_unit_enable(true);
}

static void tachyum_pmu_disable(struct pmu *c)
{
	tachyum_pmu_hw_unit_enable(false);
}

// populates /sys/devices/cpu/format with "config:0-15"

PMU_FORMAT_ATTR(event, "config:0-15");


static struct attribute *formats_attr[] = {
	&format_attr_event.attr,
	NULL,
};

static struct attribute_group pmu_format_group = {
	.name	= "format",
	.attrs	= formats_attr,
};

static const struct attribute_group *attr_groups[] = {
	&pmu_format_group,
	NULL,
};

static struct pmu min_pmu = {
	.attr_groups	= attr_groups,
	.name		= "tachyum-base",
	.event_init	= tachyum_pmu_event_init,
	.add		= tachyum_pmu_add,
	.del		= tachyum_pmu_del,
	.start		= tachyum_pmu_start,
	.stop		= tachyum_pmu_stop,
	.read		= tachyum_pmu_read,
	.pmu_enable	= tachyum_pmu_enable,
	.pmu_disable	= tachyum_pmu_disable
};

static const struct tachyum_pmu tachyum_base_pmu = {
	.pmu = &min_pmu,
	.map_raw_event = tachyum_map_raw_event,
};

static const struct of_device_id tachyum_pmu_of_ids[] = {
	{.compatible = "tachyum,base-pmu",	.data = &tachyum_base_pmu},
	{ /* sentinel value */ }
};

static int __init init_hw_perf_events(void)
{
	struct device_node *node = of_find_node_by_type(NULL, "pmu");
	const struct of_device_id *of_id = 0;
	int ret;

	tachyum_pmu = &tachyum_base_pmu;
	if (node) {
		of_id = of_match_node(tachyum_pmu_of_ids, node);

		if (of_id)
			tachyum_pmu = of_id->data;
		of_node_put(node);
	}

	ret = tachyum_pmu_init_hotplug();
	if (ret) {
		pr_err("Tachyum PMU hotplug failed\n");
		return ret;
	}

	ret = perf_pmu_register(tachyum_pmu->pmu, "cpu", PERF_TYPE_RAW);
	if (ret)
		pr_err("Tachyum PMU registration failed (%d)\n", ret);

	return ret;
}
arch_initcall(init_hw_perf_events);

void tachyum_perf_pmc_irq(struct pt_regs *regs)
{
	u64 stamp = sched_clock();

	perf_pmu_irq_handler(regs);
	perf_sample_event_took(sched_clock() - stamp);
	csr_write(kiend, regs->kisr);
}
NOKPROBE_SYMBOL(tachyum_perf_pmc_irq);

/* Arch specific implementation
   If ipu_fetch, we will ignore there - it will be set later from HW reg
   other cases go for SW pagewalk */
u64 perf_get_page_size(struct perf_event *event, unsigned long addr)
{
	if (event->pmu && strcmp(event->pmu->name, "ipu_fetch") == 0)
		return 0;
	else
		return perf_sw_get_page_size(event, addr);
}
