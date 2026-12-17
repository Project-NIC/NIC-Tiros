/* NIC-Tiros — the settings table (SETTINGS.md): definitions, defaults, ranges, the text form. */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crc32.h"
#include "le.h"
#include "settings.h"

static const char *const W_ARM[] = { "radio", "auto", NULL };
static const char *const W_HEIGHT[] = { "baro", "gnss", "either", NULL };
static const char *const W_ONOFF[] = { "on", "off", NULL };
static const char *const W_AB[] = { "A", "B", NULL };
static const char *const W_LIVEMODE[] = { "SF7/250", "SF7/125", "SF8/125", "SF9/125", NULL };
static const char *const W_GNSSBY[] = { "off", "frames", "ms", NULL };
static const char *const W_BEACONMODE[] = { "SF9/125", "SF10/125", "SF11/125", "SF12/125", NULL };
static const char *const W_HEATER[] = { "auto", "off", NULL };
static const char *const W_CELL[] = { "lfp", "lipo", NULL };

#define N(name, d, lo, hi, z) { name, KIND_NUMBER, d, lo, hi, z, 0, NULL }
#define W(name, d, w) { name, KIND_WORD, d, 0, 0, 0, 0, w }

/* In SETTINGS.md's order. */
const struct setting_def setting_defs[SETTINGS_COUNT] = {
	N("REC_READY", 0, 1, 4000, 1),
	N("REC_CLIMB", 1000, 1, 4000, 1),
	N("REC_DESC", 100, 1, 4000, 1),
	N("REC_LANDED", 0, 1, 100, 1),
	N("PRE_S", 3, 0, 10, 0),
	N("SLOW_HZ", 10, 1, 100, 0),
	N("GNSS_HZ", 10, 1, 20, 0),
	W("ARM_BY", 0, W_ARM),
	N("LAUNCH_G", 1.0f, 0.1f, 20, 1),
	N("LAUNCH_MS", 50, 10, 2000, 0),
	N("LAUNCH_UP_M", 5, 1, 100, 1),
	N("LAUNCH_UP_S", 10, 1, 120, 0),
	N("APOGEE_M", 3, 1, 100, 1),
	N("LAND_G", 3.0f, 1.1f, 100, 1),
	N("LAND_STILL_S", 10, 2, 600, 1),
	N("LAND_QUIET_S", 60, 10, 3600, 1),
	W("HEIGHT_BY", 0, W_HEIGHT),
	N("IDLE_OFF_MIN", 10, 1, 1440, 1),
	N("SESSION_MAX_S", 0, 60, 86400, 1),
	W("LIVE", 0, W_ONOFF),
	W("LIVE_CHANNEL", 1, W_AB),
	W("LINK_CHANNEL", 1, W_AB),
	W("BEACON_CHANNEL", 0, W_AB),
	N("LIVE_HZ", 20, 1, 30, 0),
	W("LIVE_MODE", 0, W_LIVEMODE),
	W("LIVE_GNSS_BY", 1, W_GNSSBY),
	N("LIVE_GNSS_N", 10, 1, 10000, 0), /* 1–255 frames or 100–10 000 ms, checked by its BY */
	N("LIVE_READY_HZ", 0, 0, 10, 0),
	N("BEACON_EVERY_S", 60, 5, 3600, 0),
	N("BEACON_FAST_MIN", 10, 0, 120, 0),
	W("BEACON_MODE", 3, W_BEACONMODE),
	N("BEACON_ACC_M", 10, 2, 100, 0),
	N("TX_DBM", 14, 0, 22, 0),        /* the SX1262's top; on the unit's 3.0 V rail a little under it */
	N("LISTEN_MS", 100, 0, 1000, 0),
	N("UNIT", 1, 1, 63, 0),
	{ "SET", KIND_NUMBER, 0, 1, 65535, 1, 1, NULL },
	{ "NAME", KIND_TEXT, 0, 0, 0, 0, 0, NULL },
	N("TABLE_RSSI", -40, -90, -20, 0),
	W("BEACON_SECRET", 0, W_ONOFF),
	W("GNSS_OFF", 0, W_ONOFF),
	N("GNSS_TRY_S", 60, 10, 600, 0),
	N("GNSS_EVERY_MIN", 60, 1, 1440, 1),
	W("HEATER", 0, W_HEATER),
	W("CELL", 0, W_CELL),
};

int settings_index(const char *name)
{
	for (int i = 0; i < SETTINGS_COUNT; i++) {
		if (strcmp(setting_defs[i].name, name) == 0) {
			return i;
		}
	}
	return -1;
}

void settings_defaults(struct settings *s)
{
	memset(s, 0, sizeof(*s));
	for (int i = 0; i < SETTINGS_COUNT; i++) {
		s->v[i] = setting_defs[i].def;
	}
}

float settings_get(const struct settings *s, const char *name)
{
	int i = settings_index(name);

	return i < 0 ? NAN : s->v[i];
}

static int word_index(const char *const *w, const char *word)
{
	for (int k = 0; w[k]; k++) {
		if (strcmp(w[k], word) == 0) {
			return k;
		}
	}
	return -1;
}

static int in_range(const struct setting_def *d, float x)
{
	if (d->zero_ok && x == 0.0f) {
		return 1;
	}
	return x >= d->min && x <= d->max;
}

/* lenient: a table kept by an older firmware — a line it cannot take passed over, not refused */
static enum table_result take(struct settings *s, const char *text, size_t len, int *bad_line, int lenient)
{
	struct settings t = *s;
	size_t i = 0;
	int line = 0;

