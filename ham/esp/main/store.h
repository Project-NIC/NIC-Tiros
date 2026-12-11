/* NIC-Tiros — what Ham keeps: the set and its key (drawn at the first start), its own count, the
 * network's name and password, the page's password (its SHA-256), in NVS; its log of every frame
 * heard on the flash's FAT partition, `/log/HAM.LOG`. */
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
void store_log(const char *line, size_t len);
#define STORE_LOG_PATH "/log/HAM.LOG"
