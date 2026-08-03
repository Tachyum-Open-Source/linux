// SPDX-License-Identifier: GPL-2.0
#include <sys/types.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../util/debug.h"
#include "../../../util/header.h"
#include "cpuid.h"

char *
get_cpuid_str(struct perf_pmu *pmu __maybe_unused)
{
        unsigned int gen = 0, ver = 0;
	char *buf = malloc(128);

        cpuid(&gen, &ver);

	scnprintf(buf, 128, "%s-%d-V%d", "TachyumProdigy", gen, ver);
	return buf;
}
