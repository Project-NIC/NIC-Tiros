/* NIC-Tiros — Hamilton on a unit (hamilton/README.md): the sensors read, laid on the record's grids in
 * the GNSS's time and written as Tiros's MUF profile, file per phase; the unit's logic ticked at
 * 1 kHz; the radio listened to and sent on; the power, the magnet and the light; on the cable the
 * disk, a run of its own. Glue only — the logic is unit.c, timeline.c, the drivers and NIC-Tiros's
 * common core, all tested on a computer. */
#include <math.h>
#include <string.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device.h>
#include <zephyr/usb/usbd.h>
#include <zephyr/usb/class/usbd_msc.h>
#include "bmp585.h"
#include "bootnames.h"
#include "gauge.h"
#include "glue.h"
#include "light.h"
#include "lsm6dsv320x.h"
#include "magnet.h"
#include "mmc5983ma.h"
#include "pmic.h"
#include "power.h"
#include "record.h"
#include "sht45.h"
#include "smp_radio.h"
#include "timeline.h"
#include "unit.h"

LOG_MODULE_REGISTER(hamilton, LOG_LEVEL_INF);

/* ---- the parts ---- */
static const struct spi_dt_spec imu_spec = SPI_DT_SPEC_GET(DT_NODELABEL(imu), SPI_WORD_SET(8) | SPI_TRANSFER_MSB | SPI_MODE_CPOL | SPI_MODE_CPHA);
static const struct i2c_dt_spec baro_spec = I2C_DT_SPEC_GET(DT_NODELABEL(baro));
static const struct i2c_dt_spec mag_spec = I2C_DT_SPEC_GET(DT_NODELABEL(mag));
static const struct i2c_dt_spec air_spec = I2C_DT_SPEC_GET(DT_NODELABEL(air));
static const struct gpio_dt_spec imu_int = GPIO_DT_SPEC_GET(DT_NODELABEL(imu_int1), gpios);
static struct bus imu, baro, mag, air;

/* ---- the state ---- */
static struct keep keep;
static struct unit unit;
static struct sx sx;
static struct clockfit clk;
static struct muf_writer w;
static int recording;
static uint32_t rec_hz = 1000;
static struct grid g_acc, g_hg, g_gyro, g_mag, g_press;
static K_MUTEX_DEFINE(radio_lock);
static K_MUTEX_DEFINE(rec_lock);
static K_MUTEX_DEFINE(unit_lock);            /* the unit's logic: the tick's and the radio's threads */
static K_SEM_DEFINE(imu_sem, 0, 1);
static struct gpio_callback imu_cb;

/* the last values, for the unit's tick and the slow streams */
static volatile float last_acc_g = 1.0f, last_height = NAN;
static volatile int32_t last_press;
static int32_t ground_press;
static volatile int16_t last_roll, last_imu_t;
static volatile uint16_t cell_mv = 3300;
static volatile int cell_low;             /* the cell empty: under CELL_END_MV for 10 s */
static volatile uint8_t off_end;          /* the machine went off: the boot log's end of the run */
static volatile int magnet_off;           /* the magnet held 6 s and let go */
static volatile uint32_t utc_at_start;    /* the start in UTC, s since 1970, once the GNSS gives it */
static volatile uint32_t usb_at, usb_listed;   /* USB switched on; ms after it, a host listed the unit */
static volatile int8_t last_rssi = -128;  /* Ham's last signal, -128 none */
static struct { uint32_t utc; uint64_t step; int32_t ns; } tie;   /* the last pulse, on the grid */
static struct unit_in pending_fix;
static volatile int fix_ready;
static uint64_t utc_s0;                   /* the session's start in UTC, s; 0 not yet known */
static uint64_t utc0_us;                  /* the same, µs since 1970 */
static uint64_t file_step0;               /* the open file's step 0 on the session's grid */
static unsigned file_letter, rolled;      /* the open file's letter; the files a full room began */

static double now_s(void) { return clock_s(&clk, k_cycle_get_64()); }
static uint32_t now_ms(void) { return k_uptime_get_32(); }

