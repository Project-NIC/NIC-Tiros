/* NIC-Tiros — Ham's SX1262 (Seeed's Wio-SX1262 on the XIAO ESP32-S3): LoRa at 868 MHz,
 * a frame received with its signal, a frame sent after the channel is heard free (CAD). */
#pragma once
#include <stddef.h>
#include <stdint.h>

struct radio_mode {
	uint32_t freq_hz;   /* channel A 869 525 000, channel B 869 850 000 (RADIO.md) */
	uint8_t sf;         /* 7–12 */
	uint16_t bw_khz;    /* 125, 250 */
	int8_t power_dbm;   /* channel A 500 mW e.r.p., B 5 mW — set by Ham's antenna */
};

int radio_init(const struct radio_mode *m);
int radio_set(const struct radio_mode *m);
/* Waits up to wait_ms for a frame; its length, 0 none, −1 a CRC error. */
int radio_receive(uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db, uint32_t wait_ms);
/* Sends after the channel is free (CAD, up to a few tries); 0 sent. */
int radio_send(const uint8_t *buf, size_t len);
