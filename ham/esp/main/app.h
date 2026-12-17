/* NIC-Tiros — what Ham's parts share: the core under its lock, what is kept, a command queued. */
#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ham.h"
#include "store.h"

extern struct ham g_ham;
extern struct ham_keep g_keep;
extern SemaphoreHandle_t g_lock;

/* Queued for the radio's task; 0 queued, −1 not (a backup Ham, the queue full). */
int app_command(uint8_t target, uint8_t command, int has_arg, uint8_t arg);
/* A table to send whole to a unit (checked before by ham_table_check); 0 queued. */
int app_table(uint8_t target, const char *text, size_t len);
/* A unit forgotten until it is heard again (ham_forget); any Ham may forget. */
void app_forget(uint8_t unit);
/* The time on Ham's own line, ms. */
uint32_t app_ms(void);
/* The network given: kept and joined. */
void app_wifi(const char *ssid, const char *pass);
/* The page's password given as its SHA-256 (hex): allowed while none is kept, or by a token. */
void app_password(const char *sha_hex);

int web_start(void);
int ble_start(void);
int usb_start(void);
/* The lock's sums, shared by the page and Bluetooth: hex SHA-256 of a string. */
void sha256_hex(const char *s, size_t n, char out[65]);
