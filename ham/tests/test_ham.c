/* NIC-Tiros — Ham's core tested on the host: a unit's frames made as the unit makes them, heard. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "crc32.h"
#include "ham.h"

int ccm_openssl(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
		const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt);

static int failed, passed;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static const uint8_t KEY[16] = { 0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6, 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c };
static uint32_t unit_count;     /* the unit's own 32-bit count */

static size_t beacon(uint8_t *f, uint8_t sender, uint8_t phase, int hide)
{
	struct head h = { FRAME_BEACON, 4711, sender, ADDR_ALL, (uint8_t)++unit_count };
	struct beacon b = { { 491951234, 166078901, 312, 3, 11 }, 4, 0, phase, 4020, -74 };
	size_t n = frame_beacon_put(f, &h, &b);
	seal_frame(ccm_openssl, KEY, f, n, unit_count, hide);
	return n;
}

static size_t live(uint8_t *f, uint8_t sender, float height, uint8_t phase, int gnss)
{
	struct head h = { FRAME_LIVE, 4711, sender, ADDR_ALL, (uint8_t)++unit_count };
	float p = 101325.0f * powf(1.0f - 2.25577e-5f * height, 5.25588f);
	struct live l = { unit_count, (int32_t)lrintf(p * 64), 120, 180, phase, 0, 3900, gnss,
			  { 491951234, 166078901, (int16_t)(300 + height), 3, 9 }, unit_count, 0 };
	return frame_live_put(f, &h, &l);
}

static struct ham ham;
/* the unit's own count as Ham last saw it: a real unit's only ever grows */
static uint32_t top(int id) { return ham.unit[id].count_signed > ham.unit[id].count_live ? ham.unit[id].count_signed : ham.unit[id].count_live; }

static int text_put(void *ctx, const char *line, size_t len)
{
	(void)len;
	strcat(ctx, line);
	return 0;
}

