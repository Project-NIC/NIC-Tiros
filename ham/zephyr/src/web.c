/* NIC-Tiros — Ham's page and its API (ham/README.md, ham/FIRMWARE.md):
 * GET / the page; GET /api/challenge; POST /api/login; POST /api/password; GET /api/state;
 * POST /api/cmd; POST /api/forget; POST /api/wifi; POST /api/buffer; GET /api/log, the buffer's
 * lines while it is on; GET /api/set?number=N, the set's TIROS.SET; GET and POST /api/table;
 * GET /api/bootlog?unit=N; POST /api/smp?unit=N, a frame of SMP for the unit as the body, its
 * answer the reply's; POST /api/recovery, Ham restarted into MCUboot's serial recovery, where it
 * waits on the USB cable for a firmware. Every /api/ but the challenge and the login asks for a
 * token. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/sys/reboot.h>
#include "app.h"
#include "bootlog.h"
#include "http.h"
#include "net.h"
#include "pmic.h"

/* the page and the map's library, gzipped at the build */
static const uint8_t page_gz[] = {
#include "index.html.gz.inc"
};
static const uint8_t leaflet_js_gz[] = {
#include "leaflet.js.gz.inc"
};
static const uint8_t leaflet_css_gz[] = {
#include "leaflet.css.gz.inc"
};

#define GZ "Content-Encoding: gzip\r\n"
#define JSON "application/json"
#define NONCES 4
#define TOKENS 4
static char nonces[NONCES][33], tokens[TOKENS][33];
static int next_nonce, next_token;

static void json(struct http_conn *c, int status, const char *s)
{
	http_reply(c, status, JSON, NULL, s, strlen(s));
}

static int authed(struct http_conn *c, const struct http_req *r)
{
	for (int i = 0; r->token[0] && i < TOKENS; i++) {
		if (tokens[i][0] && !strcmp(r->token, tokens[i])) {
			return 1;
		}
	}
	json(c, 401, "{\"error\":\"locked\"}");
	return 0;
}

static void h_challenge(struct http_conn *c)
{
	char s[80];
	random_hex(nonces[next_nonce]);
	snprintf(s, sizeof(s), "{\"nonce\":\"%s\",\"set_pw\":%s}", nonces[next_nonce],
		 g_keep.pw_sha[0] ? "false" : "true");
	next_nonce = (next_nonce + 1) % NONCES;
	json(c, 200, s);
}

static void h_login(struct http_conn *c, const char *b)
{
	char ans[65], want[65], m[33 + 65], s[64];
	if (http_form(b, "answer", ans, sizeof(ans)) || !g_keep.pw_sha[0]) {
		json(c, 403, "{\"error\":\"refused\"}");
		return;
	}
	for (int i = 0; i < NONCES; i++) {
		if (!nonces[i][0]) {
			continue;
		}
		snprintf(m, sizeof(m), "%.32s%.64s", nonces[i], g_keep.pw_sha);
		sha256_hex(m, strlen(m), want);
		if (!strcmp(ans, want)) {
			nonces[i][0] = 0;                /* a nonce answers once */
			random_hex(tokens[next_token]);
			snprintf(s, sizeof(s), "{\"token\":\"%s\"}", tokens[next_token]);
			next_token = (next_token + 1) % TOKENS;
			json(c, 200, s);
			return;
		}
	}
	json(c, 403, "{\"error\":\"refused\"}");
}

static void h_password(struct http_conn *c, const struct http_req *r, const char *b)
{
	char sha[65];
	if (g_keep.pw_sha[0] && !authed(c, r)) {
		return;
	}
	if (http_form(b, "sha", sha, sizeof(sha)) || strlen(sha) != 64) {
		json(c, 400, "{\"error\":\"no\"}");
		return;
	}
	app_password(sha);
	json(c, 200, "{\"ok\":true}");
}

