// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */
#include <linux/kernel.h>
#include <linux/irq.h>
#include <linux/module.h>
#include <linux/mod_devicetable.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/serial_core.h>
#include <linux/serial_reg.h>
#include <linux/tty_flip.h>
#include <asm/cpu_registers.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <asm/inspect.h>

#define TACHYUM_MAX_UARTS	(2)

/*
    Enable in QEMU with:
       -append 'earlycon=tachyum_tile,115200n8 console=ttyTILE0' -tile_uart

    Simple driver for Tachyum Tile UART
*/

struct tile_port {
	struct uart_port	port;
	u64 			last_kuart;
	u64 			kuart_idx;
	unsigned int		mctrl;
	bool			rx_enabled;
	bool			tx_enabled;
};

static struct tile_port tile_port_static[TACHYUM_MAX_UARTS] = {0};
#define to_tile_port(p) ((container_of((p), struct tile_port, port)))

#define TILE_THREAD_SLEEP_MSEC	50
#define TILE_UART_TTY_NAME	"ttyTILE"
#define TILE_UART_NAME		"tachyum-tile-uart"
#define TILE_SERIAL_MAJOR	141

// Do not fill whole FIFO
#define KUARTx_CAN_WRITE(kuart)         (TACHYUM_KUART0_WR_SPACE_EXTR(kuart) > 2)
#define KUARTx_TTY_RX_VALID(kuart)      ((TACHYUM_KUART0_RX_VALID_MASK) & (kuart))
#define KUARTx_CAN_READ(kuart)          (TACHYUM_KUARTP0_READ_AVAIL_EXTR(kuart))


/* return only control bits */
#define KUARTx_CTRL_WRITE(value)							\
	(((value) & (TACHYUM_KUART0_RD_INT_EN_MASK | TACHYUM_KUART0_WR_INT_EN_MASK)) |	\
	 TACHYUM_KUART0_INT_WR_EN_MASK)

static u64 tile_port_peek_kuart(struct tile_port *tile_port)
{
	switch (tile_port->kuart_idx) {
		case 0: return csr_read(kuartp0);
		case 1: return csr_read(kuartp1);
		default: BUG_ON(1);
	}
}

static u64 tile_port_read_kuart(struct tile_port *tile_port)
{
	switch (tile_port->kuart_idx) {
		case 0: return csr_read(kuart0);
		case 1: return csr_read(kuart1);
		default: BUG_ON(1);
	}
}

static void tile_port_write_kuart(struct tile_port *tile_port, uint64_t value)
{
	switch (tile_port->kuart_idx) {
		case 0: csr_write(kuart0, value); break;
		case 1: csr_write(kuart1, value); break;
		default: BUG_ON(1);
	}
}

static void tile_port_write_kiexcr(struct tile_port *tile_port, uint64_t value)
{
	switch (tile_port->kuart_idx) {
		case 0: csr_write(kie0cr, value); break;
		case 1: csr_write(kie1cr, value); break;
		default: BUG_ON(1);
	}
}

static void tile_port_write_ctrl_kuart(struct tile_port *tile_port, uint64_t value)
{
	switch (tile_port->kuart_idx) {
		case 0: csr_write(kuart0, KUARTx_CTRL_WRITE(value)); break;
		case 1: csr_write(kuart1, KUARTx_CTRL_WRITE(value)); break;
		default: BUG_ON(1);
	}
}

static bool tile_port_insert_last_kuart(struct tile_port *tile_port, u64 last_kuart)
{
	if (tile_port->rx_enabled && KUARTx_TTY_RX_VALID(last_kuart)) {
		uart_insert_char(&tile_port->port, 0, UART_LSR_OE,
			TACHYUM_KUART0_FIFO_DATA_EXTR(last_kuart), TTY_NORMAL);
		return true;
	}
	return false;
}

static bool tile_port_read_to_last_kuart_with_insert(struct tile_port *tile_port)
{
	tile_port->last_kuart = tile_port_read_kuart(tile_port);
	return tile_port_insert_last_kuart(tile_port, tile_port->last_kuart);
}

