/* NIC-Tiros — the SX1262, as sx1262.h sets it out; its opcodes from the datasheet's §13. */
#include <string.h>
#include "sx1262.h"

#define IRQ_TX_DONE 0x0001
#define IRQ_RX_DONE 0x0002
#define IRQ_PREAMBLE 0x0004
#define IRQ_HEADER_VALID 0x0010
#define IRQ_HEADER_ERR 0x0020
#define IRQ_CRC_ERR 0x0040
#define IRQ_CAD_DONE 0x0080
#define IRQ_CAD_DET 0x0100
#define IRQ_TIMEOUT 0x0200

static void wait_busy(const struct sx_io *io)
{
	for (int i = 0; i < 200 && io->busy(io->ctx); i++) {
		io->sleep_ms(io->ctx, 1);
	}
}

static void xfer(const struct sx_io *io, const uint8_t *tx, uint8_t *rx, size_t n)
{
	wait_busy(io);
	io->xfer(io->ctx, tx, rx, n);
}

static void cmd(const struct sx_io *io, uint8_t op, const uint8_t *arg, size_t n)
{
	uint8_t b[16] = { op };
	if (n) {
		memcpy(b + 1, arg, n);
	}
	xfer(io, b, 0, n + 1);
}

static uint16_t irq_take(const struct sx_io *io)
{
	uint8_t tx[4] = { 0x12 }, rx[4] = { 0 }, clr[3] = { 0x02, 0xFF, 0xFF };
	xfer(io, tx, rx, 4);
	xfer(io, clr, 0, 3);
	return (uint16_t)(rx[2] << 8 | rx[3]);
}

static void packet_params(const struct sx_io *io, uint8_t len)
{
	uint8_t p[6] = { 0x00, 0x08, 0x00, len, 0x01, 0x00 };   /* preamble 8, explicit header, CRC on, IQ standard */
	cmd(io, 0x8C, p, 6);
}

static uint8_t ldro(const struct sx_mode *m)
{
	return ((1u << m->sf) * 1000u / m->bw_khz) >= 16000u;  /* a symbol of 16 ms or more (§6.1.1.4) */
}

int sx_set(struct sx *r, const struct sx_mode *m)
{
	const struct sx_io *io = r->io;
	uint32_t f = (uint32_t)(((uint64_t)m->freq_hz << 25) / 32000000u);
	uint8_t fr[4] = { (uint8_t)(f >> 24), (uint8_t)(f >> 16), (uint8_t)(f >> 8), (uint8_t)f };
	uint8_t bw = m->bw_khz >= 500 ? 0x06 : m->bw_khz >= 250 ? 0x05 : 0x04;
	uint8_t mod[4] = { m->sf, bw, 0x01 /* CR 4/5 */, ldro(m) };
	int8_t pw = m->power_dbm > 22 ? 22 : m->power_dbm < -9 ? -9 : m->power_dbm;
	uint8_t tx[2] = { (uint8_t)pw, 0x04 /* ramp 200 µs */ }, stby = 0x00;

	cmd(io, 0x80, &stby, 1);
	cmd(io, 0x86, fr, 4);
	cmd(io, 0x8B, mod, 4);
	packet_params(io, 255);
	cmd(io, 0x8E, tx, 2);
	r->mode = *m;
	r->listening = 0;
	r->incoming = 0;
	return 0;
}

int sx_init(struct sx *r, const struct sx_io *io, const struct sx_mode *m)
{
	uint8_t stby = 0x00, lora = 0x01, dio2 = 0x01, reg = 0x01;                    /* DC-DC */
	uint8_t tcxo[4] = { io->tcxo, 0x00, 0x01, 0x40 };                            /* 5 ms */
	uint8_t cal = 0x7F, calimg[2] = { 0xD7, 0xDB };                               /* 863–870 MHz */
	uint8_t pa[4] = { 0x04, 0x07, 0x00, 0x01 };                                   /* SX1262, up to +22 dBm */
	uint8_t base[2] = { 0, 0 };
	uint8_t sync[5] = { 0x0D, 0x07, 0x40, 0x14, 0x24 };                           /* WriteRegister 0x0740 */
	uint8_t irq[8] = { 0x03, 0xFF, 0x03, 0xFF, 0, 0, 0, 0 };                      /* every IRQ on DIO1 */

	r->io = io;
	io->reset(io->ctx, 0);
	io->sleep_ms(io->ctx, 2);
	io->reset(io->ctx, 1);
	io->sleep_ms(io->ctx, 10);
	cmd(io, 0x80, &stby, 1);
	if (io->tcxo != 0xFF) {
		cmd(io, 0x97, tcxo, 4);
	}
	cmd(io, 0x96, &reg, 1);
	cmd(io, 0x89, &cal, 1);
	io->sleep_ms(io->ctx, 5);
	cmd(io, 0x98, calimg, 2);
	cmd(io, 0x9D, &dio2, 1);
	cmd(io, 0x8A, &lora, 1);
	cmd(io, 0x95, pa, 4);
	cmd(io, 0x8F, base, 2);
	xfer(io, sync, 0, 5);
	cmd(io, 0x08, irq, 8);
	sx_set(r, m);
	{       /* it answers: the sync word read back as written (ReadRegister, §13.2.2) */
		uint8_t rd[6] = { 0x1D, 0x07, 0x40, 0, 0, 0 }, back[6] = { 0 };

		xfer(io, rd, back, 6);
		return back[4] == sync[3] && back[5] == sync[4] ? 0 : -1;
	}
}