/* ---- the files: each in its room, cut after its end; a full room goes on in the next ---- */
static int64_t days_1970(int y, int m, int d)      /* a civil date's days since 1970-01-01 */
{
	y -= m <= 2;
	int64_t era = (y >= 0 ? y : y - 399) / 400;
	int64_t yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

static void file_begin(unsigned letter, uint64_t start_us)  /* under rec_lock */
{
	static const int32_t off[3] = { 0 }, mat[9] = { 1000000, 0, 0, 0, 1000000, 0, 0, 0, 1000000 };
	static char table[PIECES_MAX * PIECE_TEXT];
	char name[17];

	if (recfile_name(name, (uint16_t)keep.session, keep.number, letter)) {
		return;
	}
	uint32_t room = files_room();
	if (files_open(name, room)) {
		LOG_ERR("%s: not opened in a room of %u blocks", name, room);
		return;
	}
	settings_render(&unit.s, table, sizeof(table));
	file_letter = letter;
	recording = !rec_begin(&w, files_block, NULL, (uint16_t)keep.session, keep.number, name, rec_hz,
			       start_us, table, off, mat, room ? files_place : NULL, room);
}

static void file_end(uint8_t why)                    /* under rec_lock */
{
	uint32_t blocks = rec_end(&w, why);

	if (!blocks || (w.room && files_cut(rec_mirror_from(&w), rec_mirror_to(&w), w.heads))) {
		LOG_ERR("file %u: not ended (%u)", file_letter, why);
	}
	files_close();
	recording = 0;
}

/* the room full: this file ended (18), the next begun at the step after its last */
static void room_check(void)                         /* under rec_lock */
{
	if (recording && rec_full(&w)) {
		uint64_t next = rec_next_start(&w);

		file_step0 += w.next_step[REC_FAST];
		file_end(18);
		rolled++;
		file_begin(file_letter + 1, next);
	}
}

/* ---- the fast stream: a step assembled from the five channels' grids ---- */
#define RING 64
static struct { uint64_t step; uint8_t have; struct rec_fast f; } ring[RING];

static void step_put(uint64_t step, int which, const double *v)
{
	k_mutex_lock(&rec_lock, K_FOREVER);
	__typeof__(ring[0]) *r = &ring[step % RING];
	if (r->step != step) {
		room_check();
		if (r->have && recording) {
			rec_fast(&w, &r->f);           /* an old step left incomplete: written as it is */
		}
		memset(r, 0, sizeof(*r));
		r->step = step;
	}
	switch (which) {
	case 0: for (int k = 0; k < 3; k++) r->f.acc[k] = (int16_t)lrint(v[k]); break;
	case 1: for (int k = 0; k < 3; k++) r->f.acc_hg[k] = (int16_t)lrint(v[k]); break;
	case 2: for (int k = 0; k < 3; k++) r->f.gyro[k] = (int16_t)lrint(v[k]); break;
	case 3: for (int k = 0; k < 3; k++) r->f.mag[k] = (int16_t)lrint(v[k]); break;
	case 4: r->f.press_64pa = (int32_t)lrint(v[0]); break;
	}
	r->have |= (uint8_t)(1u << which);
	if (r->have == 0x1F) {
		room_check();
		if (recording) {
			rec_fast(&w, &r->f);
		}
		r->have = 0;
	}
	k_mutex_unlock(&rec_lock);
}
static void put_acc(void *a, uint64_t s, const double *v) { (void)a; step_put(s, 0, v); }
static void put_hg(void *a, uint64_t s, const double *v) { (void)a; step_put(s, 1, v); }
static void put_gyro(void *a, uint64_t s, const double *v) { (void)a; step_put(s, 2, v); }
static void put_mag(void *a, uint64_t s, const double *v) { (void)a; step_put(s, 3, v); }
static void put_press(void *a, uint64_t s, const double *v) { (void)a; step_put(s, 4, v); }

static void grids_start(uint32_t hz)
{
	uint64_t first = (uint64_t)ceil(now_s() * hz);
	grid_start(&g_acc, hz, 1920, 3, first);
	grid_start(&g_hg, hz, 1920, 3, first);
	grid_start(&g_gyro, hz, 1920, 3, first);
	grid_start(&g_mag, hz, 200, 3, first);
	grid_start(&g_press, hz, 240, 1, first);
	memset(ring, 0, sizeof(ring));
	file_step0 = first;
	tie.utc = 0;                              /* a tie at the old rate is not this grid's */
}

/* ---- the motion sensor: its FIFO at the watermark; its samples timed by its measured rate ---- */
static double imu_t[3];                   /* per channel, the true time of its next sample */
static double imu_hz = 1920;

static void imu_take(void *arg, const struct imu_sample *s)
{
	double v[3] = { s->v[0], s->v[1], s->v[2] };
	(void)arg;
	if (s->kind == IMU_TEMP) {
		last_imu_t = s->v[0];
		return;
	}
	if (s->kind > IMU_GYRO) {
		return;
	}
	double t = imu_t[s->kind];
	imu_t[s->kind] += 1.0 / imu_hz;
	if (s->kind == IMU_ACC) {
		last_acc_g = sqrtf((float)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])) * 0.488e-3f;
		grid_push(&g_acc, t, v, put_acc, 0);
	} else if (s->kind == IMU_ACC_HG) {
		grid_push(&g_hg, t, v, put_hg, 0);
	} else {
		last_roll = (int16_t)lrint(v[2] * 0.140);
		grid_push(&g_gyro, t, v, put_gyro, 0);
	}
}

static void on_imu_int(const struct device *d, struct gpio_callback *cb, uint32_t pins)
{
	(void)d; (void)cb; (void)pins;
	k_sem_give(&imu_sem);
}

/* what the state wants running (the unit's parts, hamilton/README.md's states): told under the unit's
 * lock, followed by the sensors' thread and by the keeper */
static volatile int want_sensors = 1, want_gnss = 1;

static void io_parts(void *ctx, int sensors, int gnss)
{
	(void)ctx;
	want_sensors = sensors;
	want_gnss = gnss;
}

/* The sensors' rail, load switch 2 (parts.md), off and on. Nothing may hold up a part with no
 * supply through a pin: the interrupt's pin let go, the three buses' pins put to their sleep
 * state, the motion sensor's chip select let go — its driver leaves it high — then the switch.
 * On: the switch, its soft start of 1.8 ms into 10 µF (nPM1300 PS v1.1, 6.4.1), the pins back,
 * and the parts' own start before a word to them: the field's 10 ms (MMC5983MA Rev A, at its
 * SW_RST), the barometer's 2 ms (BMP585 DS003, t_powup), the air's 1 ms (SHT4x V7.3, tPU); the
 * motion sensor's 40 ms from power to valid data (DS14623 Rev 3, table 4, Ton) taken for all. */
