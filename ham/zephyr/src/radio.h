/* NIC-Tiros — Ham's two SX1262 (RADIO.md): radio A on channel A, radio B on channel B, each a
 * Wio-SX1262 module on its own SPI, each in its one mode, both listening all the time; a frame
 * received with its signal, a frame sent after the channel is heard free (CAD). */
#pragma once
#include <stddef.h>
#include <stdint.h>

struct radio_mode {
	uint32_t freq_hz;   /* channel A 869 525 000, channel B 869 850 000 (RADIO.md) */
	uint8_t sf;         /* 7–12 */
	uint16_t bw_khz;    /* 125, 250 */
	int8_t power_dbm;   /* channel A 500 mW e.r.p., B 5 mW — set by Ham's antennas */
};

/* Both set up and listening; 0 both there, else bit 0 A missing, bit 1 B missing. */
int radio_init(const struct radio_mode *a, const struct radio_mode *b);
/* ch: CH_A or CH_B (listen.h). A frame heard, not waiting: its length, 0 none, −1 a CRC error. */
int radio_poll(int ch, uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db);
/* Sent after the channel is free (CAD, up to a few tries), then listening again; 0 sent. */
int radio_send(int ch, const uint8_t *buf, size_t len);
