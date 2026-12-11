/* NIC-Tiros — what a unit keeps through a restart, in Zephyr's settings on NVS: the set, its key
 * and the unit's number (from TIROS.SET), its count (kept 64 ahead), the session's number, the
 * settings' table as its text under its CRC and PARAMS.TXT's CRC as last written (SETTINGS.md,
 * *Kept in the unit*), the fuel gauge's state, and the boot log's ring of 64 records, each an entry of its own, a
 * start's slot its number mod 64 — NVS takes at most a sector's 4096 B less four entries' heads,
 * 4032 B, in one (BOOTLOG.md). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/settings/settings.h>
#include "bootlog.h"
#include "glue.h"

static struct keep *loading;
static uint32_t kept_to;
static uint8_t ring[BOOTLOG_KEPT][BOOTLOG_BYTES];
static uint8_t table[1100];
static ssize_t table_n;
static uint32_t params_crc;
static uint8_t gauge[1024];
static ssize_t gauge_n;

static int on_set(const char *key, size_t len, settings_read_cb read, void *arg)
{
	if (!strcmp(key, "set")) return read(arg, &loading->set, sizeof(loading->set)) < 0;
	if (!strcmp(key, "key")) return read(arg, loading->key, 16) < 0;
	if (!strcmp(key, "number")) return read(arg, &loading->number, 1) < 0;
	if (!strcmp(key, "count")) return read(arg, &loading->count, 4) < 0;
	if (!strcmp(key, "session")) return read(arg, &loading->session, 4) < 0;
	if (!strncmp(key, "boot/", 5)) {
		unsigned slot = (unsigned)atoi(key + 5);
		return slot < BOOTLOG_KEPT && read(arg, ring[slot], BOOTLOG_BYTES) < 0;
	}
	if (!strcmp(key, "table")) return (table_n = read(arg, table, sizeof(table))) < 0;
	if (!strcmp(key, "params")) return read(arg, &params_crc, 4) < 0;
	if (!strcmp(key, "gauge")) return (gauge_n = read(arg, gauge, sizeof(gauge))) < 0;
	(void)len;
	return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(tiros, "tiros", NULL, on_set, NULL, NULL);

int store_load(struct keep *k)
{
	memset(k, 0, sizeof(*k));
	loading = k;
	int e = settings_subsys_init();

	if (e || (e = settings_load())) {
		return e;
	}
	k->count += 64;                  /* past whatever was used after the last write */
	kept_to = k->count;
	settings_save_one("tiros/count", &kept_to, 4);
	k->session++;
	settings_save_one("tiros/session", &k->session, 4);
	return 0;
}

int store_set(const struct keep *k)
{
	return settings_save_one("tiros/set", &k->set, 2) | settings_save_one("tiros/key", k->key, 16) |
	       settings_save_one("tiros/number", &k->number, 1);
}

void store_count(struct keep *k, uint32_t count)
{
	k->count = count;
	if (count + 1 >= kept_to) {
		kept_to = count + 64;
		settings_save_one("tiros/count", &kept_to, 4);
	}
}

void store_boot(const uint8_t rec[BOOTLOG_BYTES])
{
	struct bootlog b;
	unsigned slot;
	char key[24];

	if (bootlog_unpack(rec, &b)) {
		return;
	}
	slot = bootlog_slot(b.number);
	memcpy(ring[slot], rec, BOOTLOG_BYTES);
	snprintf(key, sizeof(key), "tiros/boot/%u", slot);
	settings_save_one(key, rec, BOOTLOG_BYTES);
}

/* the newest first: from the highest number down; a slot never written or damaged is left out */
unsigned store_boot_read(uint8_t *out, unsigned n)
{
	struct bootlog b;
	uint32_t top = 0;
	unsigned have = 0, k = 0;

	for (unsigned i = 0; i < BOOTLOG_KEPT; i++) {
		if (!bootlog_unpack(ring[i], &b) && (!have || b.number > top)) {
			top = b.number;
			have = 1;
		}
	}
	for (uint32_t i = 0; have && i < BOOTLOG_KEPT && i <= top && k < n; i++) {
		const uint8_t *r = ring[bootlog_slot(top - i)];

		if (!bootlog_unpack(r, &b) && b.number == top - i) {
			memcpy(out + k++ * BOOTLOG_BYTES, r, BOOTLOG_BYTES);
		}
	}
	return k;
}

int store_table_get(struct settings *s)
{
	return table_n > 0 ? settings_unpack(s, table, (size_t)table_n) : -1;
}

int store_table(const struct settings *s)
{
	size_t n = settings_pack(s, table, sizeof(table));

	table_n = (ssize_t)n;
	return n ? settings_save_one("tiros/table", table, n) : -1;
}

uint32_t store_params_crc(void) { return params_crc; }

void store_params(uint32_t crc)
{
	params_crc = crc;
	settings_save_one("tiros/params", &crc, 4);
}

/* the fuel gauge's state, kept on the way off and once an hour */
size_t store_gauge_get(const uint8_t **state)
{
	*state = gauge;
	return gauge_n > 0 ? (size_t)gauge_n : 0;
}

void store_gauge(const uint8_t *state, size_t n)
{
	if (n && n <= sizeof(gauge)) {
		settings_save_one("tiros/gauge", state, n);
	}
}

/* The factory settings (hamilton/README.md): the set, its key and the unit's number forgotten, the table
 * back to its first values, the gauge's state forgotten. The records stay, and with them what
 * names them and what must not run backwards: the session's number, the boot log, and the count
 * — the same key given again must not meet a count already used. */
void store_factory(struct keep *k)
{
	static const char *const gone[] = { "tiros/set", "tiros/key", "tiros/number", "tiros/table",
					    "tiros/params", "tiros/gauge" };

	for (size_t i = 0; i < ARRAY_SIZE(gone); i++) {
		settings_delete(gone[i]);
	}
	k->set = 0;
	k->number = 0;
	memset(k->key, 0, sizeof(k->key));
	table_n = 0;
	params_crc = 0;
	gauge_n = 0;
}
