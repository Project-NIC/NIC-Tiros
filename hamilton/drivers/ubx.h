/* NIC-Tiros — u-blox's UBX protocol for the MIA-M10Q on a UART: frames made and checked (its
 * 8-bit Fletcher sum), a stream of bytes parsed frame by frame, NAV-PVT read, the receiver set up
 * by CFG-VALSET in RAM. The configuration keys checked against u-blox's M10 SPG 5.10 interface
 * description (UBX-21035062 R03, §4.9 and its defaults in §5). */
#ifndef TIROS_UBX_H
#define TIROS_UBX_H
#include <stddef.h>
#include <stdint.h>

#define UBX_MAX 100u          /* NAV-PVT's 92 B and the head */

struct ubx_parser {
	uint8_t state, cls, id, ck_a, ck_b;
	uint16_t len, at;
	uint8_t payload[UBX_MAX];
};

struct nav_pvt {
	uint32_t itow_ms;
	uint16_t year;
	uint8_t month, day, hour, min, sec, valid;  /* valid: bit 0 date, 1 time, 2 fully resolved */
	int32_t nano;
	uint8_t fix_type;                           /* 0 none, 2 2D, 3 3D */
	uint8_t flags;                              /* bit 0 gnssFixOK */
	uint8_t num_sv;
	int32_t lon_e7, lat_e7, height_mm, hmsl_mm;
	uint32_t hacc_mm, vacc_mm;
	int32_t vel_mms[3];                         /* north, east, down */
};

/* A frame: returns its length (8 + payload), 0 when out is too small. */
size_t ubx_frame(uint8_t *out, size_t cap, uint8_t cls, uint8_t id, const uint8_t *payload, uint16_t len);
void ubx_reset(struct ubx_parser *p);
/* A byte from the UART: 1 when a whole frame with a good sum has come (p->cls, id, len, payload). */
int ubx_byte(struct ubx_parser *p, uint8_t c);
/* NAV-PVT from a frame's payload: 0 good. */
int ubx_nav_pvt(const struct ubx_parser *p, struct nav_pvt *v);
/* The unit's set-up as one CFG-VALSET frame: UBX out on UART1 and NMEA off, NAV-PVT every
 * epoch, the rate, the airborne < 4 g model. Returns its length. */
size_t ubx_setup(uint8_t *out, size_t cap, uint16_t rate_ms);

#endif
