/* NIC-Tiros — Ham's networks: the USB cable's (Ham 192.168.7.1, the computer or the phone from .2,
 * by Ham's own DHCP) and the user's Wi-Fi as a station; ham.local by mDNS on both. */
#pragma once

int net_init(const char *ssid, const char *pass);
/* The network given joined, the one before left; 0 asked. */
int net_join(const char *ssid, const char *pass);
/* Ham's address on the Wi-Fi as text, "" none. */
const char *net_ip(void);
