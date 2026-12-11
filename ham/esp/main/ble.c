/* NIC-Tiros — Ham's Wi-Fi given over Bluetooth LE (ham/README.md): one GATT service, advertised as
 * "Ham <set>". Read the nonce, write the answer (SHA-256 of the nonce and the page's password's
 * SHA-256, hex) — then the network's name and password, and "apply"; read Ham's address back.
 * While no password is kept, the answer is not asked. */
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_random.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "app.h"
#include "net.h"

/* 7f1a0000-6e69-4354-8972-6f7348616d00 — "nicTirosHam", the characteristics …01 to …06 */
#define UUID(n) BLE_UUID128_DECLARE(0x00, 0x6d, 0x61, 0x48, 0x73, 0x6f, 0x72, 0x89, 0x54, 0x43, 0x69, 0x6e, n, 0x00, 0x1a, 0x7f)

static char nonce[33], ssid[33], pass[65];
static int authed;
static uint8_t own_addr_type;

static int access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *c, void *arg)
{
	int which = (int)(intptr_t)arg;
	char buf[80];
	uint16_t n = 0;
	(void)conn; (void)attr;

	if (c->op == BLE_GATT_ACCESS_OP_READ_CHR) {
		if (which == 1) {
			uint8_t b[16];
			esp_fill_random(b, sizeof(b));
			for (int i = 0; i < 16; i++) sprintf(nonce + 2 * i, "%02x", b[i]);
			authed = !g_keep.pw_sha[0];
			return os_mbuf_append(c->om, nonce, 32);
		}
		if (which == 6) {
			snprintf(buf, sizeof(buf), "%s ham.local", net_ip()[0] ? net_ip() : "-");
			return os_mbuf_append(c->om, buf, strlen(buf));
		}
		return BLE_ATT_ERR_READ_NOT_PERMITTED;
	}
	if (ble_hs_mbuf_to_flat(c->om, buf, sizeof(buf) - 1, &n)) {
		return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
	}
	buf[n] = 0;
	if (which == 2) {
		char m[33 + 64], want[65];
		snprintf(m, sizeof(m), "%s%s", nonce, g_keep.pw_sha);
		sha256_hex(m, strlen(m), want);
		authed = nonce[0] && !strcmp(buf, want);
		nonce[0] = 0;                                 /* a nonce answers once */
		return authed ? 0 : BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
	}
	if (!authed && g_keep.pw_sha[0]) {
		return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
	}
	if (which == 3) {
		strncpy(ssid, buf, sizeof(ssid) - 1);
	} else if (which == 4) {
		strncpy(pass, buf, sizeof(pass) - 1);
	} else if (which == 5) {
		app_wifi(ssid, pass);
		memset(pass, 0, sizeof(pass));
	}
	return 0;
}

static const struct ble_gatt_svc_def svcs[] = {
	{ .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = UUID(0x00), .characteristics = (struct ble_gatt_chr_def[]) {
		{ .uuid = UUID(0x01), .access_cb = access, .arg = (void *)1, .flags = BLE_GATT_CHR_F_READ },
		{ .uuid = UUID(0x02), .access_cb = access, .arg = (void *)2, .flags = BLE_GATT_CHR_F_WRITE },
		{ .uuid = UUID(0x03), .access_cb = access, .arg = (void *)3, .flags = BLE_GATT_CHR_F_WRITE },
		{ .uuid = UUID(0x04), .access_cb = access, .arg = (void *)4, .flags = BLE_GATT_CHR_F_WRITE },
		{ .uuid = UUID(0x05), .access_cb = access, .arg = (void *)5, .flags = BLE_GATT_CHR_F_WRITE },
		{ .uuid = UUID(0x06), .access_cb = access, .arg = (void *)6, .flags = BLE_GATT_CHR_F_READ },
		{ 0 } } },
	{ 0 }
};

static int on_gap(struct ble_gap_event *e, void *arg);

static void advertise(void)
{
	struct ble_hs_adv_fields f = { 0 };
	struct ble_gap_adv_params p = { .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN };
	const char *name = ble_svc_gap_device_name();
	f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
	f.name = (uint8_t *)name;
	f.name_len = strlen(name);
	f.name_is_complete = 1;
	ble_gap_adv_set_fields(&f);
	ble_gap_adv_start(own_addr_type, 0, BLE_HS_FOREVER, &p, on_gap, 0);
}

static int on_gap(struct ble_gap_event *e, void *arg)
{
	(void)arg;
	if (e->type == BLE_GAP_EVENT_DISCONNECT || (e->type == BLE_GAP_EVENT_CONNECT && e->connect.status)) {
		authed = 0;
		advertise();
	}
	return 0;
}

static void on_sync(void)
{
	ble_hs_id_infer_auto(0, &own_addr_type);
	advertise();
}

static void host_task(void *arg)
{
	(void)arg;
	nimble_port_run();
	nimble_port_freertos_deinit();
}

int ble_start(void)
{
	static char name[16];
	if (nimble_port_init() != ESP_OK) {
		return -1;
	}
	ble_hs_cfg.sync_cb = on_sync;
	ble_svc_gap_init();
	ble_svc_gatt_init();
	ble_gatts_count_cfg(svcs);
	ble_gatts_add_svcs(svcs);
	snprintf(name, sizeof(name), "Ham %u", g_keep.set);
	ble_svc_gap_device_name_set(name);
	nimble_port_freertos_init(host_task);
	return 0;
}