int main(void)
{
	static struct ham late, backup;
	uint8_t f[PIECE_HEAD_LEN + LOG_PIECE_RECORDS_MAX * LOG_RECORD_LEN + TAG_LEN], g[64];   /* the longest frame */
	char js[4096], line[200];
	size_t n;

	ham_start(&ham, 4711, KEY, ADDR_HAM_MASTER, ccm_openssl);

	/* a hidden beacon read, a replay of it refused */
	n = beacon(f, 1, PHASE_READY, 1);
	memcpy(g, f, n);
	CHECK(ham_log_line(line, sizeof line, f, n, -71, 8, 1000) > 0 && !strncmp(line, "1000,-71,8,01", 13));
	CHECK(ham_rx(&ham, CH_B, f, n, -71, 8, 1000) == HAM_RX_BEACON);
	CHECK(ham.unit[1].have_fix && ham.unit[1].fix.lat_e7 == 491951234 && ham.unit[1].phase == PHASE_READY);
	CHECK(ham_rx(&ham, CH_B, g, n, -71, 8, 1100) == HAM_RX_BAD_TAG);            /* the same frame again */
	/* another set, another unit's forged beacon */
	n = beacon(f, 2, PHASE_READY, 1);
	unit_count--;                                  /* unit 2's count is its own, not unit 1's */
	f[1] ^= 1;
	CHECK(ham_rx(&ham, CH_B, f, n, -80, 5, 1200) == HAM_RX_OTHER_SET);
	f[1] ^= 1; f[7] ^= 0x40;
	CHECK(ham_rx(&ham, CH_B, f, n, -80, 5, 1200) == HAM_RX_BAD_TAG && !ham.unit[2].known);

	/* a flight's live view: 300 frames, every 50 ms; frames 100–102 lost on the way */
	for (int i = 0; i < 300; i++) {
		float t = i * 0.05f - 2.0f, hgt = t < 0 ? 0 : t < 6 ? 60 * t - 4.9f * t * t : 0;
		uint8_t ph = t < 0 ? PHASE_READY : t < 6 ? PHASE_CLIMB : PHASE_LANDED;
		if (hgt < 0) hgt = 0;
		n = live(f, 1, hgt, ph, i % 10 == 0);
		if (i >= 100 && i <= 102) continue;
		if (ham_rx(&ham, CH_B, f, n, -60, 9, 2000 + (uint32_t)i * 50) != HAM_RX_LIVE) { failed++; printf("FAIL live %d\n", i); }
		if (i == 80) {
			printf("  t %.2f s: %.1f m, %.1f m/s\n", t, ham.unit[1].alt_m, ham.unit[1].vs_ms);
			CHECK(fabsf(ham.unit[1].alt_m - (60 * t - 4.9f * t * t)) < 0.5f);   /* the height to 0.5 m */
			CHECK(fabsf(ham.unit[1].vs_ms - (60 - 9.8f * t)) < 3.0f);           /* the speed, smoothed */
		}
	}
	printf("  the highest %.1f m (183.7 m true), lost %lu\n", ham.unit[1].alt_max_m, (unsigned long)ham.unit[1].lost);
	CHECK(fabsf(ham.unit[1].alt_max_m - 183.67f) < 1.0f);
	CHECK(ham.unit[1].lost == 3 && ham.unit[1].phase == PHASE_LANDED);
	/* the beacon after the live frames: the count moved on, still taken */
	n = beacon(f, 1, PHASE_LANDED, 1);
	CHECK(ham_rx(&ham, CH_B, f, n, -90, -3, 20000) == HAM_RX_BEACON);

	/* out of reach for 1000 frames, then a beacon: found a few rounds on */
	unit_count += 1000;
	n = beacon(f, 1, PHASE_LANDED, 1);
	CHECK(ham_rx(&ham, CH_B, f, n, -95, -8, 20500) == HAM_RX_BEACON && ham.unit[1].count_signed == unit_count);
	CHECK(ham.unit[1].lost == 3 + 1000);                                  /* the thousand counted lost */

	/* a Ham joining late: the unit's count far on; the rounds searched */
	ham_start(&late, 4711, KEY, 65, ccm_openssl);
	unit_count = 0x1234;
	n = beacon(f, 3, PHASE_ON, 1);
	CHECK(ham_rx(&late, CH_B, f, n, -70, 7, 100) == HAM_RX_BEACON && late.unit[3].count_signed == 0x1235);

	/* a command: made by the master, opened as the unit opens it; a backup makes none */
	n = ham_command(&ham, f, 1, CMD_ARM, 0, 0);
	CHECK(n == 11 && f[3] == ADDR_HAM_MASTER && f[6] == CMD_ARM);
	CHECK(seal_open(ccm_openssl, KEY, f, n, ham.count, 0) == 0);
	ham_start(&backup, 4711, KEY, 66, ccm_openssl);
	CHECK(ham_command(&backup, f, 1, CMD_ARM, 0, 0) == 0);
	/* the unit's answer to the master */
	{
		struct head h = { FRAME_ANSWER, 4711, 1, ADDR_HAM_MASTER, (uint8_t)++unit_count };
		struct answer a = { CMD_PING, RESULT_DONE, -66, 0x9A41C2E0u };
		unit_count = ham.unit[1].count_signed + 1;
		h.count = (uint8_t)unit_count;
		n = frame_answer_put(f, &h, &a);
		seal_frame(ccm_openssl, KEY, f, n, unit_count, 0);
		CHECK(ham_rx(&ham, CH_B, f, n, -66, 6, 21000) == HAM_RX_ANSWER && ham.unit[1].answer.result == RESULT_DONE);
	}

	/* held: unit 1 landed listens after its beacons alone; a unit not known is commanded at once */
	CHECK(ham_held(&ham, 1, 22000) && !ham_held(&ham, 9, 22000));
	{
		unit_count = top(1);
		size_t m = live(f, 1, 0, PHASE_READY, 0);   /* back on the pad: the live view again, on B */
		ham_rx(&ham, CH_B, f, m, -50, 9, 22100);
		CHECK(!ham_held(&ham, 1, 22200) && ham.unit[1].ch == CH_B);
	}

	/* a table sent whole: cut at line ends, signed, joined as the unit joins it */
	{
		static uint8_t fr[PIECES_MAX][HAM_FRAME_MAX];
		size_t lens[PIECES_MAX], k, m;
		uint32_t crc, base = ham.count;
		static char tab[1200], back[1300];
		static struct pieces got;
		int bad;
		m = 0;
		m += (size_t)snprintf(tab + m, sizeof(tab) - m, "# rocket C6\nNAME baker1\nREC_CLIMB 1000\nREC_DESC 100\n");
		for (int i = 0; i < 30; i++) m += (size_t)snprintf(tab + m, sizeof(tab) - m, "APOGEE_M %d\n", 1 + i % 9);
		k = ham_table_frames(&ham, 1, tab, m, fr, lens, &crc);
		CHECK(k >= 2 && ham.count == base + k);
		pieces_reset(&got);
		for (size_t i = 0; i < k; i++) {
			uint32_t c, w; uint8_t pc, pn; const uint8_t *pl; size_t plen;
			CHECK(seal_open(ccm_openssl, KEY, fr[i], lens[i], base + 1 + i, 0) == 0);
			CHECK(frame_piece_get(fr[i], lens[i], &c, &pc, &pn, &pl, &plen) == 0 && plen <= PIECE_TEXT && pl[plen - 1] == '\n');
			w = c;
			pieces_add(&got, w, pc, pn, (const char *)pl, plen);
		}
		CHECK(pieces_join(&got, back, sizeof back) == m && !memcmp(back, tab, m));
		CHECK(ham_table_frames(&ham, 1, "REC_CLIMB 9000\n", 15, fr, lens, &crc) == 0);   /* out of range */
		CHECK(ham_table_check("SET 12\n", 7, &bad) == TABLE_READ_ONLY);
		CHECK(ham_table_frames(&backup, 1, tab, m, fr, lens, &crc) == 0);            /* a backup sends none */

		/* the unit's table read back: its pieces to Ham, out of order */
		const char *ut = "NAME baker1\nREC_CLIMB 1000\n";
		uint32_t uc = crc32_update(0, ut, strlen(ut));
		for (int i = 1; i >= 0; i--) {
			struct head hd = { FRAME_TABLE, 4711, 1, ADDR_HAM_MASTER, 0 };
			size_t a = i ? 12 : 0, b = i ? strlen(ut) - 12 : 12;
			unit_count = top(1) + 1;
			hd.count = (uint8_t)unit_count;
			m = frame_piece_put(f, &hd, uc, (uint8_t)i, 2, (const uint8_t *)ut + a, b);
			seal_frame(ccm_openssl, KEY, f, m, unit_count, 0);
			CHECK(ham_rx(&ham, CH_B, f, m, -60, 8, 23000) == HAM_RX_PIECE);
		}
		CHECK(ham_table_text(&ham, 1, back, sizeof back) == strlen(ut) && !strcmp(back, ut));
		CHECK(ham_table_text(&ham, 3, back, sizeof back) == 0);
	}

	/* a boot log of two records */
	{
		uint8_t recs[2 * BOOTLOG_BYTES], got[2 * BOOTLOG_BYTES];
		struct bootlog r;
		bootlog_new(&r, 212, 1u << 0);
		r.fw[1] = 7; r.utc = 1763500000u; r.cell_mv = 4020; r.temp_c = 21; r.took_10ms = 84;
		for (unsigned i = 0; i < BOOTLOG_STEPS; i++) r.step[i] = bootlog_step(BOOTLOG_GOOD, 10 + i);
		bootlog_pack(&r, recs);
		r.number = 211; r.step[STEP_CARD] = bootlog_step(BOOTLOG_ABSENT, 5);
		r.end = BOOTLOG_END_SWITCH; r.own[0] = PHASE_LANDED; r.ran_s = 3600;
		bootlog_pack(&r, recs + BOOTLOG_BYTES);
		struct head hd = { FRAME_LOG, 4711, 1, ADDR_HAM_MASTER, 0 };
		unit_count = top(1) + 1;
		hd.count = (uint8_t)unit_count;
		size_t m = frame_piece_put(f, &hd, crc32_update(0, recs, sizeof recs), 0, 1, recs, sizeof recs);
		seal_frame(ccm_openssl, KEY, f, m, unit_count, 0);
		CHECK(ham_rx(&ham, CH_B, f, m, -60, 8, 23500) == HAM_RX_PIECE);
		CHECK(ham_bootlog_records(&ham, 3, got, 2) == 0);
		CHECK(ham_bootlog_records(&ham, 1, got, 2) == 2 && !memcmp(got, recs, sizeof recs));
		js[0] = 0;
		CHECK(hamilton_boot_text(got, 2, true, text_put, js) == 2);   /* as BOOT.LOG: the oldest first */
		printf("  %.160s…\n", js);
		CHECK(strstr(js, "start=211 ") == js && strstr(js, "card:5:absent") &&
		      strstr(js, "end=switch phase=landed ran=3600s\nstart=212 ") && !strstr(strstr(js, "start=212"), "end="));
	}

	/* LIVE_CHANNEL auto: a live frame asking for a word, heard on B — strong, B; weak, A; a frame
	 * asking nothing, no word; a backup Ham gives none */
	{
		static struct ham lk;
		uint8_t g[64], c[16];
		size_t m, k;
		ham_start(&lk, 4711, KEY, ADDR_HAM_MASTER, ccm_openssl);
		unit_count = 900;
		m = live(g, 5, 300, PHASE_CLIMB, 0);
		g[21] |= 0x02;
		CHECK(ham_rx(&lk, CH_B, g, m, -90, 5, 1000) == HAM_RX_LIVE && lk.unit[5].ask);
		k = ham_link(&lk, c, 5);
		CHECK(k == 12 && c[6] == CMD_LINK && c[7] == CH_B && !lk.unit[5].ask && ham_link(&lk, c, 5) == 0);
		CHECK(seal_open(ccm_openssl, KEY, c, k, lk.count, 0) == 0);
		m = live(g, 5, 400, PHASE_CLIMB, 0);
		g[21] |= 0x02;
		ham_rx(&lk, CH_B, g, m, -118, -4, 1100);             /* 3.5 dB above SF7's floor: too little */
		CHECK(ham_link(&lk, c, 5) == 12 && c[7] == CH_A);
		m = live(g, 5, 500, PHASE_DESCENT, 0);              /* on A, asking nothing */
		ham_rx(&lk, CH_A, g, m, -100, 0, 1200);
		CHECK(ham_link(&lk, c, 5) == 0 && lk.unit[5].ch == CH_A && ham_held(&lk, 5, 1200));
		m = live(g, 5, 450, PHASE_DESCENT, 0);
		g[21] |= 0x02;
		ham_rx(&backup, CH_B, g, m, -80, 8, 1300);
		CHECK(backup.unit[5].ask && ham_link(&backup, c, 5) == 0);
	}

	/* the page's state */
	n = ham_json(&ham, js, sizeof js, 22000);
	printf("  %s\n", js);
	CHECK(n > 0 && strstr(js, "\"id\":1,") && strstr(js, "\"lost\":1003") && strstr(js, "\"answer\":{\"cmd\":7,\"result\":0"));
	CHECK(strstr(js, "\"fix\":{\"lat\":49.1951234,\"lon\":16.6078901") != 0);
	CHECK(ham_json(&ham, js, 40, 22000) == 0);                               /* too small: nothing half */

	/* a landed unit armed again: by its answer it is on the pad, its session begun anew, commanded at
	 * once and given a table again */
	{
		struct answer a = { CMD_ARM, RESULT_DONE, -66, 0x9A41C2E0u };
		unit_count = top(1);
		n = beacon(f, 1, PHASE_LANDED, 1);
		CHECK(ham_rx(&ham, CH_A, f, n, -70, 7, 30000) == HAM_RX_BEACON && ham.unit[1].ch == CH_A && ham_held(&ham, 1, 40000));
		{
			static uint8_t tf[PIECES_MAX][HAM_FRAME_MAX];
			size_t tl[PIECES_MAX];
			uint32_t tc;
			CHECK(ham_table_frames(&ham, 1, "LAND_G 5\n", 9, tf, tl, &tc) == 0);   /* landed: disarmed first */
		}
		struct head h = { FRAME_ANSWER, 4711, 1, ADDR_HAM_MASTER, (uint8_t)++unit_count };
		n = frame_answer_put(f, &h, &a);
		seal_frame(ccm_openssl, KEY, f, n, unit_count, 0);
		CHECK(ham_rx(&ham, CH_B, f, n, -66, 6, 41000) == HAM_RX_ANSWER);
		CHECK(ham.unit[1].phase == PHASE_READY && ham.unit[1].events == 1 && ham.unit[1].alt_max_m == 0);
		CHECK(!ham_held(&ham, 1, 60000));
		{
			static uint8_t tf[PIECES_MAX][HAM_FRAME_MAX];
			size_t tl[PIECES_MAX];
			uint32_t tc;
			CHECK(ham_table_frames(&ham, 1, "LAND_G 5\n", 9, tf, tl, &tc) == 1);   /* on the pad: taken */
		}
		/* another unit lands: held for its beacons; the one on the pad is not */
		unit_count = 0;
		n = beacon(f, 5, PHASE_LANDED, 1);
		CHECK(ham_rx(&ham, CH_B, f, n, -70, 7, 61000) == HAM_RX_BEACON && ham.unit[5].phase == PHASE_LANDED);
		CHECK(ham_held(&ham, 5, 70000) && !ham_held(&ham, 1, 3700000));
		/* it flies: commands to it wait for its frames */
		unit_count = top(1);
		n = live(f, 1, 50, PHASE_CLIMB, 0);
		CHECK(ham_rx(&ham, CH_B, f, n, -70, 7, 3700000) == HAM_RX_LIVE && ham.unit[1].phase == PHASE_CLIMB);
		CHECK(ham_held(&ham, 1, 3710000));                                   /* flying: after its frames */

		/* a unit forgotten: it is not in the state and nothing is held for it */
		uint8_t old[64];
		size_t old_n;
		unit_count = top(1);
		h.count = (uint8_t)++unit_count;
		n = frame_answer_put(f, &h, &a);
		seal_frame(ccm_openssl, KEY, f, n, unit_count, 0);
		CHECK(ham_rx(&ham, CH_B, f, n, -66, 6, 3800000) == HAM_RX_ANSWER && ham.unit[1].phase == PHASE_READY);
		ham_forget(&ham, 1);
		CHECK(!ham.unit[1].known && !ham_held(&ham, 1, 3900000));
		CHECK(ham_json(&ham, js, sizeof js, 3900000) > 0 && !strstr(js, "\"id\":1,") && strstr(js, "\"id\":5,"));
		/* unit 5, landed and switched off, forgotten. A beacon of it heard before is not taken again —
		 * its count stays; its next one makes it known anew */
		unit_count = top(5);
		old_n = beacon(old, 5, PHASE_LANDED, 1);
		memcpy(f, old, old_n);
		CHECK(ham_rx(&ham, CH_B, f, old_n, -70, 7, 3900000) == HAM_RX_BEACON);
		ham_forget(&ham, 5);
		CHECK(!ham.unit[5].known);
		memcpy(f, old, old_n);
		CHECK(ham_rx(&ham, CH_B, f, old_n, -70, 7, 3910000) == HAM_RX_BAD_TAG && !ham.unit[5].known);
		n = beacon(f, 5, PHASE_LANDED, 1);
		CHECK(ham_rx(&ham, CH_B, f, n, -70, 7, 3920000) == HAM_RX_BEACON && ham.unit[5].known &&
		      ham.unit[5].phase == PHASE_LANDED && ham_held(&ham, 5, 3920000));
		ham_forget(&ham, 0);                                                     /* no such unit: nothing done */
		ham_forget(&ham, HAM_UNITS);
		CHECK(ham.unit[5].known);
	}

	printf("%d passed, %d failed\n", passed, failed);
	return failed != 0;
}