/* the units as ham_json gives them, and Ham's own: its cell, its buffer, its address */
static void h_state(struct http_conn *c)
{
	static char s[12000];
	size_t n;
	float v = 0;
	int charging = 0, cell = app_cell(&v, &charging);
	k_mutex_lock(&g_lock, K_FOREVER);
	n = ham_json(&g_ham, s, sizeof(s) - 160, app_ms());
	k_mutex_unlock(&g_lock);
	if (!n || s[n - 1] != '}') {
		json(c, 500, "{\"error\":\"too many\"}");
		return;
	}
	n--;
	n += snprintf(s + n, sizeof(s) - n, ",\"ham\":{\"cell_v\":");
	n += cell ? snprintf(s + n, sizeof(s) - n, "null")
		  : snprintf(s + n, sizeof(s) - n, "%.2f", (double)v);
	n += snprintf(s + n, sizeof(s) - n, ",\"charging\":%s,\"buffer\":%s,\"ip\":\"%s\"}}",
		      charging ? "true" : "false", buffer_is_on() ? "true" : "false", net_ip());
	http_reply(c, 200, JSON, NULL, s, n);
}

static void h_cmd(struct http_conn *c, const char *b)
{
	char v[8];
	int target, cmd, has = 0, arg = 0;
	if (http_form(b, "target", v, sizeof(v))) {
		json(c, 400, "{\"error\":\"no\"}");
		return;
	}
	target = atoi(v);
	if (http_form(b, "cmd", v, sizeof(v))) {
		json(c, 400, "{\"error\":\"no\"}");
		return;
	}
	cmd = atoi(v);
	if (!http_form(b, "arg", v, sizeof(v))) {
		has = 1;
		arg = atoi(v);
	}
	if (app_command((uint8_t)target, (uint8_t)cmd, has, (uint8_t)arg)) {
		json(c, 409, "{\"error\":\"not the master\"}");
		return;
	}
	json(c, 200, "{\"ok\":true}");
}

static int unit_of(const char *s, const char *key)
{
	char v[8];
	int u = http_form(s, key, v, sizeof(v)) ? 0 : atoi(v);
	return u >= 1 && u < HAM_UNITS ? u : 0;
}

/* a unit forgotten: not counted until it is heard again */
static void h_forget(struct http_conn *c, const char *b)
{
	int unit = unit_of(b, "unit");
	if (!unit) {
		json(c, 400, "{\"error\":\"the unit's number, 1-63\"}");
		return;
	}
	app_forget((uint8_t)unit);
	json(c, 200, "{\"ok\":true}");
}

static void h_wifi(struct http_conn *c, const char *b)
{
	char ssid[33], pass[65];
	if (http_form(b, "ssid", ssid, sizeof(ssid)) || http_form(b, "pass", pass, sizeof(pass))) {
		json(c, 400, "{\"error\":\"no\"}");
		return;
	}
	app_wifi(ssid, pass);
	json(c, 200, "{\"ok\":true}");
}

/* Ham's own firmware: MCUboot asked to stay in its serial recovery, and Ham restarted once the
 * answer has gone; the recovery waits on the USB cable until a firmware comes */
static void recover(struct k_work *w)
{
	ARG_UNUSED(w);
	sys_reboot(SYS_REBOOT_WARM);
}
static K_WORK_DELAYABLE_DEFINE(recovery, recover);

/* only with the cable in: the USB driver waits 200 ms for VBUS at MCUboot's start and no more, so
 * a recovery begun without it would wait for good on a port that never comes up */
static void h_recovery(struct http_conn *c)
{
	if (pmic_present() && !pmic_vbus()) {
		json(c, 409, "{\"error\":\"the USB cable first: Ham waits on it\"}");
		return;
	}
	if (bootmode_set(BOOT_MODE_TYPE_BOOTLOADER)) {
		json(c, 500, "{\"error\":\"the boot mode not kept\"}");
		return;
	}
	json(c, 200, "{\"ok\":true}");
	k_work_schedule(&recovery, K_MSEC(500));
}

