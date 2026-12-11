/* NIC-Tiros — the magnet (magnet.h). */
#include <zephyr/kernel.h>
#include "magnet.h"
#include "pmic.h"

#define POLL_MS 20

static struct gpio_callback pmic_cb;
static volatile bool down;
static void (*event_cb)(enum magnet_event);
static struct k_work_delayable poll;
static bool was, counts;
static int64_t since;

static void on_pmic(const struct device *dev, struct gpio_callback *cb, uint32_t events)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	if (events & BIT(NPM13XX_EVENT_SHIPHOLD_PRESS)) {
		down = true;
	}
	if (events & BIT(NPM13XX_EVENT_SHIPHOLD_RELEASE)) {
		down = false;
	}
}

bool magnet_held(void)
{
	return down;
}

void magnet_forget(void)
{
	counts = false;
}

static void look(struct k_work *w)
{
	bool now = down;

	ARG_UNUSED(w);
	if (now && !was) {
		since = k_uptime_get();
		counts = true;
	}
	if (was && !now && counts && event_cb) {
		event_cb(k_uptime_get() - since >= MAGNET_OFF_MS ? MAGNET_OFF : MAGNET_SHORT);
	}
	was = now;
	k_work_reschedule(&poll, K_MSEC(POLL_MS));
}

int magnet_init(void (*cb)(enum magnet_event))
{
	int e;

	/* listened to first, then read, so that a release between the two is not lost */
	e = pmic_listen(&pmic_cb, on_pmic, BIT(NPM13XX_EVENT_SHIPHOLD_PRESS) |
			BIT(NPM13XX_EVENT_SHIPHOLD_RELEASE));
	if (e) {
		return e;
	}
	down = pmic_shphld_held();
	event_cb = cb;
	was = down;
	counts = false;
	k_work_init_delayable(&poll, look);
	k_work_reschedule(&poll, K_MSEC(POLL_MS));
	return 0;
}
