/* NIC-Tiros — ST's LSM6DSV320X on SPI: ±16 g, ±320 g and ±4000 °/s at once, all through its FIFO.
 * Registers from ST's register header (STMicroelectronics/lsm6dsv320x-pid, lsm6dsv320x_reg.h);
 * the sensitivities as RECORD.md has them: 0.488 mg, 10.417 mg, 140 mdps a step. */
#ifndef TIROS_LSM6DSV320X_H
#define TIROS_LSM6DSV320X_H
#include "bus.h"

#define IMU_WHO_AM_I 0x73u

enum imu_rate { IMU_480HZ = 0x8, IMU_960HZ = 0x9, IMU_1920HZ = 0xA, IMU_3840HZ = 0xB, IMU_7680HZ = 0xC };

enum imu_kind { IMU_ACC, IMU_ACC_HG, IMU_GYRO, IMU_TEMP, IMU_OTHER };
struct imu_sample { enum imu_kind kind; int16_t v[3]; };

/* Reset, check, set the ranges and one rate for all three, the FIFO in stream mode, its watermark
 * on INT1. 0 good, −1 no chip, −2 the bus. */
int imu_init(const struct bus *b, enum imu_rate rate, uint16_t watermark);
/* Everything in the FIFO, sample by sample; returns how many, −2 the bus. */
int imu_fifo(const struct bus *b, void (*take)(void *arg, const struct imu_sample *s), void *arg);
/* Power the parts down (the unit on, not ready). */
int imu_sleep(const struct bus *b);

#endif
