/* NIC-Tiros — Hamilton's drivers against made-up chips: each a page of registers with the chip's
 * own behaviour where the driver leans on it (its reset, its identity, its FIFO, its CRC). */
#include <stdio.h>
#include <string.h>
#include "../drivers/bmp585.h"
#include "../drivers/lsm6dsv320x.h"
#include "../drivers/mmc5983ma.h"
#include "../drivers/sht45.h"
#include "../drivers/ubx.h"

static int failed, passed;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

struct chip {
	uint8_t reg[256], id_reg, id;
	uint8_t written[256];        /* the last value written to each register */
	/* the IMU's FIFO */
	uint8_t fifo[64][7];
	int fifo_n, fifo_at;
	/* the SHT45 */
	uint8_t cmd, out[6];
};

static int c_read(void *ctx, uint8_t reg, uint8_t *buf, size_t n)
{
	struct chip *c = ctx;
	if (reg == 0x78 && c->fifo_n) {                       /* the IMU's FIFO word */
		memcpy(buf, c->fifo[c->fifo_at++], 7);
		return 0;
	}
	if (reg == 0x1B && c->fifo_n) {                       /* its count */
		buf[0] = (uint8_t)(c->fifo_n - c->fifo_at);
		buf[1] = 0;
		return 0;
	}
	for (size_t i = 0; i < n; i++) buf[i] = c->reg[(uint8_t)(reg + i)];
	return 0;
}
static int c_write(void *ctx, uint8_t reg, const uint8_t *buf, size_t n)
{
	struct chip *c = ctx;
	for (size_t i = 0; i < n; i++) { c->reg[(uint8_t)(reg + i)] = buf[i]; c->written[(uint8_t)(reg + i)] = buf[i]; }
	if (reg == 0x12 && (buf[0] & 1)) c->reg[0x12] = 0;   /* the IMU's reset clears itself */
	return 0;
}
static int c_xfer(void *ctx, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx)
{
	struct chip *c = ctx;
	if (ntx) c->cmd = tx[0];
	if (nrx) memcpy(rx, c->out, nrx);
	return 0;
}
static void c_sleep(uint32_t ms) { (void)ms; }

static struct bus on(struct chip *c) { struct bus b = { c_read, c_write, c_xfer, c_sleep, c }; return b; }

static void take(void *arg, const struct imu_sample *s)
{
	struct imu_sample *got = arg;
	got[s->kind] = *s;
}

