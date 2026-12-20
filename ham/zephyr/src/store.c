/* NIC-Tiros — what Ham keeps (store.h): Zephyr's settings on ZMS in the storage partition; the
 * buffer in its own partition of the RRAM, written in blocks of 512 B gathered in RAM, so that each
 * 16 B unit is written once a round — the RRAM bears 10 000 writes a unit (the nRF54LM20A's
 * datasheet v1.0, 11.17.1). */
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/storage/flash_map.h>
#include "app.h"
#include "store.h"

LOG_MODULE_REGISTER(store, LOG_LEVEL_INF);

static struct ham_keep *keep;
static uint32_t kept_to;
static int have_set, have_key;

static int on_set(const char *name, size_t len, settings_read_cb read, void *arg)
{
	struct { const char *n; void *p; size_t s; } f[] = {
		{ "set", &keep->set, sizeof(keep->set) }, { "key", keep->key, sizeof(keep->key) },
		{ "me", &keep->me, sizeof(keep->me) }, { "count", &keep->count, sizeof(keep->count) },
		{ "ssid", keep->ssid, sizeof(keep->ssid) - 1 }, { "pass", keep->pass, sizeof(keep->pass) - 1 },
		{ "pw", keep->pw_sha, sizeof(keep->pw_sha) - 1 },
	};
	for (size_t i = 0; i < ARRAY_SIZE(f); i++) {
		if (!strcmp(name, f[i].n)) {
			if (len > f[i].s || read(arg, f[i].p, len) < 0) {
				return -EINVAL;
			}
			have_set |= i == 0;
			have_key |= i == 1;
			return 0;
		}
	}
	return -ENOENT;
}

SETTINGS_STATIC_HANDLER_DEFINE(ham, "ham", NULL, on_set, NULL, NULL);

static void save(const char *name, const void *p, size_t n)
{
	char key[16] = "ham/";
	strncat(key, name, sizeof(key) - 5);
	settings_save_one(key, p, n);
}

int store_init(struct ham_keep *k)
{
	memset(k, 0, sizeof(*k));
	k->me = 64;
	keep = k;
	if (settings_subsys_init() || settings_load_subtree("ham")) {
		LOG_ERR("no settings");
	}
	if (!have_set || !have_key) {
		/* the first start: a set drawn at random, its key with it (RADIO.md, *The key*) */
		random_bytes(&k->set, sizeof(k->set));
		k->set |= 1;
		random_bytes(k->key, sizeof(k->key));
		k->count = 0;
		save("set", &k->set, sizeof(k->set));
		save("key", k->key, sizeof(k->key));
		LOG_INF("a new set drawn: %u", k->set);
	}
	k->count += 64;                  /* past whatever was used after the last write */
	kept_to = k->count;
	save("count", &kept_to, sizeof(kept_to));
	return 0;
}

int store_save(const struct ham_keep *k)
{
	save("set", &k->set, sizeof(k->set));
	save("key", k->key, sizeof(k->key));
	save("me", &k->me, sizeof(k->me));
	save("ssid", k->ssid, strlen(k->ssid));
	save("pass", k->pass, strlen(k->pass));
	save("pw", k->pw_sha, strlen(k->pw_sha));
	return 0;
}

void store_count(struct ham_keep *k, uint32_t now)
{
	k->count = now;
	if (now + 1 < kept_to) {
		return;
	}
	kept_to = now + 64;
	save("count", &kept_to, sizeof(kept_to));
}

/* the buffer */
#define RING  (256u * 1024u)
#define BLOCK 512u
static K_MUTEX_DEFINE(buf_lock);
static const struct flash_area *fa;
static int on, wrapped;
static uint32_t head;                    /* where the next block goes */
static char stage[BLOCK];
static size_t staged;

void buffer_on(int yes)
{
	k_mutex_lock(&buf_lock, K_FOREVER);
	if (yes && !fa && flash_area_open(PARTITION_ID(buffer_partition), &fa)) {
		fa = NULL;
	}
	on = yes && fa;
	head = 0;                        /* a new round each time it is switched on */
	wrapped = 0;
	staged = 0;
	k_mutex_unlock(&buf_lock);
}

int buffer_is_on(void)
{
	return on;
}

void buffer_add(const char *line, size_t len)
{
	if (!on) {
		return;
	}
	k_mutex_lock(&buf_lock, K_FOREVER);
	while (len) {
		size_t n = MIN(len, BLOCK - staged);
		memcpy(stage + staged, line, n);
		staged += n;
		line += n;
		len -= n;
		if (staged == BLOCK) {
			flash_area_write(fa, head, stage, BLOCK);
			head += BLOCK;
			if (head == RING) {
				head = 0;
				wrapped = 1;
			}
			staged = 0;
		}
	}
	k_mutex_unlock(&buf_lock);
}

static int part(buffer_out out, void *ctx, uint32_t from, uint32_t to, int skip_partial)
{
	static char b[BLOCK];
	while (from < to) {
		size_t n = MIN(to - from, BLOCK), k = 0;
		if (flash_area_read(fa, from, b, n)) {
			return 1;
		}
		if (skip_partial) {          /* the oldest block may begin inside a line */
			while (k < n && b[k] != '\n') {
				k++;
			}
			k = k < n ? k + 1 : n;
			skip_partial = k == n;
		}
		if (n > k && out(ctx, b + k, n - k)) {
			return 1;
		}
		from += n;
	}
	return 0;
}

void buffer_read(buffer_out out, void *ctx)
{
	k_mutex_lock(&buf_lock, K_FOREVER);
	if (on && !(wrapped && part(out, ctx, head, RING, 1)) && !part(out, ctx, 0, head, 0) && staged) {
		out(ctx, stage, staged);
	}
	k_mutex_unlock(&buf_lock);
}
