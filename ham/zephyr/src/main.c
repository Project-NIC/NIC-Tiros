/* NIC-Tiros — Ham: both radios heard, the core under its lock, the commands sent, the page served
 * on the cable's network and the user's Wi-Fi, the Wi-Fi given over Bluetooth; the nPM1300's
 * charger, its button and its off. Ham keeps no log: a frame goes to the page as it comes, and
 * into the buffer, a trial, while the page has it on. */
#include <stdio.h>
#include <string.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "app.h"
#include "net.h"
#include "pmic.h"
#include "radio.h"

LOG_MODULE_REGISTER(ham, LOG_LEVEL_INF);

struct ham g_ham;
struct ham_keep g_keep;
K_MUTEX_DEFINE(g_lock);
static K_MUTEX_DEFINE(tx_lock);         /* one sender at a time: the counts go out in order */

enum { REQ_CMD, REQ_TABLE, REQ_SMP };
struct req {
	uint8_t kind, target, command, has_arg, arg;
};
K_MSGQ_DEFINE(reqs, sizeof(struct req), 8, 1);
static char table_out[PIECES_MAX * PIECE_TEXT];
static size_t table_len;
/* a frame of SMP from the page and the wait for its answer (RADIO.md, 7): one at a time, as the
 * page's requests come one at a time; 3 s, the longest answer, 10 fragments, being some 1.7 s */
#define SMP_WAIT_MS 3000
static uint8_t smp_out[SMP_FRAME_MAX];
static size_t smp_len;
static volatile int smp_none;           /* nothing made of it: Ham refused it */
static K_SEM_DEFINE(smp_done, 0, 1);
static struct req pending[HAM_UNITS];   /* for a unit flying or landed: sent after its next frame */
static uint8_t has_pending[HAM_UNITS];  /* both under g_lock */
static atomic_t alive[2];               /* each radio's thread, counting its rounds */

/* Ham's two radios, each in its channel's one mode (RADIO.md): channel A up to the SX1262's 22 dBm —
 * under the band's 500 mW; channel B 5 mW e.r.p. (7 dBm into a 2 dBi antenna). */
static const struct radio_mode MODE_A = { CHANNEL_A_HZ, CHANNEL_A_SF, CHANNEL_A_BW_KHZ, 22 };
static const struct radio_mode MODE_B = { CHANNEL_B_HZ, CHANNEL_B_SF, CHANNEL_B_BW_KHZ, 7 };

uint32_t app_ms(void)
{
	return k_uptime_get_32();
}

int app_command(uint8_t target, uint8_t command, int has_arg, uint8_t arg)
{
	struct req r = { REQ_CMD, target, command, (uint8_t)has_arg, arg };
	if (g_keep.me != ADDR_HAM_MASTER) {
		return -1;
	}
	return k_msgq_put(&reqs, &r, K_NO_WAIT) ? -1 : 0;
}

int app_table(uint8_t target, const char *text, size_t len)
{
	struct req r = { REQ_TABLE, target, 0, 0, 0 };
	if (g_keep.me != ADDR_HAM_MASTER || len >= sizeof(table_out) ||
	    k_msgq_num_used_get(&reqs) >= 7) {
		return -1;
	}
	k_mutex_lock(&g_lock, K_FOREVER);
	if (target >= 1 && target < HAM_UNITS && g_ham.unit[target].known &&
	    g_ham.unit[target].phase >= PHASE_CLIMB) {
		k_mutex_unlock(&g_lock);     /* a table goes to a unit on the pad alone */
		return -2;
	}
	memcpy(table_out, text, len);
	table_len = len;
	k_mutex_unlock(&g_lock);
	return k_msgq_put(&reqs, &r, K_NO_WAIT) ? -1 : 0;
}

int app_smp(uint8_t target, const uint8_t *frame, size_t len, uint8_t *answer, size_t cap)
{
	struct req r = { REQ_SMP, target, 0, 0, 0 };
	int n;
	if (g_keep.me != ADDR_HAM_MASTER || target < 1 || target >= HAM_UNITS || !len ||
	    len > sizeof(smp_out)) {
		return -1;
	}
	k_mutex_lock(&g_lock, K_FOREVER);
	if (g_ham.unit[target].known && g_ham.unit[target].phase >= PHASE_CLIMB) {
		k_mutex_unlock(&g_lock);     /* to a unit on the pad alone, as a table */
		return -2;
	}
	memcpy(smp_out, frame, len);
	smp_len = len;
	smp_none = 0;
	g_ham.unit[target].have_answer = 0;
	k_mutex_unlock(&g_lock);
	k_sem_reset(&smp_done);
	if (k_msgq_put(&reqs, &r, K_NO_WAIT)) {
		return -1;
	}
	if (k_sem_take(&smp_done, K_MSEC(SMP_WAIT_MS))) {
		n = -4;
	} else if (smp_none) {
		n = -1;
	} else {
		k_mutex_lock(&g_lock, K_FOREVER);
		n = (int)ham_smp_answer(&g_ham, answer, cap);
		if (!n) {                    /* answered 129: refused, or too far */
			n = g_ham.unit[target].answer.result == RESULT_TOO_FAR ? -5 : -3;
		}
		k_mutex_unlock(&g_lock);
	}
	k_mutex_lock(&g_lock, K_FOREVER);
	g_ham.smp.to = 0;                    /* a late answer taken by nobody */
	k_mutex_unlock(&g_lock);
	return n;
}

