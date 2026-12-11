<div align="center">

# The record

**Tiros's profile in NIC-SDK's MUF.**

↑ [NIC-Tiros](README.md)

</div>

---

Tiros writes **MUF**, Project-NIC's format
([`MUF.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/MUF.md), its core); this is Tiros's
profile — its streams, its groups, its fields. The mark and the extension **`MUFT`**; a file
`S00007T01.MUFT`, the session, then the unit's number.

## A file per phase

**A rate per phase is a file per phase** — a MUF stream has one rate, and a layout changed is a new
file with its own head (`MUF.md`, §10). At a change of phase (ready, climb, descent, landed —
[`hamilton/`](hamilton/README.md)) whose rate (`REC_READY`, `REC_CLIMB`, `REC_DESC`, `REC_LANDED`,
[`SETTINGS.md`](SETTINGS.md)) differs from the one running, the file is ended and the next begun;
an equal rate keeps the file. So **a rocket** with the default table writes two — the climb at
1000 Hz, the descent at 100 Hz — and **a plane** (`APOGEE_M 0`, no top looked for) **one, from the
launch to the end**. The same session, the files lettered in order: `S00007T01.MUFT`, then
`S00007T01B.MUFT`, `C`, … Each file's step 0 is its own start, laid in the GNSS's time as every
file's is, so the files join without a gap; the event that changed the phase (3, the apogee) is
the last of the one file and the start of the next.

## The room and the mirror

A file **takes its room when it opens** and writes **the head's mirror** — the head and its two
continuations again, the same bytes — in the room's last three blocks (`MUF.md`, §1): a bad first
sector does not blind the record. **The room is a sixteenth of the memory, or what is free if that
is less: 8 MB on Baker, 0.5–2 GB on Able's card of 8–32 GB** (`calc/out/record.md`) — a rocket's
whole flight is some 0.5 MB; Baker's room holds some 4 minutes at 1000 Hz, Able's 4.5–18 hours.

**At its end the file is cut:** the mirror is copied to the three blocks after the end block and
the file shortened there, so a flight takes what it wrote and the next file has the rest. **A room
that fills** — eight blocks from the mirror, enough for every stream's last block, the index and the
end — ends the file with the reason 18 and the record goes on in the session's next file, lettered
on as at a change of phase, its step 0 where the last one stopped. **A file never ended** — the
cell gone, a fall — keeps its whole room with the mirror at its end, and is read as it is; the
firmware cuts it after its last whole block at the next start, before a new session opens — a
block whole when its CRC holds, its session is the file's and its number follows the one before;
the mirror copied there, as at an end. A file cut already is known by its end just before the
mirror and left as it is.

## The streams

| kind | stream | rate | steps a block | a step | a block every |
|---|---|---|---|---|---|
| 0x10 | **fast data** — the motion, the field, the pressure | as set per phase (`REC_CLIMB`, `REC_DESC`, …): **1000 Hz** and **100 Hz** by default | 17 | 28 B | 17 ms at 1000 Hz |
| 0x11 | **slow data** — the air and the barometer's temperature | 10 Hz | 80 | 6 B | 8 s, written at least every 3 s |
| 0x12 | **position** — the GNSS's fixes | 10 Hz | 21 | 22 B | 2.1 s |
| 0x13 | **events** — irregular | — | 96 | 5 B | at each event |
| 0x05 | **information** — the device and the time | 1 Hz | 28 | 17 B | 28 s, written at least every 3 s |
| 0x06 | **constants** — the magnetometer's calibration | once | 1 | 48 B | after the head |

Every sensor runs on its own clock; the firmware filters each onto its stream's grid, and lays the
grids in the GNSS's time — it measures its own clock against the GNSS's pulse and places the steps
on true seconds (in software, no PLL); without a fix they run on the crystal, the head's byte 23
saying which.

## The groups — 22: eight in the head, thirteen and one in two continuations

One group, one unit: latitude and longitude apart from the height.

| name | stream | first, count | type (letter) | unit | scale: mantissa × 10^exp10 | what |
|---|---|---|---|---|---|---|
| `ACC` | 0x10 | 0, 3 | `h` | g | 488 × 10⁻⁶ | the accelerometer, ±16 g |
| `ACC_HG` | 0x10 | 3, 3 | `h` | g | 10417 × 10⁻⁶ | the high-g channel, ±320 g |
| `GYRO` | 0x10 | 6, 3 | `h` | dps | the sheet's, by range | the gyroscope |
| `MAG` | 0x10 | 9, 3 | `h` | T | 24414 × 10⁻¹² | the magnetometer in 16 bits: 1/4096 G, 0.244 mG |
| `PRESS` | 0x10 | 12, 1 | `i` | Pa | 15625 × 10⁻⁶ | the pressure, 1/64 Pa |
| `PTEMP` | 0x11 | 0, 1 | `h` | °C | 1 × 10⁻² | the barometer's temperature |
| `RH` | 0x11 | 1, 1 | `h` | % | 1 × 10⁻² | the humidity |
| `AIR_T` | 0x11 | 2, 1 | `h` | °C | 1 × 10⁻² | the air's temperature |
| `GNSS_LL` | 0x12 | 0, 2 | `i` | deg | 1 × 10⁻⁷ | latitude, longitude, 10⁻⁷ deg |
| `GNSS_H` | 0x12 | 2, 1 | `i` | m | 1 × 10⁻³ | height, mm |
| `GNSS_VEL` | 0x12 | 3, 3 | `h` | m/s | 1 × 10⁻² | north, east, down |
| `GNSS_FIX` | 0x12 | 6, 4 | `B` | — | — | the fix's kind (0 none, 2 2D, 3 3D), the satellites, the accuracy (dm, 255 worse), the age (10 ms) |
| `T_STEP` | 0x13 | 0, 1 | `I` | — | — | the fast stream's step the event fell in |
| `EVENT` | 0x13 | 1, 1 | `B` | — | — | 1 armed, 2 launched, 3 apogee, 4 landed, 5 a command received, 6 the heater on, 7 off, 8 the fix had, 9 the fix lost |
| `IMU_T` | 0x05 | 0, 1 | `h` | °C | 1 × 10⁻² | the IMU's temperature |
| `CELL` | 0x05 | 1, 1 | `H` | V | 1 × 10⁻³ | the cell, mV |
| `RSSI` | 0x05 | 2, 1 | `b` | dBm | 1 × 10⁰ | Ham's last signal, −128 none |
| `TIME_UTC` | 0x05 | 3, 1 | `I` | s | 1 × 10⁰ | the last whole second of the GNSS, 0 no fix |
| `TIME_STP` | 0x05 | 4, 1 | `I` | — | — | the fast stream's step its pulse fell in |
| `TIME_NS` | 0x05 | 5, 1 | `i` | s | 1 × 10⁻⁹ | its place in that step |
| `MAG_OFF` | 0x06 | 0, 3 | `i` | T | 1 × 10⁻⁹ | the magnetometer's offset, nT — its hard iron |
| `MAG_MAT` | 0x06 | 3, 9 | `i` | — | 1 × 10⁻⁶ | its matrix ×10⁻⁶, row by row — its soft iron |

## The set's table — Tiros's fields

CSV: `kind` (rocket, plane, drone, …), `name`, `motor`, `mass`, `place`, `notes`.

## The end — Tiros's reasons, after the core's

16 landed and reported, 17 the launch never came (a ready session given up), 18 the room full —
the record goes on in the next file.

## Before the launch

Not the format's matter but the firmware's ([`hamilton/`](hamilton/README.md)): the last seconds
kept in a ring in RAM (`PRE_S`, 3 s by default); at the launch written first, their steps
continuing; the file stays straight.

## The sizes

Computed by `calc/record.py` (`calc/out/record.md`): at 1000 Hz some 60 blocks a second, **~31
kB/s**, Baker's 128 MB some **1.2 hours** of it; at 200 Hz ~6.4 kB/s, some 5.6 hours; Able's card of
8 GB some 73 hours at 1000 Hz. A rocket's flight with the default table — the ring, 8 s up at 1000
Hz, a minute down at 100 Hz — is **some 0.5 MB**.
