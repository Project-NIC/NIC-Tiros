/* NIC-Tiros — Ham's core (ham/README.md): every frame heard checked, read and kept per unit; the
 * height and the vertical speed from the pressures; commands made and signed; the state given to
 * the page as JSON; a line for Ham's log. Plain C over the units' own frames.c and seal.c —
 * the radio, the network and the files are the platform's. */
#ifndef TIROS_HAM_H
#define TIROS_HAM_H
#include <stddef.h>
#include <stdint.h>
#include "bootnames.h"
#include "frames.h"
#include "listen.h"
#include "pieces.h"
#include "seal.h"
#include "settings.h"
#include "smpfrag.h"

#define HAM_UNITS 64            /* the senders 1–63 */
#define HAM_ROUNDS_MAX 4096u    /* a late Ham tries the count's rounds up to 1 M frames */

struct ham_unit {
	int known;
	/* the count: signed frames move it, the open live view keeps its own for the losses */
	uint32_t count_signed, count_live;
	int have_signed, have_live;
	uint32_t frames, lost;
	/* the last heard, and on which channel (CH_A, CH_B): a command held for the unit goes there */
	int ch;
	int ask;                    /* its last live frame asked for a word: LINK (RADIO.md) */
	uint32_t heard_ms;
	int16_t rssi_dbm;
	int8_t snr_db;
	/* the beacon */
	int have_beacon;
	struct beacon beacon;
	uint32_t beacon_ms;
	/* the live view and what Ham makes of it */
	int have_live_frame;
	struct live live;
	int32_t p0_64pa;            /* the pressure at the start: the last before the climb */
	float alt_m, vs_ms, alt_max_m;
	uint32_t alt_ms;
	uint8_t phase, events;
	uint16_t cell_mv;
	int have_fix;
	struct fix fix;             /* the last fix, from a beacon or the live view */
	uint32_t fix_ms;
	/* the last answer to Ham */
	int have_answer;
	struct answer answer;
	uint32_t answer_ms;
};

/* The pieces of a table or a boot log, one unit's at a time — the one Ham asked. */
struct ham_pieces {
	uint8_t from;
	enum pieces_state state;
	struct pieces p;
};

/* A frame of SMP relayed (RADIO.md, 7): one at a time, to the unit asked, its answer joined. */
struct ham_smp {
	uint8_t to;                 /* the unit asked; 0 none */
	int whole;                  /* its answer whole in in.buf, in.len */
	struct smpfrag in;
};

struct ham {
	uint16_t set;
	uint8_t key[16];
	uint8_t me;                 /* 64 the master, 65–67 the backups */
	int beacon_hidden;          /* BEACON_SECRET, on by default */
	uint32_t count;             /* Ham's own count, kept by the platform through a restart */
	ccm_fn ccm;
	uint8_t last_sender;        /* of the last frame taken */
	struct ham_pieces table, log;
	struct ham_smp smp;
	struct ham_unit unit[HAM_UNITS];
};

enum ham_rx {
	HAM_RX_BEACON = 1, HAM_RX_LIVE, HAM_RX_ANSWER, HAM_RX_PIECE, HAM_RX_OTHER, HAM_RX_SMP,
	HAM_RX_SHORT = -1, HAM_RX_OTHER_SET = -2, HAM_RX_NOT_A_UNIT = -3, HAM_RX_BAD_TAG = -4,
	HAM_RX_BAD_FRAME = -5,
};

void ham_start(struct ham *h, uint16_t set, const uint8_t key[16], uint8_t me, ccm_fn ccm);
/* A frame heard on channel ch (CH_A, CH_B: Ham has a radio on each, both listening all the time),
 * with its signal and Ham's time; in is changed (a hidden beacon opened). */