static unsigned int tile_serial_tx_empty(struct uart_port *port)
{
	struct tile_port *tile_port = to_tile_port(port);
	u64 val = tile_port_peek_kuart(tile_port);

	return TACHYUM_KUART0_WR_SPACE_EXTR(val) == 128 ? TIOCSER_TEMT : 0;
}

static void tile_serial_set_mctrl(struct uart_port *port, unsigned int mctrl)
{ }

static unsigned int tile_serial_get_mctrl(struct uart_port *port)
{
	/* fake flags */
	return TIOCM_CTS | TIOCM_DSR | TIOCM_CAR;
}

/*
 * serial core request to (re)enable tx
 */
static void tile_serial_start_tx(struct uart_port *port)
{
	struct tile_port *tile_port = to_tile_port(port);
	struct tty_port *tport = &tile_port->port.state->port;
	u64 kuart_ctrl_val = tile_port->rx_enabled ? TACHYUM_KUART0_RD_INT_EN_MASK : 0;

	tile_port->tx_enabled = 1;
	kuart_ctrl_val |= TACHYUM_KUART0_WR_INT_EN_MASK;

	// flush function of serial_core.c is calling 'start_tx' with empty xmit
	if (kfifo_is_empty(&tport->xmit_fifo))
		return;

	tile_port_write_ctrl_kuart(tile_port, kuart_ctrl_val);
}

/*
 * serial core request to disable tx ASAP
 */
static void tile_serial_stop_tx(struct uart_port *port)
{
	struct tile_port *tile_port = to_tile_port(port);
	u64 kuart_ctrl_val = tile_port->rx_enabled ? TACHYUM_KUART0_RD_INT_EN_MASK : 0;

	tile_port_write_ctrl_kuart(tile_port, kuart_ctrl_val);
	tile_port->tx_enabled = 0;
}

/*
 * serial core request to stop rx, called before port shutdown
 */
static void tile_serial_stop_rx(struct uart_port *port)
{
	struct tile_port *tile_port = to_tile_port(port);
	u64 kuart_ctrl_val = tile_port->tx_enabled ? TACHYUM_KUART0_WR_INT_EN_MASK : 0;

	tile_port_write_ctrl_kuart(tile_port, kuart_ctrl_val);
	tile_port->rx_enabled = 0;
}

#if defined(CONFIG_CONSOLE_POLL)
static int tile_serial_poll_getchar(struct uart_port *port)
{
	struct tile_port *tile_port = to_tile_port(port);

	tile_port->last_kuart = tile_port_read_kuart(tile_port);
	if (!(TACHYUM_KUART0_RX_VALID_MASK & tile_port->last_kuart))
		return NO_POLL_CHAR;

	return TACHYUM_KUART0_FIFO_DATA_EXTR(tile_port->last_kuart);
}

static int tile_serial_poll_init(struct uart_port *port)
{
	return 0;
}
#endif

// static void tile_serial_break_ctl(struct uart_port *port, int break_state)
// { }

