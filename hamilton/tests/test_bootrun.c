/* NIC-Tiros — a run's end written by the start after it: bootrun.c against the lines NIC-SDK's
 * record gives with Hamilton's names. */
#include <stdio.h>
#include <string.h>
#include "bootnames.h"
#include "bootrun.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static char line[BOOT_LINE_MAX];
static const char *text(const struct bootlog *b)
{
	return bootlog_line(b, &hamilton_boot_names, false, line, sizeof(line)) < 0 ? "" : line;
}

/* a start that came to its end, 650 ms, no cable */
static struct bootlog whole(uint32_t number)
{
	struct bootlog b;

	bootlog_new(&b, number, 0);
	for (unsigned i = 0; i < STEP_USB; i++) {
		b.step[i] = bootlog_step(BOOTLOG_GOOD, 5);
	}
	b.took_10ms = 65;
	return b;
}

int main(void)
{
	struct last_words w, none = { 0 };
	struct bootlog b;

	/* a fault: the handler's words, kept through the soft reset it asks for */
	b = whole(41);
	words_leave(&w, 41, BOOTLOG_END_FAULT, 3, 0x0001A2F4, 2, 95);
	CHECK(words_good(&w));
	CHECK(boot_close(&b, 42, RESET_SOFT, &w, phase_keep(2)));
	CHECK(b.end == BOOTLOG_END_FAULT && b.fatal == 3 && b.pc == 0x0001A2F4 && b.own[0] == 2 && b.ran_s == 95);
	CHECK(strstr(text(&b), " end=fault fatal=kernel_oops pc=0001A2F4 phase=climb ran=95s\n"));

	/* the watchdog: RAM cleared, the cause and the phase kept; the length not known */
	b = whole(41);
	CHECK(boot_close(&b, 42, 1u << 2, &none, phase_keep(3)));
	CHECK(b.end == BOOTLOG_END_WATCHDOG && b.own[0] == 3 && b.ran_s == 0xFFFFFFFFu && b.fatal == 0xFF);
	CHECK(strstr(text(&b), " end=watchdog phase=descent\n"));

	/* a lockup is a fault with no words; a pin reset a restart, whatever else is set */
	b = whole(41);
	CHECK(boot_close(&b, 42, RESET_LOCKUP, &none, 0) && b.end == BOOTLOG_END_FAULT && b.own[0] == 0xFF);
	b = whole(41);
	CHECK(boot_close(&b, 42, RESET_PIN | RESET_DOGS, &none, phase_keep(1)) && b.end == BOOTLOG_END_RESTART);
	CHECK(strstr(text(&b), " end=restart phase=ready\n"));

	/* a start that stopped at the card, then the watchdog: the step marked, 8191 ms or more */
	bootlog_new(&b, 41, 0);
	b.step[STEP_CLOCKS] = bootlog_step(BOOTLOG_GOOD, 3);
	b.step[STEP_POWER] = bootlog_step(BOOTLOG_GOOD, 12);
	b.step[STEP_SETTINGS] = bootlog_step(BOOTLOG_GOOD, 2);
	CHECK(boot_close(&b, 42, 1u << 2, &none, 0));
	CHECK(b.step[STEP_CARD] == bootlog_step(BOOTLOG_TIMEOUT, BOOTLOG_MS_MAX) && b.step[STEP_FS] >> 13 == BOOTLOG_NOT_REACHED);
	CHECK(strstr(text(&b), "settings:2,card:8191+:timeout,fs:-,") && strstr(text(&b), " end=watchdog\n"));

	/* the power went: nothing left, the record as it was; the same start not whole still marked */
	b = whole(41);
	CHECK(!boot_close(&b, 42, 0, &none, 0) && b.end == BOOTLOG_END_UNKNOWN);
	CHECK(strstr(text(&b), " took=650ms end=unknown\n"));
	bootlog_new(&b, 41, 0);
	CHECK(boot_close(&b, 42, 0, &none, 0) && b.step[STEP_CLOCKS] >> 13 == BOOTLOG_TIMEOUT && b.end == BOOTLOG_END_UNKNOWN);

	/* not the run before; a run that closed itself; another run's words; words spoilt */
	b = whole(40);
	CHECK(!boot_close(&b, 42, RESET_DOGS, &none, 0) && b.end == BOOTLOG_END_UNKNOWN);
	b = whole(41);
	b.end = BOOTLOG_END_COMMAND;
	CHECK(!boot_close(&b, 42, RESET_SOFT, &w, 0) && b.end == BOOTLOG_END_COMMAND);
	b = whole(41);
	words_leave(&w, 40, BOOTLOG_END_FAULT, 0, 0x100, 4, 7);
	CHECK(boot_close(&b, 42, RESET_SOFT, &w, 0) && b.end == BOOTLOG_END_RESTART && b.pc == 0);
	words_leave(&w, 41, BOOTLOG_END_FAULT, 0, 0x100, 4, 7);
	w.pc ^= 1;
	b = whole(41);
	CHECK(!words_good(&w) && boot_close(&b, 42, RESET_SOFT, &w, 0) && b.end == BOOTLOG_END_RESTART);

	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
