/* NIC-Tiros — the record's one time line (RECORD.md, *The streams*): the unit's own clock measured
 * against the GNSS's pulse, so every sample is placed on true seconds in software, no PLL; and each
 * sensor, on its own clock, filtered onto its stream's grid. Without a fix the crystal alone. */
#ifndef TIROS_TIMELINE_H
#define TIROS_TIMELINE_H
#include <stdint.h>

/* The unit's clock against the GNSS: local ticks (a free-running counter, nominal hz) to true
 * seconds since the session's start. */
struct clockfit {
	double nominal_hz, hz;       /* the counter's nominal rate and its measured one */
	uint64_t start_tick;         /* the session's step 0 */
	uint64_t pps_tick;           /* the last pulse's tick and its true time */
	double pps_s;
	int pulses;                  /* pulses taken; 0: the crystal alone */
};

void clock_start(struct clockfit *c, double nominal_hz, uint64_t start_tick);
/* A pulse captured at tick, its true time s seconds after the session's start (the GNSS's
 * whole second less the start's); a pulse whose interval strays over 500 ppm is refused. 0 taken. */
int clock_pps(struct clockfit *c, uint64_t tick, double s);
/* A tick's true time since the session's start, s. */
double clock_s(const struct clockfit *c, uint64_t tick);

/* A channel's grid: samples in at their true times, the grid's steps out at rate_hz, each the
 * channel filtered — when it comes faster than the grid, averaged over a grid step first (a box,
 * its first zero at the grid's rate), then interpolated linearly onto the step. */
#define GRID_DIMS 4
struct grid {
	double rate_hz, in_hz;       /* the grid's rate; the channel's own, nominal */
	int dims, box, in_box;
	double acc_t, acc_v[GRID_DIMS];
	int have_prev;
	double prev_t, prev_v[GRID_DIMS];
	uint64_t next_step;
};

void grid_start(struct grid *g, double rate_hz, double in_hz, int dims, uint64_t first_step);
/* A sample at its true time t: every grid step it completes handed to put (its step, its values). */
void grid_push(struct grid *g, double t, const double *v, void (*put)(void *arg, uint64_t step, const double *v), void *arg);

#endif
