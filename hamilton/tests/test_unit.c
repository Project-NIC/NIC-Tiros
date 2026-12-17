/* NIC-Tiros — a unit and a Ham on one made-up field: the unit's logic (unit.c) and Ham's core
 * (ham/core) talking over an air that carries a frame only to a radio listening on its
 * channel and in its mode. A table sent and read back, ARM, a rocket's flight in the live view,
 * the landing, the beacons on A, a POWER held for the next beacon; the files per phase; TIROS.SET;
 * the power by the table and the channel, a table from too far, an idle unit kept awake, a new
 * session's bits. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "unit.h"
#include "ham.h"

int ccm_openssl(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
		const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt);

static int failed, passed;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static const uint8_t KEY[16] = "a-set-key-16-B!";
static struct unit unit;
static struct ham ham;
static uint32_t now;
static int off, end_why, files[3], file_rates[4], nfiles, to_ham, to_unit, lost_air;
static int ham_at = -30;          /* how strong the unit hears Ham, dBm: close by, as a table asks */

/* Ham listens as ham_listen says: B in the live view's mode, or A in the beacon's */
static int ham_hears(const struct radio_use *m)
{
	enum ham_listen l = ham_listen(&ham, now);
	return l == HAM_LISTEN_BEACON ? m->freq_hz == CHANNEL_A_HZ && m->sf == 12 && m->bw_khz == 125
				      : m->freq_hz == CHANNEL_B_HZ && m->sf == 7 && m->bw_khz == 250;
}

static int u_send(void *ctx, const uint8_t *frame, size_t len, const struct radio_use *m)
{
	uint8_t f[256];
	(void)ctx;
	if (!ham_hears(m)) { lost_air++; return 0; }       /* sent, not heard */
	memcpy(f, frame, len);
	ham_rx(&ham, f, len, -70, 7, now);
	to_ham++;
	return 0;
}
static void u_file(void *ctx, enum recfile_act a, unsigned index, uint32_t hz)
{
	(void)ctx;
	files[a == RF_END ? 2 : a == RF_NEXT ? 1 : 0]++;
	if (a == RF_END) end_why = (int)index;
	if (nfiles < 4 && a != RF_END) file_rates[nfiles++] = (int)hz;
}
static void u_off(void *ctx) { (void)ctx; off = 1; }
static int events_seen;
/* a second unit, for why a file ends: nothing of it on the air */
static int f2_begin, f2_end, f2_why, p_sensors = -1, p_gnss = -1;
static void u2_parts(void *ctx, int sensors, int gnss) { (void)ctx; p_sensors = sensors; p_gnss = gnss; }
static int sent2, last2_type, last2_result;       /* what it sent: how many, the last one's type, an answer's result */
static int u2_send(void *ctx, const uint8_t *frame, size_t len, const struct radio_use *m)
{
	(void)ctx; (void)len; (void)m;
	sent2++;
	last2_type = frame[0];
	if (frame[0] == FRAME_ANSWER) last2_result = frame[7];
	return 0;
}
static void u2_file(void *ctx, enum recfile_act a, unsigned index, uint32_t hz)
{
	(void)ctx; (void)hz;
	if (a == RF_END) { f2_end++; f2_why = (int)index; } else { f2_begin++; }
}
static void u_event(void *ctx, uint8_t e, uint32_t t) { (void)ctx; (void)t; events_seen |= 1 << e; }
static uint32_t kept_crc;
static void u_table(void *ctx, const struct settings *s) { (void)ctx; kept_crc = settings_crc(s); }
static unsigned u_log(void *ctx, uint8_t *out, unsigned n)
{
	(void)ctx;
	struct bootlog r;
	unsigned k = n < 2 ? n : 2;
	bootlog_new(&r, 212, 1u << 0);
	r.fw[1] = 7; r.cell_mv = 4020; r.temp_c = 21; r.took_10ms = 84;
	for (unsigned i = 0; i < k; i++) { r.number = 212 - i; bootlog_pack(&r, out + i * BOOTLOG_BYTES); }
	return k;
}