enum ham_rx ham_rx(struct ham *h, int ch, uint8_t *in, size_t len, int16_t rssi_dbm, int8_t snr_db, uint32_t t_ms);
/* A command made and signed: target 1–63 or 255; returns its length, 0 when Ham is no master. */
size_t ham_command(struct ham *h, uint8_t *out, uint8_t target, uint8_t command, int has_arg, uint8_t arg);
/* Ham's word to a unit whose last live frame asked for one (LIVE_CHANNEL auto, RADIO.md): LINK, B
 * while it was heard on B at LINK_SNR_MIN_DB or better, else A; made, signed and the ask taken —
 * sent at once on the channel it was heard on. Its length; 0 none asked, or Ham no master. */
size_t ham_link(struct ham *h, uint8_t *out, uint8_t unit);
/* Whether a command to target goes now (0) or waits for the unit's next frame (1): a unit in
 * flight or landed listens only LISTEN_MS after each frame it sends (RADIO.md, listen.h). */
int ham_held(const struct ham *h, uint8_t target, uint32_t t_ms);
/* A unit forgotten: Ham no longer counts it — not in its state, not in the channel it listens on,
 * no command held for it — until a frame of it is heard again. Its frames' count stays, so no
 * frame is taken twice. */
void ham_forget(struct ham *h, uint8_t id);
/* A table checked as a unit takes it (settings.c): 0 good, else the table_result and *bad_line. */
int ham_table_check(const char *text, size_t len, int *bad_line);
/* A table cut into pieces (RADIO.md, 5), each signed; returns how many, 0 refused — and refused to a
 * unit Ham knows to be flying or landed: on the pad alone, a landed one disarmed first. frames[i] holds
 * up to PIECE_HEAD_LEN + PIECE_TEXT + TAG_LEN bytes. *crc the CRC-32 of the whole. */
#define HAM_FRAME_MAX (PIECE_HEAD_LEN + PIECE_TEXT + TAG_LEN)
size_t ham_table_frames(struct ham *h, uint8_t target, const char *text, size_t len,
			uint8_t frames[PIECES_MAX][HAM_FRAME_MAX], size_t lens[PIECES_MAX], uint32_t *crc);
/* A frame of SMP from the page to a unit (RADIO.md, 7), in its fragments, each signed; how many, 0
 * refused: Ham no master, the target not 1–63, the frame too long, or a unit Ham knows to be
 * flying or landed. Any answer of an earlier one is let go. */
#define HAM_SMP_FRAMES ((SMP_FRAME_MAX + SMP_PIECE_MAX - 1) / SMP_PIECE_MAX)
#define HAM_SMP_FRAME_MAX (SMP_HEAD_LEN + SMP_PIECE_MAX + TAG_LEN)
size_t ham_smp_frames(struct ham *h, uint8_t target, const uint8_t *frame, size_t len,
		      uint8_t frames[HAM_SMP_FRAMES][HAM_SMP_FRAME_MAX], size_t lens[HAM_SMP_FRAMES]);
/* The unit's answer to it, joined: its length, 0 while not whole. */
size_t ham_smp_answer(const struct ham *h, uint8_t *out, size_t cap);
/* The table read from a unit, joined: its length, 0 while not whole. */
size_t ham_table_text(const struct ham *h, uint8_t unit, char *out, size_t cap);
/* a unit's boot log once whole: its records as they came, the newest first, up to max of them;
 * how many. Their text is hamilton_boot_text()'s, the lines BOOT.LOG holds (BOOTLOG.md). */
unsigned ham_bootlog_records(const struct ham *h, uint8_t unit, uint8_t *out, unsigned max);

/* The state for the page; returns the length written, 0 when cap is too small. */
size_t ham_json(const struct ham *h, char *out, size_t cap, uint32_t t_ms);
/* A line of Ham's log: "t_ms,rssi,snr,hex\n" — every frame heard, kept as it came. */
size_t ham_log_line(char *out, size_t cap, const uint8_t *in, size_t len, int16_t rssi_dbm, int8_t snr_db,
		    uint32_t t_ms);
/* The height above p0 from the pressure (the international barometric formula). */
float ham_height_m(int32_t p_64pa, int32_t p0_64pa);

#endif