#define SENSORS_RISE_MS   5
#define SENSORS_START_MS  40

static void sensors_pins_off(void)
{
	gpio_pin_interrupt_configure_dt(&imu_int, GPIO_INT_DISABLE);
	gpio_pin_configure_dt(&imu_int, GPIO_DISCONNECTED);
	(void)pm_device_action_run(imu_spec.bus, PM_DEVICE_ACTION_SUSPEND);
	(void)pm_device_action_run(baro_spec.bus, PM_DEVICE_ACTION_SUSPEND);
	(void)pm_device_action_run(mag_spec.bus, PM_DEVICE_ACTION_SUSPEND);   /* the air's bus too */
	gpio_pin_configure_dt(&imu_spec.config.cs.gpio, GPIO_DISCONNECTED);
}

static void sensors_rail_off(void)
{
	sensors_pins_off();
	power_sensors_off();
}

static void sensors_rail_on(void)
{
	if (power_parts()) {
		LOG_WRN("the sensors' rail not switched on");
	}
	k_msleep(SENSORS_RISE_MS);
	gpio_pin_configure_dt(&imu_spec.config.cs.gpio, GPIO_OUTPUT_INACTIVE);
	(void)device_init(imu_spec.bus);    /* SPI20 deferred: set up at its rail's first rise */
	(void)pm_device_action_run(imu_spec.bus, PM_DEVICE_ACTION_RESUME);
	(void)pm_device_action_run(baro_spec.bus, PM_DEVICE_ACTION_RESUME);
	(void)pm_device_action_run(mag_spec.bus, PM_DEVICE_ACTION_RESUME);
	k_msleep(SENSORS_START_MS);
	gpio_pin_configure_dt(&imu_int, GPIO_INPUT);
	gpio_pin_interrupt_configure_dt(&imu_int, GPIO_INT_EDGE_RISING);
}

static void sensors_thread(void)
{
	uint32_t slow_next = 0, mag_next = 0, info_next = 0;
	int awake = 1;                         /* the start has them running */
	for (;;) {
		if (!want_sensors) {                   /* off, the wish looked at 50 times a second */
			if (awake) {
				awake = 0;
				last_acc_g = 1.0f;             /* none measured: at rest, not the last one seen */
				sensors_rail_off();
			}
			k_msleep(20);
			continue;
		}
		if (!awake) {                          /* each begun anew: its supply, its reset, its rates */
			awake = 1;
			sensors_rail_on();
			if (imu_init(&imu, IMU_1920HZ, 64) | baro_init(&baro) | mag_init(&mag)) {
				LOG_WRN("a sensor not woken");
			}
			sht_start(&air, SHT_MEASURE);
			k_sem_reset(&imu_sem);
			for (int k = 0; k < 3; k++) {
				imu_t[k] = now_s();            /* its samples' times from now, at its named rate */
			}
			imu_hz = 1920;
			slow_next = now_ms() + 100;
		}
		if (!k_sem_take(&imu_sem, K_MSEC(5))) {
			/* the FIFO's last sample is now: the channels' times pulled to it, the rate followed */
			double t = now_s();
			int n = imu_fifo(&imu, imu_take, 0);
			if (n > 0) {
				double lag = imu_t[IMU_ACC] - t;
				imu_hz *= 1.0 + 0.01 * lag * imu_hz / 1920.0;   /* a slow loop on the sensor's own clock */
				for (int k = 0; k < 3; k++) imu_t[k] -= 0.1 * lag;
			}
		}
		uint32_t ms = now_ms();
		if (ms >= mag_next) {                  /* the barometer and the magnetometer at 200 Hz */
			int16_t m[3];
			int32_t p, tq;
			double t = now_s();
			mag_next = ms + 5;
			if (!mag_read(&mag, m)) {
				double v[3] = { m[0], m[1], m[2] };
				grid_push(&g_mag, t, v, put_mag, 0);
			}
			if (!baro_read(&baro, &p, &tq)) {
				double v = p;
				last_press = p;
				grid_push(&g_press, t, &v, put_press, 0);
				if (unit.h.state <= ST_READY) {
					ground_press = p;
				}
				last_height = ground_press ? 44330.77f * (1.0f - powf((float)p / ground_press, 0.190263f)) : NAN;
			}
		}
		if (ms >= slow_next) {                 /* the air at 10 Hz: asked, read 10 ms later */
			int16_t tc, rh;
			int32_t p, tq;
			slow_next = ms + 100;
			if (!sht_read(&air, &tc, &rh) && !baro_read(&baro, &p, &tq) && recording) {
				struct rec_slow s = { (int16_t)(tq * 100 / 65536), rh, tc };
				k_mutex_lock(&rec_lock, K_FOREVER);
				room_check();
				rec_slow(&w, &s);
				k_mutex_unlock(&rec_lock);
			}
			sht_start(&air, SHT_MEASURE);
		}
		if (ms >= info_next && recording) {    /* the information at 1 Hz: the device, the last tie */
			info_next = ms + 1000;
			k_mutex_lock(&rec_lock, K_FOREVER);
			room_check();
			int has = tie.utc && tie.step >= file_step0;
			/* the IMU's 256 per °C, 0 at 25 °C (ST DS14623 Rev 3, Table 5) */
			struct rec_info i = { (int16_t)(2500 + last_imu_t * 100 / 256), cell_mv, last_rssi,
					      has ? tie.utc : 0, has ? (uint32_t)(tie.step - file_step0) : 0, has ? tie.ns : 0 };
			rec_info(&w, &i);
			k_mutex_unlock(&rec_lock);
		}
	}
}
K_THREAD_DEFINE(sensors, 4096, sensors_thread, NULL, NULL, NULL, 3, 0, SYS_FOREVER_MS);   /* started by the start */

