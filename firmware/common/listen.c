/* NIC-Tiros — the two channels and when a unit listens, as listen.h and RADIO.md set it out. */
#include "listen.h"

struct radio_use channel_use(int ch)
{
	struct radio_use u = { 0 };

	if (ch == CH_A) {
		u.freq_hz = CHANNEL_A_HZ;
		u.sf = CHANNEL_A_SF;
		u.bw_khz = CHANNEL_A_BW_KHZ;
	} else {
		u.freq_hz = CHANNEL_B_HZ;
		u.sf = CHANNEL_B_SF;
		u.bw_khz = CHANNEL_B_BW_KHZ;
	}
	return u;
}

struct radio_use listen_when(const struct settings *s, enum phase ph, int live_ch)
{
	int ch = ph <= PHASE_READY ? CH_B : ph == PHASE_LANDED ? (int)settings_get(s, "BEACON_CHANNEL") : live_ch;
	struct radio_use u = channel_use(ch == CH_A ? CH_A : CH_B);
	uint32_t symbols_ms = (LISTEN_SYMBOLS * (1u << u.sf) + u.bw_khz - 1) / u.bw_khz;

	u.continuous = ph <= PHASE_READY;
	u.after_ms = u.continuous ? 0 : (uint16_t)((uint32_t)settings_get(s, "LISTEN_MS") + symbols_ms);
	return u;
}

int listen_held(enum phase ph)
{
	return ph >= PHASE_CLIMB;
}
