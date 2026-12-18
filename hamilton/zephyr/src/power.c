/* NIC-Tiros — the unit's power (power.h), on Nordic's nPM1300 (NIC-SDK's pmic.h). Its rails: the
 * memory's regulator, enabled by the processor's P2.03; load switch 1 the enable of the GNSS's
 * regulator, load switch 2 the sensors; the nPM1300's bucks not used (parts.md, *The power tree*).
 *
 * A mark in the nRF54LM20A's GPREGRET[1], a register of POWER kept through every reset but the
 * power's own (the datasheet v1.0, Table 22), says what the unit asked of its own restart: to be
 * on, or to be off. The disk's run keeps the mark as it stands, so that a reset in it comes back
 * as it was; the unit's run leaves none, so that a reset it did not ask for — the watchdog's, a
 * fault's, the pin's, the debugger's — keeps it on. The watchdog is the boot log's (boot.c),
 * fed here in the loop that tries ship mode. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/sys/reboot.h>
#include <hal/nrf_power.h>
#include "bootlog.h"
#include "bootrun.h"
#include "gauge.h"
#include "glue.h"
#include "light.h"
#include "pmic.h"
#include "power.h"

LOG_MODULE_REGISTER(power, LOG_LEVEL_INF);

#define MARK_ON     0xA5u        /* restarted to be on */
#define MARK_OFF    0x5Au        /* restarted to be off: the disk's run, not switched on */
#define SHIP_TRIES  10           /* a second each, then System OFF */
/* the regulator's start, 1150 µs at most (TI TPS7A20, SBVS338H, 5.5), and a millisecond of steady
 * supply before a card's first clocks (the SD specification, as the SDK's sdhc_spi.c quotes it) */
#define MEMORY_START_MS 5

static const struct gpio_dt_spec memory_en = GPIO_DT_SPEC_GET(DT_NODELABEL(memory_en), gpios);
static bool switched;
static uint8_t kept[GAUGE_STATE_MAX];
static K_MUTEX_DEFINE(kept_lock);

int power_start(uint8_t *cause, uint16_t *cell_mv)
{
	float v, i, t;
	int32_t status, error;
	uint8_t c;
	int e = pmic_init();

	if (e) {
		return e;
	}
	c = pmic_reset_cause();
	if (c != 0xFFu) {
		*cause = c & 0x7Fu;
	}
	if (!gpio_is_ready_dt(&memory_en)) {
		return -ENODEV;
	}
	if ((e = gpio_pin_configure_dt(&memory_en, GPIO_OUTPUT_ACTIVE))) {
		return e;
	}
	k_msleep(MEMORY_START_MS);
	if ((e = pmic_measure(&v, &i, &t, &status, &error))) {
		return e;
	}
	*cell_mv = (uint16_t)(v * 1000.0f + 0.5f);
	return 0;
}

int power_memory(bool on)
{
	int e = gpio_pin_set_dt(&memory_en, on);

	if (!e && on) {
		k_msleep(MEMORY_START_MS);
	}
	return e;
}

/* The load switches by their own tasks, on as off: switched many times in a run, and the SDK's
 * regulator layer counts its enables — a second one after a switch-off would write nothing. */
int power_parts(void)
{
	return pmic_switch_on(2);
}

void power_sensors_off(void)
{
	pmic_switch_off(2);
}

int power_gnss(void)
{
	return pmic_switch_on(1);
}

void power_gnss_off(void)
{
	pmic_switch_off(1);
}

void power_parts_off(void)
{
	pmic_switch_off(2);              /* the sensors */
	pmic_switch_off(1);              /* the GNSS */
}

void power_cell_kind(bool lipo)
{
	if (pmic_present() && pmic_charge_end(lipo)) {
		LOG_ERR("the charge's end not set");
	}
}

void power_keep(void)
{
	size_t n;

	k_mutex_lock(&kept_lock, K_FOREVER);
	n = gauge_state(kept, sizeof(kept));
	if (n > 0) {
		store_gauge(kept, n);
	}
	k_mutex_unlock(&kept_lock);
}

static void mark(uint8_t m)
{
	nrf_power_gpregret_set(NRF_POWER, 1, m);
}

bool power_switched(void)
{
	return switched;
}

void power_switch(bool on)
{
	switched = on;
	mark(on ? MARK_ON : MARK_OFF);
}

FUNC_NORETURN void power_off(void)
{
	power_keep();
	light_off_now();
	mark(MARK_OFF);                  /* whatever starts the board next, not this run going on */
	if (!pmic_present()) {
		LOG_WRN("no PMIC: System OFF, the development kit's off");
		sys_poweroff();
	}
	for (int tries = 0;; tries++) {
		boot_feed();
		if (pmic_vbus()) {
			sys_reboot(SYS_REBOOT_COLD);     /* the disk's run, switched off */
		}
		if (tries >= SHIP_TRIES) {
			LOG_ERR("ship mode not taken: System OFF");
			sys_poweroff();
		}
		pmic_ship();
		k_msleep(1000);                  /* still running: the write did not take */
	}
}

FUNC_NORETURN void power_restart(bool on)
{
	light_off_now();
	mark(on ? MARK_ON : MARK_OFF);
	sys_reboot(SYS_REBOOT_COLD);
	CODE_UNREACHABLE;
}

enum power_run power_decide(uint16_t reset)
{
	uint8_t m = (uint8_t)nrf_power_gpregret_get(NRF_POWER, 1);
	/* a reset the unit did not ask to be off by: the pin's, a watchdog's, the debugger's, its
	 * own, a lockup's */
	bool restarted = (reset & (RESET_PIN | RESET_DOGS | RESET_CTRLAP | RESET_SOFT |
				   RESET_LOCKUP)) != 0;

	mark(0);
	if (!pmic_present()) {
		LOG_WRN("no PMIC answering: switched on as it is, the development kit's way");
		switched = true;
		return RUN_ON;
	}
	switched = pmic_shphld_held() || m == MARK_ON || (m != MARK_OFF && restarted);
	if (pmic_vbus()) {
		power_switch(switched);      /* the mark kept: a reset in the disk's run comes back to it */
		return RUN_DISK;
	}
	if (!switched) {
		boot_end(BOOTLOG_END_NOT_ON);    /* a magnet brushed past, or the cable gone */
		power_off();
	}
	return RUN_ON;
}