/* ---- the GNSS: the clock against its pulse, its fix to the unit and the record ---- */
static void on_pvt(const struct nav_pvt *v, uint64_t pps, int fresh)
{
	if ((v->valid & 0x03) == 0x03 && !utc_s0) {
		utc_s0 = (uint64_t)v->hour * 3600 + v->min * 60 + v->sec;   /* the day's second */
		utc0_us = ((uint64_t)days_1970(v->year, v->month, v->day) * 86400 + utc_s0) * 1000000ull;
		utc_at_start = (uint32_t)(utc0_us / 1000000u) - k_uptime_get_32() / 1000u;   /* the boot log's */
	}
	if (fresh && utc_s0 && (v->valid & 0x04) &&
	    !clock_pps(&clk, pps, (double)((uint64_t)v->hour * 3600 + v->min * 60 + v->sec - utc_s0))) {
		double s = clock_s(&clk, pps) * rec_hz, st = floor(s);   /* the pulse's step and place in it */
		k_mutex_lock(&rec_lock, K_FOREVER);
		tie.utc = (uint32_t)(days_1970(v->year, v->month, v->day) * 86400 + v->hour * 3600 + v->min * 60 + v->sec);
		tie.step = st > 0 ? (uint64_t)st : 0;
		tie.ns = (int32_t)lround((s - st) / rec_hz * 1e9);
		k_mutex_unlock(&rec_lock);
	}
	pending_fix.fix.lat_e7 = v->lat_e7;
	pending_fix.fix.lon_e7 = v->lon_e7;
	pending_fix.fix.height_m = (int16_t)(v->hmsl_mm / 1000);
	pending_fix.fix.kind = v->fix_type == 3 ? 3 : v->fix_type == 2 ? 2 : 0;
	pending_fix.fix.satellites = v->num_sv > 15 ? 15 : v->num_sv;
	pending_fix.fix_hacc_m = v->hacc_mm / 1000.0f;
	fix_ready = 1;
	if (recording) {
		struct rec_gnss g = { v->lat_e7, v->lon_e7, v->hmsl_mm, { (int16_t)(v->vel_mms[0] / 10), (int16_t)(v->vel_mms[1] / 10), (int16_t)(v->vel_mms[2] / 10) },
				      pending_fix.fix.kind, v->num_sv, (uint8_t)(v->hacc_mm / 100 > 255 ? 255 : v->hacc_mm / 100), 0 };
		k_mutex_lock(&rec_lock, K_FOREVER);
		room_check();
		rec_gnss(&w, &g);
		k_mutex_unlock(&rec_lock);
	}
}

/* ---- the unit's calls ---- */
static int io_send(void *ctx, const uint8_t *f, size_t len, const struct radio_use *m)
{
	struct sx_mode sm = { m->freq_hz, m->sf, m->bw_khz, unit_power(&unit, m->freq_hz) };
	int r;
	(void)ctx;
	k_mutex_lock(&radio_lock, K_FOREVER);
	sx_set(&sx, &sm);
	r = sx_send(&sx, f, len);
	k_mutex_unlock(&radio_lock);
	store_count(&keep, unit.count);
	return r;
}

/* ---- the memory's supply, regulator B (parts.md, *The power tree*): on at a start, from ARM to
 * the landing and while a file is open; off MEMORY_IDLE_S after the last of them. Off: the file
 * system let go, the card let go whole, the bus's pins put to their sleep state and the chip
 * select let go — the driver leaves it high — then the regulator, its output pulled down through
 * 150 Ω (TPS7A20, SBVS338H), and MEMORY_FALL_MS for the rail to fall before it may come on again.
 * On: the regulator and its start, the pins back, the card begun anew, the file system mounted. */
#define MEMORY_IDLE_S   5
#define MEMORY_FALL_MS  10
static const struct gpio_dt_spec memory_cs = GPIO_DT_SPEC_GET_BY_IDX(DT_NODELABEL(spi00), cs_gpios, 0);
static const struct device *const memory_bus = DEVICE_DT_GET(DT_NODELABEL(spi00));
static int memory_up = 1;                            /* the start has it on and mounted */
static int memory_failed;                            /* not started when asked: no second try in a
                                                      * flight, a card's start refused takes seconds */

static void memory_off(void)                         /* under rec_lock, no file open */
{
	files_unmount();                                 /* not mounted: refused, no harm */
	files_card_off();
	(void)pm_device_action_run(memory_bus, PM_DEVICE_ACTION_SUSPEND);
	gpio_pin_configure_dt(&memory_cs, GPIO_DISCONNECTED);
	power_memory(false);
	k_msleep(MEMORY_FALL_MS);
	memory_up = 0;
}

