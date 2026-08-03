/* SPDX-License-Identifier: GPL-2.0 */
/* hardirq.h: Tachyum hard IRQ support.
 *
 * Copyright (C) 2001 Matthew Wilcox <matthew@wil.cx>
 * Copyright (C) 2013 Helge Deller <deller@gmx.de>
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _TACHYUM_HARDIRQ_H
#define _TACHYUM_HARDIRQ_H

#include <asm/stats.h>

typedef struct irq_cpustat {
	unsigned int __softirq_pending;
	unsigned int irq_unaligned_count;
	unsigned int irq_tachyum_timer_count;
	unsigned int irq_tachyum_kuart_irq_count;
#ifdef CONFIG_SMP
	/* specific ipi counts */
	unsigned int ipi_resched_count;
	unsigned int ipi_call_count;
	unsigned int ipi_stop_count;
#ifdef CONFIG_TACHYUM_IPI_TLBFLUSH
	unsigned int ipi_tlb_entire;
	unsigned int ipi_tlb_kernel;
	unsigned int ipi_tlb_user;
#endif
#endif
	struct {
		unsigned int insn_cnt;
		unsigned int purgesz_cnt;
	} purge[PSTATID_LOCALITY__NR][PSTATID_SCOPE__NR][PSTATID_RANGE__NR];
	unsigned int cont_pages_cluster;

#ifdef CONFIG_TACHYUM_PTE_STATS
	union {
		unsigned int data[5*8];
		struct {
			unsigned int other2other;
			unsigned int other2leaf;
			unsigned int other2clear;
			unsigned int other2swap;
			unsigned int other2table;
			unsigned int resv1[3];

			unsigned int leaf2other;
			unsigned int leaf2leaf;
			unsigned int leaf2clear;
			unsigned int leaf2swap;
			unsigned int leaf2table;
			unsigned int resv2[3];

			unsigned int clear2other;
			unsigned int clear2leaf;
			unsigned int clear2clear;
			unsigned int clear2swap;
			unsigned int clear2table;
			unsigned int resv3[3];

			unsigned int swap2other;
			unsigned int swap2leaf;
			unsigned int swap2clear;
			unsigned int swap2swap;
			unsigned int swap2table;
			unsigned int resv4[3];

			unsigned int table2other;
			unsigned int table2leaf;
			unsigned int table2clear;
			unsigned int table2swap;
			unsigned int table2table;
			unsigned int resv5[3];
		};
	} pw_level[3];
#endif

#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	unsigned int clr_page;
	unsigned int cpy_page;
	unsigned int clr_user_page;
	unsigned int cpy_user_page;
#endif

	/* Public TLB flush API */
	unsigned int flush_tlb_all;
	unsigned int flush_tlb_mm;
	unsigned int flush_tlb_range;
	unsigned int flush_tlb_page;
	unsigned int flush_tlb_kernel_range;
	unsigned int flush_pmd_tlb_range;
	unsigned int flush_pud_tlb_range;
	/* Public, but used in arch specific code */
	unsigned int local_flush_tlb_page;
	unsigned int local_flush_tlb_all;
	unsigned int flush_hugetlb_tlb_range;
} irq_cpustat_t;

DECLARE_PER_CPU_SHARED_ALIGNED(irq_cpustat_t, irq_stat);

#define __ARCH_IRQ_STAT
/*
 * IRQ-context event counters.  Callers run with interrupts naturally
 * disabled (IPI handlers, trap handlers), so the unprotected __this_cpu_*
 * variants are safe and cheaper -- no preempt bracketing.  See #314.
 */
#define inc_irq_stat(member)		__this_cpu_inc(irq_stat.member)
#define add_irq_stat(member, val)	__this_cpu_add(irq_stat.member, val)

/*
 * Same per-CPU irq_stat storage, but for diagnostic counters bumped from
 * preemptible (IRQs-on) context: TLB-flush, clear/copy-page, page-table-walk
 * and contpte stats.  These must use the preempt-safe this_cpu_* variants --
 * __this_cpu_* here would race an RMW against migration and splat under
 * CONFIG_DEBUG_PREEMPT.
 */
#define inc_cpu_stat(member)		this_cpu_inc(irq_stat.member)
#define add_cpu_stat(member, val)	this_cpu_add(irq_stat.member, val)

#ifndef ack_bad_irq
static inline void ack_bad_irq(unsigned int irq)
{
	printk(KERN_CRIT "unexpected IRQ trap at vector %02x\n", irq);
}
#endif

extern u64 arch_irq_stat_cpu(unsigned int cpu);
#define arch_irq_stat_cpu	arch_irq_stat_cpu

#endif /* _TACHYUM_HARDIRQ_H */
