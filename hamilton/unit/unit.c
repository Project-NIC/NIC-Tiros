/* NIC-Tiros — a unit's logic, as unit.h sets it out. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "crc32.h"
#include "unit.h"

#define S(n) settings_get(&u->s, n)

void unit_init(struct unit *u, uint16_t set, const uint8_t key[16], uint8_t me, ccm_fn ccm, const struct unit_io *io,
	       uint32_t count, uint32_t t_ms)
{
	memset(u, 0, sizeof(*u));
	settings_defaults(&u->s);
	ham_init(&u->h, t_ms);
	duty_init(&u->duty);
	u->set = set;
	memcpy(u->key, key, 16);
	u->me = me;
	u->ccm = ccm;
	u->io = *io;
	u->count = count;
	u->last_state = ST_ON;
	u->live_ch = CH_B;
	u->ham_rssi = -128;
	u->sensors_on = u->gnss_on = -1;
	pieces_reset(&u->table_in);
	smpfrag_reset(&u->smp_in);
}

/* The frame goes out on its phase's channel — ch, where it is given (a live frame asking on B
 * while the unit flies on A) — and listening follows after it (RADIO.md). */
static void send(struct unit *u, uint8_t *frame, size_t len, int sign, int hide, uint32_t t_ms, int flight_live, int ch)
{
	enum phase ph = (enum phase)(u->h.state < 0 ? 0 : u->h.state);
	struct radio_use m = listen_when(&u->s, ph == PHASE_LANDED && frame[0] == FRAME_LIVE ? PHASE_DESCENT : ph,
					 ch >= 0 ? ch : u->live_ch);
	uint32_t toa;

	if (frame[0] == FRAME_ANSWER || frame[0] == FRAME_TABLE || frame[0] == FRAME_LOG ||
	    frame[0] == FRAME_SMP) {
		m = u->heard_mode;      /* an answer goes where it was asked: B on the pad, or a window's */
	}
	toa = lora_toa_us((unsigned)len, m.sf, m.bw_khz);
	if (m.freq_hz == CHANNEL_A_HZ && !duty_may_send(&u->duty, t_ms, toa, flight_live)) {
		return;                                             /* the hour's 10 % kept (RADIO.md) */
	}
	if (sign && seal_frame(u->ccm, u->key, frame, len, u->count, hide)) {
		return;
	}
	if (u->io.send(u->io.ctx, frame, len, &m)) {
		return;
	}
	if (m.freq_hz == CHANNEL_A_HZ) {
		duty_sent(&u->duty, t_ms, toa);
	}
	if (!m.continuous) {                                    /* listen after it, where it went */
		u->listen_mode = m;
		u->listen_until_ms = t_ms + toa / 1000 + m.after_ms;
	}
}

static struct head head(struct unit *u, uint8_t type, uint8_t target)
{
	struct head h = { type, u->set, u->me, target, 0 };
	u->count++;
	h.count = (uint8_t)u->count;
	return h;
}

static void answer(struct unit *u, uint8_t command, uint8_t result, uint32_t t_ms)
{
	uint8_t f[ANSWER_LEN];
	struct head h = head(u, FRAME_ANSWER, ADDR_HAM_MASTER);
	struct answer a = { command, result, u->ham_rssi, settings_crc(&u->s) };
	send(u, f, frame_answer_put(f, &h, &a), 1, 0, t_ms, 0, -1);
}

static void send_pieces(struct unit *u, uint8_t type, const uint8_t *data, size_t len, size_t piece, uint32_t t_ms)
{
	uint8_t f[PIECE_HEAD_LEN + TABLE_PIECE_TEXT_MAX + TAG_LEN];
	uint32_t crc = crc32_update(0, data, len);
	size_t count = (len + piece - 1) / piece;
	for (size_t i = 0; i < count; i++) {
		size_t n = len - i * piece < piece ? len - i * piece : piece;
		struct head h = head(u, type, ADDR_HAM_MASTER);
		send(u, f, frame_piece_put(f, &h, crc, (uint8_t)i, (uint8_t)count, data + i * piece, n), 1, 0, t_ms, 0, -1);
	}
}