void sx_listen(struct sx *r)
{
	uint8_t rx[3] = { 0xFF, 0xFF, 0xFF };                                         /* continuous */
	if (r->io->rf_sw) {
		r->io->rf_sw(r->io->ctx, 1);
	}
	packet_params(r->io, 255);
	cmd(r->io, 0x82, rx, 3);
	r->listening = 1;
	r->incoming = 0;
}

int sx_poll(struct sx *r, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db)
{
	const struct sx_io *io = r->io;
	uint8_t st_tx[4] = { 0x13 }, st[4] = { 0 }, ps_tx[5] = { 0x14 }, ps[5] = { 0 };
	uint8_t tx[3 + 255] = { 0x1E }, rx[3 + 255];
	uint16_t f;

	if (!r->listening) {
		sx_listen(r);
	}
	if (!io->dio1(io->ctx)) {
		return 0;
	}
	f = irq_take(io);
	if (f & (IRQ_CRC_ERR | IRQ_HEADER_ERR)) {
		r->incoming = 0;
		return f & IRQ_CRC_ERR ? -1 : 0;
	}
	if (!(f & IRQ_RX_DONE)) {
		if (f & (IRQ_PREAMBLE | IRQ_HEADER_VALID)) {
			r->incoming = 1;
		}
		return 0;
	}
	r->incoming = 0;
	xfer(io, st_tx, st, 4);
	size_t len = st[2] > cap ? cap : st[2];
	tx[1] = st[3];
	xfer(io, tx, rx, 3 + len);
	memcpy(buf, rx + 3, len);
	xfer(io, ps_tx, ps, 5);
	*rssi_dbm = (int16_t)(-(int)ps[2] / 2);
	*snr_db = (int8_t)((int8_t)ps[3] / 4);
	return (int)len;
}

int sx_receive(struct sx *r, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db, uint32_t ms)
{
	int n = 0;
	for (uint32_t t = 0; t <= ms; t++) {
		if ((n = sx_poll(r, buf, cap, rssi_dbm, snr_db)) != 0) {
			return n;
		}
		r->io->sleep_ms(r->io->ctx, 1);
	}
	return 0;
}

static uint16_t wait_irq(const struct sx_io *io, uint16_t mask, uint32_t ms)
{
	for (uint32_t t = 0; t < ms; t++) {
		if (io->dio1(io->ctx)) {
			uint16_t f = irq_take(io);
			if (f & mask) {
				return f;
			}
		}
		io->sleep_ms(io->ctx, 1);
	}
	return 0;
}

int sx_send(struct sx *r, const uint8_t *buf, size_t len)
{
	const struct sx_io *io = r->io;
	/* CAD over 4 symbols, its peak threshold by SF after Semtech's AN1200.48, the minimum 10 */
	static const uint8_t peak[13] = { [5] = 22, [6] = 22, [7] = 22, [8] = 22, [9] = 23, [10] = 24, [11] = 25, [12] = 28 };
	uint8_t stby = 0x00, cadp[7] = { 0x02, peak[r->mode.sf <= 12 ? r->mode.sf : 12], 10, 0x00, 0, 0, 0 };
	uint8_t w[2 + 255] = { 0x0E, 0x00 }, none[3] = { 0, 0, 0 };
	uint16_t f;

	if (len > 255) {
		return -1;
	}
	for (int tries = 0; tries < 5; tries++) {
		cmd(io, 0x80, &stby, 1);
		cmd(io, 0x88, cadp, 7);
		cmd(io, 0xC5, 0, 0);
		if (!(wait_irq(io, IRQ_CAD_DONE, 100) & IRQ_CAD_DET)) {
			break;
		}
		io->sleep_ms(io->ctx, 20 + io->random(io->ctx) % 80);
	}
	memcpy(w + 2, buf, len);
	packet_params(io, (uint8_t)len);
	xfer(io, w, 0, 2 + len);
	if (io->rf_sw) {
		io->rf_sw(io->ctx, 0);
	}
	cmd(io, 0x83, none, 3);
	f = wait_irq(io, IRQ_TX_DONE | IRQ_TIMEOUT, 3 + sx_airtime_us(r, len) / 1000 + 100);
	r->listening = 0;
	r->incoming = 0;
	return (f & IRQ_TX_DONE) ? 0 : -1;
}

void sx_sleep(struct sx *r)
{
	uint8_t warm = 0x04;                                                          /* warm start, config kept */
	cmd(r->io, 0x84, &warm, 1);
	r->listening = 0;
	r->incoming = 0;
}

uint32_t sx_airtime_us(const struct sx *r, size_t len)
{
	/* Semtech's §6.1.4: CR 4/5, explicit header, CRC on, preamble 8 */
	uint32_t sf = r->mode.sf, bw = r->mode.bw_khz, de = ldro(&r->mode);
	int32_t num = 8 * (int32_t)len - 4 * (int32_t)sf + 28 + 16;
	int32_t den = 4 * (int32_t)(sf - 2 * de);
	int32_t sym = 8 + (num > 0 ? (num + den - 1) / den : 0) * 5;
	uint32_t ts_us = (1000u << sf) / bw;                     /* a symbol, µs */
	return (uint32_t)((8 + 4.25) * ts_us) + (uint32_t)sym * ts_us;
}
