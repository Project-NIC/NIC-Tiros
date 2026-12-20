/* NIC-Tiros — Ham's Wi-Fi given over Bluetooth LE (ham/README.md): one GATT service, advertised as
 * "Ham <set>". Read the nonce, write the answer (SHA-256 of the nonce and the page's password's
 * SHA-256, hex) — then the network's name and password, and "apply"; read Ham's address back.
 * While no password is kept, the answer is not asked. One connection at a time. */
#include <stdio.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include "app.h"
#include "net.h"

/* 7f1a0000-6e69-4354-8972-6f7348616d00 — "nicTirosHam", the characteristics …01 to …06 */
#define HAM_UUID(n) BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x7f1a0000 | (n), 0x6e69, 0x4354, \
							     0x8972, 0x6f7348616d00))

static char nonce[33], ssid[33], pass[65], name[16];
static int authed;

static ssize_t rd(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf, uint16_t len,
		  uint16_t offset)
{
	static char addr[40];
	if (attr->user_data == (void *)1) {
		if (offset == 0) {           /* a new nonce at each read; its rest read by offset */
			random_hex(nonce);
			authed = !g_keep.pw_sha[0];
		}
		return bt_gatt_attr_read(conn, attr, buf, len, offset, nonce, 32);
	}
	if (offset == 0) {
		snprintf(addr, sizeof(addr), "%s ham.local", net_ip()[0] ? net_ip() : "-");
	}
	return bt_gatt_attr_read(conn, attr, buf, len, offset, addr, strlen(addr));
}

static ssize_t wr(struct bt_conn *conn, const struct bt_gatt_attr *attr, const void *buf,
		  uint16_t len, uint16_t offset, uint8_t flags)
{
	int which = (int)(intptr_t)attr->user_data;
	char v[80];
	ARG_UNUSED(conn);
	ARG_UNUSED(flags);
	if (offset || len >= sizeof(v)) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}
	memcpy(v, buf, len);
	v[len] = 0;
	if (which == 2) {
		char m[33 + 65], want[65];
		snprintf(m, sizeof(m), "%s%s", nonce, g_keep.pw_sha);
		sha256_hex(m, strlen(m), want);
		authed = nonce[0] && !strcmp(v, want);
		nonce[0] = 0;                /* a nonce answers once */
		return authed ? len : BT_GATT_ERR(BT_ATT_ERR_AUTHENTICATION);
	}
	if (!authed && g_keep.pw_sha[0]) {
		return BT_GATT_ERR(BT_ATT_ERR_AUTHENTICATION);
	}
	if (which == 3) {
		snprintf(ssid, sizeof(ssid), "%.32s", v);
	} else if (which == 4) {
		snprintf(pass, sizeof(pass), "%.64s", v);
	} else if (which == 5) {
		app_wifi(ssid, pass);
		memset(pass, 0, sizeof(pass));
	}
	return len;
}

#define RD(n) BT_GATT_CHARACTERISTIC(HAM_UUID(n), BT_GATT_CHRC_READ, BT_GATT_PERM_READ, rd, NULL, \
				    (void *)(n))
#define WR(n) BT_GATT_CHARACTERISTIC(HAM_UUID(n), BT_GATT_CHRC_WRITE, BT_GATT_PERM_WRITE, NULL, wr, \
				    (void *)(n))
BT_GATT_SERVICE_DEFINE(ham_svc,
	BT_GATT_PRIMARY_SERVICE(HAM_UUID(0x00)),
	RD(1), WR(2), WR(3), WR(4), WR(5), RD(6),
);

static void advertise(struct k_work *w)
{
	const struct bt_data ad[] = {
		BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
		BT_DATA(BT_DATA_NAME_COMPLETE, name, strlen(name)),
	};
	ARG_UNUSED(w);
	bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), NULL, 0);
}
static K_WORK_DEFINE(adv_work, advertise);

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(reason);
	authed = 0;
	memset(pass, 0, sizeof(pass));
}

static void recycled(void)
{
	k_work_submit(&adv_work);        /* the connection's object free: advertised again */
}

BT_CONN_CB_DEFINE(ham_conn) = {
	.disconnected = disconnected,
	.recycled = recycled,
};

int ble_start(void)
{
	int rc = bt_enable(NULL);
	if (rc) {
		return rc;
	}
	snprintf(name, sizeof(name), "Ham %u", g_keep.set);
	bt_set_name(name);
	k_work_submit(&adv_work);
	return 0;
}