void unit_smp_out(struct unit *u, const uint8_t *frame, size_t len, uint32_t t_ms)
{
	uint8_t f[SMP_HEAD_LEN + SMP_PIECE_MAX + TAG_LEN];
	size_t count = smpfrag_count(len);
	for (size_t i = 0; i < count; i++) {
		size_t n = len - i * SMP_PIECE_MAX < SMP_PIECE_MAX ? len - i * SMP_PIECE_MAX : SMP_PIECE_MAX;
		struct head h = head(u, FRAME_SMP, ADDR_HAM_MASTER);
		send(u, f, frame_smp_put(f, &h, smpfrag_byte(i, count), frame + i * SMP_PIECE_MAX, n), 1, 0, t_ms, 0, -1);
	}
}

int8_t unit_power(const struct unit *u, uint32_t freq_hz)
{
	int p = u->power_by_ham ? u->power_dbm : (int)S("TX_DBM");
	return (int8_t)(freq_hz == CHANNEL_B_HZ && p > CHANNEL_B_MAX_DBM ? CHANNEL_B_MAX_DBM : p);
}

/* An event of the machine into the live view's bits. An arming begins a session: the bits anew,
 * and a Ham's POWER, set while finding, forgotten. */
static void event_taken(struct unit *u, const struct ham_out *o)
{
	if (o->event == EV_ARMED) {
		u->events = 0;
		u->power_by_ham = 0;
	}
	if (o->event >= EV_ARMED && o->event <= EV_LANDED) {
		u->events |= (uint8_t)(1u << (o->event - 1));
	}
}

int unit_listening(const struct unit *u, uint32_t t_ms, struct radio_use *mode)
{
	if (u->h.state == ST_OFF) {
		return 0;
	}
	*mode = listen_when(&u->s, (enum phase)u->h.state, u->live_ch);
	if (mode->continuous) {
		return 1;
	}
	*mode = u->listen_mode;
	return t_ms < u->listen_until_ms;
}

