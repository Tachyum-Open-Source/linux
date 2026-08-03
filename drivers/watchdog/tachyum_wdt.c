// SPDX-License-Identifier: GPL-2.0
/*
 * Tachyum Watchdog driver, based on Starfive Watchdog driver
 *
 * Copyright (C) 2022 StarFive Technology Co., Ltd.
 */

#include <linux/clk.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/reset.h>
#include <linux/watchdog.h>
#include <asm/irq.h>

#define TACHYUM_WDT_NO_MMIO

#ifndef TACHYUM_WDT_NO_MMIO
#define TACHYUM_WDT_REG_COUNTER           (0)
#define TACHYUM_WDT_REG_CONTROL           (8)
#define TACHYUM_WDT_REG_RELOAD            (4)
#endif

#define TACHYUM_WDT_DEFAULT_PRETIMEOUT    (5)
#define TACHYUM_WDT_DEFAULT_TIME          (15)
#define TACHYUM_WDT_CLK                   (50000000)

static struct watchdog_device *__tachyum_wdog = NULL;

static bool nowayout = WATCHDOG_NOWAYOUT;
static int heartbeat;
static int pretimeout = TACHYUM_WDT_DEFAULT_PRETIMEOUT;
static bool early_enable = 0;

module_param(heartbeat, int, 0);
module_param(early_enable, bool, 0);
module_param(nowayout, bool, 0);
module_param(pretimeout, int, 0);

MODULE_PARM_DESC(heartbeat, "Watchdog heartbeat in seconds. (default="
		 __MODULE_STRING(TACHYUM_WDT_DEFAULT_TIME) ")");
MODULE_PARM_DESC(early_enable,
		 "Watchdog is started at boot time if set to 1, default=0");
MODULE_PARM_DESC(nowayout, "Watchdog cannot be stopped once started (default="
		 __MODULE_STRING(WATCHDOG_NOWAYOUT) ")");
MODULE_PARM_DESC(pretimeout, "Watchdog NMI pretimeout in seconds. (default="
		 __MODULE_STRING(TACHYUM_WDT_DEFAULT_PRETIMEOUT) ")");

struct tachyum_wdt {
	struct watchdog_device wdd;
	spinlock_t lock;		/* spinlock for register handling */
	void __iomem *base;
	unsigned long freq;
	u32 timeout_ticks;		/* timeout in ticks */
};

static inline int tachyum_wdt_reset_init(struct device *dev)
{
#if 0
	struct reset_control *rsts;
	int ret;

// NOTE: no reset an PM controller yet
	rsts = devm_reset_control_array_get_exclusive(dev);
	if (IS_ERR(rsts))
		return dev_err_probe(dev, PTR_ERR(rsts), "failed to get resets\n");

	ret = reset_control_deassert(rsts);
	if (ret)
		return dev_err_probe(dev, ret, "failed to deassert resets\n");
#endif

	return 0;
}

static u32 tachyum_wdt_ticks_to_sec(struct tachyum_wdt *wdt, u32 ticks)
{
	return DIV_ROUND_CLOSEST(ticks, wdt->freq);
}

static u32 tachyum_wdt_sec_to_ticks(struct tachyum_wdt *wdt, u32 sec)
{
	return sec * wdt->freq;
}

/* Serialize register access against concurrent watchdog-core callbacks. */
static void tachyum_wdt_lock(struct tachyum_wdt *wdt)
{
	spin_lock(&wdt->lock);
}

static void tachyum_wdt_unlock(struct tachyum_wdt *wdt)
{
	spin_unlock(&wdt->lock);
}

#ifndef TACHYUM_WDT_NO_MMIO
static inline void tachyum_wdt_set_control(struct tachyum_wdt *wdt, u32 value)
{
	writel(value, wdt->base + TACHYUM_WDT_REG_CONTROL);
}

static inline void tachyum_wdt_set_counter_reg(struct tachyum_wdt *wdt, u64 ticks)
{
	writel(ticks, wdt->base + TACHYUM_WDT_REG_RELOAD);
}

