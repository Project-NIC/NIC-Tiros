/* NIC-Tiros — Ham: the radio heard and every frame written down, the core under its lock, the
 * commands sent, the page served on the user's network, the Wi-Fi given over Bluetooth. */
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mbedtls/ccm.h"
#include "mbedtls/sha256.h"
#include "app.h"
#include "net.h"
#include "radio.h"

static const char *TAG = "ham";
struct ham g_ham;
struct ham_keep g_keep;
SemaphoreHandle_t g_lock;
static QueueHandle_t reqs;

enum { REQ_CMD, REQ_TABLE };
struct req { uint8_t kind, target, command, has_arg, arg; };
static char table_out[PIECES_MAX * PIECE_TEXT];
static size_t table_len;

/* The two modes Ham listens and speaks in (RADIO.md, SETTINGS.md's defaults): channel B in the
 * live view's mode, 5 mW e.r.p. (7 dBm into the kit's 2 dBi antenna); channel A in the beacon's
 * mode, up to the SX1262's 22 dBm — under the band's 500 mW. */
static const struct radio_mode MODE_LIVE = { 869850000u, 7, 250, 7 };
static const struct radio_mode MODE_BEACON = { 869525000u, 12, 125, 22 };

uint32_t app_ms(void)
{
	return (uint32_t)(esp_timer_get_time() / 1000);
}

void sha256_hex(const char *s, size_t n, char out[65])
{
	uint8_t d[32];
	mbedtls_sha256((const unsigned char *)s, n, d, 0);
	for (int i = 0; i < 32; i++) {
		sprintf(out + 2 * i, "%02x", d[i]);
	}
}

/* seal.h's ccm_fn on mbedTLS */
static int ccm_mbedtls(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
		       const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt)
{
	mbedtls_ccm_context c;
	uint8_t dummy = 0;
	int r;
	mbedtls_ccm_init(&c);
	r = mbedtls_ccm_setkey(&c, MBEDTLS_CIPHER_ID_AES, key, 128);
	if (!r) {
		r = encrypt ? mbedtls_ccm_encrypt_and_tag(&c, len, nonce, NONCE_LEN, aad, aad_len, len ? in : &dummy,
							  len ? out : &dummy, tag, 4)
			    : mbedtls_ccm_auth_decrypt(&c, len, nonce, NONCE_LEN, aad, aad_len, len ? in : &dummy,
						       len ? out : &dummy, tag, 4);
	}
	mbedtls_ccm_free(&c);
	return r ? -1 : 0;
}

int app_command(uint8_t target, uint8_t command, int has_arg, uint8_t arg)
{
	struct req r = { REQ_CMD, target, command, (uint8_t)has_arg, arg };
	if (g_keep.me != ADDR_HAM_MASTER) {
		return -1;
	}
	return xQueueSend(reqs, &r, 0) == pdTRUE ? 0 : -1;
}

int app_table(uint8_t target, const char *text, size_t len)
{
	struct req r = { REQ_TABLE, target, 0, 0, 0 };
	if (g_keep.me != ADDR_HAM_MASTER || len >= sizeof(table_out) || uxQueueMessagesWaiting(reqs) >= 7) {
		return -1;
	}
	xSemaphoreTake(g_lock, portMAX_DELAY);
	memcpy(table_out, text, len);
	table_len = len;
	xSemaphoreGive(g_lock);
	return xQueueSend(reqs, &r, 0) == pdTRUE ? 0 : -1;
}

void app_forget(uint8_t unit)
{
	xSemaphoreTake(g_lock, portMAX_DELAY);
	ham_forget(&g_ham, unit);
	xSemaphoreGive(g_lock);
}

void app_wifi(const char *ssid, const char *pass)
{
	strncpy(g_keep.ssid, ssid, sizeof(g_keep.ssid) - 1);
	strncpy(g_keep.pass, pass, sizeof(g_keep.pass) - 1);
	store_save(&g_keep);
	net_join(g_keep.ssid, g_keep.pass);
}

void app_password(const char *sha_hex)
{
	strncpy(g_keep.pw_sha, sha_hex, sizeof(g_keep.pw_sha) - 1);
	store_save(&g_keep);
}

