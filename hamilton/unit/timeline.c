/* NIC-Tiros — the record's one time line, as timeline.h sets it out. */
#include <math.h>
#include <string.h>
#include "timeline.h"

void clock_start(struct clockfit *c, double nominal_hz, uint64_t start_tick)
{
	memset(c, 0, sizeof(*c));
	c->nominal_hz = c->hz = nominal_hz;
	c->start_tick = start_tick;
}

int clock_pps(struct clockfit *c, uint64_t tick, double s)
{
	if (c->pulses) {
		double ds = s - c->pps_s, hz = (double)(tick - c->pps_tick) / ds;
		if (ds <= 0 || fabs(hz / c->nominal_hz - 1.0) > 500e-6) {
			return -1;
		}
		/* the rate averaged over the last pulses, quickly at first: the crystal drifts with heat */
		double k = c->pulses < 8 ? 1.0 / (c->pulses + 1) : 1.0 / 8;
		c->hz += k * (hz - c->hz);
	}
	c->pps_tick = tick;
	c->pps_s = s;
	c->pulses++;
	return 0;
}

double clock_s(const struct clockfit *c, uint64_t tick)
{
	if (!c->pulses) {
		return (double)(int64_t)(tick - c->start_tick) / c->nominal_hz;
	}
	return c->pps_s + (double)(int64_t)(tick - c->pps_tick) / c->hz;
}

void grid_start(struct grid *g, double rate_hz, double in_hz, int dims, uint64_t first_step)
{
	memset(g, 0, sizeof(*g));
	g->rate_hz = rate_hz;
	g->in_hz = in_hz;
	g->dims = dims > GRID_DIMS ? GRID_DIMS : dims;
	g->box = in_hz > rate_hz ? (int)(in_hz / rate_hz + 0.5) : 1;
	g->next_step = first_step;
}

static void take(struct grid *g, double t, const double *v, void (*put)(void *, uint64_t, const double *), void *arg)
{
	if (g->have_prev) {
		for (;;) {
			double ts = (double)g->next_step / g->rate_hz, out[GRID_DIMS];
			if (ts > t) {
				break;
			}
			if (ts >= g->prev_t) {
				double a = t > g->prev_t ? (ts - g->prev_t) / (t - g->prev_t) : 1.0;
				for (int k = 0; k < g->dims; k++) {
					out[k] = g->prev_v[k] + a * (v[k] - g->prev_v[k]);
				}
				put(arg, g->next_step, out);
			}
			g->next_step++;
		}
	}
	g->have_prev = 1;
	g->prev_t = t;
	memcpy(g->prev_v, v, sizeof(double) * (size_t)g->dims);
}

void grid_push(struct grid *g, double t, const double *v, void (*put)(void *arg, uint64_t step, const double *v), void *arg)
{
	if (g->box <= 1) {
		take(g, t, v, put, arg);
		return;
	}
	g->acc_t += t;
	for (int k = 0; k < g->dims; k++) {
		g->acc_v[k] += v[k];
	}
	if (++g->in_box == g->box) {
		double m[GRID_DIMS];
		for (int k = 0; k < g->dims; k++) {
			m[k] = g->acc_v[k] / g->box;
			g->acc_v[k] = 0;
		}
		take(g, g->acc_t / g->box, m, put, arg);
		g->acc_t = 0;
		g->in_box = 0;
	}
}
