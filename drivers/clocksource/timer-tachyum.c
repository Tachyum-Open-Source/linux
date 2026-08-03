// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright 2019 (c) Tachyum, Inc.
 */

#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/clockchips.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/sched/clock.h>
#include <linux/sched_clock.h>
#include <linux/random.h>
#include <linux/bitfield.h>
#include <linux/cpuhotplug.h>
#include <asm/csr.h>
#include <asm/hardirq.h>
#include <asm/div64.h>
#include <linux/seq_file.h>

#include <asm/inspect.h>

/* Fewer clock interrupts when set to 1000 */
#define MIN_TIMER_CR_DELTA 1000
/* Half of 64bit range */
#define TACHYUM_TIMER_MAX_DELTA ((~(0L)) >> 1)
#define TACHYUM_TIMER_BIT_SZ 64

static inline void tachyum_timer_disable_irq(void)
{
    /* since we're not changing IRQL ever on timer for now,
     * don't do expensive RMW
     */
	csr_write(ktimec, TACHYUM_IRQL_DEFAULT);
}

static inline void tachyum_timer_enable_irq(void)
{
    /* since we're not changing IRQL ever on timer for now,
     * don't do expensive RMW
     */
	csr_write(ktimec, TACHYUM_IRQL_DEFAULT | TACHYUM_xTIMEC_EN_MASK );
}

static inline void tachyum_timer_eoi_irq(void)
{
	csr_write(kiend, get_irq_regs()->kisr);
}

static inline void tachyum_timer_init_ktimec(u8 irql)
{
	/* Disable EN, set IRQL */
	csr_write(ktimec, FIELD_PREP(TACHYUM_xTIMEC_IRQL_MASK, irql));
}

static inline u64 tachyum_timer_get_time(void)
{
	return csr_read(ktime);
}

static inline void tachyum_timer_set_timer(u64 expire)
{
	csr_write(ktimer, expire);
}

static u64 notrace tachyum_read_sched_clock(void)
{
	return tachyum_timer_get_time();
}

static struct clock_event_device tachyum_clock_event;

/* Called explicitely from do_IRQ or TIC */
void tachyum_clock_irq(struct pt_regs *regs)
{
	struct clock_event_device *timer_evdev = this_cpu_ptr(&tachyum_clock_event);

	inc_irq_stat(irq_tachyum_timer_count);
	timer_evdev->event_handler(timer_evdev);
	tachyum_timer_eoi_irq();

	/*
	 * TODO: FIXME check other archs and usage
	 * of 'add_timer_randomness'. Keep it below EOI.
	 * Use ID=0 (TACHYUM_IRQ_NONE) to not interfere with TIC irqs
	 */
	add_interrupt_randomness(TACHYUM_IRQ_NONE);
}

static int tachyum_clock_set_next_event(unsigned long delta, struct clock_event_device *ce)
{
	unsigned long next, oscr;

	next = tachyum_timer_get_time() + delta;
	tachyum_timer_set_timer(next);
	tachyum_timer_enable_irq();
	oscr = tachyum_timer_get_time();

	return (s64)(next - oscr) <= MIN_TIMER_CR_DELTA ? -ETIME : 0;
}

static int tachyum_clock_shutdown(struct clock_event_device *ce)
{
	tachyum_timer_disable_irq();
	return 0;
}

static DEFINE_PER_CPU(struct clock_event_device, tachyum_clock_event) = {
	.name			= "tachyum_clock_clockevent",
	.features		= CLOCK_EVT_FEAT_ONESHOT,
	.rating			= 200,
	.set_next_event		= tachyum_clock_set_next_event,
	.set_state_shutdown	= tachyum_clock_shutdown,
	.set_state_oneshot	= tachyum_clock_shutdown,
};

static u64 tachyum_timer_read(struct clocksource *cs)
{
	return csr_read(ktime);
}

static struct clocksource clocksource_tachyum = {
	.name		= "tachyum-clock",
	.rating		= 200,
	.read		= tachyum_timer_read,
	.mask		= CLOCKSOURCE_MASK(TACHYUM_TIMER_BIT_SZ),
	.flags		= CLOCK_SOURCE_IS_CONTINUOUS,
	/*
	 * Advertise the arch-timer vDSO mode so userspace clock_gettime()/
	 * gettimeofday() can read the cycle counter directly instead of
	 * trapping into the kernel.  __arch_get_hw_counter() reads the utime
	 * CSR, which tracks this clocksource's ktime read because the driver
	 * keeps ktimeofs == 0 (see tachyum_timer_starting_cpu).
	 */
	.vdso_clock_mode = VDSO_CLOCKMODE_ARCHTIMER,
};

