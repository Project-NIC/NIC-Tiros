/* NIC-Tiros — Semtech's SX1262 (SX1261/2 datasheet rev 1.2/2.1, §13), shared by the units and Ham:
 * LoRa at 868 MHz, the private sync word 0x1424 (RADIO.md), the TCXO on DIO3, the RF switch on DIO2;
 * a frame received with its signal, a frame sent after the channel is heard free (CAD), sleep. The
 * pins and the SPI are the platform's, given in sx_io. */
#ifndef TIROS_SX1262_H
#define TIROS_SX1262_H
#include <stddef.h>
#include <stdint.h>

struct sx_io {
	void (*xfer)(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n);  /* NSS low around it */
	int (*busy)(void *ctx);
	int (*dio1)(void *ctx);
	void (*reset)(void *ctx, int level);
	void (*rf_sw)(void *ctx, int receive);   /* Seeed's module: RF_SW high to receive; NULL where none */
	void (*sleep_ms)(void *ctx, uint32_t ms);
	uint32_t (*random)(void *ctx);
	void *ctx;
	uint8_t tcxo;                            /* SetDIO3AsTCXOCtrl's voltage code: 0x02 1.8 V; 0xFF a crystal */
};

struct sx_mode {
	uint32_t freq_hz;
	uint8_t sf;
	uint16_t bw_khz;                         /* 125, 250, 500 */
	int8_t power_dbm;                        /* −9 … 22 */
};

struct sx {
	const struct sx_io *io;
	struct sx_mode mode;
	int listening;
	int incoming;                            /* a preamble or a header heard, the frame not yet whole */
};

/* Reset, set up, and asked whether it is there: 0 good, −1 the sync word not read back as written. */
int sx_init(struct sx *r, const struct sx_io *io, const struct sx_mode *m);
int sx_set(struct sx *r, const struct sx_mode *m);
/* Listen continuously; then sx_poll: a frame's length, 0 none yet, −1 a CRC error. While a frame is
 * under way — its preamble or its header heard (Table 8-4, PreambleDetected, HeaderValid) — incoming is
 * 1: a listening window is kept open until the frame is whole. */
void sx_listen(struct sx *r);
int sx_poll(struct sx *r, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db);
/* Listen for ms at most (the units' LISTEN_MS): as sx_poll, waiting. */
int sx_receive(struct sx *r, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db, uint32_t ms);
/* Send after a CAD finds the channel free (up to five tries); 0 sent. */
int sx_send(struct sx *r, const uint8_t *buf, size_t len);
/* Sleep with its configuration kept (600 nA, §13.1.1): the next command wakes it. */
void sx_sleep(struct sx *r);
/* The time on air of len bytes in the present mode, µs (§6.1.4) — as airtime.c. */
uint32_t sx_airtime_us(const struct sx *r, size_t len);

#endif