void unit_rx(struct unit *u, uint8_t *frame, size_t len, int16_t rssi_dbm, uint32_t t_ms)
{
	struct head h;
	struct radio_use m;
	uint32_t whole;
	uint8_t command = 0;

	if (!unit_listening(u, t_ms, &m) || frame_head_get(frame, len, &h) || h.set != u->set ||
	    h.sender != ADDR_HAM_MASTER || (h.target != u->me && h.target != ADDR_ALL)) {
		return;                                 /* another set, a backup Ham, another unit's */
	}
	u->heard_mode = m;
	if (h.type != FRAME_COMMAND && h.type != FRAME_TABLE && h.type != FRAME_SMP) {
		return;
	}
	if (seal_count(u->ham_count, u->have_ham_count, h.count, &whole) ||
	    seal_open(u->ccm, u->key, frame, len, whole, 0)) {
		return;                                 /* a tag that fails: dropped without an answer */
	}
	u->ham_count = whole;
	u->have_ham_count = 1;
	u->heard = 1;                           /* any frame of Ham's holds an idle unit awake */
	u->ham_rssi = (int8_t)(rssi_dbm < -128 ? -128 : rssi_dbm);

	if (h.type == FRAME_TABLE) {
		uint32_t crc;
		uint8_t piece, pieces;
		const uint8_t *pl;
		size_t plen;
		if (frame_piece_get(frame, len, &crc, &piece, &pieces, &pl, &plen)) {
			return;
		}
		enum pieces_state st = pieces_add(&u->table_in, crc, piece, pieces, (const char *)pl, plen);
		if (st == PIECES_WHOLE) {
			static char text[PIECES_MAX * PIECE_TEXT];
			int bad;
			size_t n = pieces_join(&u->table_in, text, sizeof(text));
			struct settings next = u->s;
			uint8_t r;
			/* on the pad alone — on or ready — on channel B, from a Ham close by (RADIO.md, 5) */
			if (u->h.state > ST_READY || m.freq_hz != CHANNEL_B_HZ) {
				r = RESULT_REFUSED;
			} else if (rssi_dbm < (int)S("TABLE_RSSI")) {
				r = RESULT_TOO_FAR;
			} else if (settings_take(&next, text, n, &bad)) {
				r = RESULT_OUT_OF_RANGE;
			} else {
				r = RESULT_DONE;
				u->s = next;                    /* taken whole, or not at all */
				if (u->io.table) {
					u->io.table(u->io.ctx, &u->s);
				}
			}
			pieces_reset(&u->table_in);
			answer(u, ANSWER_TABLE_RECEIVED, r, t_ms);
		}
		return;
	}
	if (h.type == FRAME_SMP) {
		uint8_t frag;
		const uint8_t *pl;
		size_t plen;
		if (h.target != u->me || frame_smp_get(frame, len, &frag, &pl, &plen) ||
		    smpfrag_add(&u->smp_in, frag, pl, plen) != 1) {
			return;
		}
		/* on the pad and on alone — never ready: an image ends in a restart — on channel B, from
		 * a Ham close by, as the table (RADIO.md, 7) */
		if (u->h.state != ST_ON || m.freq_hz != CHANNEL_B_HZ) {
			answer(u, ANSWER_SMP, RESULT_REFUSED, t_ms);
		} else if (rssi_dbm < (int)S("TABLE_RSSI")) {
			answer(u, ANSWER_SMP, RESULT_TOO_FAR, t_ms);
		} else if (!u->io.smp) {
			answer(u, ANSWER_SMP, RESULT_UNKNOWN, t_ms);
		} else {
			u->io.smp(u->io.ctx, u->smp_in.buf, u->smp_in.len);
		}
		smpfrag_reset(&u->smp_in);
		return;
	}
	command = frame[6];
	switch (command) {
	case CMD_ARM: case CMD_DISARM: case CMD_START: case CMD_STOP: case CMD_OFF: {
		enum ham_state before = u->h.state;
		struct ham_input in = { t_ms, 1.0f, NAN, command, 1, 0 };
		struct ham_out o;
		ham_tick(&u->h, &u->s, &in, &o);
		event_taken(u, &o);
		if (u->h.state != before) {
			u->by_command = 1;
		}
		answer(u, command, u->h.state != before || command == CMD_STOP ? RESULT_DONE : RESULT_REFUSED, t_ms);
		break;
	}
	case CMD_POWER:
		u->power_dbm = (int8_t)(len > 11 ? frame[7] : 0);
		u->power_by_ham = 1;
		answer(u, command, RESULT_DONE, t_ms);
		break;
	case CMD_PING:
		answer(u, command, RESULT_DONE, t_ms);
		break;
	case CMD_LINK:                          /* Ham's word, never answered: the next frame is on its channel */
		if ((u->h.state == ST_CLIMB || u->h.state == ST_DESCENT) && (int)S("LIVE_CHANNEL") == CH_AUTO &&
		    len > 11) {
			u->live_ch = frame[7] == CH_A ? CH_A : CH_B;
			u->ask_out = 0;
			u->asks_missed = 0;
			u->ask_next_ms = t_ms + LINK_ASK_MS;
			u->probe_next_ms = t_ms + LINK_PROBE_MS;
		}
		break;
	case CMD_TABLE_GET: {
		static char text[PIECES_MAX * PIECE_TEXT];
		size_t n;
		if (m.freq_hz != CHANNEL_B_HZ) {        /* the pieces go out on channel B only (RADIO.md, 3) */
			answer(u, command, RESULT_REFUSED, t_ms);
			break;
		}
		n = settings_render(&u->s, text, sizeof(text));
		send_pieces(u, FRAME_TABLE, (const uint8_t *)text, n, TABLE_PIECE_TEXT_MAX, t_ms);
		break;
	}
	case CMD_LOG_GET: {
		static uint8_t recs[64 * LOG_RECORD_LEN];
		unsigned want = len > 11 && frame[7] ? frame[7] : 64;
		unsigned n;
		if (m.freq_hz != CHANNEL_B_HZ) {        /* as the table: channel B only */
			answer(u, command, RESULT_REFUSED, t_ms);
			break;
		}
		n = u->io.boot_log ? u->io.boot_log(u->io.ctx, recs, want > 64 ? 64 : want) : 0;
		send_pieces(u, FRAME_LOG, recs, (size_t)n * LOG_RECORD_LEN, LOG_PIECE_RECORDS_MAX * LOG_RECORD_LEN, t_ms);
		break;
	}
	default:
		answer(u, command, RESULT_UNKNOWN, t_ms);
		break;
	}
	if (u->h.state == ST_OFF) {
		u->io.power_off(u->io.ctx);
	}
}