int main(void)
{
	static struct chip c;
	struct bus b = on(&c);

	/* the IMU */
	memset(&c, 0, sizeof c); c.reg[0x0F] = 0x73;
	CHECK(imu_init(&b, IMU_1920HZ, 300) == 0);
	CHECK(c.written[0x17] == 0x03 && c.written[0x15] == 0x05);                  /* ±16 g, ±4000 dps */
	CHECK(c.written[0x4E] == (0x80 | 5 << 3 | 4));                              /* ±320 g at 1920 Hz, on */
	CHECK(c.written[0x09] == 0xAA && c.written[0x0A] == 0x06 && c.written[0x0B] == 0x08);   /* batched, stream, high-g in */
	CHECK(c.written[0x07] == (300 & 0xFF) && c.written[0x08] == 1 && c.written[0x10] == 0x0A && c.written[0x11] == 0x0A);
	c.reg[0x0F] = 0x6B;
	CHECK(imu_init(&b, IMU_1920HZ, 300) == -1);                                 /* another chip */
	{
		static const uint8_t words[3][7] = { { 0x02 << 3, 0x10, 0x00, 0xF0, 0xFF, 0xD0, 0x07 },   /* acc: 16, −16, 2000 */
						     { 0x1D << 3 | 2, 0x64, 0x00, 0, 0, 0x9C, 0xFF },    /* high-g: 100, 0, −100 */
						     { 0x01 << 3, 0xE8, 0x03, 0, 0, 0, 0 } };            /* gyro: 1000 */
		struct imu_sample got[5];
		memset(got, 0, sizeof got);
		memcpy(c.fifo, words, sizeof words); c.fifo_n = 3; c.fifo_at = 0;
		CHECK(imu_fifo(&b, take, got) == 3);
		CHECK(got[IMU_ACC].v[0] == 16 && got[IMU_ACC].v[1] == -16 && got[IMU_ACC].v[2] == 2000);
		CHECK(got[IMU_ACC_HG].v[0] == 100 && got[IMU_ACC_HG].v[2] == -100 && got[IMU_GYRO].v[0] == 1000);
		c.fifo_n = 0;
	}

	/* the barometer */
	memset(&c, 0, sizeof c); c.reg[0x01] = 0x51;
	CHECK(baro_init(&b) == 0 && c.written[0x36] == 0x50 && c.written[0x37] == 0x83 && c.written[0x7E] == 0xB6);
	{
		int32_t p, t;
		uint32_t raw = 101325u * 64u;                                       /* 101 325 Pa */
		int32_t traw = -5 * 65536;                                          /* −5 °C */
		c.reg[0x1D] = (uint8_t)traw; c.reg[0x1E] = (uint8_t)(traw >> 8); c.reg[0x1F] = (uint8_t)(traw >> 16);
		c.reg[0x20] = (uint8_t)raw; c.reg[0x21] = (uint8_t)(raw >> 8); c.reg[0x22] = (uint8_t)(raw >> 16);
		CHECK(baro_read(&b, &p, &t) == 0 && p == 101325 * 64 && t == -5 * 65536);
	}
	c.reg[0x01] = 0x50;
	CHECK(baro_init(&b) == -1);

	/* the magnetometer */
	memset(&c, 0, sizeof c); c.reg[0x2F] = 0x30;
	CHECK(mag_init(&b) == 0 && c.written[0x0A] == 0x01 && c.written[0x09] == 0x20 && c.written[0x0B] == 0xBE);
	{
		int16_t m[3];
		/* +0.5 G on X, −0.25 G on Z, 0 on Y: 32768 ± 2048, ∓1024 */
		c.reg[0] = (32768 + 2048) >> 8; c.reg[1] = (uint8_t)(32768 + 2048);
		c.reg[2] = 0x80; c.reg[3] = 0x00;
		c.reg[4] = (32768 - 1024) >> 8; c.reg[5] = (uint8_t)(32768 - 1024);
		CHECK(mag_read(&b, m) == 0 && m[0] == 2048 && m[1] == 0 && m[2] == -1024);
	}

	/* the humidity sensor: the datasheet's CRC example, and a reading */
	{
		const uint8_t be[2] = { 0xBE, 0xEF };
		int16_t t, rh;
		CHECK(sht_crc(be, 2) == 0x92);                                     /* SHT4x V7.3, §4.4 */
		memset(&c, 0, sizeof c);
		CHECK(sht_start(&b, SHT_MEASURE) == 0 && c.cmd == 0xFD);
		uint16_t st = 0x6666, srh = 0x8000;                                /* 25 °C, 56.5 %RH */
		c.out[0] = st >> 8; c.out[1] = (uint8_t)st; c.out[2] = sht_crc(c.out, 2);
		c.out[3] = srh >> 8; c.out[4] = (uint8_t)srh; c.out[5] = sht_crc(c.out + 3, 2);
		CHECK(sht_read(&b, &t, &rh) == 0 && t == 2500 && rh == 5650);
		c.out[5] ^= 1;
		CHECK(sht_read(&b, &t, &rh) == -1);                                /* a bad CRC */
	}

	/* UBX: two polls whose sums are well known, a NAV-PVT through the parser, the set-up */
	{
		uint8_t f[128], pv[92] = { 0 };
		struct ubx_parser p;
		struct nav_pvt v;
		size_t n = ubx_frame(f, sizeof f, 0x0A, 0x04, 0, 0);
		CHECK(n == 8 && f[6] == 0x0E && f[7] == 0x34);                     /* MON-VER poll */
		n = ubx_frame(f, sizeof f, 0x01, 0x07, 0, 0);
		CHECK(f[6] == 0x08 && f[7] == 0x19);                               /* NAV-PVT poll */
		pv[4] = 0xEA; pv[5] = 0x07; pv[6] = 11; pv[7] = 21; pv[11] = 0x07; /* 2026-11-21, valid */
		pv[20] = 3; pv[21] = 1; pv[23] = 12;
		int32_t lon = 166078901, lat = 491951234, hm = 312000;
		memcpy(pv + 24, &lon, 4); memcpy(pv + 28, &lat, 4); memcpy(pv + 36, &hm, 4);
		pv[40] = 0xB8; pv[41] = 0x0B;                                      /* hAcc 3000 mm */
		n = ubx_frame(f, sizeof f, 0x01, 0x07, pv, 92);
		ubx_reset(&p);
		int whole = 0;
		ubx_byte(&p, 0x24); ubx_byte(&p, 0xB5);                            /* noise, a false start */
		for (size_t i = 0; i < n; i++) whole += ubx_byte(&p, f[i]);
		CHECK(whole == 1 && ubx_nav_pvt(&p, &v) == 0 && v.year == 2026 && v.day == 21 && v.fix_type == 3 &&
		      v.lat_e7 == lat && v.lon_e7 == lon && v.hmsl_mm == hm && v.hacc_mm == 3000 && v.num_sv == 12);
		f[20] ^= 1;                                                        /* a byte spoilt */
		whole = 0;
		for (size_t i = 0; i < n; i++) whole += ubx_byte(&p, f[i]);
		CHECK(whole == 0);
		n = ubx_setup(f, sizeof f, 100);
		CHECK(n == 8 + 4 + 5 + 5 + 5 + 6 + 5 && f[2] == 0x06 && f[3] == 0x8A);
		ubx_reset(&p);
		whole = 0;
		for (size_t i = 0; i < n; i++) whole += ubx_byte(&p, f[i]);
		CHECK(whole == 1 && p.payload[1] == 0x01 && p.payload[4] == 0x01 && p.payload[7] == 0x10);   /* RAM; the first key */
	}

	printf("%d passed, %d failed\n", passed, failed);
	return failed != 0;
}
