/* NIC-Tiros — Ham's core, as ham.h and ham/README.md set it out. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "crc32.h"
#include "ham.h"

void ham_start(struct ham *h, uint16_t set, const uint8_t key[16], uint8_t me, ccm_fn ccm)
{
	memset(h, 0, sizeof(*h));
	h->set = set;
	memcpy(h->key, key, 16);
	h->me = me;
	h->beacon_hidden = 1;
	h->ccm = ccm;
}

float ham_height_m(int32_t p_64pa, int32_t p0_64pa)
{
	if (p_64pa <= 0 || p0_64pa <= 0) {
		return 0;
	}
	return 44330.77f * (1.0f - powf((float)p_64pa / (float)p0_64pa, 0.190263f));
}

/* A signed frame's tag checked against the count's round; a late Ham searches the rounds. */
static int open_signed(struct ham *h, struct ham_unit *u, uint8_t *in, size_t len, int hidden)
{
	uint8_t copy[256];
	uint32_t whole;

	if (len > sizeof(copy)) {
		return -1;
	}
	if (u->have_signed) {
		/* the next round above the last signed count; else above the live view's, which moves
		 * the count between signed frames — the tag decides, so a forged live frame wins nothing */
		uint32_t base[2] = { u->count_signed, u->count_live };
		int b, nb = u->have_live && u->count_live > u->count_signed ? 2 : 1;
		for (b = 0; b < nb; b++) {
			memcpy(copy, in, len);
			if (!seal_count(base[b], 1, in[5], &whole) &&
			    !seal_open(h->ccm, h->key, copy, len, whole, hidden)) {
				memcpy(in, copy, len);
				break;
			}
		}
		if (b == nb) {
			/* more than a round lost in between (a unit out of reach a while): a few rounds on */
			uint32_t top = nb == 2 ? u->count_live : u->count_signed, k;
			seal_count(top, 1, in[5], &whole);
			for (k = 0; k < 16; k++, whole += 0x100u) {
				memcpy(copy, in, len);
				if (!seal_open(h->ccm, h->key, copy, len, whole, hidden)) {
					memcpy(in, copy, len);
					break;
				}
			}
			if (k == 16) {
				return -1;
			}
		}
	} else {
		uint32_t k;
		for (k = 0; k < HAM_ROUNDS_MAX; k++) {
			whole = in[5] + (k << 8);
			memcpy(copy, in, len);
			if (!seal_open(h->ccm, h->key, copy, len, whole, hidden)) {
				memcpy(in, copy, len);
				break;
			}
		}
		if (k == HAM_ROUNDS_MAX) {
			return -1;
		}
	}
	u->count_signed = whole;
	u->have_signed = 1;
	return 0;
}

static void live_taken(struct ham_unit *u, const struct live *l, uint32_t t_ms)
{
	if (l->phase <= PHASE_READY || !u->p0_64pa) {
		u->p0_64pa = l->pressure_64pa;   /* on the pad, the start's pressure follows the weather */
	}
	float alt = ham_height_m(l->pressure_64pa, u->p0_64pa);
	if (u->have_live_frame && t_ms > u->alt_ms) {
		float vs = (alt - u->alt_m) * 1000.0f / (float)(t_ms - u->alt_ms);
		u->vs_ms = u->vs_ms * 0.5f + vs * 0.5f;     /* a short smoothing: the frames come 5–50 a second */
	}
	if (l->phase <= PHASE_READY) {
		u->alt_max_m = 0;
		u->vs_ms = 0;
	}
	u->alt_m = alt;
	u->alt_ms = t_ms;
	if (alt > u->alt_max_m) {
		u->alt_max_m = alt;
	}
	u->live = *l;
	u->have_live_frame = 1;
	u->phase = l->phase;
	u->events = l->events;            /* the unit holds them once set, and begins them anew at an arming */
	u->cell_mv = l->cell_mv;
	if (l->has_gnss) {
		u->fix = l->fix;
		u->have_fix = 1;
		u->fix_ms = t_ms;
	}
}