/* Ham sends: on B in the live view's mode, or — when it holds it — in the mode of the frame it heard */
static int ham_send(const uint8_t *frame, size_t len, const struct radio_use *m)
{
	uint8_t f[256];
	struct radio_use um;
	if (!unit_listening(&unit, now, &um) || um.freq_hz != m->freq_hz || um.sf != m->sf || um.bw_khz != m->bw_khz) {
		lost_air++;
		return -1;
	}
	memcpy(f, frame, len);
	unit_rx(&unit, f, len, (int16_t)ham_at, now);
	to_unit++;
	return 0;
}
static const struct radio_use LIVE_B = { CHANNEL_B_HZ, 7, 250, 1, 0 }, BEACON_A = { CHANNEL_A_HZ, 12, 125, 0, 100 };

static float rocket(float t, float *acc)
{
	const float burn = 0.5f, a = 8.0f * 9.81f, g = 9.81f;
	float v_b = a * burn, h_b = 0.5f * a * burn * burn, t_top = burn + v_b / g, h_top = h_b + v_b * v_b / (2 * g);
	if (t < 0) { *acc = 1.0f; return 0; }
	if (t < burn) { *acc = 9.0f; return 0.5f * a * t * t; }
	if (t < t_top) { *acc = 0.0f; float u = t - burn; return h_b + v_b * u - 0.5f * g * u * u; }
	if (t < t_top + 1.0f) { *acc = 0.0f; return h_top - 0.5f * g * (t - t_top) * (t - t_top); }
	float fall = h_top - 4.9f - 3.0f * (t - t_top - 1.0f);
	if (fall > 0) { *acc = 1.0f; return fall; }
	*acc = -fall / 3.0f < 0.02f ? 6.0f : 1.0f;
	return 0;
}