	while (i < len) {
		char buf[64], name[32], value[32];
		size_t n = 0;

		line++;
		while (i < len && text[i] != '\n' && n < sizeof(buf) - 1) {
			buf[n++] = text[i++];
		}
		while (i < len && text[i] != '\n') {
			i++; /* a line too long is cut, then refused below */
		}
		i++;
		buf[n] = '\0';
		if (n && buf[n - 1] == '\r') {
			buf[--n] = '\0';
		}
		char *p = buf;
		while (isspace((unsigned char)*p)) {
			p++;
		}
		if (*p == '\0' || *p == '#') {
			continue;
		}
		enum table_result r = TABLE_TAKEN;
		int k = -1;
		const struct setting_def *d = NULL;
		if (sscanf(p, "%31s %31s", name, value) != 2) {
			r = TABLE_BAD_LINE;
		} else if ((k = settings_index(name)) < 0) {
			r = TABLE_UNKNOWN_NAME;
		} else if ((d = &setting_defs[k])->kind == KIND_NUMBER) {
			char *end;
			float x = strtof(value, &end);
			if (*end != '\0' || !in_range(d, x)) {
				r = TABLE_OUT_OF_RANGE;
			} else if (d->read_only && x != s->v[k]) {
				r = TABLE_READ_ONLY;
			} else {
				t.v[k] = x;
			}
		} else if (d->kind == KIND_WORD) {
			int w = word_index(d->words, value);
			if (w < 0) {
				r = TABLE_OUT_OF_RANGE;
			} else {
				t.v[k] = (float)w;
			}
		} else if (strlen(value) > TEXT_MAX) {
			r = TABLE_OUT_OF_RANGE;
		} else {
			strcpy(t.text[k], value);
		}
		if (r != TABLE_TAKEN && !lenient) {
			*bad_line = line;
			return r;
		}
	}
	/* LIVE_GNSS_N's range follows LIVE_GNSS_BY (SETTINGS.md): 1–255 frames, 100–10 000 ms. */
	int gb = settings_index("LIVE_GNSS_BY"), gn = settings_index("LIVE_GNSS_N");
	int by = (int)t.v[gb];
	float n = t.v[gn];
	if ((by == 1 && n > 255) || (by == 2 && n < 100)) {
		if (!lenient) {
			*bad_line = 0;
			return TABLE_OUT_OF_RANGE;
		}
		t.v[gb] = setting_defs[gb].def;
		t.v[gn] = setting_defs[gn].def;
	}
	*s = t;
	*bad_line = 0;
	return TABLE_TAKEN;
}

enum table_result settings_take(struct settings *s, const char *text, size_t len, int *bad_line)
{
	return take(s, text, len, bad_line, 0);
}

size_t settings_render(const struct settings *s, char *out, size_t cap)
{
	size_t n = 0;

	for (int i = 0; i < SETTINGS_COUNT; i++) {
		const struct setting_def *d = &setting_defs[i];
		int w;

		if (d->kind == KIND_NUMBER) {
			w = snprintf(out + n, cap - n, "%s %g\n", d->name, (double)s->v[i]);
		} else if (d->kind == KIND_WORD) {
			w = snprintf(out + n, cap - n, "%s %s\n", d->name, d->words[(int)s->v[i]]);
		} else {
			if (s->text[i][0] == '\0') {
				continue; /* no name given yet */
			}
			w = snprintf(out + n, cap - n, "%s %s\n", d->name, s->text[i]);
		}
		if (w < 0 || (size_t)w >= cap - n) {
			return 0;
		}
		n += (size_t)w;
	}
	return n;
}

uint32_t settings_crc(const struct settings *s)
{
	char buf[1024];
	size_t n = settings_render(s, buf, sizeof(buf));

	return crc32_update(0, buf, n);
}

size_t settings_pack(const struct settings *s, uint8_t *out, size_t cap)
{
	size_t n = cap > 4 ? settings_render(s, (char *)out + 4, cap - 4) : 0;

	if (!n) {
		return 0;
	}
	put_u32(out, crc32_update(0, out + 4, n));
	return n + 4;
}

int settings_unpack(struct settings *s, const uint8_t *in, size_t len)
{
	int bad;

	if (len < 4 || get_u32(in) != crc32_update(0, in + 4, len - 4)) {
		return -1;
	}
	take(s, (const char *)in + 4, len - 4, &bad, 1);
	return 0;
}

static const char *why_not(enum table_result r)
{
	return r == TABLE_UNKNOWN_NAME ? "a name not known" : r == TABLE_OUT_OF_RANGE ? "out of range" :
	       r == TABLE_READ_ONLY ? "given on the cable only (TIROS.SET)" : "not a line NAME value";
}

int settings_file(struct settings *s, const char *file, size_t len, uint32_t own_crc, char *out, size_t cap,
		  size_t *out_len)
{
	int bad = 0, result = 0, w = 0;
	size_t n;

	if (file && crc32_update(0, file, len) != own_crc) {
		struct settings next = *s;
		int too_long = len > SETTINGS_FILE_MAX;
		enum table_result r = too_long ? TABLE_BAD_LINE : settings_take(&next, file, len, &bad);
		if (r == TABLE_TAKEN) {
			result = settings_crc(&next) != settings_crc(s);
			*s = next;
		} else {
			result = -(int)r;
			w = too_long ? snprintf(out, cap, "# not taken: longer than %d bytes; the table held is below\n",
					       SETTINGS_FILE_MAX)
			    : bad ? snprintf(out, cap, "# not taken: line %d, %s; the table held is below\n", bad, why_not(r))
				: snprintf(out, cap, "# not taken: %s; the table held is below\n", why_not(r));
			if (w < 0 || (size_t)w >= cap) {
				w = 0;
			}
		}
	}
	n = settings_render(s, out + w, cap - (size_t)w);
	*out_len = n ? (size_t)w + n : 0;
	return result;
}