static void file_follow(struct unit *u, unsigned why)
{
	uint32_t next = recfile_rate(&u->s, u->h.state), hz;
	enum recfile_act a = recfile_change(u->file_hz, next, &hz);
	if (a == RF_BEGIN || a == RF_NEXT) {
		u->io.file(u->io.ctx, a, u->file_index++, hz);
	} else if (a == RF_END) {
		u->io.file(u->io.ctx, a, why, 0);
	}
	u->file_hz = hz;
}

/* What runs in the state (hamilton/README.md, The states): the sensors from ready to the landing, and
 * landed while it records; the GNSS with them, and landed for a try of GNSS_TRY_S — at the
 * landing and every GNSS_EVERY_MIN after it — ended by a fix within BEACON_ACC_M taken in it. */
static void parts_follow(struct unit *u, uint32_t t_ms)
{
	int st = u->h.state, flying = st >= ST_READY && st <= ST_DESCENT;
	int sensors = flying || (st == ST_LANDED && S("REC_LANDED") > 0);
	int gnss = flying;

	if (st == ST_LANDED) {
		uint32_t every = (uint32_t)S("GNSS_EVERY_MIN") * 60000u, since = t_ms - u->landed_ms;
		uint32_t into = every ? since % every : since;          /* into the try, or past it */
		int fixed = u->lf.have && t_ms - u->lf.at_ms <= into;   /* a good fix taken in this try */

		gnss = S("GNSS_OFF") != 0 /* off: it never sleeps */ ||
		       (into < (uint32_t)S("GNSS_TRY_S") * 1000u && !fixed);
	}
	if (sensors != u->sensors_on || gnss != u->gnss_on) {
		u->sensors_on = sensors;
		u->gnss_on = gnss;
		if (u->io.parts) {
			u->io.parts(u->io.ctx, sensors, gnss);
		}
	}
}

