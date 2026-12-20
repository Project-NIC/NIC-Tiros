/* NIC-Tiros — a unit's logic above Hamilton's machine (hamilton/README.md, RADIO.md): the frames it sends
 * and when — the live view, the beacon, the answers, its table and boot log in pieces — when it
 * listens, what it does with what it hears, the file per phase. Plain C: the radio, the record's
 * files and the power are the platform's, given as calls in unit_io. */
#ifndef TIROS_UNIT_H
#define TIROS_UNIT_H
#include <stddef.h>
#include <stdint.h>
#include "airtime.h"
#include "frames.h"
#include "hamilton.h"
#include "lastfix.h"
#include "listen.h"
#include "pieces.h"
#include "recfile.h"
#include "seal.h"
#include "settings.h"
#include "smpfrag.h"

struct unit_io {
	/* send a frame in this mode (the platform's radio); 0 sent */
	int (*send)(void *ctx, const uint8_t *frame, size_t len, const struct radio_use *mode);
	/* a file per phase: begin (index, rate), end — recfile.h's acts; at an end the index is why
	 * it ends: MUF's 1 a command, 3 the cell low, 6 the time set out; Tiros's 16 landed and
	 * reported, 17 the launch never came (RECORD.md, The end) */
	void (*file)(void *ctx, enum recfile_act act, unsigned index, uint32_t rate_hz);
	void (*power_off)(void *ctx);              /* the ship mode */
	/* the boot log's newest n records, 64 B each, into out; returns how many */
	unsigned (*boot_log)(void *ctx, uint8_t *out, unsigned n);
	/* an event of the machine for the record's event stream, when it truly fell (NULL: none) */
	void (*event)(void *ctx, uint8_t event, uint32_t t_ms);
	/* a table taken from Ham, to be kept through a restart (NULL: none) */
	void (*table)(void *ctx, const struct settings *s);
	/* what runs now (hamilton/README.md, The states): the sensors, the GNSS — told at each change
	 * (NULL: none) */
	void (*parts)(void *ctx, int sensors, int gnss);
	/* a frame of SMP whole from the master Ham, for MCUmgr (RADIO.md, 7); its answer comes back
	 * by unit_smp_out (NULL: none, the frame answered 2, unknown) */
	void (*smp)(void *ctx, const uint8_t *frame, size_t len);
	void *ctx;
};

/* What the sensors say this tick (the platform's sampling, already on the time line). */
struct unit_in {
	float accel_g, height_m;      /* height from the pressure, NAN unknown */
	int32_t pressure_64pa;
	int16_t roll_dps;
	uint16_t cell_mv;
	int cell_empty;
	int has_fix;                  /* a new fix this tick */
	struct fix fix;
	float fix_hacc_m;
};

struct unit {
	struct settings s;
	struct hamilton h;
	struct duty duty;
	struct lastfix lf;
	struct unit_io io;
	ccm_fn ccm;
	uint16_t set;
	uint8_t key[16], me;
	uint32_t count;               /* its own, every frame sent; kept by the platform through a restart */
	uint32_t ham_count;           /* the master's, the last command taken */
	int have_ham_count;
	/* the live view, and its channel in flight (LIVE_CHANNEL; auto: Ham's word asked for) */
	uint32_t live_next_ms, live_n, live_gnss_ms;
	int live_ch;                  /* CH_A or CH_B: where the live view goes in flight */
	int ask_out;                  /* an ask sent, no word of Ham's yet */
	unsigned asks_missed;         /* asks in a row unanswered */
	uint32_t ask_next_ms, probe_next_ms;
	uint8_t events;               /* the record's event n as bit n−1 (RADIO.md) */
	/* the beacon */
	uint32_t landed_ms, beacon_next_ms;
	/* listening after a frame sent: until this, in this mode */
	uint32_t listen_until_ms;
	struct radio_use listen_mode;
	struct radio_use heard_mode;  /* the mode the last frame for this unit was heard in: its answer's */
	/* the table coming in, and the file per phase */
	struct pieces table_in;
	struct smpfrag smp_in;        /* a frame of SMP coming in */
	uint32_t file_hz;
	unsigned file_index;
	enum ham_state last_state;
	int by_command;               /* the state changed by a command since the last tick */
	int heard;                    /* a frame of Ham's, its tag good, since the last tick */
	int sensors_on, gnss_on;      /* what runs, as last told to the platform; −1 not told yet */
	int power_by_ham;             /* a Ham's POWER holds, until the next arming */
	int8_t power_dbm;             /* what that POWER set, while finding */
	int8_t ham_rssi;              /* the last signal heard from a Ham */
	struct fix last_live_fix;
	uint32_t last_live_fix_step;
	int live_fix_new;
};

void unit_init(struct unit *u, uint16_t set, const uint8_t key[16], uint8_t me, ccm_fn ccm, const struct unit_io *io,
	       uint32_t count, uint32_t t_ms);
/* A tick of the unit's time line (1 ms on the unit; any steady step in the tests). */
void unit_tick(struct unit *u, const struct unit_in *in, uint32_t t_ms);
/* A frame heard by its radio; taken only when the unit listens (unit_listening). */
void unit_rx(struct unit *u, uint8_t *frame, size_t len, int16_t rssi_dbm, uint32_t t_ms);
/* MCUmgr's answer to the frame of SMP unit_io.smp gave: in its fragments to the master Ham, where
 * the frame was heard. */
void unit_smp_out(struct unit *u, const uint8_t *frame, size_t len, uint32_t t_ms);
/* The power a frame goes out at on this channel: the table's TX_DBM, or what a Ham's POWER set
 * while finding; on channel B never over CHANNEL_B_MAX_DBM. */
int8_t unit_power(const struct unit *u, uint32_t freq_hz);
/* Whether the radio should listen now, and how. */
int unit_listening(const struct unit *u, uint32_t t_ms, struct radio_use *mode);

/* TIROS.SET as RADIO.md sets it out: "set = N", "key = 32 hex digits", "number = N", any order,
 * CR or LF; 0 good, −1 refused. */
int tiros_set_parse(const char *text, size_t len, uint16_t *set, uint8_t key[16], uint8_t *number);

#endif
