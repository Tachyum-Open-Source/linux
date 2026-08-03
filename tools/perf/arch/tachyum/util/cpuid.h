/* SPDX-License-Identifier: GPL-2.0 */
#ifndef PERF_CPUID_H
#define PERF_CPUID_H 1

static inline void
cpuid(unsigned int *gen, unsigned int *ver)
{
  // should read from KPVER.GEN (8 bits) and KPVER.VER (24 bits)
  *gen = 1;
  *ver = 24;
}

#endif
