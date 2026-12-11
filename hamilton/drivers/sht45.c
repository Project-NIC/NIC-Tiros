/* NIC-Tiros — Sensirion's SHT45, as sht45.h sets it out. */
#include "sht45.h"

uint8_t sht_crc(const uint8_t *d, size_t n)
{
	uint8_t c = 0xFF;
	for (size_t i = 0; i < n; i++) {
		c ^= d[i];
		for (int k = 0; k < 8; k++) {
			c = (uint8_t)(c & 0x80 ? (c << 1) ^ 0x31 : c << 1);
		}
	}
	return c;
}

int sht_start(const struct bus *b, uint8_t cmd)
{
	return b->xfer(b->ctx, &cmd, 1, 0, 0) ? -2 : 0;
}

int sht_read(const struct bus *b, int16_t *t_cc, int16_t *rh_c)
{
	uint8_t d[6];
	if (b->xfer(b->ctx, 0, 0, d, 6)) {
		return -2;
	}
	if (sht_crc(d, 2) != d[2] || sht_crc(d + 3, 2) != d[5]) {
		return -1;
	}
	uint32_t st = (uint32_t)(d[0] << 8 | d[1]), srh = (uint32_t)(d[3] << 8 | d[4]);
	*t_cc = (int16_t)(-4500 + (int32_t)((17500u * st + 32767u) / 65535u));     /* (2) */
	*rh_c = (int16_t)(-600 + (int32_t)((12500u * srh + 32767u) / 65535u));     /* (1) */
	return 0;
}