static int memory_on(void)                           /* under rec_lock */
{
	int e;

	if (power_memory(true)) {
		LOG_WRN("the memory's regulator not switched on");   /* the kit alone: the kit feeds it */
	}
	gpio_pin_configure_dt(&memory_cs, GPIO_OUTPUT_INACTIVE);
	(void)pm_device_action_run(memory_bus, PM_DEVICE_ACTION_RESUME);
	if ((e = files_card()) || (e = files_mount())) {
		LOG_ERR("the memory not started (%d)", e);
		memory_off();
		return e;
	}
	memory_up = 1;
	return 0;
}

static void io_file(void *ctx, enum recfile_act a, unsigned index, uint32_t hz)
{
	(void)ctx;
	k_mutex_lock(&rec_lock, K_FOREVER);
	if (recording) {
		file_end(a == RF_END ? (uint8_t)index : 0);        /* at an end the index is why (unit.h) */
	}
	if (a != RF_END) {
		if (!memory_up && !memory_failed) {            /* a file asked for before the keeper's second */
			memory_failed = memory_on() != 0;
		}
		rec_hz = hz;
		grids_start(hz);
		file_begin(index + rolled, clk.pulses && utc0_us ? utc0_us + file_step0 * 1000000ull / hz : 0);
	}
	k_mutex_unlock(&rec_lock);
}

/* an event at the unit's t_ms, back-dated as the unit dates it, counted from the file's step 0 */
static void io_event(void *ctx, uint8_t e, uint32_t t_ms)
{
	(void)ctx;
	if (recording) {
		double t = now_s() - (double)(uint32_t)(now_ms() - t_ms) / 1000.0;
		int64_t step = llround(t * rec_hz) - (int64_t)file_step0;
		k_mutex_lock(&rec_lock, K_FOREVER);
		room_check();
		rec_event(&w, step > 0 ? (uint32_t)step : 0, e);
		k_mutex_unlock(&rec_lock);
	}
}

static void io_table(void *ctx, const struct settings *s) { (void)ctx; store_table(s); }
/* a frame of SMP from Ham, joined: to MCUmgr; its answer goes out from the radio's thread */
static void io_smp(void *ctx, const uint8_t *frame, size_t len) { (void)ctx; smp_radio_request(frame, len); }
/* off: asked of the keeper, with the boot log's end by what the machine went off */
static void io_off(void *ctx)
{
	static const uint8_t end[] = { [OFF_NOT] = BOOTLOG_END_ALONE, [OFF_COMMAND] = BOOTLOG_END_COMMAND,
				       [OFF_ALONE] = BOOTLOG_END_ALONE, [OFF_CELL] = BOOTLOG_END_CELL };
	(void)ctx;
	off_end = end[unit.h.off_by];
}
static unsigned io_log(void *ctx, uint8_t *out, unsigned n) { (void)ctx; return boot_records(out, n); }

/* ---- the unit ticked at 1 kHz, the radio listened to between ---- */
static void tick_thread(void)
{
	int64_t next = k_uptime_get();
	int phase = ST_OFF;
	for (;;) {
		struct unit_in in = { last_acc_g, last_height, last_press, last_roll, cell_mv, cell_low, 0, { 0 }, 0 };
		if (fix_ready) {
			in.has_fix = 1;
			in.fix = pending_fix.fix;
			in.fix_hacc_m = pending_fix.fix_hacc_m;
			fix_ready = 0;
		}
		k_mutex_lock(&unit_lock, K_FOREVER);
		unit_tick(&unit, &in, now_ms());
		k_mutex_unlock(&unit_lock);
		if (unit.h.state != phase) {
			phase = unit.h.state;
			boot_phase(phase);                 /* kept for the boot log through a reset */
		}
		next += 1;
		k_sleep(K_TIMEOUT_ABS_MS(next));
	}
}
/* 6 KB: at ARM the memory is started in it — the card's start and the mount, as the start's 4 KB
 * carries them, under the unit's logic */
K_THREAD_DEFINE(ticker, 6144, tick_thread, NULL, NULL, NULL, 2, 0, SYS_FOREVER_MS);

static void radio_thread(void)
{
	static uint8_t buf[256], answer[SMP_FRAME_MAX];
	struct radio_use m, cur = { 0 };
	uint32_t open_ms = 0;
	int16_t rssi;
	int8_t snr;
	for (;;) {
		k_mutex_lock(&radio_lock, K_FOREVER);
		uint32_t t = now_ms();
		int on = unit_listening(&unit, t, &m);
		if (on) {
			open_ms = t;
		} else if (cur.freq_hz && sx.incoming && t - open_ms < LISTEN_INCOMING_MS) {
			on = 1;                  /* a frame under way as the window closed: heard to its end */
			m = cur;
		}
		if (on) {
			if (m.freq_hz != cur.freq_hz || m.sf != cur.sf || m.bw_khz != cur.bw_khz) {
				struct sx_mode sm = { m.freq_hz, m.sf, m.bw_khz, unit_power(&unit, m.freq_hz) };
				sx_set(&sx, &sm);
				cur = m;
			}
			int n = sx_poll(&sx, buf, sizeof(buf), &rssi, &snr);
			k_mutex_unlock(&radio_lock);
			if (n > 0) {
				last_rssi = (int8_t)MAX(rssi, -128);
				k_mutex_lock(&unit_lock, K_FOREVER);
				unit_rx(&unit, buf, (size_t)n, rssi, now_ms());
				k_mutex_unlock(&unit_lock);
			}
		} else {
			if (cur.freq_hz) {
				sx_sleep(&sx);
				cur.freq_hz = 0;
			}
			k_mutex_unlock(&radio_lock);
		}
		size_t an = smp_radio_answer(answer, sizeof(answer));   /* MCUmgr's, to the Ham that asked */
		if (an) {
			k_mutex_lock(&unit_lock, K_FOREVER);
			unit_smp_out(&unit, answer, an, now_ms());
			k_mutex_unlock(&unit_lock);
		}
		k_msleep(1);
	}
}
K_THREAD_DEFINE(radio, 2048, radio_thread, NULL, NULL, NULL, 4, 0, SYS_FOREVER_MS);

