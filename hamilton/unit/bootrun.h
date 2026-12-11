/* NIC-Tiros — a run's end, written into its record by the start after it (BOOTLOG.md; NIC-SDK's
 * BOOTLOG.md, *Closed by the next start*). What a reset leaves of the run before, on the
 * nRF54LM20A (datasheet v1.0, Table 22): a soft reset leaves RAM, so the last words the fault
 * handler wrote there; a watchdog's and a pin's reset clear RAM and leave RESETREAS and the
 * retained register, so the cause and the phase; a power-off leaves nothing. */
#ifndef TIROS_BOOTRUN_H
#define TIROS_BOOTRUN_H
#include "bootlog.h"

/* RESET.RESETREAS's bits that end a run (nRF54LM20A datasheet v1.0, 5.8.11.1) */
#define RESET_PIN    (1u << 0)
#define RESET_DOGS   (3u << 1)          /* DOG0, DOG1 */
#define RESET_CTRLAP (7u << 3)          /* the debugger's soft, hard and pin reset */
#define RESET_SOFT   (1u << 6)
#define RESET_LOCKUP (1u << 7)

/* A run's last words, left in RAM that is not cleared at a start. */
struct last_words {
	uint32_t mark;                  /* WORDS_MARK */
	uint32_t number;                /* the start whose run they end */
	uint32_t pc;                    /* a fault's address; 0 none */
	uint32_t ran_s;                 /* the run's length */
	uint8_t end, fatal, phase, zero;
	uint32_t crc;                   /* CRC-32 of the 20 B before */
};
#define WORDS_MARK 0x54495253u

void words_leave(struct last_words *w, uint32_t number, uint8_t end, uint8_t fatal, uint32_t pc,
		 uint8_t phase, uint32_t ran_s);
bool words_good(const struct last_words *w);

/* The phase in the retained register's 8 bits; 0 nothing kept. */
#define PHASE_KEPT 0x80u
static inline uint8_t phase_keep(unsigned phase) { return (uint8_t)(PHASE_KEPT | (phase & 7u)); }

/* The record of the run before start `number`, closed: the step a start not whole stopped in
 * marked no answer in time; its end from its last words, else from this start's cause — a
 * watchdog, a lockup (a fault), a restart — with the phase kept. A record that is not the run
 * before, or that its own run closed, is left. Returns true when the record changed. */
bool boot_close(struct bootlog *run, uint32_t number, uint16_t reset, const struct last_words *w,
		uint8_t kept);

#endif
