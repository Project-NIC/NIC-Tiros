/* NIC-Tiros — the SX1262 driver against a made-up chip: its commands as the datasheet's §13 has
 * them, a frame received and one sent after a free CAD; its airtime against airtime.c's. */
#include <stdio.h>
#include <string.h>
#include "../drivers/sx1262.h"
#include "airtime.h"

static int failed, passed;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

struct chip {
	uint8_t log[64][16];            /* every command: its bytes, up to 16 */
	size_t logn, loglen[64];
	uint16_t irq;                   /* pending IRQ flags */
	uint8_t rx[64], rxlen;          /* a frame waiting */
	uint8_t txbuf[256];
	size_t txlen;
	int rf, reset_low, cad_busy, dead;
	uint8_t sync[2];
};

static void c_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n)
{
	struct chip *c = ctx;
	if (c->logn < 64) {
		memcpy(c->log[c->logn], tx, n < 16 ? n : 16);
		c->loglen[c->logn++] = n;
	}
	if (c->dead) {
		return;
	}
	switch (tx[0]) {
	case 0x0D: if (tx[1] == 0x07 && tx[2] == 0x40) memcpy(c->sync, tx + 3, 2); break;
	case 0x1D: if (tx[1] == 0x07 && tx[2] == 0x40) memcpy(rx + 4, c->sync, 2); break;
	case 0x12: rx[2] = (uint8_t)(c->irq >> 8); rx[3] = (uint8_t)c->irq; break;
	case 0x02: c->irq = 0; break;
	case 0x13: rx[2] = c->rxlen; rx[3] = 0; break;
	case 0x1E: memcpy(rx + 3, c->rx + tx[1], n - 3); break;
	case 0x14: rx[2] = 140; rx[3] = (uint8_t)(int8_t)(7 * 4); break;     /* −70 dBm, 7 dB */
	case 0x0E: memcpy(c->txbuf, tx + 2, n - 2); c->txlen = n - 2; break;
	case 0xC5: c->irq = 0x0080 | (c->cad_busy-- > 0 ? 0x0100 : 0); break; /* CAD done, detected while busy */
	case 0x83: c->irq = 0x0001; break;                                     /* TX done */
	}
}
static int c_busy(void *ctx) { (void)ctx; return 0; }
static int c_dio1(void *ctx) { return ((struct chip *)ctx)->irq != 0; }
static void c_reset(void *ctx, int level) { ((struct chip *)ctx)->reset_low += !level; }
static void c_rf(void *ctx, int receive) { ((struct chip *)ctx)->rf = receive; }
static void c_sleep(void *ctx, uint32_t ms) { (void)ctx; (void)ms; }
static uint32_t c_rand(void *ctx) { (void)ctx; return 7; }

static const uint8_t *find(struct chip *c, uint8_t op, size_t *n)
{
	for (size_t i = 0; i < c->logn; i++) if (c->log[i][0] == op) { *n = c->loglen[i]; return c->log[i]; }
	return 0;
}

int main(void)
{
	static struct chip c;
	struct sx_io io = { c_xfer, c_busy, c_dio1, c_reset, c_rf, c_sleep, c_rand, &c, 0x02 };
	struct sx_mode a = { 869525000u, 12, 125, 22 }, b = { 869850000u, 7, 250, 7 };
	struct sx r;
	const uint8_t *p;
	size_t n;
	uint8_t buf[64];
	int16_t rssi;
	int8_t snr;

	c.dead = 1;
	CHECK(sx_init(&r, &io, &a) == -1);                                          /* no chip: no answer */
	c.dead = 0;
	c.reset_low = 0;
	CHECK(sx_init(&r, &io, &a) == 0);                                           /* its sync word read back */
	CHECK(c.reset_low == 1);
	CHECK((p = find(&c, 0x97, &n)) && p[1] == 0x02);                           /* the TCXO at 1.8 V */
	CHECK((p = find(&c, 0x98, &n)) && p[1] == 0xD7 && p[2] == 0xDB);            /* the image at 863–870 MHz */
	CHECK((p = find(&c, 0x0D, &n)) && p[1] == 0x07 && p[2] == 0x40 && p[3] == 0x14 && p[4] == 0x24);   /* the sync word */
	CHECK((p = find(&c, 0x9D, &n)) && p[1] == 1);                              /* DIO2 the RF switch */
	uint32_t f = (uint32_t)(((uint64_t)869525000u << 25) / 32000000u);
	CHECK((p = find(&c, 0x86, &n)) && (uint32_t)(p[1] << 24 | p[2] << 16 | p[3] << 8 | p[4]) == f && f == (uint32_t)(869525000.0 * 33554432.0 / 32e6));
	CHECK((p = find(&c, 0x8B, &n)) && p[1] == 12 && p[2] == 0x04 && p[3] == 0x01 && p[4] == 1);   /* SF12/125, CR 4/5, LDRO on */
	CHECK((p = find(&c, 0x8E, &n)) && p[1] == 22);
	c.logn = 0;
	sx_set(&r, &b);
	CHECK((p = find(&c, 0x8B, &n)) && p[1] == 7 && p[2] == 0x05 && p[4] == 0);  /* SF7/250, LDRO off */

	/* a frame received */
	c.logn = 0;
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == 0 && c.rf == 1 && find(&c, 0x82, &n));
	memcpy(c.rx, "\x02\x67\x12\x01\xff\x05hello", 11); c.rxlen = 11; c.irq = 0x0002;
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == 11 && !memcmp(buf + 6, "hello", 5) && rssi == -70 && snr == 7);
	c.irq = 0x0004;                                                              /* a preamble heard */
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == 0 && r.incoming);
	c.irq = 0x0020;                                                              /* its header spoilt */
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == 0 && !r.incoming);
	c.irq = 0x0010;                                                              /* a header heard */
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == 0 && r.incoming);
	c.irq = 0x0040 | 0x0002;
	CHECK(sx_poll(&r, buf, sizeof buf, &rssi, &snr) == -1 && !r.incoming);      /* a CRC error */

	/* a frame sent: the channel busy twice, then free */
	c.logn = 0; c.cad_busy = 2;
	CHECK(sx_send(&r, (const uint8_t *)"\x03\x67\x12\x40\x01\x09\x01" "ABCD", 11) == 0);
	size_t cads = 0;
	for (size_t i = 0; i < c.logn; i++) cads += c.log[i][0] == 0xC5;
	CHECK(cads == 3 && c.txlen == 11 && c.txbuf[6] == 0x01 && c.rf == 0);
	CHECK((p = find(&c, 0x8C, &n)) && p[4] == 11);                             /* the packet's length set */

	/* the airtime, against airtime.c's */
	struct sx_mode m;
	int same = 1;
	for (unsigned sf = 7; sf <= 12; sf++) for (unsigned bw = 125; bw <= 250; bw += 125) for (unsigned len = 1; len < 60; len += 7) {
		m.sf = (uint8_t)sf; m.bw_khz = (uint16_t)bw; r.mode = m;
		uint32_t x = sx_airtime_us(&r, len), y = lora_toa_us(len, sf, bw);
		if (x > y + 50 || y > x + 50) { same = 0; printf("  SF%u/%u %u B: %u against %u µs\n", sf, bw, len, x, y); }
	}
	CHECK(same);

	printf("%d passed, %d failed\n", passed, failed);
	return failed != 0;
}