static const struct radio_mode *mode_now;

static void use(const struct radio_mode *m)
{
	if (mode_now != m) {
		radio_set(m);
		mode_now = m;
	}
}

/* A command signed now — never ahead of its turn, so the counts go out in order — and sent. */
static void send_command(const struct req *q)
{
	static uint8_t out[16];
	xSemaphoreTake(g_lock, portMAX_DELAY);
	size_t len = ham_command(&g_ham, out, q->target, q->command, q->has_arg, q->arg);
	uint32_t count = g_ham.count;
	xSemaphoreGive(g_lock);
	store_count(&g_keep, count);
	if (len && radio_send(out, len)) {
		ESP_LOGW(TAG, "command %u not sent", q->command);
	}
}

static void radio_task(void *arg)
{
	static uint8_t buf[256], frames[PIECES_MAX][HAM_FRAME_MAX];
	static size_t lens[PIECES_MAX];
	static char line[600];
	static struct req pending[HAM_UNITS];   /* for a unit flying or landed: sent after its next frame */
	static uint8_t has_pending[HAM_UNITS];
	struct req q;
	int16_t rssi;
	int8_t snr;
	(void)arg;

	for (;;) {
		xSemaphoreTake(g_lock, portMAX_DELAY);
		enum ham_listen l = ham_listen(&g_ham, app_ms());
		xSemaphoreGive(g_lock);
		use(l == HAM_LISTEN_BEACON ? &MODE_BEACON : &MODE_LIVE);

		int n = radio_receive(buf, sizeof(buf), &rssi, &snr, 20);
		if (n > 0) {
			uint32_t t = app_ms();
			size_t k = ham_log_line(line, sizeof(line), buf, (size_t)n, rssi, snr, t);   /* as it came */
			store_log(line, k);
			xSemaphoreTake(g_lock, portMAX_DELAY);
			enum ham_rx r = ham_rx(&g_ham, buf, (size_t)n, rssi, snr, t);
			uint8_t from = g_ham.last_sender;
			xSemaphoreGive(g_lock);
			if (r > 0 && has_pending[from]) {
				send_command(&pending[from]);       /* within its LISTEN_MS, on its frame's channel */
				has_pending[from] = 0;
			}
		}
		while (xQueueReceive(reqs, &q, 0) == pdTRUE) {
			if (q.kind == REQ_CMD) {
				xSemaphoreTake(g_lock, portMAX_DELAY);
				int wait = ham_held(&g_ham, q.target, app_ms());
				xSemaphoreGive(g_lock);
				if (wait) {
					pending[q.target] = q;
					has_pending[q.target] = 1;
					continue;
				}
				use(&MODE_LIVE);
				send_command(&q);
			} else {
				uint32_t crc;
				use(&MODE_LIVE);                     /* the table on channel B only */
				xSemaphoreTake(g_lock, portMAX_DELAY);
				size_t k = ham_table_frames(&g_ham, q.target, table_out, table_len, frames, lens, &crc);
				uint32_t count = g_ham.count;
				xSemaphoreGive(g_lock);
				store_count(&g_keep, count);
				for (size_t i = 0; i < k; i++) {
					radio_send(frames[i], lens[i]);
					vTaskDelay(pdMS_TO_TICKS(30));
				}
			}
		}
	}
}

void app_main(void)
{
	g_lock = xSemaphoreCreateMutex();
	reqs = xQueueCreate(8, sizeof(struct req));
	store_init(&g_keep);
	ham_start(&g_ham, g_keep.set, g_keep.key, g_keep.me, ccm_mbedtls);
	g_ham.count = g_keep.count;
	ESP_LOGI(TAG, "Ham %u of set %u", g_keep.me - 63, g_keep.set);
	mode_now = &MODE_LIVE;
	if (radio_init(&MODE_LIVE)) {
		ESP_LOGE(TAG, "no radio");
	}
	net_init(g_keep.ssid, g_keep.pass);
	usb_start();
	web_start();
	ble_start();
	xTaskCreatePinnedToCore(radio_task, "radio", 6144, 0, 5, 0, 1);
}
