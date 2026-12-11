/* NIC-Tiros — the unit's power: how it started and how it goes off (hamilton/README.md, *The power, the
 * magnet and the light*). Off is the PMIC's ship mode; the magnet or the cable brings the board
 * back as from power-on, and this start then decides: switched on — the magnet still there, or
 * a restart the unit did not ask to be off by — or not. On the cable the unit is the disk, a run
 * of its own, whether switched on or not; off it and not switched on, ship mode again.
 * Not run on hardware: the kit decides it. */
#ifndef TIROS_POWER_H
#define TIROS_POWER_H

#include <stdbool.h>
#include <stdint.h>
#include <zephyr/toolchain.h>

enum power_run {
	RUN_ON,                  /* the unit: its sensors, its radio, its record */
	RUN_DISK,                /* on the cable: the disk, the charge, the magnet */
};

/* The boot log's step: the PMIC up, its own reset cause read and cleared (FFh left when it does
 * not answer), the memory's rail on, the cell read. */
int power_start(uint8_t *cause, uint16_t *cell_mv);

/* After power_start, the gauge and the light: how this start goes on, by the processor's reset
 * cause (RESETREAS), the mark the run before left, the magnet and the cable. Does not return
 * for a unit not switched on and off the cable: ship mode, the record's end `not_on`. With no
 * PMIC answering — the development kit alone — the unit runs as it is. */
enum power_run power_decide(uint16_t reset);

bool power_switched(void);               /* switched on: stays on when the cable leaves */
void power_switch(bool on);              /* in the disk's run, by the magnet */

int power_memory(bool on);               /* the memory's regulator; on, its start waited */
int power_parts(void);                   /* the sensors' rail on */
void power_sensors_off(void);            /* … and off */
int power_gnss(void);                    /* the GNSS's rail on */
void power_gnss_off(void);               /* … and off */
void power_parts_off(void);              /* both off, whatever the run before left */
void power_cell_kind(bool lipo);         /* the charge's end by the table's CELL */

void power_keep(void);                   /* the gauge's state kept now; once an hour */

/* Off, the record and the boot log's record closed by the caller first: the gauge's state kept,
 * the light dark, ship mode — ten tries a second apart, then the processor's own System OFF.
 * With the cable in, never ship mode (nPM1300 product specification v1.1, 7.4): a restart into
 * the disk's run, switched off. */
FUNC_NORETURN void power_off(void);

/* A restart on purpose, the boot log's record closed by the caller first and the gauge's state
 * kept by it, power_keep — not after the factory settings, which forget it: switched on after
 * it, or off — on the cable the disk's run, not switched on; off it, ship mode. */
FUNC_NORETURN void power_restart(bool on);

#endif
