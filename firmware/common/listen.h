/* NIC-Tiros — the two channels and when a unit listens (RADIO.md, *The two channels*, *When a unit
 * listens*), shared by the units and Ham. Each channel has one mode: A SF12/125, B SF7/250 — Ham
 * hears both at once, a radio for each. On and ready a unit listens all the time, on B; in flight
 * and landed, after each frame it sends, on that frame's channel — a Ham's command to it is sent the
 * moment one of its frames is heard. */
#ifndef TIROS_LISTEN_H
#define TIROS_LISTEN_H
#include <stdint.h>
#include "frames.h"
#include "settings.h"

#define CHANNEL_A_HZ 869525000u
#define CHANNEL_B_HZ 869850000u
/* Each channel's one mode: A SF12/125 — LoRaWAN's own at 869.525 MHz (RP002-1.0.3, EU868: RX2 and
 * Class B, DR0) — the reach for the beacon and the slow live view; B SF7/250, the fast live view. */
#define CHANNEL_A_SF 12
#define CHANNEL_A_BW_KHZ 125
#define CHANNEL_B_SF 7
#define CHANNEL_B_BW_KHZ 250
/* Channel B's 5 mW e.r.p. (RADIO.md, The two channels) at a unit's radio: 7 dBm e.r.p. is 9.15 dBm
 * e.i.r.p.; less the units' best antenna, the dipole puck's peak of 3.8 dBi (PARTS.md) — 5.35 dBm,
 * the whole dBm below it. */
#define CHANNEL_B_MAX_DBM 5

/* The channels as the settings' words name them: A, B; LIVE_CHANNEL has auto beside them. */
enum channel { CH_A = 0, CH_B = 1, CH_AUTO = 2 };

/* LIVE_CHANNEL auto (RADIO.md, *The channel in flight*), LoRaWAN's ADR made small: on B the live
 * view asks for a word of Ham's at most once a second; three asks unanswered and the unit goes to A
 * by itself. On A, a frame on B every 30 s asks again. Ham answers each ask heard on B: B while it
 * hears the unit at LINK_SNR_MIN_DB or better — 6.5 dB above SF7's floor of −7.5 dB (Semtech
 * SX1261/2 rev 1.2, Table 6-1) — else A. The numbers are to be tried on the kit. */
#define LINK_ASK_MS 1000u
#define LINK_ASKS 3u
#define LINK_PROBE_MS 30000u
#define LINK_SNR_MIN_DB (-1)
/* After each frame a unit listens LISTEN_MS and twelve symbols more of the channel's mode: time for
 * Ham's channel check (CAD) and its preamble to be heard — 394 ms on A, 7 ms on B. */
#define LISTEN_SYMBOLS 12u
/* A frame under way when the window closes — its preamble or its header heard — is heard to its end,
 * at most this long: a command on A is 1155 ms on air (calc/out/airtime.md). */
#define LISTEN_INCOMING_MS 2000u

struct radio_use {
	uint32_t freq_hz;
	uint8_t sf;
	uint16_t bw_khz;
	int continuous;         /* 1 all the time; 0 after_ms after each frame sent */
	uint16_t after_ms;
};

/* A channel's frequency and mode. */
struct radio_use channel_use(int ch);
/* How a unit in phase ph listens, by its table; live_ch the channel its live view goes on in flight. */
struct radio_use listen_when(const struct settings *s, enum phase ph, int live_ch);
/* Whether a command to a unit in phase ph waits for one of its frames (1) or goes at once (0). */
int listen_held(enum phase ph);

#endif