static inline u32 tachyum_wdt_get_counter_reg(struct tachyum_wdt *wdt)
{
	return readl(wdt->base + TACHYUM_WDT_REG_COUNTER);
}

/* enable watchdog */
static inline void tachyum_wdt_enable(struct tachyum_wdt *wdt)
{
	tachyum_wdt_set_control(wdt, 1);
}

/* disable watchdog */
static inline void tachyum_wdt_disable(struct tachyum_wdt *wdt)
{
	tachyum_wdt_set_control(wdt, 0);
}

#else

/*
 * FIXME (#479, deferred): kwdt/kwdtc are per-hart CSRs. The watchdog core
 * pings/arms from a kworker that may run on any CPU, so these writes can land
 * on a different core's counter than the one that will actually reset. Pinning
 * the arm/keepalive to a single CPU is left as a follow-up pending
 * confirmation of the hardware's per-hart vs. global reset semantics.
 */
static inline void tachyum_wdt_set_pretimeout_reg(struct tachyum_wdt *wdt, u64 pre_ticks)
{
	csr_write(kwdtc, pre_ticks);
}

static inline void tachyum_wdt_set_counter_reg(struct tachyum_wdt *wdt, u64 ticks)
{
	csr_write(kwdt, ticks);
}

static inline u32 tachyum_wdt_get_counter_reg(struct tachyum_wdt *wdt)
{
	return csr_read(kwdt);
}

static inline void tachyum_wdt_enable(struct tachyum_wdt *wdt) {}

static inline void tachyum_wdt_disable(struct tachyum_wdt *wdt) {}

#endif

static unsigned int tachyum_wdt_max_timeout(struct tachyum_wdt *wdt)
{
	/*
	 * The driver handles the counter as a 32-bit tick value (see
	 * tachyum_wdt_get_counter_reg()/sec_to_ticks()), so the largest timeout
	 * that fits without overflow is 0xFFFFFFFF / freq. Derive it rather than
	 * hardcoding the default.
	 */
	return DIV_ROUND_UP(0xFFFFFFFFU, wdt->freq) - 1;
}

static unsigned int tachyum_wdt_get_timeleft(struct watchdog_device *wdd)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);

	return tachyum_wdt_ticks_to_sec(wdt, tachyum_wdt_get_counter_reg(wdt));
}

static int tachyum_wdt_keepalive(struct watchdog_device *wdd)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);

	tachyum_wdt_lock(wdt);
	tachyum_wdt_set_counter_reg(wdt, wdt->timeout_ticks);
	tachyum_wdt_unlock(wdt);

	return 0;
}

static int tachyum_wdt_start_wdt(struct tachyum_wdt *wdt)
{
	tachyum_wdt_lock(wdt);
	tachyum_wdt_disable(wdt);
	/* Arm with the configured timeout, not the compile-time default. */
	tachyum_wdt_set_counter_reg(wdt, wdt->timeout_ticks);
	tachyum_wdt_enable(wdt);
	tachyum_wdt_unlock(wdt);

	return 0;
}

static int tachyum_wdt_start(struct watchdog_device *wdd)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);

	return tachyum_wdt_start_wdt(wdt);
}

static int tachyum_wdt_stop_wdt(struct tachyum_wdt *wdt)
{
	/*
	 * The Tachyum watchdog counter cannot be disabled: there is no
	 * enable/control CSR (tachyum_wdt_disable() is a no-op) and KWDT always
	 * counts down to a reset. A real stop is therefore impossible; reload
	 * the full timeout as a best effort to push the reset out. This is used
	 * only by probe and .shutdown -- it is deliberately NOT wired to
	 * watchdog_ops.stop (see tachyum_wdt_ops) so the core keeps feeding the
	 * counter after a stop/close instead of assuming the dog is off.
	 */
	tachyum_wdt_lock(wdt);
	tachyum_wdt_disable(wdt);
	tachyum_wdt_set_counter_reg(wdt, wdt->timeout_ticks);
	tachyum_wdt_unlock(wdt);

	return 0;
}