static irqreturn_t tile_serial_isr(int irq, void *dev_id)
{
	struct tile_port *tile_port = to_tile_port(dev_id);
	struct tty_port *tport = &tile_port->port.state->port;
	bool received = false;
	u8 ch;
	u64 last_kuart;

	inc_irq_stat(irq_tachyum_kuart_irq_count);

	spin_lock(&tile_port->port.lock);
	do {
		last_kuart = tile_port->last_kuart = tile_port_read_kuart(tile_port);
		/*
		 * has valid data in RX_FIFO and RX_FIFO interrupts
		 * are enabled (means TTY is ready to receive char)
		 */
		received |= tile_port_insert_last_kuart(tile_port, last_kuart);

		/* has space to feed TX FIFO */
		if (tile_port->tx_enabled && KUARTx_CAN_WRITE(last_kuart)) {
			uart_port_tx_limited(&tile_port->port, ch, 1,
				true,
				tile_port_write_kuart(tile_port, ch),
				({}));
			tile_port->tx_enabled = !kfifo_is_empty(&tport->xmit_fifo) && !uart_tx_stopped(&tile_port->port);
		}
	} while (KUARTx_CAN_READ(last_kuart) || (KUARTx_CAN_WRITE(last_kuart) && tile_port->tx_enabled));

	/*
	 * Re-arm the interrupts to match the current rx/tx enable state (TX is
	 * disabled here once 'xmit' has drained). This must run under port.lock:
	 * doing it after the unlock would (a) race with a concurrent
	 * start_tx/stop_tx/stop_rx on another CPU and overwrite its ctrl write
	 * with stale state, and (b) unconditionally re-enable the RX interrupt
	 * even after stop_rx() had disabled it (breaking the stop_rx contract at
	 * port shutdown).
	 */
	tile_port_write_ctrl_kuart(tile_port,
		TACHYUM_KUART0_RD_INT_EN_DEPS(tile_port->rx_enabled) |
		TACHYUM_KUART0_WR_INT_EN_DEPS(tile_port->tx_enabled));
	spin_unlock(&tile_port->port.lock);

	if (received)
		tty_flip_buffer_push(&tile_port->port.state->port);

	if (kfifo_len(&tport->xmit_fifo) < WAKEUP_CHARS)
		uart_write_wakeup(&tile_port->port);

	return IRQ_HANDLED;
}

void tile_serial_do_isr(int uart_idx);
void tile_serial_do_isr(int uart_idx)
{
	if (uart_idx < TACHYUM_MAX_UARTS)
		tile_serial_isr(10 + uart_idx, &tile_port_static[uart_idx].port);
}

static int tile_serial_startup(struct uart_port *port)
{
	unsigned long flags;
	struct tile_port *tile_port = to_tile_port(port);

	spin_lock_irqsave(&port->lock, flags);

	tile_port_write_ctrl_kuart(tile_port, TACHYUM_KUART0_RD_INT_EN_MASK);
	tile_port->rx_enabled = 1;

	spin_unlock_irqrestore(&port->lock, flags);
	return 0;
}

static void tile_serial_shutdown(struct uart_port *port)
{ }

static void tile_serial_set_termios(struct uart_port *port, struct ktermios *new, const struct ktermios *old)
{ }

static const char *tile_serial_type(struct uart_port *port)
{
	return port->type == PORT_ARC ? TILE_UART_NAME : NULL;
}

static void tile_serial_release_port(struct uart_port *port)
{ }

static int tile_serial_request_port(struct uart_port *port)
{
	return 0;
}

static int tile_serial_verify_port(struct uart_port *port, struct serial_struct *ser)
{
	if (port->type != PORT_UNKNOWN && ser->type != PORT_ARC)
		return -EINVAL;
	return 0;
}

static void tile_serial_config_port(struct uart_port *port, int flags)
{
	/* Hijack ARCH port ID */
	if (flags & UART_CONFIG_TYPE)
		port->type = PORT_ARC;
}

static void tile_serial_poll_putchar(struct uart_port *port, unsigned char chr)
{
	struct tile_port *tile_port = to_tile_port(port);
	bool received = false;

	/* Keep in infinite loop until there is some room in TXFIFO */
	if (tile_port_read_to_last_kuart_with_insert(tile_port)) {
		received = true;
	}
	while (!TACHYUM_KUART0_WR_SPACE_EXTR(tile_port->last_kuart)) {
		cpu_relax();
		if (tile_port_read_to_last_kuart_with_insert(tile_port)) {
			received = true;
		}
	}

	tile_port_write_kuart(tile_port, TACHYUM_KUART0_FIFO_DATA_DEPS(chr));
	if (received)
		tty_flip_buffer_push(&tile_port->port.state->port);
}