enum ham_rx ham_rx(struct ham *h, int ch, uint8_t *in, size_t len, int16_t rssi_dbm, int8_t snr_db, uint32_t t_ms)
{
	struct head hd;
	struct ham_unit *u;

	if (frame_head_get(in, len, &hd)) {
		return HAM_RX_SHORT;
	}
	if (hd.set != h->set) {
		return HAM_RX_OTHER_SET;
	}
	if (hd.sender < 1 || hd.sender >= HAM_UNITS) {
		return HAM_RX_NOT_A_UNIT;       /* another Ham's command: heard, not taken */
	}
	u = &h->unit[hd.sender];
	if (hd.type == FRAME_LIVE) {
		struct live l;
		uint32_t whole;
		if (frame_live_get(in, len, &l)) {
			return HAM_RX_BAD_FRAME;
		}
		uint32_t top = u->count_live > u->count_signed ? u->count_live : u->count_signed;
		int have = u->have_live || u->have_signed;
		seal_count(top, have, hd.count, &whole);
		if (have && whole - top > 1) {
			u->lost += whole - top - 1;     /* every frame the unit sent counts, signed or not */
		}
		u->count_live = whole;
		u->have_live = 1;
		live_taken(u, &l, t_ms);
		u->ask = l.ask;
	} else {
		int hidden = hd.type == FRAME_BEACON && h->beacon_hidden;
		if (hd.type == FRAME_COMMAND) {
			return HAM_RX_NOT_A_UNIT;
		}
		uint32_t top = u->count_live > u->count_signed ? u->count_live : u->count_signed;
		int have = u->have_live || u->have_signed;
		if (open_signed(h, u, in, len, hidden)) {
			return HAM_RX_BAD_TAG;
		}
		if (have && u->count_signed > top + 1) {
			u->lost += u->count_signed - top - 1;
		}
		if (hd.type == FRAME_BEACON) {
			if (frame_beacon_get(in, len, &u->beacon)) {
				return HAM_RX_BAD_FRAME;
			}
			u->have_beacon = 1;
			u->beacon_ms = t_ms;
			u->phase = u->beacon.phase;
			u->cell_mv = u->beacon.cell_mv;
			if (u->beacon.fix.kind) {
				u->fix = u->beacon.fix;
				u->have_fix = 1;
				u->fix_ms = t_ms;
			}
		} else if (hd.type == FRAME_TABLE || hd.type == FRAME_LOG) {
			struct ham_pieces *ps = hd.type == FRAME_TABLE ? &h->table : &h->log;
			uint32_t crc;
			uint8_t piece, pieces;
			const uint8_t *pl;
			size_t plen;
			if (hd.target != h->me || frame_piece_get(in, len, &crc, &piece, &pieces, &pl, &plen)) {
				return HAM_RX_OTHER;
			}
			if (ps->from != hd.sender) {
				pieces_reset(&ps->p);
				ps->from = hd.sender;
			}
			ps->state = pieces_add(&ps->p, crc, piece, pieces, (const char *)pl, plen);
		} else if (hd.type == FRAME_SMP) {
			uint8_t frag;
			const uint8_t *pl;
			size_t plen;
			if (hd.target != h->me || hd.sender != h->smp.to || h->smp.whole ||
			    frame_smp_get(in, len, &frag, &pl, &plen)) {
				return HAM_RX_OTHER;
			}
			h->smp.whole = smpfrag_add(&h->smp.in, frag, pl, plen) == 1;
		} else if (hd.type == FRAME_ANSWER) {
			if (hd.target != h->me || frame_answer_get(in, len, &u->answer)) {
				return HAM_RX_OTHER;
			}
			u->have_answer = 1;
			u->answer_ms = t_ms;
			/* an ARM or a DISARM done is the unit's phase from that answer: a landed unit's beacons
			 * are over, it listens on the link's channel again, and Ham turns back to it there. An
			 * arming begins a session: its bits and its highest anew, as the unit begins them */
			if (u->answer.result == RESULT_DONE && u->answer.command == CMD_ARM) {
				u->phase = PHASE_READY;
				u->events = 1u << 0;
				u->alt_max_m = 0;
				u->vs_ms = 0;
			} else if (u->answer.result == RESULT_DONE && u->answer.command == CMD_DISARM) {
				u->phase = PHASE_ON;
				u->events = 0;
			}
		}
	}
	h->last_sender = hd.sender;
	if (hd.type != FRAME_LIVE) {
		u->ask = 0;
	}
	u->ch = ch == CH_A ? CH_A : CH_B;
	u->known = 1;
	u->frames++;
	u->heard_ms = t_ms;
	u->rssi_dbm = rssi_dbm;
	u->snr_db = snr_db;
	switch (hd.type) {
	case FRAME_BEACON: return HAM_RX_BEACON;
	case FRAME_LIVE: return HAM_RX_LIVE;
	case FRAME_ANSWER: return HAM_RX_ANSWER;
	case FRAME_TABLE: case FRAME_LOG: return HAM_RX_PIECE;
	case FRAME_SMP: return h->smp.whole ? HAM_RX_SMP : HAM_RX_OTHER;
	default: return HAM_RX_OTHER;
	}
}

