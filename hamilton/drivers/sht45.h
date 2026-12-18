/* NIC-Tiros — Sensirion's SHT45 on I2C (SHT4x datasheet V7.3): a measurement asked, read 8.3 ms
 * later, each word checked by its CRC-8 (0x31, from 0xFF); its heater against creep in cloud. */
#ifndef TIROS_SHT45_H
#define TIROS_SHT45_H
#include "bus.h"

#define SHT_ADDR 0x44u
#define SHT_MEASURE 0xFDu      /* high repeatability, 8.3 ms at most */
#define SHT_SERIAL 0x89u       /* its serial number: two words, each with its CRC, as a reading */
/* the heater at 110 mW for 1 s, 55 mA at most (V7.3, the supply current): the sensors share the
 * PMIC's load switch of 100 mA, which the 200 mW step, 100 mA at most, would fill alone */
#define SHT_HEAT_110MW_1S 0x2Fu

uint8_t sht_crc(const uint8_t *d, size_t n);
/* Ask: 0 good. */
int sht_start(const struct bus *b, uint8_t cmd);
/* Read what was asked: the temperature in 0.01 °C, the humidity in 0.01 %RH (−6 to 119 % as the
 * formula gives, clipped by the caller); 0 good, −1 a CRC fails or not ready, −2 the bus. */
int sht_read(const struct bus *b, int16_t *t_cc, int16_t *rh_c);

#endif