/* the buffer, a trial: on or off from the page, off at every start */
static void h_buffer(struct http_conn *c, const char *b)
{
	char v[4];
	if (http_form(b, "on", v, sizeof(v)) || (v[0] != '0' && v[0] != '1')) {
		json(c, 400, "{\"error\":\"on=0 or on=1\"}");
		return;
	}
	buffer_on(v[0] == '1');
	json(c, 200, buffer_is_on() ? "{\"buffer\":true}" : "{\"buffer\":false}");
}

static int out(void *ctx, const char *p, size_t n)
{
	return http_write(ctx, p, n);
}

static void h_log(struct http_conn *c)
{
	if (!buffer_is_on()) {
		json(c, 409, "{\"error\":\"the buffer is off\"}");
		return;
	}
	http_open(c, 200, "text/plain",
		  "Content-Disposition: attachment; filename=\"HAM.LOG\"\r\n");
	buffer_read(out, c);
}

static void h_set(struct http_conn *c, const char *q)
{
	char s[160], key[33];
	int number = unit_of(q, "number");
	if (!number) {
		json(c, 400, "{\"error\":\"the unit's number, 1-63\"}");
		return;
	}
	for (int i = 0; i < 16; i++) {
		snprintf(key + 2 * i, 3, "%02X", g_keep.key[i]);
	}
	/* TIROS.SET as RADIO.md sets it out: set, key, the unit's number */
	int n = snprintf(s, sizeof(s), "set = %u\r\nkey = %s\r\nnumber = %d\r\n", g_keep.set, key,
			 number);
	http_reply(c, 200, "text/plain",
		   "Content-Disposition: attachment; filename=\"TIROS.SET\"\r\n", s, n);
}

/* the unit's table as read from it, JSON-escaped; Ham keeps no table of its own */
static void h_table_get(struct http_conn *c, const char *q)
{
	static char text[PIECES_MAX * PIECE_TEXT + 1], s[2 * sizeof(text) + 64];
	size_t n, k;
	k_mutex_lock(&g_lock, K_FOREVER);
	n = ham_table_text(&g_ham, (uint8_t)unit_of(q, "unit"), text, sizeof(text));
	k_mutex_unlock(&g_lock);
	k = snprintf(s, sizeof(s), "{\"whole\":%s,\"text\":\"", n ? "true" : "false");
	for (size_t i = 0; i < n; i++) {
		char ch = text[i];
		if (ch == '"' || ch == '\\') {
			s[k++] = '\\';
			s[k++] = ch;
		} else if (ch == '\n') {
			s[k++] = '\\';
			s[k++] = 'n';
		} else if ((unsigned char)ch >= 0x20) {
			s[k++] = ch;
		}
	}
	memcpy(s + k, "\"}", 2);
	http_reply(c, 200, JSON, NULL, s, k + 2);
}

static void h_table_post(struct http_conn *c, const char *b)
{
	static char text[PIECES_MAX * PIECE_TEXT + 1];
	char v[8], e[64];
	int bad = 0, res, sent;
	if (http_form(b, "target", v, sizeof(v)) || http_form(b, "text", text, sizeof(text))) {
		json(c, 400, "{\"error\":\"no\"}");
		return;
	}
	if ((res = ham_table_check(text, strlen(text), &bad))) {
		snprintf(e, sizeof(e), "{\"error\":\"line %d refused (%d)\"}", bad, res);
		json(c, 422, e);
		return;
	}
	sent = app_table((uint8_t)atoi(v), text, strlen(text));
	if (sent) {
		json(c, 409, sent == -2 ? "{\"error\":\"flying or landed: disarm it first\"}"
					: "{\"error\":\"not sent\"}");
		return;
	}
	json(c, 200, "{\"ok\":true}");
}

/* a frame of SMP relayed to a unit on the pad, the reply its answer (RADIO.md, 7); the page is the
 * SMP client, an image's upload request after request (ham/FIRMWARE.md, A unit's firmware) */
