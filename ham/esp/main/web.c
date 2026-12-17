/* NIC-Tiros — Ham's page and its API (ham/README.md, ham/FIRMWARE.md):
 * GET / the page; GET /api/challenge; POST /api/login; POST /api/password; GET /api/state;
 * POST /api/cmd; POST /api/wifi; GET /api/log; GET /api/set?number=N, the set's TIROS.SET. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "app.h"
#include "net.h"

extern const char page_start[] asm("_binary_index_html_start");
extern const char page_end[] asm("_binary_index_html_end");
extern const char leaflet_js_start[] asm("_binary_leaflet_js_start");
extern const char leaflet_js_end[] asm("_binary_leaflet_js_end");
extern const char leaflet_css_start[] asm("_binary_leaflet_css_start");
extern const char leaflet_css_end[] asm("_binary_leaflet_css_end");

#define NONCES 4
#define TOKENS 4
static char nonces[NONCES][33], tokens[TOKENS][33];
static int next_nonce, next_token;

static void random_hex(char out[33])
{
	uint8_t b[16];
	esp_fill_random(b, sizeof(b));
	for (int i = 0; i < 16; i++) {
		sprintf(out + 2 * i, "%02x", b[i]);
	}
}

static int authed(httpd_req_t *r)
{
	char t[40];
	if (httpd_req_get_hdr_value_str(r, "X-Ham-Token", t, sizeof(t)) == ESP_OK) {
		for (int i = 0; i < TOKENS; i++) {
			if (tokens[i][0] && !strcmp(t, tokens[i])) {
				return 1;
			}
		}
	}
	httpd_resp_set_status(r, "401 Unauthorized");
	httpd_resp_set_type(r, "application/json");
	httpd_resp_sendstr(r, "{\"error\":\"locked\"}");
	return 0;
}

/* a form's value, URL-decoded */
static int form(const char *body, const char *key, char *out, size_t cap)
{
	static char raw[12000];
	if (httpd_query_key_value(body, key, raw, sizeof(raw)) != ESP_OK) {
		return -1;
	}
	size_t n = 0;
	for (const char *p = raw; *p && n + 1 < cap; p++) {
		if (*p == '+') {
			out[n++] = ' ';
		} else if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
			char h[3] = { p[1], p[2], 0 };
			out[n++] = (char)strtol(h, 0, 16);
			p += 2;
		} else {
			out[n++] = *p;
		}
	}
	out[n] = 0;
	return 0;
}

static int body(httpd_req_t *r, char *buf, size_t cap)
{
	int n = 0, k;
	if (r->content_len >= cap) {
		return -1;
	}
	while (n < (int)r->content_len && (k = httpd_req_recv(r, buf + n, r->content_len - n)) > 0) {
		n += k;
	}
	buf[n] = 0;
	return n;
}

static esp_err_t json(httpd_req_t *r, const char *s)
{
	httpd_resp_set_type(r, "application/json");
	return httpd_resp_sendstr(r, s);
}

static esp_err_t h_page(httpd_req_t *r)
{
	httpd_resp_set_type(r, "text/html; charset=utf-8");
	return httpd_resp_send(r, page_start, page_end - page_start - 1);   /* EMBED_TXTFILES adds a 0 */
}

/* the map's library, carried in Ham (ham/README.md, *The map*) */
static esp_err_t h_leaflet(httpd_req_t *r)
{
	int css = strstr(r->uri, ".css") != 0;
	httpd_resp_set_type(r, css ? "text/css" : "application/javascript");
	httpd_resp_set_hdr(r, "Cache-Control", "max-age=86400");
	return css ? httpd_resp_send(r, leaflet_css_start, leaflet_css_end - leaflet_css_start - 1)
		   : httpd_resp_send(r, leaflet_js_start, leaflet_js_end - leaflet_js_start - 1);
}

static esp_err_t h_challenge(httpd_req_t *r)
{
	char s[80];
	random_hex(nonces[next_nonce]);
	snprintf(s, sizeof(s), "{\"nonce\":\"%s\",\"set_pw\":%s}", nonces[next_nonce], g_keep.pw_sha[0] ? "false" : "true");
	next_nonce = (next_nonce + 1) % NONCES;
	return json(r, s);
}

static esp_err_t h_login(httpd_req_t *r)
{
	char b[200], ans[65], want[65], s[64];
	if (body(r, b, sizeof(b)) < 0 || form(b, "answer", ans, sizeof(ans)) || !g_keep.pw_sha[0]) {
		httpd_resp_set_status(r, "403 Forbidden");
		return json(r, "{\"error\":\"refused\"}");
	}
	for (int i = 0; i < NONCES; i++) {
		char m[33 + 64];
		if (!nonces[i][0]) {
			continue;
		}
		snprintf(m, sizeof(m), "%s%s", nonces[i], g_keep.pw_sha);
		sha256_hex(m, strlen(m), want);
		if (!strcmp(ans, want)) {
			nonces[i][0] = 0;                        /* a nonce answers once */
			random_hex(tokens[next_token]);
			snprintf(s, sizeof(s), "{\"token\":\"%s\"}", tokens[next_token]);
			next_token = (next_token + 1) % TOKENS;
			return json(r, s);
		}
	}
	httpd_resp_set_status(r, "403 Forbidden");
	return json(r, "{\"error\":\"refused\"}");
}