void unit_tick(struct unit *u, const struct unit_in *in, uint32_t t_ms)
{
	struct ham_input hi = { t_ms, in->accel_g, in->height_m, 0, u->heard, in->cell_empty };
	struct ham_out o;
	int by_command = u->by_command;       /* a command heard since the last tick changed the state */

	u->by_command = 0;
	u->heard = 0;
	ham_tick(&u->h, &u->s, &hi, &o);
	event_taken(u, &o);
	if (o.event && u->io.event) {
		u->io.event(u->io.ctx, (uint8_t)o.event, o.event_t_ms);
	}
	if (in->has_fix) {
		lastfix_offer(&u->lf, &in->fix, in->fix_hacc_m, S("BEACON_ACC_M"), t_ms);
		u->last_live_fix = in->fix;
		u->last_live_fix_step = t_ms;
		u->live_fix_new = 1;
	}
	if (o.event == EV_GIVEN_UP && u->file_hz) {       /* the wait given up: its file ended, the next begun */
		u->io.file(u->io.ctx, RF_END, 17, 0);
		u->io.file(u->io.ctx, RF_BEGIN, u->file_index++, u->file_hz);
	}
	int landing = 0;
	if (u->h.state != u->last_state) {
		float smax = S("SESSION_MAX_S");
		int flew = u->last_state == ST_DESCENT || u->last_state == ST_CLIMB;
		/* the time set out as the machine counts it in a flight: from the launch */
		unsigned why = by_command ? 1 : in->cell_empty ? 3
			     : flew && smax > 0 && t_ms - u->h.launch_t >= (uint32_t)(smax * 1000.0f) ? 6 : 16;
		if (u->h.state == ST_CLIMB && u->last_state != ST_DESCENT) {
			/* the launch: the live view's channel as set; auto begins on B */
			int ch = (int)S("LIVE_CHANNEL");
			u->live_ch = ch == CH_A ? CH_A : CH_B;
			u->ask_out = 0;
			u->asks_missed = 0;
			u->ask_next_ms = t_ms;
			u->probe_next_ms = t_ms + LINK_PROBE_MS;
		}
		if (u->h.state == ST_LANDED) {
			u->landed_ms = t_ms;
			u->beacon_next_ms = t_ms + 1000;   /* the landing's live frame first, then the beacons */
			landing = u->last_state == ST_DESCENT || u->last_state == ST_CLIMB;
		}
		if (u->h.state <= ST_ON) {
			u->events = 0;
		}
		u->last_state = u->h.state;
		file_follow(u, why);
		if (u->h.state == ST_OFF) {
			u->io.power_off(u->io.ctx);
			return;
		}
	}
	parts_follow(u, t_ms);

	/* the live view: every LIVE_EVERY_MS in flight, LIVE_READY_HZ on the pad (RADIO.md, 2) */
	int flying = u->h.state == ST_CLIMB || u->h.state == ST_DESCENT;
	int autoch = flying && (int)S("LIVE_CHANNEL") == CH_AUTO;
	uint32_t every = flying ? (S("LIVE") == 0 /* on */ ? (uint32_t)S("LIVE_EVERY_MS") : 0)
		       : u->h.state == ST_READY && S("LIVE_READY_HZ") > 0 ? (uint32_t)(1000.0f / S("LIVE_READY_HZ")) : 0;
	int ch = flying ? u->live_ch : CH_B, ask = 0;
	if (landing && S("LIVE") == 0) {
		every = 1;                             /* one live frame more: the landing, so a Ham sees it at once */
		u->live_next_ms = t_ms;
		ch = u->live_ch;
	}
	if (autoch && every && u->live_ch == CH_A && t_ms >= u->probe_next_ms && t_ms < u->live_next_ms) {
		ch = CH_B;                             /* on A: a frame on B now and then, asking for B again */
		ask = 1;
		u->ask_out = 1;
		u->probe_next_ms = t_ms + LINK_PROBE_MS;
	} else if (autoch && every && u->live_ch == CH_B && t_ms >= u->live_next_ms && t_ms >= u->ask_next_ms) {
		if (u->ask_out && ++u->asks_missed >= LINK_ASKS) {
			u->live_ch = ch = CH_A;        /* three asks unanswered: out of B's reach, to A */
			u->ask_out = 0;
			u->asks_missed = 0;
			u->probe_next_ms = t_ms + LINK_PROBE_MS;
		} else {
			ask = 1;
			u->ask_out = 1;
			u->ask_next_ms = t_ms + LINK_ASK_MS;
		}
	}
	if (every && (ask || t_ms >= u->live_next_ms)) {
		uint8_t f[LIVE_GNSS_LEN];
		int by = (int)S("LIVE_GNSS_BY"), gn = (int)S("LIVE_GNSS_N");
		int gnss = u->live_fix_new && (by == 1 ? (int)(u->live_n % (unsigned)(gn ? gn : 1)) == 0
					       : by == 2 && t_ms - u->live_gnss_ms >= (uint32_t)gn);
		struct head h = head(u, FRAME_LIVE, ADDR_ALL);
		struct live l = { t_ms, in->pressure_64pa, (int16_t)lrintf(in->accel_g * 100), in->roll_dps, (uint8_t)u->h.state,
				  u->events, in->cell_mv, gnss, u->last_live_fix, u->last_live_fix_step, ask };
		size_t len;
		if (gnss) {
			u->live_fix_new = 0;
			u->live_gnss_ms = t_ms;
		}
		u->live_n++;
		len = frame_live_put(f, &h, &l);
		if (!(ask && ch != u->live_ch && flying)) {
			/* on A no sooner than ten times the frame's time on air: the hour's 10 % kept by the live
			 * view alone (RADIO.md, The two channels) — SF12, 37 B: every 20 s */
			uint32_t gap = ch == CH_A ? 10u * lora_toa_us((unsigned)len, CHANNEL_A_SF, CHANNEL_A_BW_KHZ) / 1000u : 0;
			u->live_next_ms = t_ms + (every > gap ? every : gap);
		}
		send(u, f, len, 0, 0, t_ms, flying || landing, ch);
	}

	/* the beacon once landed: every 5 s for BEACON_FAST_MIN, then BEACON_EVERY_S */
	if (u->h.state == ST_LANDED && t_ms >= u->beacon_next_ms) {
		uint8_t f[BEACON_LEN];
		struct head h = head(u, FRAME_BEACON, ADDR_ALL);
		struct beacon b = { { 0 }, 255, 255, PHASE_LANDED, in->cell_mv, u->ham_rssi };
		lastfix_beacon(&u->lf, &b, t_ms);
		b.phase = PHASE_LANDED;
		b.cell_mv = in->cell_mv;
		b.rssi_dbm = u->ham_rssi;
		int fast = t_ms - u->landed_ms < (uint32_t)(S("BEACON_FAST_MIN") * 60000.0f);
		u->beacon_next_ms = t_ms + (fast ? 5000u : (uint32_t)(S("BEACON_EVERY_S") * 1000.0f));
		send(u, f, frame_beacon_put(f, &h, &b), 1, S("BEACON_SECRET") == 0 /* on: hidden */, t_ms, 0, -1);
	}
}