static int tachyum_timer_starting_cpu(unsigned int cpu)
{
	unsigned long clock_tick_rate;
	struct clock_event_device *timer_evdev;

	/* Set time offset for utime */
	csr_write(ktimeofs, 0UL);

#if defined(CONFIG_TACHYUM_INSPECT_EARLY_BOOT_CHECK)
	extern u64 tachyum_exceptions_en;
	tachyum_exceptions_en = 0xab;
#endif

	clock_tick_rate = tachyum_timebase;
	timer_evdev = this_cpu_ptr(&tachyum_clock_event);
	/*
	 * tick_check_percpu() requires cpumask_equal(dev->cpumask,
	 * cpumask_of(smp_processor_id())), i.e. the *logical* CPU.  The
	 * hardware vcore id differs from the logical id on any non-identity
	 * topology, which would leave this tick device unadopted.
	 */
	timer_evdev->cpumask = cpumask_of(cpu);
	tachyum_timer_init_ktimec(TACHYUM_IRQL_DEFAULT);
	clockevents_config_and_register(timer_evdev, clock_tick_rate, MIN_TIMER_CR_DELTA * 2, TACHYUM_TIMER_MAX_DELTA);
	return 0;
}

static int tachyum_timer_dying_cpu(unsigned int cpu)
{
	/* Disable timer interrupts.
     * since we're not changing IRQL ever, there's no point to do RMW
     * SPR RMW is expensive */
	csr_write(ktimec, TACHYUM_IRQL_DEFAULT);
	return 0;
}

static int __init tachyum_clock_init_dt(struct device_node *np)
{
	unsigned long clock_tick_rate;
	int error;

	clock_tick_rate = tachyum_timebase;

	/* Register tachyum clock source */
	error = clocksource_register_hz(&clocksource_tachyum, clock_tick_rate);
	if (error) {
		pr_err("Tachyum timer register failed %d\n", error);
		return error;
	}

	sched_clock_register(tachyum_read_sched_clock, TACHYUM_TIMER_BIT_SZ, clock_tick_rate);

	error = cpuhp_setup_state(CPUHP_AP_TACHYUM_TIMER_STARTING,
			 "clockevents/tachyum/timer:starting",
			 tachyum_timer_starting_cpu, tachyum_timer_dying_cpu);
	if (error) {
		pr_err("Tachyum timer cpu hotplug failed %d\n", error);
		return error;
	}

	return 0;
}

TIMER_OF_DECLARE(tachyum_clock, "tachyum,timer", tachyum_clock_init_dt);


#if IS_BUILTIN(CONFIG_TACHYUM_INSPECT)
#include <linux/proc_fs.h>
#include <linux/module.h>

static ssize_t tachyum_inspect_write(struct file *file, const char __user *ubuf, size_t count, loff_t *ppos)
{
	char new_val_buf[19] = {0};
	u64 new_val = 0;

	if (!count)
		return -1;

	if (count > sizeof(new_val_buf) - 1)
		count = sizeof(new_val_buf) - 1;

	if (copy_from_user(new_val_buf, ubuf, count))
		return -EFAULT;

	if (sscanf(new_val_buf, "0x%llx", &new_val) == 1) {
		tachyum_inspect_enable = new_val;
	} else
		return -EFAULT;

	return count;
}

static int tachyum_inspect_show(struct seq_file *seq, void *v)
{
	seq_printf(seq, "0x%llx\n", tachyum_inspect_enable);
	return 0;
}

static int tachyum_inspect_open(struct inode *inode, struct file *file)
{
	return single_open(file, tachyum_inspect_show, NULL);
}

static struct proc_ops tachyum_inspect_ops =
{
	.proc_open = tachyum_inspect_open,
	.proc_read = seq_read,
	.proc_write = tachyum_inspect_write,
	.proc_lseek = seq_lseek,
	.proc_release = single_release
};


static int tachyum_inspect_init(void)
{
	proc_create("tachyum_inspect", 0660, NULL, &tachyum_inspect_ops);
	return 0;
}

static void tachyum_inspect_cleanup(void)
{

}

module_init(tachyum_inspect_init);
module_exit(tachyum_inspect_cleanup);

#endif