static esp_err_t h_password(httpd_req_t *r)
{
	char b[200], sha[65];
	if (g_keep.pw_sha[0] && !authed(r)) {
		return ESP_OK;
	}
	if (body(r, b, sizeof(b)) < 0 || form(b, "sha", sha, sizeof(sha)) || strlen(sha) != 64) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"no\"}");
	}
	app_password(sha);
	return json(r, "{\"ok\":true}");
}

static esp_err_t h_state(httpd_req_t *r)
{
	static char s[12000];
	size_t n;
	if (!authed(r)) {
		return ESP_OK;
	}
	xSemaphoreTake(g_lock, portMAX_DELAY);
	n = ham_json(&g_ham, s, sizeof(s), app_ms());
	xSemaphoreGive(g_lock);
	if (!n) {
		return json(r, "{\"error\":\"too many\"}");
	}
	return json(r, s);
}

static esp_err_t h_cmd(httpd_req_t *r)
{
	char b[200], v[8];
	int target, cmd, has = 0, arg = 0;
	if (!authed(r)) {
		return ESP_OK;
	}
	if (body(r, b, sizeof(b)) < 0 || form(b, "target", v, sizeof(v)) || (target = atoi(v), form(b, "cmd", v, sizeof(v)))) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"no\"}");
	}
	cmd = atoi(v);
	if (!form(b, "arg", v, sizeof(v))) {
		has = 1;
		arg = atoi(v);
	}
	if (app_command((uint8_t)target, (uint8_t)cmd, has, (uint8_t)arg)) {
		httpd_resp_set_status(r, "409 Conflict");
		return json(r, "{\"error\":\"not the master\"}");
	}
	return json(r, "{\"ok\":true}");
}

/* A unit forgotten: not counted until it is heard again. */
static esp_err_t h_forget(httpd_req_t *r)
{
	char b[64], v[8];
	int unit = 0;
	if (!authed(r)) {
		return ESP_OK;
	}
	if (body(r, b, sizeof(b)) >= 0 && !form(b, "unit", v, sizeof(v))) {
		unit = atoi(v);
	}
	if (unit < 1 || unit >= HAM_UNITS) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"the unit's number, 1-63\"}");
	}
	app_forget((uint8_t)unit);
	return json(r, "{\"ok\":true}");
}

static esp_err_t h_wifi(httpd_req_t *r)
{
	char b[300], ssid[33], pass[65];
	if (!authed(r)) {
		return ESP_OK;
	}
	if (body(r, b, sizeof(b)) < 0 || form(b, "ssid", ssid, sizeof(ssid)) || form(b, "pass", pass, sizeof(pass))) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"no\"}");
	}
	app_wifi(ssid, pass);
	return json(r, "{\"ok\":true}");
}

static esp_err_t h_log(httpd_req_t *r)
{
	char buf[1024];
	size_t n;
	if (!authed(r)) {
		return ESP_OK;
	}
	FILE *f = fopen(STORE_LOG_PATH, "r");
	httpd_resp_set_type(r, "text/plain");
	httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"HAM.LOG\"");
	while (f && (n = fread(buf, 1, sizeof(buf), f)) > 0) {
		httpd_resp_send_chunk(r, buf, n);
	}
	if (f) {
		fclose(f);
	}
	return httpd_resp_send_chunk(r, 0, 0);
}

static esp_err_t h_set(httpd_req_t *r)
{
	char q[40], v[8], s[160], key[33];
	int number = 0;
	if (!authed(r)) {
		return ESP_OK;
	}
	if (httpd_req_get_url_query_str(r, q, sizeof(q)) == ESP_OK && httpd_query_key_value(q, "number", v, sizeof(v)) == ESP_OK) {
		number = atoi(v);
	}
	if (number < 1 || number > 63) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"the unit's number, 1-63\"}");
	}
	for (int i = 0; i < 16; i++) {
		sprintf(key + 2 * i, "%02X", g_keep.key[i]);
	}
	/* TIROS.SET as RADIO.md sets it out: set, key, the unit's number */
	snprintf(s, sizeof(s), "set = %u\r\nkey = %s\r\nnumber = %d\r\n", g_keep.set, key, number);
	httpd_resp_set_type(r, "text/plain");
	httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"TIROS.SET\"");
	return httpd_resp_sendstr(r, s);
}

