/* NIC-Tiros — the MIA-M10Q: UBX parsed from its UART as the bytes come, its time pulse captured on
 * the unit's clock; each NAV-PVT handed on with the last pulse — the pulse marks the start of the
 * second the NAV-PVT that follows it names (u-blox's time pulse, aligned to the top of the second). */
#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <zephyr/sys/ring_buffer.h>
#include "glue.h"

static const struct device *const uart = DEVICE_DT_GET(DT_NODELABEL(uart24));
static const struct gpio_dt_spec pps = GPIO_DT_SPEC_GET(DT_NODELABEL(gnss_pps), gpios);
static struct gpio_callback pps_cb;
static struct ubx_parser parser;
static gnss_pvt_fn pvt_fn;
static volatile uint64_t pps_cycles;
static volatile int pps_fresh;
static volatile int spoke, framed;       /* a byte from the receiver; a UBX frame whole */
static volatile int again;               /* a start since the last byte parsed: the parser begun anew */
static int hooked;                       /* the pulse's and the UART's handlers set, once */
RING_BUF_DECLARE(rx_ring, 1024);         /* a second of NAV-PVT at 10 Hz */
static K_SEM_DEFINE(rx_sem, 0, 1);

/* How long the receiver is waited for — its first byte after its rail comes on, then its first
 * UBX frame after the set-up: to be tried on the kit. */
#define GNSS_WAIT_MS 1500

static void on_pps(const struct device *d, struct gpio_callback *cb, uint32_t pins)
{
	(void)d; (void)cb; (void)pins;
	pps_cycles = k_cycle_get_64();
	pps_fresh = 1;
}

/* The interrupt only moves the bytes on: a NAV-PVT's handler writes to the record under its lock,
 * which an interrupt may not take. */
static void on_uart(const struct device *d, void *ud)
{
	uint8_t buf[32];
	int n;
	(void)ud;
	if (!uart_irq_update(d) || !uart_irq_rx_ready(d)) {
		return;
	}
	while ((n = uart_fifo_read(d, buf, sizeof(buf))) > 0) {
		spoke = 1;
		ring_buf_put(&rx_ring, buf, n);
	}
	k_sem_give(&rx_sem);
}

static void rx_thread(void)
{
	uint8_t buf[64];
	uint32_t n;

	for (;;) {
		k_sem_take(&rx_sem, K_FOREVER);
		if (again) {
			again = 0;
			ubx_reset(&parser);
		}
		while ((n = ring_buf_get(&rx_ring, buf, sizeof(buf))) > 0) {
			for (uint32_t i = 0; i < n; i++) {
				struct nav_pvt v;
				if (!ubx_byte(&parser, buf[i])) {
					continue;
				}
				framed = 1;
				if (!ubx_nav_pvt(&parser, &v) && pvt_fn) {
					int fresh = pps_fresh;
					pps_fresh = 0;
					pvt_fn(&v, pps_cycles, fresh);
				}
			}
		}
	}
}
K_THREAD_DEFINE(gnss_rx, 4096, rx_thread, NULL, NULL, NULL, 5, 0, 0);

static int waited(const volatile int *flag)
{
	for (int ms = 0; !*flag; ms++) {
		if (ms >= GNSS_WAIT_MS) {
			return -ETIMEDOUT;
		}
		k_msleep(1);
	}
	return 0;
}

int gnss_start(gnss_pvt_fn on_pvt, uint16_t rate_ms)
{
	uint8_t setup[80];
	size_t n = ubx_setup(setup, sizeof(setup), rate_ms);

	(void)device_init(uart);              /* UART24 deferred: set up once the rail is on */
	if (!device_is_ready(uart)) {
		return -ENODEV;
	}
	pvt_fn = on_pvt;
	spoke = framed = 0;
	pps_fresh = 0;                       /* a pulse from before a stop is no NAV-PVT's */
	again = 1;
	(void)pm_device_action_run(uart, PM_DEVICE_ACTION_RESUME);   /* after a stop; else as it is */
	gpio_pin_configure_dt(&pps, GPIO_INPUT);
	if (!hooked) {
		hooked = 1;
		gpio_init_callback(&pps_cb, on_pps, BIT(pps.pin));
		gpio_add_callback(pps.port, &pps_cb);
		uart_irq_callback_user_data_set(uart, on_uart, NULL);
	}
	gpio_pin_interrupt_configure_dt(&pps, GPIO_INT_EDGE_RISING);
	uart_irq_rx_enable(uart);
	if (waited(&spoke)) {                /* a set-up sent before the receiver is up is lost */
		return -ETIMEDOUT;
	}
	for (size_t i = 0; i < n; i++) {
		uart_poll_out(uart, setup[i]);
	}
	return waited(&framed);
}

/* Before the receiver's rail goes off: no pin of ours left holding an unpowered receiver up — the
 * UART to its sleep state (its pins let go), the pulse let go. Its RESET_N is not wired: the
 * receiver is started anew by its rail (PINS.md). */
void gnss_stop(void)
{
	if (!device_is_ready(uart)) {         /* never set up: its pins as from the reset */
		gpio_pin_configure_dt(&pps, GPIO_DISCONNECTED);
		return;
	}
	uart_irq_rx_disable(uart);
	gpio_pin_interrupt_configure_dt(&pps, GPIO_INT_DISABLE);
	(void)pm_device_action_run(uart, PM_DEVICE_ACTION_SUSPEND);
	gpio_pin_configure_dt(&pps, GPIO_DISCONNECTED);
}
