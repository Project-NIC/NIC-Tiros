/* NIC-Tiros — the record: Tiros's profile in MUF (RECORD.md), written through NIC-SDK's writer. */
#ifndef TIROS_RECORD_H
#define TIROS_RECORD_H
#include <stdint.h>
#include "muf.h"

enum rec_stream { REC_FAST, REC_SLOW, REC_GNSS, REC_EVENTS, REC_INFO, REC_CONST, REC_STREAMS };

struct rec_fast { int16_t acc[3], acc_hg[3], gyro[3], mag[3]; int32_t press_64pa; };
struct rec_slow { int16_t ptemp_cc, rh_c, air_t_cc; };
struct rec_gnss { int32_t lat_e7, lon_e7, h_mm; int16_t vel_cms[3]; uint8_t kind, sats, acc_dm, age_10ms; };
struct rec_info { int16_t imu_t_cc; uint16_t cell_mv; int8_t rssi; uint32_t utc, utc_step; int32_t utc_ns; };

int rec_begin(struct muf_writer *w, muf_write_fn write, void *ctx, uint16_t session, uint8_t unit,
	      const char *name, uint32_t fast_hz, uint64_t start_us, const char *table_csv,
	      const int32_t mag_off_nt[3], const int32_t mag_mat_e6[9], muf_place_fn place, uint32_t room);
/* place and room: the file's room in blocks, taken whole at its start, the head's mirror in its
 * last blocks (MUF.md §1, RECORD.md, *The room and the mirror*); NULL and 0 for none. */

/* The room nearly full: what is left holds only each stream's last block, the index and the end —
 * the file is to be ended now and the record goes on in the session's next file. */
#define REC_RESERVE (REC_STREAMS + 2u)
int rec_full(const struct muf_writer *w);
/* The file ended; returns the blocks it holds once cut — the end block's place and the head's
 * mirror after it. The platform copies the mirror's blocks from the room's last ones to just after
 * the end (rec_mirror_from → rec_mirror_to, w->heads of them) and cuts the file there; 0 on an
 * error. With no room: the blocks written, nothing to copy. */
uint32_t rec_end(struct muf_writer *w, uint8_t why);
static inline uint32_t rec_mirror_from(const struct muf_writer *w) { return w->room - w->heads; }
static inline uint32_t rec_mirror_to(const struct muf_writer *w) { return w->pos; }
/* The room full: the instant the session's next file begins, µs since 1970 — just after this
 * file's last fast step (0 unknown). Taken before rec_end; the next file's steps count from it. */
uint64_t rec_next_start(const struct muf_writer *w);

/* A block read at its place in the file, counted in blocks: 0 read, else an error. */
typedef int (*rec_read_fn)(void *ctx, uint32_t index, uint8_t block[MUF_BLOCK]);
/* A file found at a start, its length blocks (RECORD.md, *The room and the mirror*): the blocks
 * it keeps — the head's, then every block whole, of its session and in its number's order, through
 * the end if it has one — and *heads, the head's blocks. A file already cut keeps blocks − *heads.
 * Less than that, the file was never ended: the platform copies the mirror, the file's last *heads
 * blocks, to just after the kept ones and cuts the file there. 0: not Tiros's, or unreadable.
 * Fast for a cut file: its end, just before the mirror, is read first. */
uint32_t rec_whole(rec_read_fn read, void *ctx, uint32_t blocks, uint32_t *heads);
int rec_fast(struct muf_writer *w, const struct rec_fast *f);
int rec_slow(struct muf_writer *w, const struct rec_slow *s);
int rec_gnss(struct muf_writer *w, const struct rec_gnss *g);
int rec_event(struct muf_writer *w, uint32_t t_step, uint8_t event);
int rec_info(struct muf_writer *w, const struct rec_info *i);

#endif
