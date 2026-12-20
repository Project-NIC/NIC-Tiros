<div align="center">

# Ham: the firmware and the page

**The receiver's core, its page and its board's project, tested on a computer.**

↑ [Ham](README.md) · [NIC-Tiros](../README.md)

</div>

---

On Ham's own board ([`BOARD.md`](BOARD.md)): Fanstel's WM02C20C module, two Wio-SX1262, the
nPM1300. Built as Hamilton is: **the core in plain C, tested on a computer**, sharing the units'
`frames.c`, `seal.c`, `settings.c`, `pieces.c`, `bootnames.c` (NIC-Tiros's `firmware/common/`) and
NIC-SDK's `bootlog.c`, the boot log's record and line; the board's project on the nRF Connect SDK
and Zephyr around it; the page tested in Chromium against the core.

## The core — `core/ham.[ch]`, 65 checks (`make test`)

Every frame heard: the set checked; a signed frame's tag and count — the next round above the unit's
highest count, a few rounds on after a gap, a late Ham searching the rounds; a hidden beacon opened.
Per unit: the beacon, the live view, the fix, the answer, the frames and **those lost, counted
against every frame the unit sent**; **the height above the start from the pressure, the vertical
speed, the highest**. **Each frame with the channel it came on** — both heard at once; **a unit's
ask answered** by LINK, B while its frame came at −1 dB SNR or better, else A (RADIO.md, *The
channel in flight*); a landed unit on the pad again by its answer to ARM or DISARM, its session's
bits and its highest begun anew; **a unit forgotten** — not counted until it is heard again, its
frames' count kept, so none is taken twice; a command to a unit flying or landed **held for its next
frame**, sent in its window on the channel it was heard on (RADIO.md, *When a unit listens*;
`listen.c`). **A table checked as a unit takes it, refused to a unit flying or landed, cut at line
ends into signed pieces of 200 B**; a unit's table and boot log joined from their pieces; **a frame
of SMP from the page cut into signed fragments** for a unit on the pad, its answer joined (RADIO.md,
7). The state as JSON; a line `t_ms,rssi,snr,hex` for every frame as it came, for the buffer.

## The page — `page/index.html`, 53 checks; `page/setup.html`, 8 (`make page`)

One file, nothing fetched from elsewhere but the map's tiles. **The lock** (a password chosen at the
first start, at least 12 characters; then a challenge answered with SHA-256 in the page — a page
over plain HTTP has no `crypto.subtle`). **Field**: each unit's card, ARM/DISARM/START, STOP and OFF
held a second, the last answer, *table…*, *forget* held a second — a hold ended by a release
anywhere, the cards not drawn anew under it. **Flight**: the height and the speed large, the
highest, the graph, the events. **Find**: the arrow by the signal and a tone, or **the map —
OpenStreetMap's tiles, or ČÚZK's WMS: the orthophoto, the base map (ZTM), ZABAGED's planimetry (25
of its 149 layers: the ground, water, obstacles, the ways), and ZABAGED's contours (from zoom 16)
and the cadastre over any of them; Leaflet 1.9.4 carried in Ham (BSD-2, `page/leaflet/`)**, the
track and the last fix; *open in maps* to the phone's own map. **A unit**: its table read, edited,
sent whole (a value out of range refused, its line named), and **tables kept by the page** — in the
browser's storage by a name, or in a file: Ham keeps none; its boot log, the lines its `BOOT.LOG`
holds; **its firmware** — an image signed for MCUboot chosen, uploaded by SMP request after request,
a lost answer asked again, marked for a test by its own hash and the unit restarted (RADIO.md, 7):
the page is the SMP client, with its own small CBOR. **Record**: MUF files read by NIC-SDK's
`muf_view`, built for the page and carried in it (WebAssembly, 13 kB, `make wasm`) — only the window
shown decoded; a session's files on one time line, a full room's five as the one file, step by step;
the envelope, a scale per unit, CSV and GPX. **Open:** a file is read whole into the page's memory;
one larger than the browser holds wants a worker that reads only its blocks. **Ham**: its cell, the
Wi-Fi given, TIROS.SET for a unit's number, **the buffer** switched on and its lines fetched; **a
firmware over the cable** — Ham restarted into its recovery, then the image sent by Web Serial in
MCUboot's serial lines (a frame's length, the frame, its CRC-16, in base64 lines of 123 B at most),
512 B a request, the restart after: Ham's own, or a unit's in its 3 s; from the page opened from its
file or over HTTPS, Web Serial wanting a secure page. Opened from a file or from the project's pages
(HTTPS, which Ham never serves): the Record and the firmware over the cable. **`setup.html`** — the
Wi-Fi given over Bluetooth LE (Web Bluetooth wants a secure page: from the project's pages over
HTTPS, or the file); an iPhone takes the cable.