static int tachyum_wdt_stop(struct watchdog_device *wdd)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);

	return tachyum_wdt_stop_wdt(wdt);
}

static int tachyum_wdt_set_timeout(struct watchdog_device *wdd,
				    unsigned int timeout)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);

	wdd->timeout = timeout;
	wdt->timeout_ticks = timeout * wdt->freq;

	tachyum_wdt_lock(wdt);
	tachyum_wdt_set_counter_reg(wdt, wdt->timeout_ticks);
	tachyum_wdt_unlock(wdt);

	return 0;
}

static int tachyum_wdt_set_pretimeout(struct watchdog_device *wdd,
				   unsigned int new_pretimeout)
{
	struct tachyum_wdt *wdt = watchdog_get_drvdata(wdd);
	u64 pre_ticks;

	/*
	 * KWDTC.THRES fires the NMI when the down-counter reaches it, so the
	 * pretimeout must be strictly less than the timeout for the NMI to
	 * arrive before the reset. (0 disables the pretimeout NMI.)
	 */
	if (new_pretimeout >= wdd->timeout)
		return -EINVAL;

	pre_ticks = (u64)new_pretimeout * wdt->freq;
	wdd->pretimeout = new_pretimeout;
	tachyum_wdt_set_pretimeout_reg(wdt, pre_ticks);

	return 0;
}

/*
 * Watchdog pretimeout NMI handler, registered with the arch NMI dispatch via
 * tachyum_set_wdt_handler(). The EOI (csr_write(kiend, ...)) is done by the
 * arch dispatcher after this returns, so it is not repeated here.
 */
static void tachyum_wdt_isr(struct pt_regs *regs, u64 isr)
{
	pr_emerg("Watchdog NMI, going to reboot soon\n");
	if (__tachyum_wdog)
		watchdog_notify_pretimeout(__tachyum_wdog);
}

#define TACHYUM_WDT_OPTIONS (WDIOF_SETTIMEOUT | WDIOF_KEEPALIVEPING | WDIOF_MAGICCLOSE | WDIOF_PRETIMEOUT)

static const struct watchdog_info tachyum_wdt_info = {
	.options = TACHYUM_WDT_OPTIONS,
	.identity = "Tachyum Watchdog",
};

static const struct watchdog_ops tachyum_wdt_ops = {
	.owner = THIS_MODULE,
	.start = tachyum_wdt_start,
	/*
	 * No .stop: the hardware counter cannot be disabled (see
	 * tachyum_wdt_stop_wdt()). Omitting .stop makes watchdog_stop() keep
	 * WDOG_HW_RUNNING set and keep the core's ping worker feeding the
	 * counter, so a stop/close never leads to a surprise reset. If we
	 * provided .stop, the core would clear WDOG_HW_RUNNING first and stop
	 * feeding -- the machine would reset one timeout later.
	 */
	.ping = tachyum_wdt_keepalive,
	.set_timeout = tachyum_wdt_set_timeout,
	.set_pretimeout = tachyum_wdt_set_pretimeout,
	.get_timeleft = tachyum_wdt_get_timeleft,
};

static int tachyum_wdt_probe(struct platform_device *pdev)
{
	struct tachyum_wdt *wdt;
	int ret;

	wdt = devm_kzalloc(&pdev->dev, sizeof(*wdt), GFP_KERNEL);
	if (!wdt)
		return -ENOMEM;

#ifndef TACHYUM_WDT_NO_MMIO
	wdt->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(wdt->base))
		return dev_err_probe(&pdev->dev, PTR_ERR(wdt->base), "error mapping registers\n");
