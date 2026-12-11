/* NIC-Tiros — the SX1262 (sx_io) on Zephyr: SPI21 and its pins from the overlay; the Wio-SX1262's
 * RF_SW on P0.04 (PINS.md), high to receive and low to send as Seeed's kit drives it — the
 * direction itself DIO2's. */
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <psa/crypto.h>
#include "glue.h"

static const struct spi_dt_spec lora = SPI_DT_SPEC_GET(DT_NODELABEL(lora), SPI_WORD_SET(8) | SPI_TRANSFER_MSB);
static const struct gpio_dt_spec busy = GPIO_DT_SPEC_GET(DT_NODELABEL(lora_busy), gpios);
static const struct gpio_dt_spec dio1 = GPIO_DT_SPEC_GET(DT_NODELABEL(lora_dio1), gpios);
static const struct gpio_dt_spec nreset = GPIO_DT_SPEC_GET(DT_NODELABEL(lora_reset), gpios);
static const struct gpio_dt_spec rfsw = GPIO_DT_SPEC_GET(DT_NODELABEL(lora_rf_sw), gpios);

static void xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n)
{
	(void)ctx;
	struct spi_buf t = { (void *)tx, n }, r = { rx, n };
	struct spi_buf_set ts = { &t, 1 }, rs = { &r, 1 };
	spi_transceive_dt(&lora, &ts, rx ? &rs : NULL);
}
static int is_busy(void *ctx) { (void)ctx; return gpio_pin_get_dt(&busy); }
static int is_dio1(void *ctx) { (void)ctx; return gpio_pin_get_dt(&dio1); }
static void reset(void *ctx, int level) { (void)ctx; gpio_pin_set_dt(&nreset, !level); }   /* active low */
static void rf_sw(void *ctx, int receive) { (void)ctx; gpio_pin_set_dt(&rfsw, receive); }
static void sleep(void *ctx, uint32_t ms) { (void)ctx; k_msleep(ms ? ms : 1); }
static uint32_t rnd(void *ctx) { uint32_t r = 7; (void)ctx; psa_generate_random((uint8_t *)&r, sizeof(r)); return r; }   /* the CAD's back-off: PSA's random, CRACEN's */

static const struct sx_io IO = { xfer, is_busy, is_dio1, reset, rf_sw, sleep, rnd, NULL, 0x02 /* the module's TCXO at 1.8 V */ };

const struct sx_io *radio_io(void)
{
	gpio_pin_configure_dt(&busy, GPIO_INPUT);
	gpio_pin_configure_dt(&dio1, GPIO_INPUT);
	gpio_pin_configure_dt(&nreset, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&rfsw, GPIO_OUTPUT_ACTIVE);
	return &IO;
}