int ham_held(const struct ham *h, uint8_t target, uint32_t t_ms)
{
	const struct ham_unit *u;
	if (target < 1 || target >= HAM_UNITS || !h->unit[target].known) {
		return 0;                       /* unknown, or all of the set: at once, for those on the pad */
	}
	(void)t_ms;
	u = &h->unit[target];
	return listen_held((enum phase)u->phase);   /* flying or landed: it listens after its frames alone */
}

size_t ham_link(struct ham *h, uint8_t *out, uint8_t unit)
{
	struct ham_unit *u;
	if (unit < 1 || unit >= HAM_UNITS || !h->unit[unit].ask || h->me != ADDR_HAM_MASTER) {
		return 0;
	}
	u = &h->unit[unit];
	u->ask = 0;
	return ham_command(h, out, unit, CMD_LINK, 1, u->ch == CH_B && u->snr_db >= LINK_SNR_MIN_DB ? CH_B : CH_A);
}

void ham_forget(struct ham *h, uint8_t id)
{
	struct ham_unit *u, was;

	if (id < 1 || id >= HAM_UNITS) {
		return;
	}
	u = &h->unit[id];
	was = *u;
	memset(u, 0, sizeof(*u));
	u->count_signed = was.count_signed;     /* the count stays: a frame heard before is not taken again */
	u->count_live = was.count_live;
	u->have_signed = was.have_signed;
	u->have_live = was.have_live;
}

int ham_table_check(const char *text, size_t len, int *bad_line)
{
	static struct settings s;
	settings_defaults(&s);
	return (int)settings_take(&s, text, len, bad_line);
}

size_t ham_table_frames(struct ham *h, uint8_t target, const char *text, size_t len,
			uint8_t frames[PIECES_MAX][HAM_FRAME_MAX], size_t lens[PIECES_MAX], uint32_t *crc)
{
	size_t count = 0, at = 0;
	int bad;

	if (h->me != ADDR_HAM_MASTER || ham_table_check(text, len, &bad) ||
	    (target >= 1 && target < HAM_UNITS && h->unit[target].known && h->unit[target].phase >= PHASE_CLIMB)) {
		return 0;
	}
	*crc = crc32_update(0, (const uint8_t *)text, len);
	/* pieces cut at line ends, each up to 200 B */
	while (at < len) {
		size_t n = len - at;
		if (n > PIECE_TEXT) {
			n = PIECE_TEXT;
			while (n && text[at + n - 1] != '\n') {
				n--;
			}
			if (!n) {
				return 0;               /* a line longer than a piece */
			}
		}
		if (count == PIECES_MAX) {
			return 0;
		}
		at += n;
		count++;
	}
	at = 0;
	for (size_t i = 0; i < count; i++) {
		size_t n = len - at;
		if (n > PIECE_TEXT) {
			n = PIECE_TEXT;
			while (text[at + n - 1] != '\n') {
				n--;
			}
		}
		struct head hd = { FRAME_TABLE, h->set, h->me, target, 0 };
		h->count++;
		hd.count = (uint8_t)h->count;
		lens[i] = frame_piece_put(frames[i], &hd, *crc, (uint8_t)i, (uint8_t)count, (const uint8_t *)text + at, n);
		if (!lens[i] || seal_frame(h->ccm, h->key, frames[i], lens[i], h->count, 0)) {
			return 0;
		}
		at += n;
	}
	return count;
}

