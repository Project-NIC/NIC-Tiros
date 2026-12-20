/* NIC-Tiros — SMP over the radio on a unit (RADIO.md, 7; hamilton/FIRMWARE.md, The updates). */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* A frame of SMP the unit's logic joined (unit_io.smp), handed to MCUmgr as a request. */
void smp_radio_request(const uint8_t *frame, size_t len);
/* MCUmgr's answer, once made: its length, 0 none waiting; taken by the radio's thread, which sends
 * it in its fragments (unit_smp_out). */
size_t smp_radio_answer(uint8_t *out, size_t cap);
