/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2020 Tachyum, Inc
 */

#include <linux/reboot.h>
#include <linux/smp.h>
#include <asm/io.h>
#include <asm/csr.h>

#if defined(CONFIG_TACHYUM_INSPECT_UPTIME)

/*
 * The correct timestamps are set early at the boot.
 * Set some non-zero value to prevent .bss cleaning later.
 */
u64 tachyum_start_count = 1;
u64 tachyum_start_time = 1;

static void tachyum_print_u64(u64 value)
{
	int i;
	u8 nibble;

	for (i = 60; i >= 0; i -= 4) {
		nibble = (value >> i) & 0xF;
		nibble = nibble >= 10 ? nibble - 10 + 'A' : nibble + '0';
		csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(nibble));
	}
}

static void tachyum_kreset_msg(void) {
	u64 count = csr_read(kinst);
	u64 time = csr_read(ktime);

	/* Wait until we have room to write data at once */
	while (TACHYUM_KUART0_WR_SPACE_EXTR(csr_read(kuart0)) != 128) {
		__asm("nop");
	}

	/* Final message */
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(13));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(10));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('S'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('T'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(tachyum_start_count);
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(tachyum_start_time);

	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(13));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(10));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('E'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('T'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(count);
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(time);

	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(13));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(10));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('U'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS('T'));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(count - tachyum_start_count);
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(':'));
	tachyum_print_u64(time - tachyum_start_time);

	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(13));
	csr_write(kuart0, TACHYUM_KUART0_FIFO_DATA_DEPS(10));

	/* Wait until all chars are transmitted to output before reseting the chip */
	while (TACHYUM_KUART0_WR_SPACE_EXTR(csr_read(kuart0)) != 128) {
		__asm("nop");
	}
}
#endif

static void default_power_off(void)
{
#if defined(CONFIG_TACHYUM_INSPECT_UPTIME)
	tachyum_kreset_msg();
#endif
	csr_write(kreset, TACHYUM_KRESET_POWER_OFF);
}

void (*pm_power_off)(void) = default_power_off;
EXPORT_SYMBOL(pm_power_off);

void machine_restart(char *cmd)
{
	local_irq_disable();
	smp_send_stop();
	do_kernel_restart(cmd);
	csr_write(kreset, TACHYUM_KRESET_P_RESET);
	while (1);
}

void machine_halt(void)
{
	local_irq_disable();
	smp_send_stop();
	csr_write(kreset, TACHYUM_KRESET_POWER_OFF);
	while (1);
}

void machine_power_off(void)
{
	local_irq_disable();
	/*
	 * 'pm_power_off' reference can be overwriten/implemented by
	 * PMIC/power/regulator driver to cut off the power supply.
	 */
	pm_power_off();
	while (1);
}