size_t ham_smp_frames(struct ham *h, uint8_t target, const uint8_t *frame, size_t len,
		      uint8_t frames[HAM_SMP_FRAMES][HAM_SMP_FRAME_MAX], size_t lens[HAM_SMP_FRAMES])
{
	size_t count = smpfrag_count(len);

	if (h->me != ADDR_HAM_MASTER || target < 1 || target >= HAM_UNITS || !count ||
	    (h->unit[target].known && h->unit[target].phase >= PHASE_CLIMB)) {
		return 0;
	}
	h->smp.to = target;
	h->smp.whole = 0;
	smpfrag_reset(&h->smp.in);
	for (size_t i = 0; i < count; i++) {
		size_t n = len - i * SMP_PIECE_MAX < SMP_PIECE_MAX ? len - i * SMP_PIECE_MAX : SMP_PIECE_MAX;
		struct head hd = { FRAME_SMP, h->set, h->me, target, 0 };
		h->count++;
		hd.count = (uint8_t)h->count;
		lens[i] = frame_smp_put(frames[i], &hd, smpfrag_byte(i, count), frame + i * SMP_PIECE_MAX, n);
		if (!lens[i] || seal_frame(h->ccm, h->key, frames[i], lens[i], h->count, 0)) {
			return 0;
		}
	}
	return count;
}

size_t ham_smp_answer(const struct ham *h, uint8_t *out, size_t cap)
{
	if (!h->smp.whole || h->smp.in.len > cap) {
		return 0;
	}
	memcpy(out, h->smp.in.buf, h->smp.in.len);
	return h->smp.in.len;
}

size_t ham_table_text(const struct ham *h, uint8_t unit, char *out, size_t cap)
{
	size_t n;
	if (h->table.from != unit || h->table.state != PIECES_WHOLE || !cap) {
		return 0;
	}
	n = pieces_join(&h->table.p, out, cap - 1);
	out[n] = 0;
	return n;
}

size_t ham_command(struct ham *h, uint8_t *out, uint8_t target, uint8_t command, int has_arg, uint8_t arg)
{
	struct head hd = { FRAME_COMMAND, h->set, h->me, target, 0 };
	size_t n;

	if (h->me != ADDR_HAM_MASTER) {
		return 0;               /* Hams 2–4 hear only */
	}
	h->count++;
	hd.count = (uint8_t)h->count;
	n = frame_command_put(out, &hd, command, has_arg, arg);
	return seal_frame(h->ccm, h->key, out, n, h->count, 0) ? 0 : n;
}

#define PUT(...) do { int k_ = snprintf(out + n, cap - n, __VA_ARGS__); \
	if (k_ < 0 || (size_t)k_ >= cap - n) { return 0; } \
	n += (size_t)k_; } while (0)

static size_t fix_json(char *out, size_t cap, const struct fix *f)
{
	size_t n = 0;
	PUT("{\"lat\":%.7f,\"lon\":%.7f,\"h\":%d,\"kind\":%u,\"sats\":%u}", f->lat_e7 / 1e7, f->lon_e7 / 1e7,
	    f->height_m, f->kind, f->satellites);
	return n;
}

