/* NIC-Tiros — a sensor's bus as the drivers see it: registers read and written (SPI or I2C), a
 * bare transfer for the parts that take commands (SHT45), a pause. Zephyr's spi/i2c behind it on
 * the unit, a made-up chip behind it in the tests. 0 good. */
#ifndef TIROS_BUS_H
#define TIROS_BUS_H
#include <stddef.h>
#include <stdint.h>

struct bus {
	int (*read)(void *ctx, uint8_t reg, uint8_t *buf, size_t n);
	int (*write)(void *ctx, uint8_t reg, const uint8_t *buf, size_t n);
	int (*xfer)(void *ctx, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx);
	void (*sleep_ms)(uint32_t ms);
	void *ctx;
};

static inline int bus_put(const struct bus *b, uint8_t reg, uint8_t v) { return b->write(b->ctx, reg, &v, 1); }
static inline int bus_get(const struct bus *b, uint8_t reg, uint8_t *v) { return b->read(b->ctx, reg, v, 1); }

#endif