/* ---- the disk on the cable (USB mass storage, the device stack "next"): switched on in the
 * disk's run alone, the file system let go first — a disk has one master ---- */
USBD_DEVICE_DEFINE(tiros_usbd, DEVICE_DT_GET(DT_NODELABEL(usbhs)), 0x1915, 0x5452);   /* Nordic's VID, a product id to be had */
USBD_DESC_LANG_DEFINE(tiros_lang);
USBD_DESC_MANUFACTURER_DEFINE(tiros_mfr, "Project-NIC");
USBD_DESC_PRODUCT_DEFINE(tiros_product, "NIC-Tiros");
USBD_DESC_CONFIG_DEFINE(tiros_cfg_desc, "the disk");
USBD_CONFIGURATION_DEFINE(tiros_hs, 0, 250, &tiros_cfg_desc);
USBD_CONFIGURATION_DEFINE(tiros_fs, 0, 250, &tiros_cfg_desc);
USBD_DEFINE_MSC_LUN(sd, "SD", "NIC", "Tiros", "1.0");

/* the boot log's step: a host listed the unit — taken when it happens, the start not kept waiting */
static void on_usb(struct usbd_context *const ctx, const struct usbd_msg *const msg)
{
	(void)ctx;
	if (msg->type == USBD_MSG_CONFIGURATION && !usb_listed) {
		usb_listed = MAX(now_ms() - usb_at, 1);
	}
}

static int usb_start(void)
{
	int e = usbd_msg_register_cb(&tiros_usbd, on_usb) | usbd_add_descriptor(&tiros_usbd, &tiros_lang) | usbd_add_descriptor(&tiros_usbd, &tiros_mfr) |
		usbd_add_descriptor(&tiros_usbd, &tiros_product) |
		usbd_add_configuration(&tiros_usbd, USBD_SPEED_HS, &tiros_hs) |
		usbd_add_configuration(&tiros_usbd, USBD_SPEED_FS, &tiros_fs) |
		usbd_register_all_classes(&tiros_usbd, USBD_SPEED_HS, 1, NULL) |
		usbd_register_all_classes(&tiros_usbd, USBD_SPEED_FS, 1, NULL);
	return e ? e : usbd_init(&tiros_usbd) ? -1 : usbd_enable(&tiros_usbd);
}

/* ---- the keeper, below every other thread: the watchdog fed while they let it run, the cell and
 * its gauge, the light, the boot log's UTC, and the run's ends — off, or into the disk's run ---- */
#define CELL_END_MV 3100                  /* hamilton/README.md, *The cell empty*: under 3.10 V for 10 s */

static void on_magnet(enum magnet_event e)   /* a hold let go, from the system's work queue */
{
	if (e == MAGNET_SHORT) {
		light_show_cell(gauge_pct());
	} else {
		magnet_off = 1;
	}
}

/* The run's end: the logic stopped for good, the radio asleep, the file closed, the disk let go,
 * the boot log's record closed; then off, or a restart into the disk's run, still switched on.
 * Never in a flight: then it returns with nothing done. */
static void run_end(uint8_t end, uint8_t why, bool off)
{
	k_mutex_lock(&unit_lock, K_FOREVER);
	if (unit.h.state == ST_CLIMB || unit.h.state == ST_DESCENT) {
		k_mutex_unlock(&unit_lock);
		return;
	}
	k_mutex_lock(&radio_lock, K_FOREVER);
	sx_sleep(&sx);
	k_mutex_lock(&rec_lock, K_FOREVER);
	if (recording) {
		file_end(why);
	}
	if (memory_up) {
		files_unmount();
	}
	boot_end(end);
	if (off) {
		power_off();
	}
	power_keep();
	power_restart(true);
}

static enum light light_wanted(void)
{
	int st = unit.h.state;

	if (gauge_present() && gauge_pct() < 20) {
		return LIGHT_RED_BLINK;
	}
	return st == ST_READY || st == ST_CLIMB || st == ST_DESCENT || recording ? LIGHT_GREEN_FAST : LIGHT_GREEN_SLOW;
}