static void h_smp(struct http_conn *c, const char *q, const char *body, size_t len)
{
	static uint8_t answer[SMP_FRAME_MAX];
	int n = app_smp((uint8_t)unit_of(q, "unit"), (const uint8_t *)body, len, answer, sizeof(answer));
	if (n > 0) {
		http_reply(c, 200, "application/octet-stream", NULL, answer, (size_t)n);
		return;
	}
	json(c, n == -4 ? 504 : 409,
	     n == -2 ? "{\"error\":\"flying or landed: disarm it first\"}"
	     : n == -3 ? "{\"error\":\"refused: the unit not on, or not on channel B\"}"
	     : n == -4 ? "{\"error\":\"no answer\"}"
	     : n == -5 ? "{\"error\":\"too far: bring Ham close\"}"
		       : "{\"error\":\"not sent\"}");
}

static int put_line(void *ctx, const char *line, size_t len)
{
	return http_write(ctx, line, len);
}

/* a unit's boot log as BOOT.LOG's text, a start a line; nothing until it is whole */
static void h_bootlog(struct http_conn *c, const char *q)
{
	static uint8_t recs[BOOTLOG_KEPT * BOOTLOG_BYTES];
	unsigned n;
	k_mutex_lock(&g_lock, K_FOREVER);
	n = ham_bootlog_records(&g_ham, (uint8_t)unit_of(q, "unit"), recs, BOOTLOG_KEPT);
	k_mutex_unlock(&g_lock);
	http_open(c, 200, "text/plain", NULL);
	hamilton_boot_text(recs, n, true, put_line, c);   /* the unit that answered runs: no end yet */
}

static void handle(struct http_conn *c, const struct http_req *r, char *body, size_t len)
{
	int get = !strcmp(r->method, "GET"), post = !strcmp(r->method, "POST");
	const char *p = r->path;
	ARG_UNUSED(len);

	if (get && (!strcmp(p, "/") || !strcmp(p, "/index.html"))) {
		http_reply(c, 200, "text/html; charset=utf-8", GZ, page_gz, sizeof(page_gz));
	} else if (get && !strcmp(p, "/leaflet/leaflet.js")) {
		http_reply(c, 200, "application/javascript", GZ "Cache-Control: max-age=86400\r\n",
			   leaflet_js_gz, sizeof(leaflet_js_gz));
	} else if (get && !strcmp(p, "/leaflet/leaflet.css")) {
		http_reply(c, 200, "text/css", GZ "Cache-Control: max-age=86400\r\n", leaflet_css_gz,
			   sizeof(leaflet_css_gz));
	} else if (get && !strcmp(p, "/api/challenge")) {
		h_challenge(c);
	} else if (post && !strcmp(p, "/api/login")) {
		h_login(c, body);
	} else if (post && !strcmp(p, "/api/password")) {
		h_password(c, r, body);
	} else if (strncmp(p, "/api/", 5)) {
		http_reply(c, 404, "text/plain", NULL, "", 0);
	} else if (!authed(c, r)) {
		return;
	} else if (get && !strcmp(p, "/api/state")) {
		h_state(c);
	} else if (post && !strcmp(p, "/api/cmd")) {
		h_cmd(c, body);
	} else if (post && !strcmp(p, "/api/forget")) {
		h_forget(c, body);
	} else if (post && !strcmp(p, "/api/wifi")) {
		h_wifi(c, body);
	} else if (post && !strcmp(p, "/api/buffer")) {
		h_buffer(c, body);
	} else if (get && !strcmp(p, "/api/log")) {
		h_log(c);
	} else if (get && !strcmp(p, "/api/set")) {
		h_set(c, r->query);
	} else if (get && !strcmp(p, "/api/table")) {
		h_table_get(c, r->query);
	} else if (post && !strcmp(p, "/api/table")) {
		h_table_post(c, body);
	} else if (post && !strcmp(p, "/api/smp")) {
		h_smp(c, r->query, body, len);
	} else if (get && !strcmp(p, "/api/bootlog")) {
		h_bootlog(c, r->query);
	} else if (post && !strcmp(p, "/api/recovery")) {
		h_recovery(c);
	} else {
		json(c, 404, "{\"error\":\"no such\"}");
	}
}

int web_start(void)
{
	return http_start(handle);
}
