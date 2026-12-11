/* NIC-Tiros — the time line: a crystal 40 ppm fast and drifting, measured against the GNSS's
 * pulse; a 1920 Hz motion channel and a 240 Hz barometer laid on a 1000 Hz grid in true time. */
#include <math.h>
#include <stdio.h>
#include "timeline.h"

#define PI_ 3.14159265358979323846

static int failed, passed;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static double worst_motion, worst_baro;
static uint64_t steps_motion, steps_baro, last_motion = 0;
static int gaps;

static double motion(double t) { return sin(2 * PI_ * 7.0 * t) + 0.3 * sin(2 * PI_ * 31.0 * t); }   /* a shaking flight */
static double press(double t) { return 101325.0 - 1200.0 * t + 5.0 * sin(2 * PI_ * 2.0 * t); }

static void put_motion(void *arg, uint64_t step, const double *v)
{
	(void)arg;
	double t = step / 1000.0, e = fabs(v[0] - motion(t));
	if (steps_motion && step != last_motion + 1) gaps++;
	last_motion = step;
	if (t > 1.0 && e > worst_motion) worst_motion = e;
	steps_motion++;
}
static void put_baro(void *arg, uint64_t step, const double *v)
{
	(void)arg;
	double t = step / 1000.0, e = fabs(v[0] - press(t));
	if (t > 1.0 && e > worst_baro) worst_baro = e;
	steps_baro++;
}

int main(void)
{
	struct clockfit c;
	struct grid gm, gb;
	const double f0 = 32768.0;                          /* the RTC's crystal */
	/* the crystal: 40 ppm fast, drifting 2 ppm a minute as it warms */
	#define LOCAL(t) ((uint64_t)llround(f0 * ((t) * (1 + 40e-6) + 1e-6 * (t) * (t) / 60.0)))

	clock_start(&c, f0, 0);
	/* without a pulse: the crystal's error grows */
	CHECK(fabs(clock_s(&c, LOCAL(10.0)) - 10.0) > 300e-6);
	for (int s = 1; s <= 120; s++) CHECK(clock_pps(&c, LOCAL((double)s), (double)s) == 0 || s < 1);
	double worst = 0;
	for (double t = 100; t < 120; t += 0.137) { double e = fabs(clock_s(&c, LOCAL(t)) - t); if (e > worst) worst = e; }
	printf("  the clock against the pulse: %.1f µs at worst between pulses\n", worst * 1e6);
	CHECK(worst < 50e-6);                               /* within a step of a 20 kHz grid */
	CHECK(clock_pps(&c, LOCAL(121.0) + 1000, 121.0) == -1);   /* a pulse 30 ms off: refused */

	/* the grids: from the start, each sensor on its own clock read through the fit */
	clock_start(&c, f0, 0);
	grid_start(&gm, 1000, 1920, 1, 0);
	grid_start(&gb, 1000, 240, 1, 0);
	double tm = 0, tb = 0;
	for (double t = 0; t < 60.0; ) {
		/* the motion sensor's own clock: 1920 Hz, 0.3 % slow */
		double next_m = tm + 1.0 / (1920 * 0.997), next_b = tb + 1.0 / (240 * 1.002);
		t = next_m < next_b ? next_m : next_b;
		if (t >= floor(t) && (int)floor(t) > c.pulses - 1 + 0 && floor(t) >= 1 && c.pulses < (int)floor(t))
			clock_pps(&c, LOCAL(floor(t)), floor(t));
		if (next_m <= next_b) {
			tm = next_m;
			/* its sample stamped by the unit's counter when read, then through the fit */
			double v = motion(tm), ts = clock_s(&c, LOCAL(tm));
			grid_push(&gm, ts, &v, put_motion, 0);
		} else {
			tb = next_b;
			double v = press(tb), ts = clock_s(&c, LOCAL(tb));
			grid_push(&gb, ts, &v, put_baro, 0);
		}
	}
	printf("  1920 Hz onto 1000 Hz: %.4f at worst of 1.3; 240 Hz onto 1000 Hz: %.2f Pa at worst; %llu and %llu steps\n",
	       worst_motion, worst_baro, (unsigned long long)steps_motion, (unsigned long long)steps_baro);
	CHECK(steps_motion > 59900 && steps_motion < 60001 && gaps == 0);   /* every step once, none lost */
	CHECK(steps_baro > 59900 && steps_baro < 60001);
	CHECK(worst_motion < 0.05);                         /* the box's loss at 31 Hz and the interpolation */
	CHECK(worst_baro < 0.5);                            /* the pressure's grid within half a pascal */

	printf("%d passed, %d failed\n", passed, failed);
	return failed != 0;
}