unsigned ham_bootlog_records(const struct ham *h, uint8_t unit, uint8_t *out, unsigned max)
{
	static uint8_t raw[PIECES_MAX * PIECE_TEXT];
	unsigned n;

	if (h->log.from != unit || h->log.state != PIECES_WHOLE) {
		return 0;
	}
	n = (unsigned)(pieces_join(&h->log.p, (char *)raw, sizeof(raw)) / BOOTLOG_BYTES);
	if (n > max) {
		n = max;
	}
	memcpy(out, raw, (size_t)n * BOOTLOG_BYTES);
	return n;
}

size_t ham_json(const struct ham *h, char *out, size_t cap, uint32_t t_ms)
{
	size_t n = 0, k;
	int first = 1;

	PUT("{\"set\":%u,\"me\":%u,\"t\":%lu,\"listen\":\"%s\",\"table\":{\"from\":%u,\"have\":%u,\"of\":%u,\"whole\":%s},"
	    "\"log\":{\"from\":%u,\"whole\":%s},\"units\":[", h->set, h->me, (unsigned long)t_ms,
	    "A SF12/125 + B SF7/250", h->table.from,
	    (unsigned)__builtin_popcount(h->table.p.have), h->table.p.count, h->table.state == PIECES_WHOLE ? "true" : "false",
	    h->log.from, h->log.state == PIECES_WHOLE ? "true" : "false");
	for (int i = 1; i < HAM_UNITS; i++) {
		const struct ham_unit *u = &h->unit[i];
		if (!u->known) {
			continue;
		}
		PUT("%s{\"id\":%d,\"phase\":%u,\"events\":%u,\"cell\":%u,\"ch\":\"%c\",\"rssi\":%d,\"snr\":%d,\"ago\":%lu,"
		    "\"frames\":%lu,\"lost\":%lu", first ? "" : ",", i, u->phase, u->events, u->cell_mv, u->ch == CH_A ? 'A' : 'B', u->rssi_dbm,
		    u->snr_db, (unsigned long)(t_ms - u->heard_ms), (unsigned long)u->frames, (unsigned long)u->lost);
		first = 0;
		if (u->have_live_frame) {
			PUT(",\"alt\":%.1f,\"vs\":%.1f,\"max\":%.1f,\"acc\":%.2f,\"roll\":%d", (double)u->alt_m, (double)u->vs_ms,
			    (double)u->alt_max_m, u->live.accel_cg / 100.0, u->live.roll_dps);
		}
		if (u->have_beacon) {
			PUT(",\"acc_m\":%u,\"age_min\":%u,\"hears_ham\":%d", u->beacon.accuracy_m, u->beacon.age_min,
			    u->beacon.rssi_dbm);
		}
		if (u->have_fix) {
			PUT(",\"fix_ago\":%lu,\"fix\":", (unsigned long)(t_ms - u->fix_ms));
			if (!(k = fix_json(out + n, cap - n, &u->fix))) {
				return 0;
			}
			n += k;
		}
		if (u->have_answer) {
			PUT(",\"answer\":{\"cmd\":%u,\"result\":%u,\"rssi\":%d,\"crc\":\"%08lX\",\"ago\":%lu}",
			    u->answer.command, u->answer.result, u->answer.rssi_dbm, (unsigned long)u->answer.table_crc,
			    (unsigned long)(t_ms - u->answer_ms));
		}
		PUT("}");
	}
	PUT("]}");
	return n;
}

size_t ham_log_line(char *out, size_t cap, const uint8_t *in, size_t len, int16_t rssi_dbm, int8_t snr_db,
		    uint32_t t_ms)
{
	size_t n = 0;

	PUT("%lu,%d,%d,", (unsigned long)t_ms, rssi_dbm, snr_db);
	for (size_t i = 0; i < len; i++) {
		PUT("%02x", in[i]);
	}
	PUT("\n");
	return n;
}