static int unit_arg(httpd_req_t *r)
{
	char q[40], v[8];
	if (httpd_req_get_url_query_str(r, q, sizeof(q)) == ESP_OK && httpd_query_key_value(q, "unit", v, sizeof(v)) == ESP_OK) {
		return atoi(v);
	}
	return 0;
}

/* the unit's table as read, JSON-escaped */
static esp_err_t h_table_get(httpd_req_t *r)
{
	static char text[PIECES_MAX * PIECE_TEXT + 1], s[2 * sizeof(text) + 64];
	size_t n, k = 0;
	if (!authed(r)) {
		return ESP_OK;
	}
	xSemaphoreTake(g_lock, portMAX_DELAY);
	n = ham_table_text(&g_ham, (uint8_t)unit_arg(r), text, sizeof(text));
	xSemaphoreGive(g_lock);
	k += sprintf(s, "{\"whole\":%s,\"text\":\"", n ? "true" : "false");
	for (size_t i = 0; i < n; i++) {
		char c = text[i];
		if (c == '"' || c == '\\') { s[k++] = '\\'; s[k++] = c; }
		else if (c == '\n') { s[k++] = '\\'; s[k++] = 'n'; }
		else if ((unsigned char)c >= 0x20) { s[k++] = c; }
	}
	strcpy(s + k, "\"}");
	return json(r, s);
}

static esp_err_t h_table_post(httpd_req_t *r)
{
	static char b[12000], text[PIECES_MAX * PIECE_TEXT + 1];
	char v[8], e[64];
	int bad = 0, res;
	if (!authed(r)) {
		return ESP_OK;
	}
	if (body(r, b, sizeof(b)) < 0 || form(b, "target", v, sizeof(v)) || form(b, "text", text, sizeof(text))) {
		httpd_resp_set_status(r, "400 Bad Request");
		return json(r, "{\"error\":\"no\"}");
	}
	if ((res = ham_table_check(text, strlen(text), &bad))) {
		snprintf(e, sizeof(e), "{\"error\":\"line %d refused (%d)\"}", bad, res);
		httpd_resp_set_status(r, "422 Unprocessable Entity");
		return json(r, e);
	}
	if (app_table((uint8_t)atoi(v), text, strlen(text))) {
		httpd_resp_set_status(r, "409 Conflict");
		return json(r, "{\"error\":\"not sent\"}");
	}
	return json(r, "{\"ok\":true}");
}

static int log_chunk(void *ctx, const char *line, size_t len)
{
	return httpd_resp_send_chunk(ctx, line, len) != ESP_OK;
}

/* a unit's boot log as BOOT.LOG's text, a start a line; nothing until it is whole */
static esp_err_t h_bootlog(httpd_req_t *r)
{
	static uint8_t recs[BOOTLOG_KEPT * BOOTLOG_BYTES];
	unsigned n;
	if (!authed(r)) {
		return ESP_OK;
	}
	xSemaphoreTake(g_lock, portMAX_DELAY);
	n = ham_bootlog_records(&g_ham, (uint8_t)unit_arg(r), recs, BOOTLOG_KEPT);
	xSemaphoreGive(g_lock);
	httpd_resp_set_type(r, "text/plain");
	hamilton_boot_text(recs, n, true, log_chunk, r);   /* the unit that answered runs: no end yet */
	return httpd_resp_send_chunk(r, 0, 0);
}

int web_start(void)
{
	httpd_handle_t srv;
	httpd_config_t c = HTTPD_DEFAULT_CONFIG();
	c.max_uri_handlers = 16;
	c.uri_match_fn = httpd_uri_match_wildcard;
	c.stack_size = 8192;
	const httpd_uri_t u[] = {
		{ "/", HTTP_GET, h_page, 0 }, { "/index.html", HTTP_GET, h_page, 0 },
		{ "/api/challenge", HTTP_GET, h_challenge, 0 }, { "/api/login", HTTP_POST, h_login, 0 },
		{ "/api/password", HTTP_POST, h_password, 0 }, { "/api/state", HTTP_GET, h_state, 0 },
		{ "/api/cmd", HTTP_POST, h_cmd, 0 }, { "/api/wifi", HTTP_POST, h_wifi, 0 },
		{ "/api/forget", HTTP_POST, h_forget, 0 },
		{ "/api/log", HTTP_GET, h_log, 0 }, { "/api/set", HTTP_GET, h_set, 0 },
		{ "/api/table", HTTP_GET, h_table_get, 0 }, { "/api/table", HTTP_POST, h_table_post, 0 },
		{ "/api/bootlog", HTTP_GET, h_bootlog, 0 }, { "/leaflet/*", HTTP_GET, h_leaflet, 0 },
	};
	if (httpd_start(&srv, &c) != ESP_OK) {
		return -1;
	}
	for (size_t i = 0; i < sizeof(u) / sizeof(u[0]); i++) {
		httpd_register_uri_handler(srv, &u[i]);
	}
	return 0;
}