static const struct uart_ops tile_serial_pops = {
	.tx_empty	= tile_serial_tx_empty,
	.set_mctrl	= tile_serial_set_mctrl,
	.get_mctrl	= tile_serial_get_mctrl,
	.stop_tx	= tile_serial_stop_tx,
	.start_tx	= tile_serial_start_tx,
	//(*throttle)(struct uart_port *);
	//(*unthrottle)(struct uart_port *);
	//(*send_xchar)(struct uart_port *, char ch);
	.stop_rx	= tile_serial_stop_rx,
	//(*enable_ms)(struct uart_port *);
	// .break_ctl	= tile_serial_break_ctl,
	.startup	= tile_serial_startup,
	.shutdown	= tile_serial_shutdown,
	//(*flush_buffer)(struct uart_port *);
	.set_termios	= tile_serial_set_termios,
	//(*set_ldisc)(struct uart_port *, struct ktermios *);
	//(*pm)(struct uart_port *, unsigned int state, unsigned int oldstate);
	.type		= tile_serial_type,
	.release_port	= tile_serial_release_port,
	.request_port	= tile_serial_request_port,
	.config_port	= tile_serial_config_port,
	.verify_port	= tile_serial_verify_port,
#if defined(CONFIG_CONSOLE_POLL)
	.poll_init	= tile_serial_poll_init,
	.poll_put_char	= tile_serial_poll_putchar,
	.poll_get_char	= tile_serial_poll_getchar,
#endif
};

static void wait_for_xmitr(struct uart_port *port)
{
	/* Wait up to 5ms for the character(s) to be sent. */
	unsigned int tmout = 5000;

	while (--tmout) {
		if (tile_serial_tx_empty(port))
			break;
		udelay(1);
	}
}

static void tile_serial_console_write(struct console *co, const char *s, unsigned int count)
{
	struct uart_port *port = &tile_port_static[co->index].port;
	int locked = 1;
	unsigned long flags;

	BUG_ON(co->index < 0 || co->index >= TACHYUM_MAX_UARTS);

	if (oops_in_progress)
		locked = spin_trylock_irqsave(&port->lock, flags);
	else
		spin_lock_irqsave(&port->lock, flags);

	/* call helper to deal with \r\n */
	uart_console_write(port, s, count, tile_serial_poll_putchar);

	/* and wait for transmit to finish */
	wait_for_xmitr(port);

	if (locked)
		spin_unlock_irqrestore(&port->lock, flags);
}

static int tile_serial_console_setup(struct console *co, char *options)
{
	struct uart_port *port;
	int baud = 115200;
	int bits = 8;
	int parity = 'n';
	int flow = 'n';

	if (co->index < 0 || co->index >= TACHYUM_MAX_UARTS)
		return -EINVAL;

	port = &tile_port_static[co->index].port;
	if (!port->membase)
		return -ENODEV;

	if (options)
		uart_parse_options(options, &baud, &parity, &bits, &flow);

	/* port->lock is initialized here */
	return uart_set_options(port, co, baud, parity, bits, flow);
}

static struct console tile_console;

static struct uart_driver tile_uart_driver = {
	.owner		= THIS_MODULE,
	.driver_name	= TILE_UART_NAME,
	.dev_name	= TILE_UART_TTY_NAME,
	.major		= TILE_SERIAL_MAJOR,
	.minor		= 0,
	.nr		= TACHYUM_MAX_UARTS,
	.cons		= &tile_console,
};

static struct console tile_console = {
	.name	= TILE_UART_TTY_NAME,
	.write	= tile_serial_console_write,
	.device	= uart_console_device,
	.setup	= tile_serial_console_setup,
	.flags	= CON_PRINTBUFFER,
	.index	= -1,
	.data	= &tile_uart_driver
};

/*
 * The port embedded in struct earlycon_device is not backed by a
 * struct tile_port, so it must never be handed to tile_serial_poll_putchar()
 * (which does container_of() back to tile_port).  Write through the
 * matching tile_port_static[] entry instead.
 */
