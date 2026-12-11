/* NIC-Tiros — Ham on the USB cable as a network adapter (CDC-NCM, as NIC-Strelka's Povodok):
 * Ham 192.168.7.1, the phone or computer given an address by Ham's DHCP; the page and its API
 * over the cable as over Wi-Fi, ham.local on both — the Wi-Fi's name and password given there.
 * TinyUSB takes the S3's USB from its serial-JTAG: a new firmware goes in with BOOT held. */
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "mdns.h"
#include "tinyusb.h"
#include "tinyusb_net.h"
#include "app.h"

static const char *TAG = "usb";
static esp_netif_t *usb_netif;

static esp_err_t to_host(void *h, void *buffer, size_t len)
{
	(void)h;
	return tinyusb_net_send_sync(buffer, (uint16_t)len, 0, pdMS_TO_TICKS(100));
}

static void free_rx(void *h, void *buffer)
{
	(void)h;
	free(buffer);
}

static esp_err_t from_host(void *buffer, uint16_t len, void *ctx)
{
	(void)ctx;
	void *copy = malloc(len);
	if (!copy || !usb_netif) {
		free(copy);
		return ESP_ERR_NO_MEM;
	}
	memcpy(copy, buffer, len);
	return esp_netif_receive(usb_netif, copy, len, 0);
}

int usb_start(void)
{
	uint8_t mac[6], host[6];
	const tinyusb_config_t tusb = { 0 };          /* the default descriptors, NCM by Kconfig */
	esp_netif_ip_info_t ip = { .ip.addr = ESP_IP4TOADDR(192, 168, 7, 1), .netmask.addr = ESP_IP4TOADDR(255, 255, 255, 0),
				   .gw.addr = ESP_IP4TOADDR(192, 168, 7, 1) };
	esp_netif_inherent_config_t base = { .flags = ESP_NETIF_DHCP_SERVER | ESP_NETIF_FLAG_AUTOUP, .ip_info = &ip,
					     .if_key = "USB_NCM", .if_desc = "ham usb", .route_prio = 10 };
	esp_netif_driver_ifconfig_t drv = { .handle = (void *)1, .transmit = to_host, .driver_free_rx_buffer = free_rx };
	esp_netif_config_t cfg = { .base = &base, .driver = &drv, .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH };

	esp_read_mac(mac, ESP_MAC_ETH);
	memcpy(host, mac, 6);
	host[0] |= 0x02;                               /* the host's side: locally administered */
	host[5] ^= 0x01;
	memcpy(base.mac, mac, 6);
	usb_netif = esp_netif_new(&cfg);
	if (!usb_netif) {
		return -1;
	}
	esp_netif_action_start(usb_netif, 0, 0, 0);
	esp_netif_action_connected(usb_netif, 0, 0, 0);

	tinyusb_net_config_t net = { .on_recv_callback = from_host };
	memcpy(net.mac_addr, host, 6);
	if (tinyusb_driver_install(&tusb) != ESP_OK || tinyusb_net_init(TINYUSB_USBDEV_0, &net) != ESP_OK) {
		ESP_LOGE(TAG, "no USB network");
		return -1;
	}
	mdns_register_netif(usb_netif);
	mdns_netif_action(usb_netif, MDNS_EVENT_ENABLE_IP4);
	ESP_LOGI(TAG, "on the cable: 192.168.7.1");
	return 0;
}
