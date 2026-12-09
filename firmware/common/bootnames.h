/* NIC-Tiros — Hamilton's names for the boot log (BOOTLOG.md). The record of 64 B and its line of
 * text are NIC-SDK's, bootlog/bootlog.h, the same in every unit; a unit gives its names: its
 * steps, its reset register's and its PMIC's bits, its fatal reasons, and its own byte — the
 * flight's phase. */
#ifndef TIROS_BOOTNAMES_H
#define TIROS_BOOTNAMES_H
#include "bootlog.h"

/* the steps of a start, in the order main takes them */
enum boot_step { STEP_CLOCKS, STEP_POWER, STEP_SETTINGS, STEP_CARD, STEP_FS, STEP_MOTION, STEP_BARO,
		 STEP_MAG, STEP_HUMIDITY, STEP_GNSS, STEP_RADIO, STEP_USB };

#define BOOT_LINE_MAX 640u              /* a line's room: the most NIC-SDK's page gives one */

extern const struct bootlog_names hamilton_boot_names;

/* Records as a unit holds or sends them, n of them, the newest first, as BOOT.LOG's text: a start
 * a line, the oldest first, a record whose CRC fails left out. running: the newest one's run is
 * not over, its end not written. Each line is handed to put with its length; returns the lines
 * written, or −1 when put returned other than 0. */
int hamilton_boot_text(const uint8_t *recs, unsigned n, bool running,
		       int (*put)(void *ctx, const char *line, size_t len), void *ctx);

#endif