static void tile_serial_early_write(struct console *con, const char *s, unsigned n)
{
	struct uart_port *port = &tile_port_static[con->index].port;

	uart_console_write(port, s, n, tile_serial_poll_putchar);
	wait_for_xmitr(port);
}

static int __init tile_serial_early_console_setup(struct earlycon_device *device, const char *opt)
{
	struct console *con = device->con;

	if (con->index < 0 || con->index >= TACHYUM_MAX_UARTS)
		return -ENODEV;

	tile_port_static[con->index].kuart_idx = con->index;
	con->write = tile_serial_early_write;
	return 0;
}

OF_EARLYCON_DECLARE(tachyum_tile, "tachyum,tile-uart", tile_serial_early_console_setup);

static int __init tile_console_init(void)
{
	register_console(&tile_console);
	return 0;
}
console_initcall(tile_console_init);

/*
 * platform driver probe/remove callback
 */
static int tile_serial_probe(struct platform_device *pdev)
{
	int result, uart_idx = 0;
	struct uart_port *port;

	if (!pdev->dev.of_node)
		return -ENODEV;

	// of_node_get(pdev->of_node);
	// addr = of_get_address(pdev->of_node, 0, NULL, NULL);
	if (of_property_read_u32(pdev->dev.of_node, "reg", &uart_idx) < 0)
		panic("missing 'reg' node");

	if (uart_idx >= TACHYUM_MAX_UARTS)
		return -ENXIO;

	tile_port_static[uart_idx].kuart_idx = uart_idx;
	port = &tile_port_static[uart_idx].port;
	memset(port, 0, sizeof(*port));

	port->iotype = UPIO_MEM; /* driver specific type */
	port->dev = &pdev->dev;
	port->ops = &tile_serial_pops;
	port->line = uart_idx;
	port->fifosize = 128;
	port->flags = UPF_BOOT_AUTOCONF | UPF_SPD_VHI;
	port->irq = platform_get_irq(pdev, 0);
	if (port->irq <= 0)
		return -ENXIO;

	/* set default IRQ priority level */
	tile_port_write_kiexcr(&tile_port_static[uart_idx], (TACHYUM_xIE0CR_EN_MASK |
				TACHYUM_xIE0CR_IRQL_DEPS(TACHYUM_IRQL_DEFAULT)));

	/*
	* Put something here !0 to pass condition in 'uart_configure_port'
	* Userspace range address (1) causes exception if ever accessed
	*/
	port->membase = (void*)(1);
	tile_port_static[uart_idx].last_kuart = tile_port_read_kuart(&tile_port_static[uart_idx]);

	result = uart_add_one_port(&tile_uart_driver, port);
	if (result) {
		port->membase = NULL;
		return result;
	}
	platform_set_drvdata(pdev, port);
	return 0;
}

static void tile_serial_remove(struct platform_device *pdev)
{ }

static const struct of_device_id tile_serial_dt_ids[] = {
	{ .compatible = "tachyum,tile-uart" },
	{ }
};

static struct platform_driver tile_serial_platform_driver = {
	.probe	= tile_serial_probe,
	.remove	= tile_serial_remove,
	.driver	= {
		.owner		= THIS_MODULE,
		.name		= KBUILD_MODNAME,
		.of_match_table = tile_serial_dt_ids,
	}
};

static int __init tile_serial_init(void)
{
	int result = uart_register_driver(&tile_uart_driver);
	if (result)
		return result;

	result = platform_driver_register(&tile_serial_platform_driver);
	if (result)
		uart_unregister_driver(&tile_uart_driver);

	return result;
}

static void __exit tile_serial_exit(void)
{
	platform_driver_unregister(&tile_serial_platform_driver);
	uart_unregister_driver(&tile_uart_driver);
}

module_init(tile_serial_init);
module_exit(tile_serial_exit);

MODULE_DESCRIPTION("Tachyum tile serial driver");
MODULE_LICENSE("GPL v2");
