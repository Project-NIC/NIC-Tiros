/* NIC-Tiros — a made-up field heard through Ham's real core: ham_sim > states.jsonl, one state a
 * quarter second for two minutes — unit 1 a rocket (ready, launched at 10 s, 20 live frames a
 * second, beacons every 5 s), unit 3 switched on and waiting. For the page's test (mock_ham.py). */
#include <math.h>
#include <stdio.h>
#include "ham.h"

int ccm_openssl(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
		const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt);

static const uint8_t KEY[16] = "tiros-test-key!";
static uint32_t count[64];

static float height(float t) /* t from the launch */
{
	if (t < 0) return 0;
	if (t < 1.5f) return 0.5f * 70 * t * t;
	float v = 105, h = 78.75f, u = t - 1.5f;
	if (u < v / 9.81f) return h + v * u - 4.905f * u * u;
	float top = h + v * v / 19.62f, d = (u - v / 9.81f) * 7;
	return d < top ? top - d : 0;
}

int main(void)
{
	static struct ham h;
	uint8_t f[64];
	char js[4096];

	ham_start(&h, 4711, KEY, ADDR_HAM_MASTER, ccm_openssl);
	for (uint32_t ms = 0; ms < 120000; ms += 50) {
		float t = ms / 1000.0f - 10, hgt = height(t);
		uint8_t ph = t < 0 ? PHASE_READY : t < 1.5f + 105 / 9.81f ? PHASE_CLIMB : hgt > 0 ? PHASE_DESCENT : PHASE_LANDED;
		uint8_t ev = 1 | (t >= 0 ? 2 : 0) | (ph >= PHASE_DESCENT ? 4 : 0) | (ph == PHASE_LANDED ? 8 : 0);
		int16_t rssi = (int16_t)(-55 - 20 * log10f(1 + hgt / 20) - (ms % 700 == 0 ? 3 : 0));
		if (ph < PHASE_LANDED) {                       /* the live view, 20 a second */
			struct head hd = { FRAME_LIVE, 4711, 1, ADDR_ALL, (uint8_t)++count[1] };
			float p = 101325.0f * powf(1.0f - 2.25577e-5f * hgt, 5.25588f);
			struct live l = { ms, (int32_t)lrintf(p * 64), (int16_t)(t > 0 && t < 1.5f ? 720 : 100), (int16_t)(ph == PHASE_CLIMB ? 200 : 0),
					  ph, ev, 3950, ms % 1000 == 0, { 491951234 + (int32_t)(t > 0 ? t * 300 : 0), 166078901, (int16_t)(300 + hgt), 3, 11 }, ms, 0 };
			size_t n = frame_live_put(f, &hd, &l);
			if (ms % 1900 != 0) ham_rx(&h, CH_B, f, n, rssi, 8, ms);     /* now and then one lost */
		}
		if (ms % 5000 == 0) {                          /* the beacons, hidden */
			for (uint8_t id = 1; id <= 3; id += 2) {
				struct head hd = { FRAME_BEACON, 4711, id, ADDR_ALL, (uint8_t)++count[id] };
				struct beacon b = { { id == 1 ? 491951234 + (int32_t)(t > 0 ? t * 300 : 0) : 491950000, 166078901, 300, 3, id == 1 ? 11 : 6 },
						    (uint8_t)(id == 1 ? 3 : 9), 0, id == 1 ? ph : PHASE_ON, (uint16_t)(id == 1 ? 3950 : 3710), -70 };
				size_t n = frame_beacon_put(f, &hd, &b);
				seal_frame(ccm_openssl, KEY, f, n, count[id], 1);
				ham_rx(&h, CH_B, f, n, id == 1 ? rssi : -88, id == 1 ? 7 : 2, ms);
			}
		}
		if (ms % 250 == 0 && ham_json(&h, js, sizeof js, ms)) {
			puts(js);
		}
	}
	return 0;
}
