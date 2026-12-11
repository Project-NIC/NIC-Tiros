/* NIC-Tiros — ST's LSM6DSV320X, as lsm6dsv320x.h sets it out. */
#include "lsm6dsv320x.h"

#define FUNC_CFG_ACCESS 0x01
#define FIFO_CTRL1 0x07      /* watermark [7:0] */
#define FIFO_CTRL2 0x08      /* bit 0: watermark [8] */
#define FIFO_CTRL3 0x09      /* bdr_xl [3:0], bdr_gy [7:4] */
#define FIFO_CTRL4 0x0A      /* fifo_mode [2:0]: 6 stream */
#define COUNTER_BDR_REG1 0x0B /* bit 3: xl_hg_batch_en */
#define INT1_CTRL 0x0D       /* bit 3: int1_fifo_th */
#define WHO_AM_I 0x0F
#define CTRL1 0x10           /* odr_xl [3:0], op_mode_xl [6:4] */
#define CTRL2 0x11           /* odr_g [3:0], op_mode_g [6:4] */
#define CTRL3 0x12           /* bit 0 sw_reset, bit 2 if_inc, bit 6 bdu */
#define CTRL6 0x15           /* fs_g [2:0]: 5 ±4000 dps */
#define CTRL8 0x17           /* fs_xl [1:0]: 3 ±16 g */
#define FIFO_STATUS1 0x1B    /* diff_fifo [7:0] */
#define FIFO_STATUS2 0x1C    /* bit 0 diff_fifo [8] */
#define CTRL1_XL_HG 0x4E     /* fs_xl_hg [2:0]: 4 ±320 g; odr_xl_hg [5:3]; bit 7 xl_hg_regout_en */
#define FIFO_DATA_OUT_TAG 0x78

/* the high-g channel's rates are its own codes: 480 Hz 3 … 7680 Hz 7 */
static uint8_t hg_rate(enum imu_rate r)
{
	return (uint8_t)(r - IMU_480HZ + 3);
}

int imu_init(const struct bus *b, enum imu_rate rate, uint16_t watermark)
{
	uint8_t id = 0, v = 0;

	if (bus_get(b, WHO_AM_I, &id)) {
		return -2;
	}
	if (id != IMU_WHO_AM_I) {
		return -1;
	}
	bus_put(b, CTRL3, 0x01);                        /* software reset */
	for (int i = 0; i < 10; i++) {
		b->sleep_ms(1);
		if (!bus_get(b, CTRL3, &v) && !(v & 0x01)) {
			break;
		}
	}
	int e = bus_put(b, CTRL3, 0x44)                 /* bdu, if_inc */
		| bus_put(b, CTRL8, 0x03)               /* ±16 g */
		| bus_put(b, CTRL6, 0x05)               /* ±4000 dps */
		| bus_put(b, CTRL1_XL_HG, (uint8_t)(0x80 | hg_rate(rate) << 3 | 0x04))   /* ±320 g, its rate, on */
		| bus_put(b, FIFO_CTRL1, (uint8_t)watermark)
		| bus_put(b, FIFO_CTRL2, (uint8_t)((watermark >> 8) & 1))
		| bus_put(b, FIFO_CTRL3, (uint8_t)(rate | rate << 4))
		| bus_put(b, COUNTER_BDR_REG1, 0x08)    /* the high-g channel into the FIFO */
		| bus_put(b, FIFO_CTRL4, 0x06)          /* stream */
		| bus_put(b, INT1_CTRL, 0x08)           /* the watermark on INT1 */
		| bus_put(b, CTRL1, (uint8_t)rate)      /* high-performance mode (0), the rate */
		| bus_put(b, CTRL2, (uint8_t)rate);
	return e ? -2 : 0;
}

int imu_fifo(const struct bus *b, void (*take)(void *arg, const struct imu_sample *s), void *arg)
{
	uint8_t st[2], w[7];
	int n, i;

	if (b->read(b->ctx, FIFO_STATUS1, st, 2)) {
		return -2;
	}
	n = st[0] | (st[1] & 1) << 8;
	for (i = 0; i < n; i++) {
		struct imu_sample s;
		if (b->read(b->ctx, FIFO_DATA_OUT_TAG, w, 7)) {
			return -2;
		}
		switch (w[0] >> 3) {                        /* the tag: bits 7–3 */
		case 0x02: s.kind = IMU_ACC; break;
		case 0x1D: s.kind = IMU_ACC_HG; break;
		case 0x01: s.kind = IMU_GYRO; break;
		case 0x03: s.kind = IMU_TEMP; break;
		default: s.kind = IMU_OTHER; break;
		}
		for (int k = 0; k < 3; k++) {
			s.v[k] = (int16_t)(w[1 + 2 * k] | w[2 + 2 * k] << 8);
		}
		take(arg, &s);
	}
	return n;
}

int imu_sleep(const struct bus *b)
{
	return bus_put(b, CTRL1, 0) | bus_put(b, CTRL2, 0) | bus_put(b, CTRL1_XL_HG, 0) ? -2 : 0;
}
