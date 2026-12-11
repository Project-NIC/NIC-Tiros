/* NIC-Tiros — Ham on the user's network (ham/README.md): it joins the network it was given, found as
 * ham.local (mDNS); its address told to the page and over Bluetooth. */
#pragma once
int net_init(const char *ssid, const char *pass);
int net_join(const char *ssid, const char *pass);
/* "192.168.1.23", or "" while not joined. */
const char *net_ip(void);