#endif

	wdt->wdd.parent = &pdev->dev;
	platform_set_drvdata(pdev, wdt);

	ret = tachyum_wdt_reset_init(&pdev->dev);
	if (ret)
		goto err_exit;

	watchdog_set_drvdata(&wdt->wdd, wdt);
	wdt->wdd.info = &tachyum_wdt_info;
	wdt->wdd.ops = &tachyum_wdt_ops;
	spin_lock_init(&wdt->lock);

	wdt->freq = 50000000;
	if (!wdt->freq) {
		dev_err(&pdev->dev, "get clock rate failed.\n");
		ret = -EINVAL;
		goto err_exit;
	}

	wdt->wdd.min_timeout = 1;
	wdt->wdd.max_timeout = tachyum_wdt_max_timeout(wdt);
	wdt->wdd.timeout = TACHYUM_WDT_DEFAULT_TIME;
	watchdog_init_timeout(&wdt->wdd, heartbeat, &pdev->dev);
	tachyum_wdt_set_pretimeout(&wdt->wdd, pretimeout);

	/*
	 * Seed timeout_ticks from the resolved timeout. Without this the first
	 * keepalive would reload the counter with 0 ticks (the probe-time
	 * set_timeout() used to be commented out), firing the watchdog almost
	 * immediately.
	 */
	wdt->timeout_ticks = tachyum_wdt_sec_to_ticks(wdt, wdt->wdd.timeout);

	watchdog_set_nowayout(&wdt->wdd, nowayout);
	watchdog_stop_on_reboot(&wdt->wdd);
	watchdog_stop_on_unregister(&wdt->wdd);

	/*
	 * The hardware counter cannot be stopped (see tachyum_wdt_stop_wdt()),
	 * so it is effectively always running. Mark it as such so the watchdog
	 * core feeds it from register time onward even before userspace opens
	 * /dev/watchdog. Combined with the absent watchdog_ops.stop, the core
	 * keeps the ping worker alive across a stop/close too.
	 */
	set_bit(WDOG_HW_RUNNING, &wdt->wdd.status);

	if (early_enable) {
		ret = tachyum_wdt_start_wdt(wdt);
		if (ret)
			goto err_exit;
	} else {
		tachyum_wdt_stop_wdt(wdt);
	}

	ret = watchdog_register_device(&wdt->wdd);
	if (ret)
		goto err_exit;

	__tachyum_wdog = &wdt->wdd;

	/*
	 * Hook the arch NMI dispatch last, once the device is fully registered:
	 * from here on an EXTINT pretimeout NMI will be routed to
	 * tachyum_wdt_isr(). Paired with tachyum_set_wdt_handler(NULL) in remove.
	 */
	tachyum_set_wdt_handler(tachyum_wdt_isr);

	return 0;

err_exit:
	tachyum_wdt_stop_wdt(wdt);

	return ret;
}

static void tachyum_wdt_remove(struct platform_device *pdev)
{
	struct tachyum_wdt *wdt = platform_get_drvdata(pdev);

	/*
	 * Unhook the NMI handler before tearing the device down so a late
	 * EXTINT NMI is acked by the arch dispatch instead of dereferencing a
	 * handler in about-to-be-freed module text.
	 */
	tachyum_set_wdt_handler(NULL);
	__tachyum_wdog = NULL;

	tachyum_wdt_stop_wdt(wdt);
	watchdog_unregister_device(&wdt->wdd);

#if 0
	if (pm_runtime_enabled(&pdev->dev))
		pm_runtime_disable(&pdev->dev);
	else
		/* disable clock without PM */
		tachyum_wdt_disable_clock(wdt);
#endif
}

static void tachyum_wdt_shutdown(struct platform_device *pdev)
{
	struct tachyum_wdt *wdt = platform_get_drvdata(pdev);

	tachyum_wdt_stop(&wdt->wdd);
}

static const struct of_device_id tachyum_wdt_match[] = {
	{ .compatible = "tachyum,wdt" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, tachyum_wdt_match);

static struct platform_driver tachyum_wdt_driver = {
	.probe = tachyum_wdt_probe,
	.remove = tachyum_wdt_remove,
	.shutdown = tachyum_wdt_shutdown,
	.driver = {
		.name = "tachyum_wdt",
		.of_match_table = tachyum_wdt_match,
	},
};
module_platform_driver(tachyum_wdt_driver);

MODULE_DESCRIPTION("Tachyum Watchdog Device Driver");
MODULE_LICENSE("GPL");
