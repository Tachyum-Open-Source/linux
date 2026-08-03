// SPDX-License-Identifier: GPL-2.0
#include "util/map_symbol.h"
#include "util/mem-events.h"
#include "mem-events.h"

#define E(t, n, s, l, a) { .tag = t, .name = n, .event_name = s, .ldlat = l, .aux_event = a }

struct perf_mem_event perf_mem_events_tachyum[PERF_MEM_EVENTS__MAX] = {
	E("ipu-ld",     "%s/ecr_cntmc=0,ecr_l3mo=0,ecr_fe=1,ecr_ld=1,ecr_st=0/",    NULL, true, 0),
	E("ipu-st",     "%s/ecr_cntmc=0,ecr_l3mo=0,ecr_fe=1,ecr_ld=0,ecr_st=1/",    NULL, false, 0),
	E("ipu-ldst",   "%s/ecr_cntmc=0,ecr_l3mo=0,ecr_fe=1,ecr_ld=1,ecr_st=1/",    NULL, true, 0),
};
