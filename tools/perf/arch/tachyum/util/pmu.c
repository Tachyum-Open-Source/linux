#include <internal/cpumap.h>
#include "../../../util/cpumap.h"
#include "../../../util/header.h"
#include "../../../util/pmu.h"
#include "../../../util/pmus.h"
#include <api/fs/fs.h>
#include <math.h>
#include "../../tachyum/util/mem-events.h"

void perf_pmu__arch_init(struct perf_pmu *pmu __maybe_unused)
{
	pmu->selectable = true;
	pmu->is_uncore = false;
	// pmu->perf_event_attr_init_default = arm_spe_pmu_default_config;
	if (!strcmp(pmu->name, "ipu_exec"))
		pmu->mem_events = perf_mem_events_tachyum;
}
