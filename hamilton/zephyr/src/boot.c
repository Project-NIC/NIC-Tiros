/* NIC-Tiros — the boot log on the unit (BOOTLOG.md): the reset's cause read and cleared, this
 * start's record written as the start goes, the run before closed, a run's own end, its last
 * words at a fault, and the watchdog. The record and its text are NIC-SDK's; what a reset
 * leaves of a run, and how the record of the run before is closed from it, is bootrun.c's. */
#include <stdlib.h>
#include <app_version.h>
#include <hal/nrf_power.h>
#include <hal/nrf_reset.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/fatal.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/reboot.h>
#include "bootrun.h"
#include "glue.h"

/* The watchdog's time: over 8191 ms, the most a step's word holds, so that a step the watchdog
 * ended is truly "8191 ms or more" — to be tried on the kit against the card's slowest start. */
#define WATCHDOG_MS 10000

static const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));
static const struct device *const die = DEVICE_DT_GET(DT_NODELABEL(temp));
static int wdt_channel = -1;
static struct bootlog br;
static bool kept;                          /* the store is up: the record written from here on */
static uint8_t phase_before;               /* the run before's, from the retained register */
static struct last_words before;           /* its last words */
static __noinit struct last_words words;   /* this run's: RAM a soft reset leaves alone */
static volatile uint8_t phase_now = 0xFF;
static K_MUTEX_DEFINE(lock);

static void save(void)
{
	uint8_t rec[BOOTLOG_BYTES];

	if (kept) {
		bootlog_pack(&br, rec);
		store_boot(rec);
	}
}

void boot_feed(void)
{
	if (wdt_channel >= 0) {
		wdt_feed(wdt, wdt_channel);
	}
}

void boot_begin(void)
{
	static const struct wdt_timeout_cfg cfg = { .window = { 0, WATCHDOG_MS }, .flags = WDT_FLAG_RESET_SOC };
	uint32_t reas = nrf_reset_resetreas_get(NRF_RESET);
	struct sensor_value t;

	nrf_reset_resetreas_clear(NRF_RESET, reas);        /* or the next start reads this one's too */
	phase_before = (uint8_t)nrf_power_gpregret_get(NRF_POWER, 0);
	nrf_power_gpregret_set(NRF_POWER, 0, 0);
	before = words;
	words.mark = 0;
	if (device_is_ready(wdt) && (wdt_channel = wdt_install_timeout(wdt, &cfg)) >= 0) {
		wdt_setup(wdt, WDT_OPT_PAUSE_HALTED_BY_DBG);
	}
	bootlog_new(&br, 0, (uint16_t)(reas & 0x7FFFu));
	br.fw[0] = APP_VERSION_MAJOR;
	br.fw[1] = APP_VERSION_MINOR;
	br.fw[2] = APP_PATCHLEVEL;
	br.commit = FW_COMMIT;
	br.confirmed = boot_is_img_confirmed();
	if (device_is_ready(die) && !sensor_sample_fetch(die) && !sensor_channel_get(die, SENSOR_CHAN_DIE_TEMP, &t)) {
		br.temp_c = (int8_t)CLAMP(t.val1 + (t.val2 >= 500000) - (t.val2 <= -500000), -127, 127);
	}
}

uint16_t boot_reset(void)
{
	return br.reset;
}

void boot_step(unsigned step, unsigned result, int err, uint32_t ms)
{
	k_mutex_lock(&lock, K_FOREVER);
	br.step[step] = bootlog_step(result, ms);
	if (result == BOOTLOG_ERROR && !br.err) {
		br.err = (uint8_t)MIN(abs(err), 255);
	}
	save();
	k_mutex_unlock(&lock);
	boot_feed();
}

void boot_power(uint8_t pmic, uint16_t cell_mv)
{
	br.pmic = pmic;
	br.cell_mv = cell_mv;
}

void boot_number(uint32_t number)
{
	uint8_t rec[BOOTLOG_BYTES];
	struct bootlog run;

	br.number = number;
	if (store_boot_read(rec, 1) == 1 && !bootlog_unpack(rec, &run) &&
	    boot_close(&run, number, br.reset, &before, phase_before)) {
		bootlog_pack(&run, rec);
		store_boot(rec);
	}
	kept = true;
	save();
}

unsigned boot_records(uint8_t *out, unsigned n)
{
	if (kept) {
		return store_boot_read(out, n);
	}
	if (n) {
		bootlog_pack(&br, out);            /* no store: this start alone */
	}
	return n ? 1 : 0;
}

void boot_whole(uint32_t ms)
{
	k_mutex_lock(&lock, K_FOREVER);
	br.took_10ms = (uint16_t)CLAMP(ms / 10, 1, UINT16_MAX);
	save();
	k_mutex_unlock(&lock);
}

/* A new image runs as a test until it confirms itself: its run whole, the watchdog running, it is
 * kept; one that hangs before is taken back by MCUboot at the next reset (hamilton/FIRMWARE.md) */
void boot_image_keep(void)
{
	if (!boot_is_img_confirmed()) {
		boot_write_img_confirmed();
	}
}

void boot_utc(uint32_t utc)
{
	k_mutex_lock(&lock, K_FOREVER);
	if (!br.utc) {
		br.utc = utc;
		save();
	}
	k_mutex_unlock(&lock);
}

void boot_phase(int phase)
{
	if (phase >= 0) {                          /* off is not a phase: the one it went off in stays */
		phase_now = (uint8_t)phase;
		nrf_power_gpregret_set(NRF_POWER, 0, phase_keep((unsigned)phase));
	}
}

void boot_end(uint8_t end)
{
	k_mutex_lock(&lock, K_FOREVER);
	br.end = end;
	br.own[0] = phase_now;
	br.ran_s = (uint32_t)(k_uptime_get() / 1000);
	save();
	k_mutex_unlock(&lock);
}

/* A fatal error: the last words left in RAM, then a soft reset, which leaves RAM as it is
 * (nRF54LM20A datasheet v1.0, Table 22); the next start writes them into this run's record. */
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	words_leave(&words, br.number, BOOTLOG_END_FAULT, (uint8_t)reason, esf ? esf->basic.pc : 0,
		    phase_now, (uint32_t)(k_uptime_get() / 1000));
	LOG_PANIC();
	sys_reboot(SYS_REBOOT_COLD);
	CODE_UNREACHABLE;
}
