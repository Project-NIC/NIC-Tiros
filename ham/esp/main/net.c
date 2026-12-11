/* NIC-Tiros — Ham's Wi-Fi as a station on the user's network, and mDNS. */
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "net.h"

static const char *TAG = "net";
static char ip[16];

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
	(void)arg;
	if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
		esp_wifi_connect();
	} else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
		ip[0] = 0;
		esp_wifi_connect();                 /* the hotspot comes and goes: try again, always */
	} else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
		ip_event_got_ip_t *e = data;
		esp_ip4addr_ntoa(&e->ip_info.ip, ip, sizeof(ip));
		ESP_LOGI(TAG, "joined: %s, ham.local", ip);
	}
}

int net_join(const char *ssid, const char *pass)
{
	wifi_config_t c = { 0 };
	if (!ssid || !ssid[0]) {
		return -1;
	}
	strncpy((char *)c.sta.ssid, ssid, sizeof(c.sta.ssid));
	strncpy((char *)c.sta.password, pass, sizeof(c.sta.password));
	c.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
	esp_wifi_disconnect();
	esp_wifi_set_config(WIFI_IF_STA, &c);
	return esp_wifi_connect() == ESP_OK ? 0 : -1;
}

int net_init(const char *ssid, const char *pass)
{
	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

	esp_netif_init();
	esp_event_loop_create_default();
	esp_netif_create_default_wifi_sta();
	esp_wifi_init(&cfg);
	esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, 0);
	esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, 0);
	esp_wifi_set_mode(WIFI_MODE_STA);
	esp_wifi_set_ps(WIFI_PS_MIN_MODEM);         /* the radio shares the antenna's time with Bluetooth */
	esp_wifi_start();
	if (ssid && ssid[0]) {
		net_join(ssid, pass);
	}
	mdns_init();
	mdns_hostname_set("ham");
	mdns_instance_name_set("NIC-Tiros Ham");
	mdns_service_add(0, "_http", "_tcp", 80, 0, 0);
	return 0;
}

const char *net_ip(void)
{
	return ip;
}