**Ham's API:** `GET /api/state`; `POST /api/cmd` (`target`, `cmd`, `arg`); `POST /api/forget`
(`unit`); `GET /api/table?unit=N`, `POST /api/table` (`target`, `text`); `GET /api/bootlog?unit=N`
(text: `BOOT.LOG`'s lines, nothing until the log is whole); `POST /api/wifi` (`ssid`, `pass`); `GET
/api/set?number=N`; `POST /api/smp?unit=N` (a frame of SMP as the body, the unit's answer the
reply's; 3 s at most; 409 refused or too far, 504 no answer); `POST /api/buffer` (`on`, 0 or 1);
`GET /api/log` (the buffer's lines while it is on); `POST /api/recovery` (Ham restarts into
MCUboot's recovery half a second after its answer; 409 without the USB cable in, for the driver
waits 200 ms for VBUS at MCUboot's start and no more); `GET /api/challenge` (`nonce`, `set_pw`), `POST
/api/password` (`sha`), `POST /api/login` (`answer` = SHA-256 of the nonce and the password's
SHA-256, hex) → `token`, sent after as `X-Ham-Token`; the state carries Ham's own as `ham`:
`cell_v`, `charging`, `buffer`, `ip`. **Bluetooth:** service `7f1a0000-6e69-4354-8972-6f7348616d00`;
…01 the nonce (read), …02 the answer, …03 the network's name, …04 its password, …05 apply (writes),
…06 Ham's address (read).

## The board — `zephyr/`, nRF Connect SDK v3.4.0: built; not yet run on a board

Built for the nRF54LM20-DK's devicetree with Ham's overlay over it: the module's pins as
[`BOARD.md`](BOARD.md) sets them. **The application 786 kB of its 1 632 kB, the RAM 353 kB of
511 kB; MCUboot 84 kB of its 96 kB.**

| file | what |
|---|---|
| `src/radio.[ch]` | **two SX1262, each on its own SPI** — radio A on SPIM21, radio B on SPIM20 — through the units' driver: the TCXO on DIO3 (1.8 V), the RF switch on the module's RF_SW, the image calibrated for 863–870 MHz, the private sync word 0x1424, continuous receive with the signal and SNR, sending after a CAD |
| `src/main.c` | **a thread for each radio** (A SF12/125 at 22 dBm, B SF7/250 at 7 dBm), each on its own SX1262, so a frame sent on one never holds up the other's listening; one sender at a time, the counts in order; every frame given to the core with its channel under its lock, and to the buffer while it is on; a unit's ask answered by LINK on its channel, commands signed when they go — a flying or landed unit's the moment its next frame is heard, on that frame's channel — commands to the pad and tables on B; a table to a unit flying or landed refused ("disarm it first"); a frame of SMP from the page sent on B in its fragments, its answer waited for 3 s, the web server held meanwhile; the watchdog fed while both threads go round; the nPM1300 through NIC-SDK's `nrf/pmic.c`: its light the charger's, the cell read each second, the button held 2 s off the cable the off (ship mode) |
| `src/store.[ch]` | the settings on ZMS: the set and its key drawn at the first start, Ham's count kept 64 ahead, the network, the password's SHA-256. **The buffer, a trial**: off at every start, switched on from the page; 256 kB of the RRAM as a ring, written in blocks of 512 B gathered in RAM, the oldest overwritten |
| `src/net.[ch]` | the cable's network — Ham 192.168.7.1, its DHCP giving the other side .2 on — and the user's Wi-Fi as a station, 2.4 or 5 GHz, joined again after a loss (5 s, doubling to 60); `ham.local` and the web service by mDNS |
| `src/usb.c` | **the USB network adapter** (CDC-NCM), enabled when VBUS comes |
| `src/http.[ch]`, `src/httpmsg.c` | the web server: one request at a time on port 80, each connection closed after its answer, a client silent 5 s let go; the head and a form parsed in plain C, tested on a computer (`make test`) |
| `src/web.c` | the page, Leaflet (both gzipped at the build) and the API above; four nonces, four tokens |
| `src/ble.c` | the Bluetooth service above, advertised as "Ham <set>"; the writes refused without the answer once a password is kept |
| `src/crypto.c` | AES-CCM, SHA-256 and the random on the CRACEN through PSA |
| `sysbuild.conf`, `sysbuild/` | **MCUboot with one slot**: at every start it listens 3 s on the USB cable, a serial port of its own ("Ham recovery"), for a new firmware, written straight over the old one; then starts Ham; **asked by Ham** (`POST /api/recovery`: Zephyr's boot mode in GPREGRET[0], kept through the soft reset) **or with no image it can start**, an upload cut short, it stays in the recovery until a firmware or a restart comes; it feeds Ham's watchdog, which runs on through a soft reset |

**The RRAM:** MCUboot 96 kB from 0; the application 1 632 kB from 0x18000; the buffer 256 kB
from 0x1B0000; the settings 24 kB from 0x1F0000.

Build: `west build -b nrf54lm20dk/nrf54lm20a/cpuapp --sysbuild ham/zephyr` (NIC-SDK beside the
repository). **The first firmware** through the SWD pads; **every later one** over the cable: from
the page — Ham restarted into its recovery on its *Ham* view, the image sent from the page opened
from its file or from the project's pages, by Web Serial (the browsers:
[`COMPATIBILITY.md`](../COMPATIBILITY.md)) — or from a computer within MCUboot's 3 s after Ham is
switched on or reset: `mcumgr --conntype serial --connstring dev=<the port> image upload
build/zephyr/zephyr.signed.bin`, then `reset`.

## To be tried on the board, and what Ham assumes of the units

- **The pins: checked** against Fanstel's BM20C specification v1.00 and Seeed's Wio-SX1262 sheet
  V1.0 — TCXO 1.8 V within its 1.7–3.3 V; the CAD's thresholds and the powers against the band
  (B 5 mW e.r.p., A 500 mW) to be tried.
- **The images signed with MCUboot's development key** until Ham has its own, given at the build
  (`sysbuild.conf`).
- **The buffer's wear:** the RRAM bears 10 000 writes a 16 B unit (the nRF54LM20A's datasheet
  v1.0, 11.17.1), and the ring writes each unit once a round: 2.5 GB of lines, at the busiest
  some 1.3 kB/s (two channels full, some 63 B a line) some 560 hours of the buffer on.
- **Whether a phone takes the cable's network beside its own** — Ham's DHCP offers itself as the
  router; a phone may then send its internet there while the cable is in.
- **The firmware over the cable from the page:** its lines checked against a made-up recovery
  (`tests/mock_recovery.py`) written from MCUboot's `boot_serial.c` — the lines of 127 B at most,
  8 lines and 1 024 B a frame, the fields it reads — not yet against MCUboot on the board; Web
  Serial over USB on an Android phone untried.
- **The two radios side by side:** Ham sends 22 dBm on A while B listens, and an SX1262 takes
  10 dBm at its input at most (SX1261/2 datasheet, Table 3-2) — the two antennas at least 12 dB
  apart, to be measured; a frame on the other channel while one sends is lost.
- **The channel in flight's numbers** (`firmware/common/listen.h`: an ask a second, three
  unanswered, a frame on B every 30 s on A, −1 dB SNR) to be tried in the field.
- `setup.html` on the project's pages (GitHub Pages, once switched on) when Ham moves to
  NIC-Tiros.
