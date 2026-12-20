/* NIC-Tiros — Ham's two SX1262 through the units' driver (hamilton/drivers/sx1262.c): radio A on
 * SPI21, radio B on SPI20, each with its own reset, BUSY, DIO1 and RF switch (ham/BOARD.md). The
 * Wio-SX1262's TCXO fed by DIO3 at 1.8 V, transmit or receive set by DIO2, RF_SW held high to
 * receive and low to send (Seeed's module sheet V1.0) — as on the units. */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "app.h"
#include "listen.h"
#include "radio.h"
#include "sx1262.h"

LOG_MODULE_REGISTER(radio, LOG_LEVEL_INF);

struct pins {
	struct spi_dt_spec spi;
	struct gpio_dt_spec busy, dio1, reset, rf_sw;
};

#define SPI_OP (SPI_WORD_SET(8) | SPI_TRANSFER_MSB)
static const struct pins P[2] = {
	[CH_A] = { SPI_DT_SPEC_GET(DT_NODELABEL(radio_a), SPI_OP),
		   GPIO_DT_SPEC_GET(DT_NODELABEL(a_busy), gpios), GPIO_DT_SPEC_GET(DT_NODELABEL(a_dio1), gpios),
		   GPIO_DT_SPEC_GET(DT_NODELABEL(a_reset), gpios), GPIO_DT_SPEC_GET(DT_NODELABEL(a_rf_sw), gpios) },
	[CH_B] = { SPI_DT_SPEC_GET(DT_NODELABEL(radio_b), SPI_OP),
		   GPIO_DT_SPEC_GET(DT_NODELABEL(b_busy), gpios), GPIO_DT_SPEC_GET(DT_NODELABEL(b_dio1), gpios),
		   GPIO_DT_SPEC_GET(DT_NODELABEL(b_reset), gpios), GPIO_DT_SPEC_GET(DT_NODELABEL(b_rf_sw), gpios) },
};
static struct sx sx[2];

static void io_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n)
{
	const struct pins *p = ctx;
	struct spi_buf t = { (void *)tx, n }, r = { rx, n };
	struct spi_buf_set ts = { &t, 1 }, rs = { &r, 1 };
	spi_transceive_dt(&p->spi, &ts, rx ? &rs : NULL);
}
static int io_busy(void *ctx) { return gpio_pin_get_dt(&((const struct pins *)ctx)->busy); }
static int io_dio1(void *ctx) { return gpio_pin_get_dt(&((const struct pins *)ctx)->dio1); }
/* the driver's level is the pin's: 0 holds the chip in reset; the devicetree's flag is active low */
static void io_reset(void *ctx, int level) { gpio_pin_set_dt(&((const struct pins *)ctx)->reset, !level); }
static void io_rf_sw(void *ctx, int receive) { gpio_pin_set_dt(&((const struct pins *)ctx)->rf_sw, receive); }
static void io_sleep(void *ctx, uint32_t ms) { (void)ctx; k_msleep(ms ? ms : 1); }
static uint32_t io_random(void *ctx) { uint32_t r = 7; (void)ctx; random_bytes(&r, sizeof(r)); return r; }

static const struct sx_io IO[2] = {
	[CH_A] = { io_xfer, io_busy, io_dio1, io_reset, io_rf_sw, io_sleep, io_random, (void *)&P[CH_A], 0x02 /* 1.8 V */ },
	[CH_B] = { io_xfer, io_busy, io_dio1, io_reset, io_rf_sw, io_sleep, io_random, (void *)&P[CH_B], 0x02 },
};

static int one(int ch, const struct radio_mode *m)
{
	const struct pins *p = &P[ch];
	struct sx_mode s = { m->freq_hz, m->sf, m->bw_khz, m->power_dbm };

	if (!spi_is_ready_dt(&p->spi) || gpio_pin_configure_dt(&p->busy, GPIO_INPUT) ||
	    gpio_pin_configure_dt(&p->dio1, GPIO_INPUT) || gpio_pin_configure_dt(&p->reset, GPIO_OUTPUT_INACTIVE) ||
	    gpio_pin_configure_dt(&p->rf_sw, GPIO_OUTPUT_ACTIVE)) {
		return -1;
	}
	if (sx_init(&sx[ch], &IO[ch], &s)) {
		LOG_ERR("no SX1262 on channel %c", ch == CH_A ? 'A' : 'B');
		sx[ch].io = 0;                     /* not used */
		return -1;
	}
	sx_listen(&sx[ch]);
	LOG_INF("channel %c: %u Hz, SF%u, %u kHz", ch == CH_A ? 'A' : 'B', m->freq_hz, m->sf, m->bw_khz);
	return 0;
}

int radio_init(const struct radio_mode *a, const struct radio_mode *b)
{
	return (one(CH_A, a) ? 1 : 0) | (one(CH_B, b) ? 2 : 0);
}

int radio_poll(int ch, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db)
{
	return sx[ch].io ? sx_poll(&sx[ch], buf, cap, rssi_dbm, snr_db) : 0;
}

int radio_send(int ch, const uint8_t *buf, size_t len)
{
	if (!sx[ch].io) {
		return -1;
	}
	int r = sx_send(&sx[ch], buf, len);
	sx_listen(&sx[ch]);                /* back to listening at once */
	return r;
}
