/* NIC-Tiros — Bosch's BMP585, as bmp585.h sets it out; registers from the datasheet's §8. */
#include "bmp585.h"

#define CHIP_ID 0x01
#define TEMP_XLSB 0x1D       /* 0x1D–0x1F temperature, 0x20–0x22 pressure, little-endian */
#define STATUS 0x28
#define DSP_IIR 0x31
#define OSR_CONFIG 0x36      /* osr_t [2:0], osr_p [5:3], press_en bit 6 */
#define ODR_CONFIG 0x37      /* pwr_mode [1:0], odr [6:2], deep_dis bit 7 */
#define CMD 0x7E

int baro_init(const struct bus *b)
{
	uint8_t id = 0;
	bus_put(b, CMD, 0xB6);                       /* soft reset */
	b->sleep_ms(2);
	if (bus_get(b, CHIP_ID, &id)) {
		return -2;
	}
	if (id != BARO_CHIP_ID) {
		return -1;
	}
	int e = bus_put(b, ODR_CONFIG, 0x80)         /* standby first: the configuration is written there */
		| bus_put(b, DSP_IIR, 0x00)
		| bus_put(b, OSR_CONFIG, 0x40 | 2 << 3 | 0)
		| bus_put(b, ODR_CONFIG, 0x80 | 0x03);   /* non-stop */
	return e ? -2 : 0;
}

int baro_read(const struct bus *b, int32_t *press_64pa, int32_t *temp_q16)
{
	uint8_t d[6];
	if (b->read(b->ctx, TEMP_XLSB, d, 6)) {
		return -2;
	}
	int32_t t = d[0] | d[1] << 8 | d[2] << 16;
	if (t & 0x800000) {
		t -= 0x1000000;                          /* signed 24 bits */
	}
	*temp_q16 = t;
	*press_64pa = d[3] | d[4] << 8 | d[5] << 16;
	return 0;
}

int baro_sleep(const struct bus *b)
{
	return bus_put(b, ODR_CONFIG, 0x80) ? -2 : 0;
}