void app_forget(uint8_t unit)
{
	k_mutex_lock(&g_lock, K_FOREVER);
	ham_forget(&g_ham, unit);
	k_mutex_unlock(&g_lock);
}

void app_wifi(const char *ssid, const char *pass)
{
	snprintf(g_keep.ssid, sizeof(g_keep.ssid), "%s", ssid);
	snprintf(g_keep.pass, sizeof(g_keep.pass), "%s", pass);
	store_save(&g_keep);
	net_join(g_keep.ssid, g_keep.pass);
}

void app_password(const char *sha_hex)
{
	snprintf(g_keep.pw_sha, sizeof(g_keep.pw_sha), "%s", sha_hex);
	store_save(&g_keep);
}

/* the cell as main's loop last measured it */
static float cell_v;
static int cell_ok, cell_charging;

int app_cell(float *volts, int *charging)
{
	*volts = cell_v;
	*charging = cell_charging;
	return cell_ok ? 0 : -1;
}

/* A command signed now — never ahead of its turn — and sent on ch; tx_lock held. */
static void send_command(const struct req *q, int ch)
{
	static uint8_t out[16];
	k_mutex_lock(&g_lock, K_FOREVER);
	size_t len = ham_command(&g_ham, out, q->target, q->command, q->has_arg, q->arg);
	uint32_t count = g_ham.count;
	k_mutex_unlock(&g_lock);
	store_count(&g_keep, count);
	if (len && radio_send(ch, out, len)) {
		LOG_WRN("command %u not sent", q->command);
	}
}

/* A table in its pieces, on channel B only; tx_lock held. */
static void send_table(uint8_t target)
{
	static uint8_t frames[PIECES_MAX][HAM_FRAME_MAX];
	static size_t lens[PIECES_MAX];
	uint32_t crc;
	k_mutex_lock(&g_lock, K_FOREVER);
	size_t k = ham_table_frames(&g_ham, target, table_out, table_len, frames, lens, &crc);
	uint32_t count = g_ham.count;
	k_mutex_unlock(&g_lock);
	store_count(&g_keep, count);
	for (size_t i = 0; i < k; i++) {
		radio_send(CH_B, frames[i], lens[i]);
		k_msleep(30);
	}
}

/* A frame of SMP in its fragments, on channel B only; tx_lock held. */
static void send_smp(uint8_t target)
{
	static uint8_t frames[HAM_SMP_FRAMES][HAM_SMP_FRAME_MAX];
	static size_t lens[HAM_SMP_FRAMES];
	k_mutex_lock(&g_lock, K_FOREVER);
	size_t k = ham_smp_frames(&g_ham, target, smp_out, smp_len, frames, lens);
	uint32_t count = g_ham.count;
	k_mutex_unlock(&g_lock);
	store_count(&g_keep, count);
	if (!k) {
		smp_none = 1;
		k_sem_give(&smp_done);
		return;
	}
	for (size_t i = 0; i < k; i++) {
		radio_send(CH_B, frames[i], lens[i]);
		if (i + 1 < k) {
			k_msleep(30);
		}
	}
}

/* A thread for each radio: each reads and sends on its own SX1262 alone, on its own SPI, and a
 * frame sent on one never holds up the other's listening. Channel B's thread also sends what the
 * page asks: a unit on the pad listens on B all the time. */