static void keeper_thread(void)
{
	enum light shown = LIGHT_GREEN_SLOW, l;
	int utc_done = 0, gnss_on = 1;         /* the start has the GNSS running */
	uint32_t gnss_next = 0, memory_idle = 0;

	for (uint32_t s = 1;; s++) {
		boot_feed();
		gauge_service();
		if (gauge_present()) {
			cell_mv = gauge_mv();
			cell_low = gauge_empty();
		}
		if (!utc_done && utc_at_start) {
			utc_done = 1;
			boot_utc(utc_at_start);
		}
		if ((l = light_wanted()) != shown) {
			light_set(shown = l);
		}
		if (s % 3600 == 0) {
			power_keep();                      /* the gauge's state, once an hour */
		}
		if (!want_gnss && gnss_on) {           /* the GNSS as the state wants it: its rail */
			gnss_on = 0;
			gnss_stop();
			power_gnss_off();
		} else if (want_gnss && !gnss_on && s >= gnss_next) {
			int e = power_gnss();
			if (!e && !(e = gnss_start(on_pvt, 100))) {
				gnss_on = 1;
			} else {                           /* not up: off again, tried again in 10 s */
				LOG_WRN("the GNSS not woken (%d)", e);
				gnss_stop();
				power_gnss_off();
				gnss_next = s + 10;
			}
		}
		k_mutex_lock(&rec_lock, K_FOREVER);    /* the memory as the state wants it: its regulator */
		if (want_sensors || recording) {
			memory_idle = 0;
			if (!memory_up && !memory_failed) {
				memory_failed = memory_on() != 0;
			}
		} else {
			memory_failed = 0;                 /* asked anew at the next ARM */
			if (memory_up && ++memory_idle >= MEMORY_IDLE_S) {
				memory_off();
			}
		}
		k_mutex_unlock(&rec_lock);
		if (off_end) {
			run_end(off_end, 5, true);         /* the machine's own off; its file is closed by it */
		}
		if (magnet_off) {
			magnet_off = 0;
			run_end(BOOTLOG_END_SWITCH, 2, true);      /* 2, MUF's own: the button */
		}
		if (pmic_vbus()) {
			run_end(BOOTLOG_END_RESTART, 1, false);    /* the cable in: the disk */
		}
		k_msleep(1000);
	}
}
K_THREAD_DEFINE(keeper, 4096, keeper_thread, NULL, NULL, NULL, 10, 0, SYS_FOREVER_MS);

/* ---- the disk's run: on the cable the unit is a USB disk and nothing else — the charge, the
 * gauge, the magnet. The magnet held until the light shows switches it on, held 6 s off again;
 * the cable gone, a unit switched on restarts as the unit, another goes into ship mode. ---- */
static uint8_t recs[BOOTLOG_KEPT * BOOTLOG_BYTES];

static FUNC_NORETURN void disk_run(uint32_t t0)
{
	int usb_done = 0, e;

	/* BOOT.LOG before the disk is given to USB: the starts kept, the last line this start so far */
	if (files_boot_log(recs, boot_records(recs, BOOTLOG_KEPT)) < 0) {
		LOG_WRN("BOOT.LOG not written");
	}
	files_unmount();
	usb_at = now_ms();
	e = usb_start();
	if (e) {                                      /* else the step is taken when a host lists the unit */
		boot_step(STEP_USB, BOOTLOG_ERROR, e, now_ms() - usb_at);
	}
	boot_whole(now_ms() - t0);
	light_set(LIGHT_CHARGER);
	LOG_INF("the disk: on the cable, %sswitched on", power_switched() ? "" : "not ");
	for (uint32_t s = 1;; s++) {
		boot_feed();
		k_msleep(1000);
		gauge_service();
		if (!usb_done && usb_listed) {
			usb_done = 1;
			boot_step(STEP_USB, BOOTLOG_GOOD, 0, usb_listed);
			boot_image_keep();             /* this run whole: the disk given to a host */
		}
		if (magnet_held() && !power_switched()) {
			power_switch(true);
			magnet_forget();                   /* this hold's release tells nothing */
			light_flash(COLOUR_GREEN, 2000);
		}
		if (magnet_off) {
			magnet_off = 0;
			power_switch(false);
		}
		if (!pmic_vbus()) {
			usbd_disable(&tiros_usbd);
			if (power_switched()) {
				boot_end(BOOTLOG_END_RESTART);
				power_keep();
				power_restart(true);
			}
			boot_end(BOOTLOG_END_NOT_ON);
			power_off();
		}
		if (s % 3600 == 0) {
			power_keep();
		}
	}
}

/* ---- the start: the boot log's steps, each timed and written as it is done (BOOTLOG.md) ---- */
static unsigned result_of(int e)              /* Zephyr's errno */
{
	return !e ? BOOTLOG_GOOD : e == -ENODEV ? BOOTLOG_ABSENT
		  : e == -ETIMEDOUT || e == -EAGAIN ? BOOTLOG_TIMEOUT : BOOTLOG_ERROR;
}
static unsigned part_of(int e)                /* our drivers': −1 it answered wrongly, −2 the bus */
{
	return !e ? BOOTLOG_GOOD : e == -1 ? BOOTLOG_WRONG : BOOTLOG_ABSENT;
}
/* a step's time is its own: what is done between two steps is in the start's whole time only */
#define STEP(i, call) do { uint32_t at_ = now_ms(); int e_ = (call); \
	boot_step(i, result_of(e_), e_, now_ms() - at_); } while (0)
#define PART(i, call) do { uint32_t at_ = now_ms(); int e_ = (call); \
	boot_step(i, part_of(e_), 0, now_ms() - at_); } while (0)

