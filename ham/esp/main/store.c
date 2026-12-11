/* NIC-Tiros — what Ham keeps, as store.h sets it out. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "esp_log.h"
#include "esp_random.h"
#include "esp_vfs_fat.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "store.h"

static const char *TAG = "store";
static FILE *logf;
static uint32_t kept_to;

int store_init(struct ham_keep *k)
{
	nvs_handle_t h;
	size_t n;
	esp_err_t e = nvs_flash_init();

	if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		nvs_flash_erase();
		nvs_flash_init();
	}
	memset(k, 0, sizeof(*k));
	k->me = 64;
	if (nvs_open("ham", NVS_READWRITE, &h)) {
		return -1;
	}
	n = sizeof(k->key);
	if (nvs_get_u16(h, "set", &k->set) || nvs_get_blob(h, "key", k->key, &n)) {
		/* the first start: a set drawn at random, its key with it (RADIO.md, *The key*) */
		k->set = (uint16_t)(esp_random() | 1);
		esp_fill_random(k->key, sizeof(k->key));
		nvs_set_u16(h, "set", k->set);
		nvs_set_blob(h, "key", k->key, sizeof(k->key));
		nvs_set_u32(h, "count", 0);
		ESP_LOGI(TAG, "a new set drawn: %u", k->set);
	}
	nvs_get_u8(h, "me", &k->me);
	nvs_get_u32(h, "count", &k->count);
	n = sizeof(k->ssid); nvs_get_str(h, "ssid", k->ssid, &n);
	n = sizeof(k->pass); nvs_get_str(h, "pass", k->pass, &n);
	n = sizeof(k->pw_sha); nvs_get_str(h, "pw", k->pw_sha, &n);
	k->count += 64;                  /* past whatever was used after the last write */
	kept_to = k->count;
	nvs_set_u32(h, "count", kept_to);
	nvs_commit(h);
	nvs_close(h);

	esp_vfs_fat_mount_config_t m = { .format_if_mount_failed = true, .max_files = 3, .allocation_unit_size = 4096 };
	static wl_handle_t wl;
	if (esp_vfs_fat_spiflash_mount_rw_wl("/log", "log", &m, &wl) == ESP_OK) {
		logf = fopen(STORE_LOG_PATH, "a");
	}
	if (!logf) {
		ESP_LOGW(TAG, "no log");
	}
	return 0;
}

int store_save(const struct ham_keep *k)
{
	nvs_handle_t h;
	if (nvs_open("ham", NVS_READWRITE, &h)) {
		return -1;
	}
	nvs_set_u16(h, "set", k->set);
	nvs_set_blob(h, "key", k->key, sizeof(k->key));
	nvs_set_u8(h, "me", k->me);
	nvs_set_str(h, "ssid", k->ssid);
	nvs_set_str(h, "pass", k->pass);
	nvs_set_str(h, "pw", k->pw_sha);
	esp_err_t e = nvs_commit(h);
	nvs_close(h);
	return e ? -1 : 0;
}

void store_count(struct ham_keep *k, uint32_t now)
{
	nvs_handle_t h;
	k->count = now;
	if (now + 1 < kept_to || nvs_open("ham", NVS_READWRITE, &h)) {
		return;
	}
	kept_to = now + 64;
	nvs_set_u32(h, "count", kept_to);
	nvs_commit(h);
	nvs_close(h);
}

void store_log(const char *line, size_t len)
{
	static int unsynced;
	if (!logf) {
		return;
	}
	fwrite(line, 1, len, logf);
	if (++unsynced >= 20) {          /* a flush every 20 frames: a second of live view */
		fflush(logf);
		fsync(fileno(logf));
		unsynced = 0;
	}
}
