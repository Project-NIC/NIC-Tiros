/* NIC-Tiros — Memsic's MMC5983MA, as mmc5983ma.h sets it out; its register map, rev A p. 12–16. */
#include "mmc5983ma.h"

#define XOUT0 0x00            /* X, Y, Z [17:10] and [9:2], then XYZout2 */
#define CTRL0 0x09            /* bit 5 Auto_SR_en */
#define CTRL1 0x0A            /* BW [1:0]; bit 7 SW_RST */
#define CTRL2 0x0B            /* Cm_freq [2:0], Cmm_en bit 3, Prd_set [6:4], En_prd_set bit 7 */
#define PRODUCT_ID 0x2F

int mag_init(const struct bus *b)
{
	uint8_t id = 0;
	bus_put(b, CTRL1, 0x80);                     /* software reset: 10 ms */
	b->sleep_ms(10);
	if (bus_get(b, PRODUCT_ID, &id)) {
		return -2;
	}
	if (id != MAG_PRODUCT_ID) {
		return -1;
	}
	int e = bus_put(b, CTRL1, 0x01)              /* BW 01: 4 ms, 200 Hz */
		| bus_put(b, CTRL0, 0x20)               /* the automatic SET/RESET */
		| bus_put(b, CTRL2, 0x80 | 3 << 4 | 0x08 | 0x06);  /* periodic SET every 100; continuous at 200 Hz */
	return e ? -2 : 0;
}

int mag_read(const struct bus *b, int16_t xyz[3])
{
	uint8_t d[6];
	if (b->read(b->ctx, XOUT0, d, 6)) {
		return -2;
	}
	for (int k = 0; k < 3; k++) {                /* 16 bits, unsigned around 32768 */
		xyz[k] = (int16_t)((d[2 * k] << 8 | d[2 * k + 1]) - 32768);
	}
	return 0;
}

int mag_sleep(const struct bus *b)
{
	return bus_put(b, CTRL2, 0) ? -2 : 0;
}
