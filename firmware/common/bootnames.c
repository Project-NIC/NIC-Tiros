/* NIC-Tiros — Hamilton's names for the boot log, and its text from a unit's records. */
#include "bootnames.h"

/* RESET.RESETREAS, bits 0–14 (nRF54LM20A datasheet v1.0, 5.8.11.1) */
static const char *const reset[16] = {
	"pin", "watchdog0", "watchdog1", "ctrlap_soft", "ctrlap_hard", "ctrlap_pin", "soft", "lockup",
	"system_off", "lpcomp", "debug", "grtc", "nfc", "tamper", "vbus", "",
};
/* the nPM1300's RSTCAUSE, bits 0–6, its fields' own names (nPM1300 PS v1.1, 7.8.1.4) */
static const char *const pmic[8] = {
	"shipmodeexit", "bootmonitortimeout", "watchdogtimeout", "longpresstimeout",
	"thermalshutdown", "vsyslow", "swreset", "",
};
static const char *const step[BOOTLOG_STEPS] = {
	"clocks", "power", "settings", "card", "fs", "motion", "baro", "mag", "humidity", "gnss",
	"radio", "usb",
};
/* Zephyr's K_ERR_*, from 0 */
static const char *const fatal[] = {
	"cpu_exception", "spurious_irq", "stack_chk_fail", "kernel_oops", "kernel_panic",
};
/* enum phase, as the radio's frames say it */
static const char *const phase[] = { "on", "ready", "climb", "descent", "landed" };

const struct bootlog_names hamilton_boot_names = {
	reset, pmic, step, fatal, 5, { "phase", NULL }, { phase, NULL }, { 5, 0 },
};

int hamilton_boot_text(const uint8_t *recs, unsigned n, bool running,
		       int (*put)(void *ctx, const char *line, size_t len), void *ctx)
{
	static char line[BOOT_LINE_MAX];
	struct bootlog b;
	int lines = 0;

	for (unsigned i = n; i-- > 0;) {
		int len;

		if (bootlog_unpack(recs + i * BOOTLOG_BYTES, &b)) {
			continue;
		}
		len = bootlog_line(&b, &hamilton_boot_names, running && i == 0, line, sizeof(line));
		if (len < 0 || put(ctx, line, (size_t)len)) {
			return -1;
		}
		lines++;
	}
	return lines;
}
