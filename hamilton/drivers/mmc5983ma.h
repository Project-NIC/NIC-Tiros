/* NIC-Tiros — Memsic's MMC5983MA on I2C (rev A): the field in 16 bits, 4096 counts a gauss —
 * 24.414 nT a step, the record's MAG — in continuous mode with its periodic SET. */
#ifndef TIROS_MMC5983MA_H
#define TIROS_MMC5983MA_H
#include "bus.h"

#define MAG_PRODUCT_ID 0x30u
#define MAG_ADDR 0x30u        /* 7-bit 0110000 */

/* Reset, check, 200 Hz bandwidth (4 ms), continuous at 200 Hz, a SET every 100 measurements.
 * 0 good, −1 no chip, −2 the bus. */
int mag_init(const struct bus *b);
/* The last field, signed around its null; 0 good. */
int mag_read(const struct bus *b, int16_t xyz[3]);
int mag_sleep(const struct bus *b);

#endif