int main(void)
{
	static const struct unit_io io = { u_send, u_file, u_off, u_log, u_event, u_table, 0, 0 };
	static uint8_t fr[PIECES_MAX][HAM_FRAME_MAX];
	size_t lens[PIECES_MAX], k, n;
	uint8_t f[64];
	uint32_t crc;
	char text[3300];

	unit_init(&unit, 4711, KEY, 1, ccm_openssl, &io, 0, 0);
	ham_start(&ham, 4711, KEY, ADDR_HAM_MASTER, ccm_openssl);

	/* the power: the table's TX_DBM; on channel B its 5 mW at most */
	CHECK(unit_power(&unit, CHANNEL_A_HZ) == 14 && unit_power(&unit, CHANNEL_B_HZ) == CHANNEL_B_MAX_DBM);
	/* the unit on the pad, heard by nothing yet: a table sent whole — the live view before the start on.
	 * From a Ham too far it is not taken, and answered so (RADIO.md, 5) */
	const char *tab = "LIVE_READY_HZ 2\nREC_DESC 100\nTX_DBM 10\n";
	k = ham_table_frames(&ham, 1, tab, strlen(tab), fr, lens, &crc);
	ham_at = -66;
	for (size_t i = 0; i < k; i++) ham_send(fr[i], lens[i], &LIVE_B);
	CHECK(settings_get(&unit.s, "LIVE_READY_HZ") == 0 && ham.unit[1].answer.command == ANSWER_TABLE_RECEIVED &&
	      ham.unit[1].answer.result == RESULT_TOO_FAR);
	ham_at = -30;
	k = ham_table_frames(&ham, 1, tab, strlen(tab), fr, lens, &crc);
	for (size_t i = 0; i < k; i++) ham_send(fr[i], lens[i], &LIVE_B);
	CHECK(settings_get(&unit.s, "LIVE_READY_HZ") == 2);
	CHECK(unit_power(&unit, CHANNEL_A_HZ) == 10 && unit_power(&unit, CHANNEL_B_HZ) == CHANNEL_B_MAX_DBM);
	CHECK(ham.unit[1].have_answer && ham.unit[1].answer.command == ANSWER_TABLE_RECEIVED &&
	      ham.unit[1].answer.result == RESULT_DONE && ham.unit[1].answer.table_crc == settings_crc(&unit.s));
	CHECK(kept_crc == settings_crc(&unit.s));             /* the table taken is kept */
	/* a table out of range: refused, the old one kept */
	k = ham_table_frames(&ham, 1, "LIVE_READY_HZ 3\n", 16, fr, lens, &crc);
	CHECK(k == 1);
	fr[0][12] = '9';                         /* spoilt after signing: the tag fails, no answer */
	ham.unit[1].have_answer = 0;
	ham_send(fr[0], lens[0], &LIVE_B);
	CHECK(!ham.unit[1].have_answer && settings_get(&unit.s, "LIVE_READY_HZ") == 2);
	/* read back */
	n = ham_command(&ham, f, 1, CMD_TABLE_GET, 0, 0);
	ham_send(f, n, &LIVE_B);
	CHECK(ham_table_text(&ham, 1, text, sizeof text) > 0 && strstr(text, "LIVE_READY_HZ 2"));
	/* the boot log */
	n = ham_command(&ham, f, 1, CMD_LOG_GET, 1, 0);
	ham_send(f, n, &LIVE_B);
	{
		uint8_t recs[2 * BOOTLOG_BYTES];
		struct bootlog b;
		CHECK(ham_bootlog_records(&ham, 1, recs, 2) == 2 && !bootlog_unpack(recs, &b) && b.number == 212 &&
		      !bootlog_unpack(recs + BOOTLOG_BYTES, &b) && b.number == 211 && b.cell_mv == 4020);
	}

	/* ARM */
	n = ham_command(&ham, f, 1, CMD_ARM, 0, 0);
	ham_send(f, n, &LIVE_B);
	CHECK(unit.h.state == ST_READY && ham.unit[1].answer.command == CMD_ARM && ham.unit[1].answer.result == RESULT_DONE);
	/* a replay of the same ARM: dropped */
	ham.unit[1].have_answer = 0;
	ham_send(f, n, &LIVE_B);
	CHECK(!ham.unit[1].have_answer);

	/* the flight: launched at 10 s by the acceleration, 1 ms ticks for 3 minutes */
	int power_sent = 0, ham_beacons = 0;
	float top = 0;
	for (now = 1000; now < 180000; now++) {
		float t = now / 1000.0f - 10.0f, acc, hgt = rocket(t, &acc);
		struct unit_in in = { acc, hgt, (int32_t)lrintf(101325.0f * powf(1 - 2.25577e-5f * hgt, 5.25588f) * 64), 120, 3950, 0,
				      now % 100 == 0, { 491951234 + (int32_t)(t > 0 ? t * 100 : 0), 166078901, (int16_t)(300 + hgt), 3, 11 }, 3.0f };
		if (hgt > top) top = hgt;
		uint32_t before = ham.unit[1].frames;
		unit_tick(&unit, &in, now);
		if (ham.unit[1].frames > before && ham.last_sender == 1 && ham.unit[1].phase == PHASE_LANDED && ham.unit[1].have_beacon)
			ham_beacons++;
		/* a POWER asked 20 s after the landing: Ham holds it for the unit's next frame */
		if (unit.h.state == ST_LANDED && now - unit.landed_ms == 20000) {
			CHECK(ham_held(&ham, 1, now) && ham_listen(&ham, now) == HAM_LISTEN_BEACON);
			power_sent = -1;
		}
		if (power_sent == -1 && ham.unit[1].frames > before) {       /* its beacon heard: within its LISTEN_MS */
			n = ham_command(&ham, f, 1, CMD_POWER, 1, 8);
			power_sent = ham_send(f, n, &BEACON_A) == 0;
		}
	}
	printf("  the top %.1f m; Ham's highest %.1f m; %d frames to Ham, %d to the unit, %d unheard; %d beacons heard\n",
	       top, ham.unit[1].alt_max_m, to_ham, to_unit, lost_air, ham_beacons);
	CHECK(fabsf(ham.unit[1].alt_max_m - top) < 1.5f);                         /* the live view's height */
	CHECK(unit.h.state == ST_LANDED && ham.unit[1].phase == PHASE_LANDED);
	CHECK((ham.unit[1].events & 0x0F) == 0x0F);                                /* armed, launched, apogee, landed */
	CHECK((events_seen & 0x1C) == 0x1C);                                       /* launched, apogee, landed to the record */
	CHECK(ham.unit[1].have_fix && ham.unit[1].fix.kind == 3);
	CHECK(ham_beacons >= 10);                                                  /* every 5 s at first, on A, hidden, heard */
	CHECK(power_sent == 1 && unit.power_dbm == 8 && ham.unit[1].answer.command == CMD_POWER);
	CHECK(unit_power(&unit, CHANNEL_A_HZ) == 8);                               /* Ham's POWER holds while finding */
	CHECK(files[0] == 1 && files[1] == 1 && files[2] == 1 && file_rates[0] == 1000 && file_rates[1] == 100);
	CHECK(end_why == 16);                                                      /* landed and reported */
	CHECK(unit.duty.n > 0 && duty_used_us(&unit.duty, now) < 360000000u);     /* the hour's 10 % on A */
	/* ARM again, landed: a new session — the events' bits anew, Ham's POWER forgotten */
	{
		struct unit_in calm = { 1.0f, 0.0f, 101325 * 64, 0, 3950, 0, 0, { 0 }, 0.0f };
		struct radio_use um;
		uint32_t until = now + 120000;
		CHECK((unit.events & 0x0F) == 0x0F);
		while (!unit_listening(&unit, now, &um) && now < until) unit_tick(&unit, &calm, ++now);   /* a beacon's window */
		n = ham_command(&ham, f, 1, CMD_ARM, 0, 0);
		CHECK(ham_send(f, n, &BEACON_A) == 0);
		unit_tick(&unit, &calm, ++now);
		CHECK(unit.h.state == ST_READY && unit.events == 0x01);
		CHECK(unit_power(&unit, CHANNEL_A_HZ) == 10);
		/* Ham has it on the pad again by its answer and turns back to channel B: the next flight heard */
		CHECK(ham.unit[1].phase == PHASE_READY && ham.unit[1].events == 0x01 && ham.unit[1].alt_max_m == 0);
		CHECK(ham_listen(&ham, now) == HAM_LISTEN_LIVE);
		now += 10000;                                                          /* silent on the pad, and still B */
		CHECK(ham_listen(&ham, now) == HAM_LISTEN_LIVE);
		n = ham_command(&ham, f, 1, CMD_START, 0, 0);
		CHECK(ham_send(f, n, &LIVE_B) == 0);
		for (uint32_t end = now + 1000; now < end; ) unit_tick(&unit, &calm, ++now);
		CHECK(unit.h.state == ST_CLIMB && ham.unit[1].phase == PHASE_CLIMB && ham.unit[1].events == 0x03);
		/* STOP in the window after a live frame; landed, Ham on A for its beacon */
		until = now + 120000;
		while (!unit_listening(&unit, now, &um) && now < until) unit_tick(&unit, &calm, ++now);
		n = ham_command(&ham, f, 1, CMD_STOP, 0, 0);
		CHECK(ham_send(f, n, &LIVE_B) == 0);
		while (!(unit_listening(&unit, now, &um) && um.freq_hz == CHANNEL_A_HZ) && now < until) unit_tick(&unit, &calm, ++now);
		CHECK(unit.h.state == ST_LANDED && ham.unit[1].phase == PHASE_LANDED && ham_listen(&ham, now) == HAM_LISTEN_BEACON);
		/* DISARM, landed: on, and Ham on channel B for it */
		n = ham_command(&ham, f, 1, CMD_DISARM, 0, 0);
		CHECK(ham_send(f, n, &BEACON_A) == 0);
		unit_tick(&unit, &calm, ++now);
		CHECK(unit.h.state == ST_ON && ham.unit[1].phase == PHASE_ON && ham_listen(&ham, now) == HAM_LISTEN_LIVE);
	}

	/* TIROS.SET */
	{
		uint16_t set; uint8_t key[16], num;
		const char *ok = "set = 4711\r\nkey = 612D7365742D6B65792D31362D422100\r\nnumber = 7\r\n";
		CHECK(tiros_set_parse(ok, strlen(ok), &set, key, &num) == 0 && set == 4711 && num == 7 && !memcmp(key, KEY, 16));
		CHECK(tiros_set_parse("set = 4711\nnumber = 7\n", 22, &set, key, &num) == -1);                 /* no key */
		const char *bad = "set = 4711\nkey = 612D7365742D6B65792D31362D4221\nnumber = 7\n";
		CHECK(tiros_set_parse(bad, strlen(bad), &set, key, &num) == -1);                                /* a short key */
	}
	/* why a file ends (RECORD.md, The end): a second unit recording while ready */
	{
		static struct unit u2;
		static const struct unit_io io2 = { u2_send, u2_file, u_off, u_log, 0, 0, u2_parts, 0 };
		struct unit_in still = { 1.0f, 0.0f, 101325 * 64, 0, 3950, 0, 0, { 0 }, 0.0f };
		uint32_t t2 = 0;

		unit_init(&u2, 4711, KEY, 2, ccm_openssl, &io2, 0, 0);
		u2.s.v[settings_index("REC_READY")] = 50;
		u2.s.v[settings_index("SESSION_MAX_S")] = 60;
		unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_ON && p_sensors == 0 && p_gnss == 0);                      /* on: the parts asleep */
		n = ham_command(&ham, f, 2, CMD_ARM, 0, 0);
		unit_rx(&u2, f, n, -60, t2);
		unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_READY && f2_begin == 1 && f2_end == 0 && p_sensors == 1 && p_gnss == 1);
		while (t2 < 61000) unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_READY && f2_end == 1 && f2_why == 17 && f2_begin == 2);  /* the wait given up */
		n = ham_command(&ham, f, 2, CMD_DISARM, 0, 0);
		unit_rx(&u2, f, n, -60, t2);
		unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_ON && f2_end == 2 && f2_why == 1);                         /* a command */
		n = ham_command(&ham, f, 2, CMD_ARM, 0, 0);
		unit_rx(&u2, f, n, -60, t2);
		unit_tick(&u2, &still, ++t2);
		n = ham_command(&ham, f, 2, CMD_START, 0, 0);
		unit_rx(&u2, f, n, -60, t2);
		while (u2.h.state != ST_LANDED && t2 < 200000) unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_LANDED && f2_end == 3 && f2_why == 6);                    /* the time set out */
		/* landed, nothing recorded: the sensors asleep; the GNSS for a try of GNSS_TRY_S, asleep
		 * after it, woken every GNSS_EVERY_MIN, asleep again at a good fix (hamilton/README.md) */
		uint32_t l0 = u2.landed_ms;
		CHECK(p_sensors == 0 && p_gnss == 1);
		while (t2 < l0 + 59000) unit_tick(&u2, &still, ++t2);
		CHECK(p_gnss == 1);
		while (t2 < l0 + 61000) unit_tick(&u2, &still, ++t2);
		CHECK(p_gnss == 0);                                                              /* the try over, no fix */
		while (t2 < l0 + 3599000) unit_tick(&u2, &still, ++t2);
		CHECK(p_gnss == 0);
		while (t2 < l0 + 3601000) unit_tick(&u2, &still, ++t2);
		CHECK(p_gnss == 1);                                                              /* woken an hour on */
		struct unit_in good = still;
		good.has_fix = 1;
		good.fix = (struct fix){ 491951234, 166078901, 300, 3, 9 };
		good.fix_hacc_m = 3.0f;
		unit_tick(&u2, &good, ++t2);
		CHECK(p_gnss == 0 && u2.lf.have);                                                /* a good fix: asleep at once */
		struct radio_use um;
		while (!unit_listening(&u2, t2, &um) && t2 < 300000) unit_tick(&u2, &still, ++t2);   /* a beacon's window */
		n = ham_command(&ham, f, 2, CMD_ARM, 0, 0);
		unit_rx(&u2, f, n, -60, t2);
		unit_tick(&u2, &still, ++t2);
		still.cell_empty = 1;
		unit_tick(&u2, &still, ++t2);
		CHECK(u2.h.state == ST_OFF && f2_end == 4 && f2_why == 3);                       /* the cell empty */
	}
	/* a third unit, 10 ms ticks. Awake and not ready: any frame of Ham's holds it on — a PING every
	 * minute for eleven of IDLE_OFF_MIN's ten; then nothing heard, and off */
	{
		static struct unit u3;
		static const struct unit_io io3 = { u2_send, u2_file, u_off, u_log, 0, 0, 0, 0 };
		struct unit_in calm = { 1.0f, 0.0f, 101325 * 64, 0, 3950, 0, 0, { 0 }, 0.0f };
		uint32_t t3 = 0;

		unit_init(&u3, 4711, KEY, 3, ccm_openssl, &io3, 0, 0);
		for (; t3 < 11 * 60000u; t3 += 10) {
			if (t3 % 60000u == 30000u) {
				n = ham_command(&ham, f, 3, CMD_PING, 0, 0);
				unit_rx(&u3, f, n, -60, t3);
			}
			unit_tick(&u3, &calm, t3);
		}
		CHECK(u3.h.state == ST_ON);
		for (; t3 < 21 * 60000u; t3 += 10) unit_tick(&u3, &calm, t3);
		CHECK(u3.h.state == ST_OFF && u3.h.off_by == OFF_ALONE);

		/* ARM_BY auto: ready on waking; a DISARM is done and holds */
		unit_init(&u3, 4711, KEY, 3, ccm_openssl, &io3, 0, 0);
		u3.s.v[settings_index("ARM_BY")] = 1;
		unit_tick(&u3, &calm, t3 = 10);
		CHECK(u3.h.state == ST_READY && u3.events == 0x01);
		n = ham_command(&ham, f, 3, CMD_DISARM, 0, 0);
		unit_rx(&u3, f, n, -60, t3);
		unit_tick(&u3, &calm, t3 += 10);
		CHECK(u3.h.state == ST_ON && u3.events == 0);

		/* a table on channel A is not taken, however close its Ham */
		unit_init(&u3, 4711, KEY, 3, ccm_openssl, &io3, 0, 0);
		u3.s.v[settings_index("LINK_CHANNEL")] = 0;
		k = ham_table_frames(&ham, 3, "LAND_G 5\n", 9, fr, lens, &crc);
		for (size_t i = 0; i < k; i++) unit_rx(&u3, fr[i], lens[i], -30, 0);
		CHECK(settings_get(&u3.s, "LAND_G") == 3);
		u3.s.v[settings_index("LINK_CHANNEL")] = 1;
		k = ham_table_frames(&ham, 3, "LAND_G 5\n", 9, fr, lens, &crc);
		for (size_t i = 0; i < k; i++) unit_rx(&u3, fr[i], lens[i], -30, 0);
		CHECK(settings_get(&u3.s, "LAND_G") == 5);

		/* why a file ends, the time set out counted from the launch: armed, launched 590 s on, landed
		 * by its stillness 10 s later — past SESSION_MAX_S since the arming, and still "landed" */
		unit_init(&u3, 4711, KEY, 3, ccm_openssl, &io3, 0, 0);
		u3.s.v[settings_index("REC_READY")] = 50;
		u3.s.v[settings_index("SESSION_MAX_S")] = 600;
		u3.s.v[settings_index("LAND_QUIET_S")] = 10;
		n = ham_command(&ham, f, 3, CMD_ARM, 0, 0);
		unit_rx(&u3, f, n, -60, 0);
		for (t3 = 10; u3.h.state != ST_LANDED && t3 < 700000; t3 += 10) {
			if (t3 == 590000) {
				n = ham_command(&ham, f, 3, CMD_START, 0, 0);
				unit_rx(&u3, f, n, -60, t3);
			}
			unit_tick(&u3, &calm, t3);
		}
		CHECK(u3.h.state == ST_LANDED && t3 < 610000 && f2_why == 16);

		/* landed, a table is taken — never in flight is all (RADIO.md, 5): its beacons on channel B
		 * here, the table in the window after one */
		struct radio_use um;
		uint32_t until = t3 + 120000;
		u3.s.v[settings_index("BEACON_CHANNEL")] = 1;
		while (!(unit_listening(&u3, t3, &um) && um.freq_hz == CHANNEL_B_HZ) && t3 < until) unit_tick(&u3, &calm, t3 += 10);
		k = ham_table_frames(&ham, 3, "LAND_G 5\n", 9, fr, lens, &crc);
		for (size_t i = 0; i < k; i++) unit_rx(&u3, fr[i], lens[i], -30, t3);
		CHECK(u3.h.state == ST_LANDED && settings_get(&u3.s, "LAND_G") == 5 && last2_result == RESULT_DONE);
		/* in flight it is refused, close by and on channel B though it is */
		n = ham_command(&ham, f, 3, CMD_ARM, 0, 0);
		unit_rx(&u3, f, n, -60, t3);
		unit_tick(&u3, &calm, t3 += 10);
		n = ham_command(&ham, f, 3, CMD_START, 0, 0);
		unit_rx(&u3, f, n, -60, t3);
		until = t3 + 10000;
		do unit_tick(&u3, &calm, t3 += 10); while (!unit_listening(&u3, t3, &um) && t3 < until);
		k = ham_table_frames(&ham, 3, "LAND_G 7\n", 9, fr, lens, &crc);
		for (size_t i = 0; i < k; i++) unit_rx(&u3, fr[i], lens[i], -30, t3);
		CHECK(u3.h.state == ST_CLIMB && um.freq_hz == CHANNEL_B_HZ && settings_get(&u3.s, "LAND_G") == 5 &&
		      last2_type == FRAME_ANSWER && last2_result == RESULT_REFUSED);

		/* TABLE_GET and LOG_GET: their pieces on channel B only — asked on A, refused in one answer */
		unit_init(&u3, 4711, KEY, 3, ccm_openssl, &io3, 0, 0);
		u3.s.v[settings_index("LINK_CHANNEL")] = 0;
		sent2 = 0;
		n = ham_command(&ham, f, 3, CMD_TABLE_GET, 0, 0);
		unit_rx(&u3, f, n, -60, 0);
		CHECK(sent2 == 1 && last2_type == FRAME_ANSWER && last2_result == RESULT_REFUSED);
		n = ham_command(&ham, f, 3, CMD_LOG_GET, 1, 0);
		unit_rx(&u3, f, n, -60, 0);
		CHECK(sent2 == 2 && last2_type == FRAME_ANSWER && last2_result == RESULT_REFUSED);
		u3.s.v[settings_index("LINK_CHANNEL")] = 1;
		n = ham_command(&ham, f, 3, CMD_TABLE_GET, 0, 0);
		unit_rx(&u3, f, n, -60, 0);
		CHECK(sent2 > 2 && last2_type == FRAME_TABLE);
		n = ham_command(&ham, f, 3, CMD_LOG_GET, 1, 0);
		unit_rx(&u3, f, n, -60, 0);
		CHECK(last2_type == FRAME_LOG);
	}
	/* OFF, on the ground */
	n = ham_command(&ham, f, 1, CMD_OFF, 0, 0);
	(void)n;
	printf("%d passed, %d failed\n", passed, failed);
	return failed != 0;
}