static void radio_thread(void *p1, void *p2, void *p3)
{
	static uint8_t bufs[2][256], words[2][16];
	static char lines[2][600];
	int ch = (int)(intptr_t)p1;
	uint8_t *buf = bufs[ch], *word = words[ch];
	char *line = lines[ch];
	struct req q, held;
	int16_t rssi;
	int8_t snr;
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	for (;;) {
		atomic_inc(&alive[ch]);
		int n = radio_poll(ch, buf, sizeof(bufs[0]), &rssi, &snr);
		if (n > 0) {
			uint32_t t = app_ms();
			if (buffer_is_on()) {        /* as it came */
				buffer_add(line, ham_log_line(line, sizeof(lines[0]), buf, n, rssi,
							      snr, t));
			}
			k_mutex_lock(&g_lock, K_FOREVER);
			enum ham_rx r = ham_rx(&g_ham, ch, buf, (size_t)n, rssi, snr, t);
			uint8_t from = g_ham.last_sender;
			int has = r > 0 && from < HAM_UNITS && has_pending[from];
			int asks = r > 0 && from < HAM_UNITS && g_ham.unit[from].ask &&
				   g_ham.me == ADDR_HAM_MASTER;
			/* the answer to the frame of SMP waited for: whole, or 129 */
			int smp_back = r > 0 && from == g_ham.smp.to &&
				       (r == HAM_RX_SMP || (r == HAM_RX_ANSWER &&
							    g_ham.unit[from].answer.command == ANSWER_SMP));
			if (has) {
				held = pending[from];
				has_pending[from] = 0;
			}
			k_mutex_unlock(&g_lock);
			if (smp_back) {
				k_sem_give(&smp_done);
			}
			if (has || asks) {           /* in its window, on the channel it was heard on */
				k_mutex_lock(&tx_lock, K_FOREVER);
				if (has) {
					send_command(&held, ch);
				}
				k_mutex_lock(&g_lock, K_FOREVER);
				size_t w = ham_link(&g_ham, word, from);   /* its ask answered: A or B */
				uint32_t count = g_ham.count;
				k_mutex_unlock(&g_lock);
				if (w) {
					store_count(&g_keep, count);
					radio_send(ch, word, w);
				}
				k_mutex_unlock(&tx_lock);
			}
			continue;
		}
		if (ch == CH_B && !k_msgq_get(&reqs, &q, K_NO_WAIT)) {
			int wait = 0;
			if (q.kind == REQ_CMD) {
				k_mutex_lock(&g_lock, K_FOREVER);
				wait = ham_held(&g_ham, q.target, app_ms());
				if (wait) {
					pending[q.target] = q;
					has_pending[q.target] = 1;
				}
				k_mutex_unlock(&g_lock);
			}
			if (!wait) {
				k_mutex_lock(&tx_lock, K_FOREVER);
				if (q.kind == REQ_CMD) {
					send_command(&q, CH_B);
				} else if (q.kind == REQ_SMP) {
					send_smp(q.target);
				} else {
					send_table(q.target);
				}
				k_mutex_unlock(&tx_lock);
			}
			continue;
		}
		k_msleep(1);
	}
}

K_THREAD_STACK_DEFINE(stack_a, 3072);
K_THREAD_STACK_DEFINE(stack_b, 3072);
static struct k_thread thread_a, thread_b;

/* the watchdog, fed while both radios' threads go round: 10 s */
static const struct device *const wdt = DEVICE_DT_GET(DT_NODELABEL(wdt31));
static int wdt_ch = -1;

static void watchdog_start(void)
{
	const struct wdt_timeout_cfg c = { .window = { 0, 10000 }, .flags = WDT_FLAG_RESET_SOC };
	if (device_is_ready(wdt) && (wdt_ch = wdt_install_timeout(wdt, &c)) >= 0 &&
	    wdt_setup(wdt, WDT_OPT_PAUSE_HALTED_BY_DBG)) {
		wdt_ch = -1;
	}
}

int main(void)
{
	atomic_val_t seen[2] = { -1, -1 };
	int held_s = 0;

	store_init(&g_keep);
	ham_start(&g_ham, g_keep.set, g_keep.key, g_keep.me, ccm_psa);
	g_ham.count = g_keep.count;
	LOG_INF("Ham %u of set %u", g_keep.me - 63, g_keep.set);
	if (pmic_init() == 0) {
		pmic_light_to_charger(true);  /* red the charger's fault, green its charge */
	}
	int missing = radio_init(&MODE_A, &MODE_B);
	if (missing) {
		LOG_ERR("no radio on%s%s", missing & 1 ? " A" : "", missing & 2 ? " B" : "");
	}
	usb_start();
	net_init(g_keep.ssid, g_keep.pass);
	web_start();
	ble_start();
	k_thread_create(&thread_a, stack_a, K_THREAD_STACK_SIZEOF(stack_a), radio_thread,
			(void *)(intptr_t)CH_A, NULL, NULL, K_PRIO_PREEMPT(5), 0, K_NO_WAIT);
	k_thread_create(&thread_b, stack_b, K_THREAD_STACK_SIZEOF(stack_b), radio_thread,
			(void *)(intptr_t)CH_B, NULL, NULL, K_PRIO_PREEMPT(5), 0, K_NO_WAIT);
	watchdog_start();

	for (;;) {
		float v, i, t;
		int32_t status, error;
		k_sleep(K_SECONDS(1));
		if (wdt_ch >= 0 && atomic_get(&alive[0]) != seen[0] && atomic_get(&alive[1]) != seen[1]) {
			wdt_feed(wdt, wdt_ch);
		}
		seen[0] = atomic_get(&alive[0]);
		seen[1] = atomic_get(&alive[1]);
		if (!pmic_present()) {
			continue;
		}
		if (pmic_measure(&v, &i, &t, &status, &error) == 0) {
			cell_v = v;
			cell_ok = 1;
		}
		cell_charging = pmic_charge() == PMIC_CHARGING;
		/* the button held 2 s off the cable: off, the cell parted (ship mode); a press wakes Ham */
		held_s = pmic_shphld_held() ? held_s + 1 : 0;
		if (held_s >= 2 && !pmic_vbus()) {
			LOG_INF("off");
			k_sleep(K_MSEC(100));
			pmic_ship();
		}
	}
	return 0;
}
