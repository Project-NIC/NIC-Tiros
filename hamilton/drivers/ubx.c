/* NIC-Tiros — u-blox's UBX, as ubx.h sets it out. */
#include <string.h>
#include "ubx.h"

static void sum(const uint8_t *d, size_t n, uint8_t *a, uint8_t *b)
{
	for (size_t i = 0; i < n; i++) {
		*a = (uint8_t)(*a + d[i]);
		*b = (uint8_t)(*b + *a);
	}
}

size_t ubx_frame(uint8_t *out, size_t cap, uint8_t cls, uint8_t id, const uint8_t *payload, uint16_t len)
{
	uint8_t a = 0, b = 0;
	if (cap < (size_t)len + 8) {
		return 0;
	}
	out[0] = 0xB5; out[1] = 0x62; out[2] = cls; out[3] = id;
	out[4] = (uint8_t)len; out[5] = (uint8_t)(len >> 8);
	if (len) {
		memcpy(out + 6, payload, len);
	}
	sum(out + 2, (size_t)len + 4, &a, &b);
	out[6 + len] = a;
	out[7 + len] = b;
	return (size_t)len + 8;
}

void ubx_reset(struct ubx_parser *p)
{
	memset(p, 0, sizeof(*p));
}

int ubx_byte(struct ubx_parser *p, uint8_t c)
{
	switch (p->state) {
	case 0: p->state = c == 0xB5; return 0;
	case 1: p->state = c == 0x62 ? 2 : (c == 0xB5); return 0;
	case 2: p->cls = c; p->ck_a = c; p->ck_b = c; p->state = 3; return 0;
	case 3: p->id = c; sum(&c, 1, &p->ck_a, &p->ck_b); p->state = 4; return 0;
	case 4: p->len = c; sum(&c, 1, &p->ck_a, &p->ck_b); p->state = 5; return 0;
	case 5:
		p->len |= (uint16_t)(c << 8);
		sum(&c, 1, &p->ck_a, &p->ck_b);
		p->at = 0;
		p->state = p->len > UBX_MAX ? 0 : p->len ? 6 : 7;
		return 0;
	case 6:
		p->payload[p->at++] = c;
		sum(&c, 1, &p->ck_a, &p->ck_b);
		if (p->at == p->len) {
			p->state = 7;
		}
		return 0;
	case 7: p->state = c == p->ck_a ? 8 : 0; return 0;
	case 8: p->state = 0; return c == p->ck_b;
	default: p->state = 0; return 0;
	}
}

static uint32_t u32(const uint8_t *d) { return (uint32_t)(d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24); }

int ubx_nav_pvt(const struct ubx_parser *p, struct nav_pvt *v)
{
	const uint8_t *d = p->payload;
	if (p->cls != 0x01 || p->id != 0x07 || p->len != 92) {
		return -1;
	}
	v->itow_ms = u32(d);
	v->year = (uint16_t)(d[4] | d[5] << 8);
	v->month = d[6]; v->day = d[7]; v->hour = d[8]; v->min = d[9]; v->sec = d[10]; v->valid = d[11];
	v->nano = (int32_t)u32(d + 16);
	v->fix_type = d[20]; v->flags = d[21]; v->num_sv = d[23];
	v->lon_e7 = (int32_t)u32(d + 24); v->lat_e7 = (int32_t)u32(d + 28);
	v->height_mm = (int32_t)u32(d + 32); v->hmsl_mm = (int32_t)u32(d + 36);
	v->hacc_mm = u32(d + 40); v->vacc_mm = u32(d + 44);
	for (int k = 0; k < 3; k++) {
		v->vel_mms[k] = (int32_t)u32(d + 48 + 4 * k);
	}
	return 0;
}

/* a key and its value, the value's size by the key's bits 30–28: 1 a bit, 2 one byte, 3 two, 4 four */
static size_t kv(uint8_t *d, uint32_t key, uint32_t value)
{
	unsigned size = (key >> 28) & 7, n = size <= 2 ? 1 : size == 3 ? 2 : 4;
	for (int i = 0; i < 4; i++) d[i] = (uint8_t)(key >> 8 * i);
	for (unsigned i = 0; i < n; i++) d[4 + i] = (uint8_t)(value >> 8 * i);
	return 4 + n;
}

/* The keys and UBX-CFG-VALSET, 0x06 0x8A, as u-blox's M10 SPG 5.10 interface description gives
 * them (UBX-21035062 R03: 3.10.5; Tables 57, 19, 36, 20; the dynamic model's 8, AIR4, Table 23). */
size_t ubx_setup(uint8_t *out, size_t cap, uint16_t rate_ms)
{
	uint8_t p[64] = { 0x00, 0x01, 0, 0 };          /* version 0, the RAM layer */
	size_t n = 4;
	n += kv(p + n, 0x10740001u, 1);                /* CFG-UART1OUTPROT-UBX */
	n += kv(p + n, 0x10740002u, 0);                /* CFG-UART1OUTPROT-NMEA */
	n += kv(p + n, 0x20910007u, 1);                /* CFG-MSGOUT-UBX_NAV_PVT_UART1: every epoch */
	n += kv(p + n, 0x30210001u, rate_ms);          /* CFG-RATE-MEAS */
	n += kv(p + n, 0x20110021u, 8);                /* CFG-NAVSPG-DYNMODEL: airborne < 4 g */
	return ubx_frame(out, cap, 0x06, 0x8A, p, (uint16_t)n);
}
