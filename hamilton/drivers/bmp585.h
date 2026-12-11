/* NIC-Tiros — Bosch's BMP585 on I2C (BST-BMP585-DS003): the pressure in 1/64 Pa — the record's
 * PRESS as it is — and the temperature in 1/65536 °C, from its 24-bit registers 0x1D–0x22. */
#ifndef TIROS_BMP585_H
#define TIROS_BMP585_H
#include "bus.h"

#define BARO_CHIP_ID 0x51u

/* Reset, check, pressure ×4 and temperature ×1 oversampled (0.41 Pa RMS, Table 9), the IIR off, in
 * continuous mode (non-stop, §4.3.6). 0 good, −1 no chip, −2 the bus. */
int baro_init(const struct bus *b);
/* The last measurement: 0 good. */
int baro_read(const struct bus *b, int32_t *press_64pa, int32_t *temp_q16);
/* Standby, deep standby left disabled for a quick start. */
int baro_sleep(const struct bus *b);

#endif