static int crystal(void)                      /* returns once the 32.768 kHz crystal runs */
{
	z_nrf_clock_control_lf_on(CLOCK_CONTROL_NRF_LF_START_STABLE);
	return 0;
}

static int air_serial(void)                   /* the humidity sensor's serial number, its CRCs good */
{
	int16_t a, b;
	int e = sht_start(&air, SHT_SERIAL);

	if (e) {
		return e;
	}
	k_msleep(1);
	return sht_read(&air, &a, &b);
}

int main(void)
{
	static const struct unit_io io = { io_send, io_file, io_off, io_log, io_event, io_table, io_parts, io_smp, NULL };
	const uint8_t *gauge_kept;
	enum power_run run;
	uint32_t t0 = now_ms();
	uint16_t mv = 0;
	uint8_t cause = 0xFF;
	size_t n;
	int e;

	boot_begin();
	clock_start(&clk, sys_clock_hw_cycles_per_sec(), k_cycle_get_64());
	STEP(STEP_CLOCKS, crystal());
	STEP(STEP_POWER, power_start(&cause, &mv));
	boot_power(cause, mv);
	if (mv) {
		cell_mv = mv;
	}
	STEP(STEP_SETTINGS, e = store_load(&keep));
	if (!e) {
		boot_number(keep.session);            /* the run before closed; this record kept from here on */
	}
	n = store_gauge_get(&gauge_kept);
	gauge_init(n ? gauge_kept : NULL, n, CELL_END_MV);
	light_init();
	run = power_decide(boot_reset());             /* not switched on and off the cable: no return */
	magnet_init(on_magnet);
	if (run == RUN_ON) {
		sensors_rail_on();            /* the rail, its rise, the pins, the parts' 40 ms */
		light_set(LIGHT_GREEN_SLOW);
	} else {                                  /* the disk's run: both rails off, no pin left on them */
		gnss_stop();
		sensors_pins_off();
		power_parts_off();
	}
	STEP(STEP_CARD, files_card());
	STEP(STEP_FS, files_mount());
	{
		int cut = files_sweep();                  /* records never ended, cut before this session's */
		if (cut) {
			LOG_INF("records cut at the start: %d", cut);
		}
	}
	if (files_tiros_rst() == 1) {                 /* the factory settings, then the start anew */
		LOG_INF("TIROS.RST taken: the factory settings");
		store_factory(&keep);
		light_flash(COLOUR_GREEN, 2000);
		k_msleep(2000);
		files_unmount();
		boot_end(BOOTLOG_END_RESTART);
		power_restart(power_switched());
	}
	e = files_tiros_set(&keep);                   /* its light green 2 s, red 2 s for a file refused */
	if (e) {
		LOG_INF("TIROS.SET %s: set %u, unit %u", e == 1 ? "taken" : "refused", keep.set, keep.number);
		light_flash(e == 1 ? COLOUR_GREEN : COLOUR_RED, 2000);
	}
	unit_init(&unit, keep.set, keep.key, keep.number, ccm_psa, &io, keep.count, now_ms());
	store_table_get(&unit.s);                     /* the table kept, then PARAMS.TXT if it was changed */
	{
		int p = files_params(&unit.s);
		if (p == 1) {
			store_table(&unit.s);
		} else if (p < 0) {
			LOG_WRN("PARAMS.TXT not taken (%d); the table held written back", -p);
		}
	}
	power_cell_kind(settings_get(&unit.s, "CELL") != 0);   /* the charge's end: lfp 3.50 V, lipo 4.10 V */
	boot_feed();
	if (run == RUN_DISK) {
		disk_run(t0);
	}
	imu = bus_spi(&imu_spec);
	baro = bus_i2c(&baro_spec);
	mag = bus_i2c(&mag_spec);
	air = bus_i2c(&air_spec);
	PART(STEP_MOTION, imu_init(&imu, IMU_1920HZ, 64));
	gpio_pin_configure_dt(&imu_int, GPIO_INPUT);
	gpio_pin_interrupt_configure_dt(&imu_int, GPIO_INT_EDGE_RISING);
	gpio_init_callback(&imu_cb, on_imu_int, BIT(imu_int.pin));
	gpio_add_callback(imu_int.port, &imu_cb);
	PART(STEP_BARO, baro_init(&baro));
	PART(STEP_MAG, mag_init(&mag));
	PART(STEP_HUMIDITY, air_serial());
	sht_start(&air, SHT_MEASURE);
	STEP(STEP_GNSS, (e = power_gnss()) ? e : gnss_start(on_pvt, 100));
	{
		struct sx_mode m = { CHANNEL_B_HZ, 7, 250, 14 };
		PART(STEP_RADIO, sx_init(&sx, radio_io(), &m));
	}
	boot_feed();
	/* BOOT.LOG: the starts kept, the last line this start so far */
	if (files_boot_log(recs, boot_records(recs, BOOTLOG_KEPT)) < 0) {
		LOG_WRN("BOOT.LOG not written");
	}
	boot_whole(now_ms() - t0);
	boot_image_keep();
	k_thread_start(sensors);
	k_thread_start(ticker);
	k_thread_start(radio);
	k_thread_start(keeper);
	LOG_INF("Hamilton up: set %u, unit %u, session %u", keep.set, keep.number, keep.session);
	return 0;
}
