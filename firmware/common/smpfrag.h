/* NIC-Tiros — an SMP frame in fragments over the radio (RADIO.md, 7): the fragment byte as
 * the frame over ESB has it in Strelka's way — bits 7–6 the kind, 0 a whole frame, 1 the first,
 * 2 a middle one, 3 the last; bits 5–0 the fragment's index — each fragment in a frame of type 7,
 * signed as every frame. One frame joined at a time, from one sender. */
#ifndef TIROS_SMPFRAG_H
#define TIROS_SMPFRAG_H
#include <stddef.h>
#include <stdint.h>
#include "frames.h"

#define SMP_FRAME_MAX 2048u  /* an SMP frame, its header and CBOR: 10 fragments at most */

enum smpfrag_kind { SMPFRAG_WHOLE = 0, SMPFRAG_FIRST = 1, SMPFRAG_MIDDLE = 2, SMPFRAG_LAST = 3 };

struct smpfrag {
	uint8_t buf[SMP_FRAME_MAX];
	size_t len;
	uint8_t next;            /* the index awaited */
	int open;                /* a first fragment taken, the last not yet */
};

void smpfrag_reset(struct smpfrag *f);
/* A fragment taken: 1 the frame whole (f->buf, f->len), 0 more to come, −1 dropped — out of
 * order or too long, the frame begun let go. */
int smpfrag_add(struct smpfrag *f, uint8_t frag, const uint8_t *p, size_t len);
/* How many fragments a frame of len goes in; 0 none or too long. */
size_t smpfrag_count(size_t len);
/* The fragment byte of fragment i of count. */
uint8_t smpfrag_byte(size_t i, size_t count);

#endif
