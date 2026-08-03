// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Tachyum, Inc.
 */

#include <linux/interrupt.h>
#include <linux/irqchip.h>
#include <linux/irqdomain.h>
#include <linux/seq_file.h>
#include <asm/smp.h>
#include <linux/bitfield.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/mod_devicetable.h>
#include <linux/of_irq.h>
#include <linux/hardirq.h>
#include <linux/reboot.h>
#include <asm/inspect.h>
#include <asm/tlbflush.h>
#include <asm/asm-prototypes.h>
#include <asm/irq-prototypes.h>

/*
 * The high order bit of the trap cause register is always set for
 * interrupts, which allows us to differentiate them from exceptions
 * quickly.  The INTERRUPT_CAUSE_* macros don't contain that bit, so we
 * need to mask it off.
 */
#define INTERRUPT_CAUSE_FLAG	(1UL << 63)

DEFINE_PER_CPU_SHARED_ALIGNED(irq_cpustat_t, irq_stat);
EXPORT_PER_CPU_SYMBOL(irq_stat);
/*
 * /proc/interrupts for arch specific interrupts
 */
int arch_show_interrupts(struct seq_file *p, int prec)
{
	int j;

	seq_printf(p, "%*s: ", prec, "UMA");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).irq_unaligned_count);
	seq_printf(p, " Unaligned Memory Access\n");

	seq_printf(p, "%*s: ", prec, "TMR");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).irq_tachyum_timer_count);
	seq_printf(p, " Tachyum Timer Count\n");

	seq_printf(p, "%*s: ", prec, "URT");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).irq_tachyum_kuart_irq_count);
	seq_printf(p, " TILE UART (KUART) IRQ Count\n");

	smpstat_show(p, prec);
	tlbstat_show(p, prec);
	purgestat_show(p, prec);
	pgdirstat_show(p, prec);

	return 0;
}

/*
 * /proc/stat helpers
 */
u64 arch_irq_stat_cpu(unsigned int cpu)
{
	u64 sum = per_cpu(irq_stat, cpu).irq_unaligned_count;

	sum += per_cpu(irq_stat, cpu).irq_tachyum_timer_count;
	sum += per_cpu(irq_stat, cpu).irq_tachyum_kuart_irq_count;
	sum += smp_irq_stat_cpu(cpu);

	return sum;
}

static void (*tachyum_error_handler)(struct pt_regs*, u64) = NULL;
void tachyum_set_error_handler(void (*handler)(struct pt_regs*, u64))
{
	tachyum_error_handler = handler;
}
EXPORT_SYMBOL(tachyum_set_error_handler);

static void (*tachyum_wdt_handler)(struct pt_regs*, u64) = NULL;
void tachyum_set_wdt_handler(void (*handler)(struct pt_regs*, u64))
{
	tachyum_wdt_handler = handler;
}
EXPORT_SYMBOL(tachyum_set_wdt_handler);

asmlinkage void __irq_entry do_MCE(struct pt_regs *regs, u64 isr)
{
	nmi_enter();
	if (tachyum_error_handler)
		tachyum_error_handler(regs, isr);
	/* Write to EOI to restore previous IRQL */
	csr_write(kiend, isr);
	nmi_exit();
}

#if defined(CONFIG_SERIAL_TACHYUM_TILE)
extern void tile_serial_do_isr(int uart_idx);
#endif

void __irq_entry tachyum_do_IRQ(struct pt_regs *regs, u64 isr)
{
	struct pt_regs *old_regs = set_irq_regs(regs);

	irq_enter();
	switch (FIELD_GET(TACHYUM_xISR_VECTOR_MASK, isr)) {
	case TACHYUM_V_EXTINT:
#ifdef CONFIG_GENERIC_IRQ_MULTI_HANDLER
		handle_arch_irq(regs);
#endif
		break;
#if defined(CONFIG_SERIAL_TACHYUM_TILE)
	case TACHYUM_V_EPIN0:
		tile_serial_do_isr(0);
		/* write EOI */
		csr_write(kiend, isr);
		break;
	case TACHYUM_V_EPIN1:
		tile_serial_do_isr(1);
		/* write EOI */
		csr_write(kiend, isr);
		break;
#endif
#if defined(CONFIG_SMP)
	case TACHYUM_V_IPI0:
		tachyum_handle_ipi(regs);
		break;
#endif
	case TACHYUM_V_TIMER:
		/* KIRQ is autoclaimed by HW. */
		tachyum_clock_irq(regs);
		break;
	case TACHYUM_V_INIT:
		/* TODO: this is out of spec and requires further discussion */
		emergency_sync();
		kernel_power_off();
		/* We should never reach this point */
		BUG_ON(1);
		break;
	default:
		panic("unexpected interrupt cause");
	}
	irq_exit();
	set_irq_regs(old_regs);
}


void __irq_entry tachyum_do_NMI(struct pt_regs *regs, u64 isr)
{
	struct pt_regs *old_regs = set_irq_regs(regs);

	nmi_enter();
	switch (FIELD_GET(TACHYUM_xISR_VECTOR_MASK, isr)) {
	case TACHYUM_V_EXTINT:
		/*
		 * The watchdog pretimeout arrives as an EXTINT NMI. The driver
		 * (which may be a module) registers its handler via
		 * tachyum_set_wdt_handler(); when nothing is bound we still ack
		 * below so a stray EXTINT does not re-fire, rather than panic.
		 */
		if (tachyum_wdt_handler)
			tachyum_wdt_handler(regs, isr);
		/* Write to EOI to restore previous IRQL */
		csr_write(kiend, isr);
		break;
	default:
		panic("unexpected NMI cause");
	}
	nmi_exit();
	set_irq_regs(old_regs);
}


asmlinkage void __irq_entry do_IRQ(struct pt_regs *regs, u64 isr)
{
	tachyum_do_IRQ(regs, isr);
}

asmlinkage void __irq_entry do_perf_pmc_IRQ(struct pt_regs *regs, u64 isr)
{
	struct pt_regs *old_regs = set_irq_regs(regs);
	irq_enter();
#ifdef CONFIG_PERF_EVENTS
	tachyum_perf_pmc_irq(regs);
#else
	panic("perf events not enabled");
#endif
	irq_exit();
	set_irq_regs(old_regs);
}

asmlinkage void __irq_entry do_perf_ipu_IRQ(struct pt_regs *regs, u64 isr)
{
	struct pt_regs *old_regs = set_irq_regs(regs);
	irq_enter();
#ifdef CONFIG_PERF_EVENTS
	tachyum_perf_ipu_irq(regs);
#else
	panic("perf events not enabled");
#endif
	irq_exit();
	set_irq_regs(old_regs);
}

asmlinkage void __irq_entry do_NMI(struct pt_regs *regs, u64 isr)
{
	tachyum_do_NMI(regs, isr);
}

void __init init_IRQ(void)
{
	irqchip_init();
}

static void tachyum_virt_dummy_handler(struct pt_regs *regs, u64 isr)
{ }

void (*tachyum_virt_callback)(struct pt_regs *regs, u64 isr) = tachyum_virt_dummy_handler;
