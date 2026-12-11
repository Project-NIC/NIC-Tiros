/* NIC-Tiros — a sensor's bus (bus.h) over Zephyr's SPI (the read bit 0x80, as the LSM6DSV320X
 * wants) and I2C. */
#include <zephyr/kernel.h>
#include "glue.h"

static int spi_rd(void *ctx, uint8_t reg, uint8_t *buf, size_t n)
{
	const struct spi_dt_spec *s = ctx;
	uint8_t a = reg | 0x80;
	struct spi_buf tx = { &a, 1 }, rx[2] = { { 0, 1 }, { buf, n } };
	struct spi_buf_set ts = { &tx, 1 }, rs = { rx, 2 };
	return spi_transceive_dt(s, &ts, &rs);
}
static int spi_wr(void *ctx, uint8_t reg, const uint8_t *buf, size_t n)
{
	const struct spi_dt_spec *s = ctx;
	struct spi_buf tx[2] = { { &reg, 1 }, { (void *)buf, n } };
	struct spi_buf_set ts = { tx, 2 };
	return spi_write_dt(s, &ts);
}
static int i2c_rd(void *ctx, uint8_t reg, uint8_t *buf, size_t n) { return i2c_burst_read_dt(ctx, reg, buf, n); }
static int i2c_wr(void *ctx, uint8_t reg, const uint8_t *buf, size_t n) { return i2c_burst_write_dt(ctx, reg, buf, n); }
static int i2c_xf(void *ctx, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx)
{
	if (ntx && i2c_write_dt(ctx, tx, ntx)) {
		return -1;
	}
	return nrx ? i2c_read_dt(ctx, rx, nrx) : 0;
}
static void sleep_ms(uint32_t ms) { k_msleep(ms); }

struct bus bus_spi(const struct spi_dt_spec *spec)
{
	struct bus b = { spi_rd, spi_wr, 0, sleep_ms, (void *)spec };
	return b;
}

struct bus bus_i2c(const struct i2c_dt_spec *spec)
{
	struct bus b = { i2c_rd, i2c_wr, i2c_xf, sleep_ms, (void *)spec };
	return b;
}
