<div align="center">

# Ham: the firmware and the page

**The receiver's core, its page and its board's project, tested on a computer.**

↑ [Ham](README.md) · [NIC-Tiros](../README.md)

</div>

---

On Seeed's XIAO ESP32-S3 & Wio-SX1262 kit ([`PARTS.md`](../PARTS.md), *Ham*; [Ham](README.md)).
Built as Hamilton is: **the core in plain C, tested on a computer**, sharing the units' `frames.c`,
`seal.c`, `settings.c`, `pieces.c`, `bootnames.c` (NIC-Tiros's `firmware/common/`) and NIC-SDK's
`bootlog.c`, the boot log's record and line; the board's project on ESP-IDF around it; the page
tested in Chromium against the core.

## The core — `core/ham.[ch]`, 62 checks (`make test`)

Every frame heard: the set checked; a signed frame's tag and count — the next round above the unit's
highest count, a few rounds on after a gap, a late Ham searching the rounds; a hidden beacon opened.
Per unit: the beacon, the live view, the fix, the answer, the frames and **those lost, counted
against every frame the unit sent**; **the height above the start from the pressure, the vertical
speed, the highest**. **The channel to listen on**: B in the live view's mode while a unit is on the
pad or flying — ready or flying, though it is silent; awake and not ready, while heard in the last
5 s — **A in the beacon's mode once every unit heard has landed** (or a flying one —
climbing or falling — silent a minute: lost on B, it is looked for on A, no listening interleaved,
one receiver); a landed unit on the pad again by its answer to ARM or DISARM, its session's bits
and its highest begun anew; **a unit forgotten** — not counted until it is heard again, its
frames' count kept, so none is taken twice; a command to a unit flying or landed **held for its
next frame**, within its `LISTEN_MS` (RADIO.md, *When a unit listens*; `listen.c`). **A table
checked as a unit takes it, cut at line ends into signed pieces of 200 B**; a unit's table and
boot log joined from their pieces. The state as JSON; a log line `t_ms,rssi,snr,hex` for every
frame as it came.

## The page — `page/index.html`, 42 checks; `page/setup.html`, 8 (`make page`)

One file, nothing fetched from elsewhere but the map's tiles. **The lock** (a password chosen at the
first start, at least 12 characters; then a challenge answered with SHA-256 in the page — a page
over plain HTTP has no `crypto.subtle`). **Field**: each unit's card, ARM/DISARM/START, STOP and OFF
held a second, the last answer, *table…*, *forget* held a second — a hold ended by a release
anywhere, the cards not drawn anew under it. **Flight**: the height and the speed large, the
highest,
the graph, the events. **Find**: the arrow by the signal and a tone, or **the map — OpenStreetMap's
tiles, or ČÚZK's WMS: the orthophoto, the base map (ZTM), ZABAGED's planimetry (25 of its 149
layers: the ground, water, obstacles, the ways), and ZABAGED's contours (from zoom 16) and the
cadastre over any of them; Leaflet 1.9.4 carried in Ham (BSD-2, `page/leaflet/`)**, the track and
the last fix; *open in maps* to the phone's own map. **A unit**: its table read, edited, sent whole
(a value out of range refused, its line named); its boot log, the lines its `BOOT.LOG` holds.
**Record**: MUF files
read by NIC-SDK's `muf_view`, built for the page and carried in it (WebAssembly, 13 kB, `make
wasm`) — only the window shown decoded; a session's files on one time line, a full room's five as
the one file, step by step; the envelope, a scale per unit, CSV and GPX. **Open:** a file is read
whole into the page's memory; one larger than the browser holds wants a worker that reads only its
blocks. **Ham**: the Wi-Fi given, TIROS.SET for a unit's number, the log. Opened from a file: the
Record alone. **`setup.html`** — the Wi-Fi given over Bluetooth LE (Web Bluetooth wants a secure
page: from the project's pages over HTTPS, or the file); an iPhone takes the cable.

**Ham's API:** `GET /api/state`; `POST /api/cmd` (`target`, `cmd`, `arg`); `POST /api/forget`
(`unit`); `GET /api/table?unit=N`,
`POST /api/table` (`target`, `text`); `GET /api/bootlog?unit=N` (text: `BOOT.LOG`'s lines, nothing
until the log is whole); `POST /api/wifi` (`ssid`, `pass`); `GET /api/set?number=N`;
`GET /api/log`; `GET /api/challenge` (`nonce`, `set_pw`), `POST /api/password` (`sha`),
`POST /api/login` (`answer` = SHA-256 of the nonce and the password's SHA-256, hex) → `token`,
sent after as `X-Ham-Token`. **Bluetooth:** service
`7f1a0000-6e69-4354-8972-6f7348616d00`; …01 the nonce (read), …02 the answer, …03 the network's
name, …04 its password, …05 apply (writes), …06 Ham's address (read).

## The board — `esp/`, ESP-IDF 5.4.1: built, 1.40 MB of 2 MB; not yet run on a board

The 1.40 MB is a build with the page as it stands, its Record view with muf_view in it.

| file | what |
|---|---|
| `main/radio.[ch]` | the SX1262 after Semtech's datasheet: the TCXO on DIO3 (1.8 V), the RF switch on DIO2, the image calibrated for 863–870 MHz, the private sync word 0x1424, continuous receive with the signal and SNR, sending after a CAD; **the kit's pins from Meshtastic's variant for it — to be checked against Seeed's schematic** |
| `main/main.c` | the radio's task: the mode followed (B SF7/250 at 7 dBm, A SF12/125 at 22 dBm), every frame logged as it came and given to the core under its lock, commands signed when they go — a flying or landed unit's the moment its next frame is heard — and tables sent on B; AES-CCM and SHA-256 on mbedTLS |
| `main/store.[ch]` | NVS: the set and its key drawn at the first start, Ham's count kept 64 ahead, the network, the password's SHA-256; `HAM.LOG` on the flash's FAT partition (6 MB) |
| `main/net.[ch]` | a station on the user's network, joining again whenever it drops; `ham.local` by mDNS |
| `main/usb.c` | **the USB network adapter** (TinyUSB's CDC-NCM): Ham 192.168.7.1, the other side given an address by Ham's DHCP; the page and the API over the cable; `ham.local` there too. The S3's USB taken from its serial-JTAG: a new firmware goes in with BOOT held |
| `main/web.c` | the page, Leaflet and the API above; four nonces, four tokens |
| `main/ble.c` | the Bluetooth service above, advertised as "Ham <set>"; the writes refused without the answer once a password is kept |

Build: `. $IDF_PATH/export.sh; cd esp; idf.py build` (NIC-SDK beside the repository); flash:
`idf.py -p PORT flash monitor`, BOOT held on plugging in.

## To be tried on the kit, and what Ham assumes of the units

- **The pins: checked** against Seeed's schematics (the Wio-SX1262 for XIAO V1.0, the XIAO
  ESP32-S3 v1.2, their J3) and the module's sheet — TCXO 1.8 V within its 1.7–3.3 V; the CAD's
  thresholds and the powers against the band (B 5 mW e.r.p., A 500 mW) to be tried.
- **Whether a phone takes the cable's network beside its own** — Ham's DHCP offers itself as the
  router; a phone may then send its internet there while the cable is in.
- **When a unit listens is written for both** (RADIO.md, *When a unit listens*). Ham follows the
  units at their default channels and modes — a unit set otherwise (`LIVE_CHANNEL A`, another
  `BEACON_MODE`) is not yet followed by Ham's listening.
- `setup.html` on the project's pages (GitHub Pages, once switched on) when Ham moves to
  NIC-Tiros.
