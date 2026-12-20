/* NIC-Tiros — Ham's networks (net.h). The cable's network as NIC-Strelka's lead: the address and
 * the DHCP server set before the host sees the link. The Wi-Fi joined with what Ham keeps, tried
 * again after a loss or a refusal: 5 s, doubling to 60. */
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/net/dhcpv4_server.h>
#include <zephyr/net/dns_sd.h>
#include <zephyr/net/net_event.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>
#include "net.h"

LOG_MODULE_REGISTER(net, LOG_LEVEL_INF);

#define LEAD_ADDR { { { 192, 168, 7, 1 } } }
#define LEAD_MASK { { { 255, 255, 255, 0 } } }
#define LEAD_POOL { { { 192, 168, 7, 2 } } }

/* the page found as ham.local and as a web service, port 80 */
DNS_SD_REGISTER_TCP_SERVICE(ham_http, CONFIG_NET_HOSTNAME, "_http", "local", DNS_SD_EMPTY_TXT,
			    80);

static struct net_if *lead, *wifi;
static struct net_mgmt_event_callback if_cb, wifi_cb, ip_cb;
static char ssid[33], pass[65], ip[16];
static int wifi_up;
static unsigned rejoin_s = 5;

static void join(void)
{
	struct wifi_connect_req_params p = { 0 };
	if (!wifi || !ssid[0]) {
		return;
	}
	p.ssid = (const uint8_t *)ssid;
	p.ssid_length = strlen(ssid);
	p.psk = (const uint8_t *)pass;
	p.psk_length = strlen(pass);
	p.security = pass[0] ? WIFI_SECURITY_TYPE_PSK : WIFI_SECURITY_TYPE_NONE;
	p.band = WIFI_FREQ_BAND_UNKNOWN;         /* 2.4 or 5 GHz, whichever the network has */
	p.channel = WIFI_CHANNEL_ANY;
	p.mfp = WIFI_MFP_OPTIONAL;
	p.timeout = SYS_FOREVER_MS;
	if (net_mgmt(NET_REQUEST_WIFI_CONNECT, wifi, &p, sizeof(p))) {
		LOG_WRN("the Wi-Fi not asked");
	}
}

static void rejoin_fn(struct k_work *w)
{
	ARG_UNUSED(w);
	if (!wifi_up) {
		join();
	}
}
static K_WORK_DELAYABLE_DEFINE(rejoin_work, rejoin_fn);

static void rejoin_later(void)
{
	k_work_reschedule(&rejoin_work, K_SECONDS(rejoin_s));
	rejoin_s = MIN(rejoin_s * 2, 60u);
}

static void lead_up(void)
{
	struct net_in_addr addr = LEAD_ADDR, mask = LEAD_MASK, pool = LEAD_POOL;
	static int served;
	if (served || !lead) {
		return;
	}
	if (!net_if_ipv4_addr_add(lead, &addr, NET_ADDR_MANUAL, 0)) {
		LOG_ERR("the cable's address did not take");
		return;
	}
	net_if_ipv4_set_netmask_by_addr(lead, &addr, &mask);
	if (net_dhcpv4_server_start(lead, &pool)) {
		LOG_ERR("the cable's DHCP server did not start");
		return;
	}
	served = 1;
}

static void on_if(struct net_mgmt_event_callback *cb, uint64_t ev, struct net_if *iface)
{
	ARG_UNUSED(cb);
	if (ev == NET_EVENT_IF_UP && iface == lead) {
		lead_up();
	}
}

static void on_wifi(struct net_mgmt_event_callback *cb, uint64_t ev, struct net_if *iface)
{
	const struct wifi_status *st = cb->info;
	if (ev == NET_EVENT_WIFI_CONNECT_RESULT) {
		wifi_up = st && st->status == 0;
		if (wifi_up) {
			rejoin_s = 5;
			net_dhcpv4_start(iface);
		} else {
			LOG_WRN("the Wi-Fi refused");
			rejoin_later();
		}
	} else if (ev == NET_EVENT_WIFI_DISCONNECT_RESULT) {
		wifi_up = 0;
		ip[0] = 0;
		net_dhcpv4_stop(iface);
		rejoin_later();                  /* the hotspot comes and goes: try again, always */
	}
}

static void on_ip(struct net_mgmt_event_callback *cb, uint64_t ev, struct net_if *iface)
{
	ARG_UNUSED(cb);
	if (ev == NET_EVENT_IPV4_ADDR_ADD && iface == wifi) {
		struct net_if_ipv4 *v4 = iface->config.ip.ipv4;
		for (int i = 0; v4 && i < NET_IF_MAX_IPV4_ADDR; i++) {
			if (v4->unicast[i].ipv4.is_used) {
				net_addr_ntop(NET_AF_INET, &v4->unicast[i].ipv4.address.in_addr, ip,
					      sizeof(ip));
				LOG_INF("joined: %s, ham.local", ip);
				break;
			}
		}
	}
}

int net_init(const char *s, const char *p)
{
	lead = net_if_lookup_by_dev(DEVICE_DT_GET(DT_NODELABEL(cdc_ncm_eth0)));
	wifi = net_if_get_first_wifi();
	net_mgmt_init_event_callback(&if_cb, on_if, NET_EVENT_IF_UP);
	net_mgmt_add_event_callback(&if_cb);
	net_mgmt_init_event_callback(&wifi_cb, on_wifi,
				     NET_EVENT_WIFI_CONNECT_RESULT | NET_EVENT_WIFI_DISCONNECT_RESULT);
	net_mgmt_add_event_callback(&wifi_cb);
	net_mgmt_init_event_callback(&ip_cb, on_ip, NET_EVENT_IPV4_ADDR_ADD);
	net_mgmt_add_event_callback(&ip_cb);
	lead_up();
	return net_join(s, p);
}

int net_join(const char *s, const char *p)
{
	if (!s || !s[0]) {
		return -1;
	}
	snprintf(ssid, sizeof(ssid), "%s", s);
	snprintf(pass, sizeof(pass), "%s", p ? p : "");
	if (wifi && wifi_up) {
		/* left first: the disconnect's event joins the new one */
		rejoin_s = 1;
		return net_mgmt(NET_REQUEST_WIFI_DISCONNECT, wifi, NULL, 0);
	}
	join();
	return 0;
}

const char *net_ip(void)
{
	return ip;
}