static int hexval(int c)
{
	return isdigit(c) ? c - '0' : isxdigit(c) ? (tolower(c) - 'a' + 10) : -1;
}

int tiros_set_parse(const char *text, size_t len, uint16_t *set, uint8_t key[16], uint8_t *number)
{
	int have = 0;
	size_t i = 0;
	while (i < len) {
		char line[96];
		size_t n = 0;
		while (i < len && text[i] != '\n' && text[i] != '\r') {
			if (n + 1 < sizeof(line)) line[n++] = text[i];
			i++;
		}
		while (i < len && (text[i] == '\n' || text[i] == '\r')) i++;
		line[n] = 0;
		char *eq = strchr(line, '=');
		if (!eq) continue;
		*eq = 0;
		char *k = line, *v = eq + 1;
		while (*k == ' ') k++;
		for (char *e = k + strlen(k); e > k && e[-1] == ' '; ) *--e = 0;
		while (*v == ' ') v++;
		for (char *e = v + strlen(v); e > v && (e[-1] == ' '); ) *--e = 0;
		if (!strcmp(k, "set")) {
			long s = strtol(v, 0, 10);
			if (s < 1 || s > 65535) return -1;
			*set = (uint16_t)s; have |= 1;
		} else if (!strcmp(k, "key")) {
			if (strlen(v) != 32) return -1;
			for (int j = 0; j < 16; j++) {
				int a = hexval(v[2 * j]), b = hexval(v[2 * j + 1]);
				if (a < 0 || b < 0) return -1;
				key[j] = (uint8_t)(a << 4 | b);
			}
			have |= 2;
		} else if (!strcmp(k, "number")) {
			long nmb = strtol(v, 0, 10);
			if (nmb < 1 || nmb > 63) return -1;
			*number = (uint8_t)nmb; have |= 4;
		}
	}
	return have == 7 ? 0 : -1;
}
