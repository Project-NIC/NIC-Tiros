/* NIC-Tiros — what Ham's parts share: the core under its lock, what is kept, a command queued. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <zephyr/kernel.h>
#include "ham.h"
#include "seal.h"
#include "store.h"

extern struct ham g_ham;
extern struct ham_keep g_keep;
extern struct k_mutex g_lock;

/* Queued for radio B's thread; 0 queued, −1 not (a backup Ham, the queue full). */
int app_command(uint8_t target, uint8_t command, int has_arg, uint8_t arg);
/* A table to send whole to a unit (checked before by ham_table_check); 0 queued, −2 the unit flying
 * or landed (a table goes to a unit on the pad alone: disarm it first). */
int app_table(uint8_t target, const char *text, size_t len);
/* A frame of SMP relayed to a unit on the pad and its answer waited for, 3 s at most (RADIO.md, 7):
 * the answer's length; −1 not sent (a backup Ham, Ham refused it), −2 the unit flying or landed,
 * −3 the unit refused it (not on, or on channel A), −4 no answer, −5 Ham too far for it. */
int app_smp(uint8_t target, const uint8_t *frame, size_t len, uint8_t *answer, size_t cap);
/* A unit forgotten until it is heard again (ham_forget); any Ham may forget. */
void app_forget(uint8_t unit);
/* The time on Ham's own line, ms. */
uint32_t app_ms(void);
/* The network given: kept and joined. */
void app_wifi(const char *ssid, const char *pass);
/* The page's password given as its SHA-256 (hex): allowed while none is kept, or by a token. */
void app_password(const char *sha_hex);
/* Ham's own cell for the page: its volts and whether it charges; 0 read, −1 not. */
int app_cell(float *volts, int *charging);

int web_start(void);
int ble_start(void);
int usb_start(void);

/* PSA on the CRACEN: seal.h's ccm_fn, SHA-256 as hex, the random. */
int ccm_psa(const uint8_t key[16], const uint8_t nonce[NONCE_LEN], const uint8_t *aad, size_t aad_len,
	    const uint8_t *in, uint8_t *out, size_t len, uint8_t tag[4], int encrypt);
void sha256_hex(const char *s, size_t n, char out[65]);
void random_bytes(void *p, size_t n);
void random_hex(char out[33]);   /* 16 random bytes as 32 hex digits */
