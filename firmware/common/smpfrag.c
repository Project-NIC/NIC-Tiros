/* NIC-Tiros — an SMP frame in fragments (smpfrag.h). */
#include <string.h>
#include "smpfrag.h"

void smpfrag_reset(struct smpfrag *f)
{
	f->len = 0;
	f->next = 0;
	f->open = 0;
}

int smpfrag_add(struct smpfrag *f, uint8_t frag, const uint8_t *p, size_t len)
{
	unsigned kind = frag >> 6, index = frag & 0x3Fu;

	if (kind == SMPFRAG_WHOLE || kind == SMPFRAG_FIRST) {
		smpfrag_reset(f);
		if (index != 0) {
			return -1;
		}
		f->open = kind == SMPFRAG_FIRST;
	} else if (!f->open || index != f->next) {
		smpfrag_reset(f);
		return -1;
	}
	if (len > SMP_FRAME_MAX - f->len) {
		smpfrag_reset(f);
		return -1;
	}
	memcpy(f->buf + f->len, p, len);
	f->len += len;
	f->next = (uint8_t)(index + 1);
	if (kind == SMPFRAG_WHOLE || kind == SMPFRAG_LAST) {
		f->open = 0;
		return 1;
	}
	return 0;
}

size_t smpfrag_count(size_t len)
{
	if (!len || len > SMP_FRAME_MAX) {
		return 0;
	}
	return (len + SMP_PIECE_MAX - 1) / SMP_PIECE_MAX;
}

uint8_t smpfrag_byte(size_t i, size_t count)
{
	unsigned kind = count == 1 ? SMPFRAG_WHOLE : i == 0 ? SMPFRAG_FIRST
			: i + 1 == count ? SMPFRAG_LAST : SMPFRAG_MIDDLE;
	return (uint8_t)(kind << 6 | (i & 0x3Fu));
}
