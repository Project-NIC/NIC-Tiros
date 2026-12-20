# Hamilton — NIC-Tiros's firmware

**The protocol's and the record's code in plain C, compiled and tested on the
host** before any board exists; the nRF Connect SDK's project on Zephyr (target
`nrf54lm20dk/nrf54lm20a/cpuapp`) around it later.

## Written

| file | what | from |
|---|---|---|
| `common/frames.[ch]` | every radio frame encoded byte for byte, and read back as Ham reads them, its size asserted by the tests | `RADIO.md` |
| `common/settings.[ch]` | the 41 settings, their defaults and ranges; a table taken whole or not at all; the text form and its CRC-32; the table kept through a restart, `PARAMS.TXT` at a start (`settings_pack`, `settings_unpack`, `settings_file`) | `SETTINGS.md` |
| `common/hamilton.[ch]` | the machine of states: the launch back-dated to the departure, confirmed by the height; the top; the landing by a spike and stillness; every condition 0-off; OFF, idle, the session's limit | `hamilton/` |
| `common/bootnames.[ch]` | Hamilton's names for the boot log — its steps, RESETREAS's and the nPM1300's bits, the phase — and its text, a start a line; the record of 64 B and its line are NIC-SDK's `bootlog/bootlog.[ch]` | `BOOTLOG.md` |
| `common/airtime.[ch]` | LoRa's time on air (Semtech's 6.1.4, the same figures as `calc/airtime.py`) and channel A's sliding hour: at most 10 %, 30 s kept for a flight, the live view in flight never refused | `RADIO.md` |
| `common/lastfix.[ch]` | the beacon's last good fix: a worse one never replaces it; its age and accuracy | `RADIO.md`, 1 |
| `common/pieces.[ch]` | a table received in pieces, out of order, taken when whole and its CRC-32 agrees | `RADIO.md`, 5 |
| `common/smpfrag.[ch]` | a frame of SMP in fragments, the fragment byte's kind and index: cut, and joined only in order, a frame begun let go at a gap | `RADIO.md`, 7 |
| `common/recfile.[ch]` | a file per phase: a rate other than the running one begins the next file, lettered `S00007T01B.MUFT`, … | `RECORD.md`, *A file per phase* |
| `common/listen.[ch]` | when a unit listens, by phase and by its table: on the pad all the time, in flight and landed `LISTEN_MS` and 12 symbols after each frame; the two channels' fixed modes and the numbers of the channel in flight; a Ham's command held for one of its frames | `RADIO.md`, *When a unit listens* |
| `common/seal.[ch]` | the signature: the nonce, a frame signed or hidden and opened, the whole count from its low byte; the AES-CCM the platform's, given as one function | `RADIO.md`, *The key* |
| `common/crc32.[ch]`, `common/le.h` | CRC-32 (zlib's), little-endian | — |
| `common/record.[ch]` | **the record**: Tiros's profile in MUF — its 6 streams, its 22 groups — written through NIC-SDK's writer (`muf.c`, from a checkout of `Project-NIC/NIC-SDK` 0.5 or later); the file's room, the head's mirror in its last blocks, the room nearly full, the file's length once cut, the next file's start (`rec_full`, `rec_end`, `rec_next_start`); a file never ended found whole up to its last good block at the next start (`rec_whole`) | `RECORD.md` |
| `tests/fly.c`, `tests/test_record.py` | a rocket flown through the machine and written as a record, read back by NIC-SDK's reader: the head `MUFT`, the 22 groups, 80 s at 1 kHz whole, the pressure on the pad, the events back-dated (armed 0.010 s, launched 3.000 s, the top, the landing), the GNSS's 800 fixes and its top, the time's ties, the end; then the same in a room of 8 MB — the file cut after its end, the head's three blocks there again, every step read with the head destroyed; a room of 1200 blocks that fills — five files, each ended by the room (18) and the next begun the step after; a file left unended at 40 s, cut after its last whole block, its head destroyed or not, and cut again unchanged | |
| `tests/test_host.c`, `tests/ccm_openssl.c` | 170 checks (AES-CCM through OpenSSL on the host): when a unit listens, the frames' bytes and read back, a beacon hidden and opened, a forged head or result refused, the count, the settings, the table kept and `PARAMS.TXT`, a file per phase, a rocket (two files), a plane (one), a bump on the pad, a landing with no blow, everything off, the idle off, the airtimes, an hour of beacons every 5 s, the last fix, a table in pieces, the boot log's two lines | |

Run: `make test [SDK=…]` (OpenSSL's `libcrypto` for the host's AES-CCM; NIC-SDK's `bootlog.c`);
the record: `python3 tests/test_record.py [SDK]` — `SDK` a checkout of
[NIC-SDK](https://github.com/Project-NIC/NIC-SDK), 0.5.2 or later, by default `NIC-SDK` beside
`NIC-Tiros`.

## Decided in the code

- **A MUF stream has one rate**, so a rate per phase is **a file per phase** (`RECORD.md`):
  `common/recfile.[ch]` decides when the next file begins and names it. `tests/fly.c` writes the
  one-rate case, and the next files at a full room; the next file at a change of phase is the
  Zephyr project's.
- **The answer to a table received is 128**, above the commands' 1–127.
- **A motor's thrust is a spike too**: a spike not followed by stillness within 5 s is forgotten
  (`BOUNCE_MS`), or the burn would count as the impact.
- "The acceleration near 1 g" is taken as within 0.1 g, "the pressure steady" as the height within
  1 m (`STILL_G`, `STEADY_M`) — to be tried on the bench; settings if they prove to matter.
- A table missing some names keeps their values; an unknown name or a value out of range refuses
  the whole; `SET` is read-only (given by `TIROS.SET` on the cable).

## Not yet

The firmware on the unit itself — the Zephyr project and its devicetree, the drivers, the power,
the USB disk — is not published: it is built, and waits to be run on the board.
