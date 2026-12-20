/* NIC-Tiros — what Ham keeps, in the settings: the set and its key (drawn at the first start), its
 * own count, the network's name and password, the page's password (its SHA-256). Ham keeps no log
 * of frames: they go to the page as they come. The one exception is a buffer, a trial, off at
 * every start, switched on from the page: the latest frames' lines in 256 kB of the RRAM, for the
 * page to read after a while away. */
#pragma once
#include <stddef.h>
#include <stdint.h>

struct ham_keep {
	uint16_t set;
	uint8_t key[16];
	uint8_t me;              /* 64 the master, 65–67 */
	uint32_t count;
	char ssid[33], pass[65];
	char pw_sha[65];         /* hex, "" none yet: the page asks for one first */
};

int store_init(struct ham_keep *k);
int store_save(const struct ham_keep *k);
/* The count kept ahead in steps of 64, so a restart never repeats one (as LoRaWAN's). */
void store_count(struct ham_keep *k, uint32_t now);

/* The buffer: on or off (off at every start), a line added, the lines read oldest first. */
void buffer_on(int on);
int buffer_is_on(void);
void buffer_add(const char *line, size_t len);
typedef int (*buffer_out)(void *ctx, const char *p, size_t n);   /* non-zero: stop */
void buffer_read(buffer_out out, void *ctx);
