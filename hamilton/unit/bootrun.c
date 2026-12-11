/* NIC-Tiros — a run's end, written into its record by the start after it (bootrun.h). */
#include <stddef.h>
#include "bootrun.h"
#include "crc32.h"

void words_leave(struct last_words *w, uint32_t number, uint8_t end, uint8_t fatal, uint32_t pc,
		 uint8_t phase, uint32_t ran_s)
{
	*w = (struct last_words){ WORDS_MARK, number, pc, ran_s, end, fatal, phase, 0, 0 };
	w->crc = crc32_update(0, w, offsetof(struct last_words, crc));
}

bool words_good(const struct last_words *w)
{
	return w->mark == WORDS_MARK && w->crc == crc32_update(0, w, offsetof(struct last_words, crc));
}

bool boot_close(struct bootlog *run, uint32_t number, uint16_t reset, const struct last_words *w,
		uint8_t kept)
{
	bool changed = false;
	uint8_t end;

	if (run->number + 1 != number || run->end != BOOTLOG_END_UNKNOWN) {
		return false;
	}
	if (!run->took_10ms) {
		for (unsigned i = 0; i < BOOTLOG_STEPS; i++) {
			if (run->step[i] >> 13 == BOOTLOG_NOT_REACHED) {
				run->step[i] = bootlog_step(BOOTLOG_TIMEOUT, BOOTLOG_MS_MAX);
				changed = true;
				break;
			}
		}
	}
	if (w && words_good(w) && w->number == run->number && w->end != BOOTLOG_END_UNKNOWN) {
		run->end = w->end;
		run->fatal = w->fatal;
		run->pc = w->pc;
		run->own[0] = w->phase;
		run->ran_s = w->ran_s;
		return true;
	}
	if (reset & RESET_PIN) {                /* with a pin reset the other bits are not looked at */
		end = BOOTLOG_END_RESTART;
	} else if (reset & RESET_DOGS) {
		end = BOOTLOG_END_WATCHDOG;
	} else if (reset & RESET_LOCKUP) {
		end = BOOTLOG_END_FAULT;
	} else if (reset & (RESET_CTRLAP | RESET_SOFT)) {
		end = BOOTLOG_END_RESTART;
	} else {
		return changed;                 /* a power-on, a wake: nothing left of the end */
	}
	run->end = end;
	if (kept & PHASE_KEPT) {
		run->own[0] = kept & 7u;
	}
	return true;
}
