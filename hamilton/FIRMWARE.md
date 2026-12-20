<div align="center">

# Hamilton: the drivers and the unit's logic

**The units' drivers, their logic, the time line and the Zephyr project, tested on a computer.**

↑ [Hamilton](README.md) · [NIC-Tiros](../README.md)

</div>

---

Written and tested on a computer **before the nRF Connect SDK is fetched**: everything that needs no
compiling for the board first, the SDK once, for the last build. The core is
[`firmware/common/`](../firmware/README.md); this is what goes beside it.

## The drivers — `drivers/`, 24 + 21 checks (`make test`)

Plain C over `bus.h` — a register read and write, a bare transfer, a pause — so Zephyr's SPI and
I2C go behind it on the unit and a made-up chip behind it in the tests.

| file | the part | from |
|---|---|---|
| `lsm6dsv320x.[ch]` | ±16 g, ±320 g and ±4000 °/s at one rate (480–7680 Hz), all batched into the FIFO in stream mode, its watermark on INT1; the FIFO read word by word by its tag | ST's register header, `STMicroelectronics/lsm6dsv320x-pid` (the datasheet not to be had from st.com here) |
| `bmp585.[ch]` | pressure ×4, temperature ×1 (0.41 Pa RMS), non-stop; the pressure read as 1/64 Pa — the record's `PRESS` as it is | Bosch BST-BMP585-DS003, §4.3, §8, Table 9 |
| `mmc5983ma.[ch]` | 200 Hz bandwidth, continuous at 200 Hz, the automatic SET/RESET and a SET every 100; 16 bits, 1/4096 G | Memsic MMC5983MA rev A, its register map |
| `sht45.[ch]` | high repeatability (8.3 ms), its CRC-8 — the datasheet's example `CRC(0xBEEF) = 0x92` checked; the heater at 110 mW, 55 mA at most, within the sensors' load switch of 100 mA | Sensirion SHT4x V7.3, §4.4–4.6 |
| `sx1262.[ch]` | **shared by the units and Ham** — Ham's `radio.c` stands on it: the TCXO, the image calibration, the private sync word, continuous or timed receive, a frame under way told by its preamble or header heard, sending after a CAD (its thresholds by SF after AN1200.48), warm sleep; its start good only when the sync word reads back; its airtime the same as `airtime.c`'s to 50 µs | Semtech SX1261/2 rev 1.2, §13 |
| `ubx.[ch]` | UBX frames and their sum (MON-VER's and NAV-PVT's polls checked against their known sums), a byte stream parsed, NAV-PVT read, the set-up as one CFG-VALSET: UBX out and NMEA off, NAV-PVT every epoch, the rate, airborne < 4 g | u-blox's M10 SPG 5.10 interface description, UBX-21035062 R03: UBX-CFG-VALSET 3.10.5, the keys in Tables 57, 19, 36 and 20, the dynamic model's 8 (AIR4) in Table 23 |

**Found on the way:** the record's `MAG` scale was 25 nT a step; the MMC5983MA's 16 bits are
1/4096 G, 24.414 nT — 2.4 % off. Corrected in NIC-Tiros (`RECORD.md`, `record.c`).

## The unit's logic — `unit/unit.[ch]`, 81 checks (`make test`)

Above Hamilton's machine, as RADIO.md sets it out: **the live view** (`LIVE_EVERY_MS` in flight, on
the channel `LIVE_CHANNEL` and Ham's LINK give, `LIVE_READY_HZ` on the pad, the fix in every n-th
frame or every n ms, **one frame more at the landing**), **the beacon** once landed (every 5 s for
`BEACON_FAST_MIN`, then `BEACON_EVERY_S`, the last good fix, hidden), **listening** as `listen.c`
says, **the commands** (ARM, DISARM, START, STOP, OFF through the machine; POWER, PING; TABLE_GET
and LOG_GET answered in pieces), **a table taken only whole** and answered with its CRC, the hour's
10 % on channel A, **the file per phase** (`recfile.c`), **`TIROS.SET` read**, **a frame of SMP**
joined from its fragments for MCUmgr, on the pad, on and close by alone, and its answer sent back
in fragments (RADIO.md, 7). The radio, the files, the power and MCUmgr are the platform's
(`unit_io`).

**Tested as a field** (`tests/test_unit.c`): the unit and **Ham's own core** over an air that
carries a frame only to a radio listening on its channel and mode — a table sent and read back, a
spoilt one dropped, frames of SMP whole and in three with answers of one and two fragments, one lost
on the way, one refused as too far and one while ready, the boot log, ARM and its replay dropped, a
rocket's flight: **Ham's highest 88.3 m of 88.3**, the four events, the fix, 26 beacons heard on A,
**a POWER held by Ham for the next beacon and taken**, the files at 1000 and 100 Hz, `TIROS.SET`;
**the power** the table's `TX_DBM`, 5 dBm at most on channel B, Ham's POWER forgotten at the next
arming; a table from too far answered 5, one on channel A or in flight not taken, one landed refused
and taken once disarmed; **out of B's reach six seconds: on A after three asks unanswered, its
frames there 14.8 s apart, B again at its frame on B answered**; TABLE_GET and LOG_GET refused on
channel A; an idle unit held on by a PING; `ARM_BY auto` held off by a DISARM; a new session's bits
begun anew; a landed unit armed again and its next flight heard. Ham's `ham_init` renamed
`ham_start` (Hamilton's machine has its own).

**Why a file ends** the logic says with the end (`RECORD.md`, *The end*): 1 a command, 3 the cell
low, 6 the time set out, 16 landed and reported, 17 the wait given up — its file ended and the next
begun; held in the field test by a second unit recording while ready. **An answer goes out on the
channel its command was heard on** — B on the pad, its frame's in a window.

**What runs by the state** the logic tells the platform (`unit_io`'s `parts`; [the
states](README.md#the-states)): the sensors from ready to the landing, and landed while it records;
the GNSS with them, and landed for a try of `GNSS_TRY_S` — at the landing and every `GNSS_EVERY_MIN`
after it — ended by a fix within `BEACON_ACC_M` taken in it; `GNSS_OFF off` keeps it on. Held in the
field test by the second unit: asleep in on, awake at ARM, the try over at 60 s, woken an hour on,
asleep at the fix. **The platform follows:** the sensors' thread switches the sensors' rail off —
the interrupt's pin, the three buses' pins and the chip select let go first, none holding an
unpowered part up — and on again: the switch, 5 ms for its rise, the pins back, 40 ms for the parts'
own start, then each begun anew by its reset, the motion sensor's time line from that moment. The
keeper switches the GNSS's rail, the UART put to its sleep state first — its pins and the pulse's
let go — and starts the receiver again as at a start, a failed one tried again in 10 s; the
receiver's RESET_N is not wired, its rail starts it anew. In the disk's run both rails are off and
their pins let go. At the boot SPI00, SPI20 and UART24 are not set up until their part's rail is on
(`zephyr,deferred-init`, `device_init` at the first rise), the sensors' rail switched at a start as
at a waking. **The memory's regulator** is on at a start, from ARM to the landing and while a file
is open; 5 s after the last of them the keeper lets the file system and the card go — by force, the
SDK's disk layer counting its starts — then the bus's pins and the chip select, and switches it off,
10 ms left for the rail to fall. On again, by the keeper within its second or by the file's opening
before that: the regulator, 5 ms, the pins, the card begun anew, the mount; a card that does not
start is asked once at an arming and not again until the unit is back in on. **The load switches go
on and off by the PMIC's own tasks** (NIC-SDK's `pmic_switch_on`, `pmic_switch_off`), not by the
SDK's regulator calls: those count their enables, and a second one after a switch-off writes
nothing. Off, a rail is pulled down through 2 kΩ. **Found on the way:** a NAV-PVT was handled in the
UART's interrupt and took the record's lock there, which an interrupt may not; the bytes now go
through a ring to a thread of the GNSS's own.

## A run closed by the next start — `unit/bootrun.[ch]`, 20 checks (`make test`)

What a reset leaves of a run, and how the next start closes that run's record in the boot log
(NIC-Tiros `BOOTLOG.md`, *Where it is kept*): a fault's last words in RAM through a soft reset;
a watchdog's or the pin's reset clears RAM (nRF54LM20A datasheet v1.0, Table 22), so its end is
told by the next start's RESETREAS and its phase by GPREGRET[0]; a start that never came whole
gets its first step not reached marked as the one that hung.

## The time line — `unit/timeline.[ch]`, tested with a drifting crystal

**The unit's clock measured against the GNSS's pulse** — the rate averaged over the last pulses,
a pulse straying over 500 ppm refused — so a 32 768 Hz crystal 40 ppm fast and warming 2 ppm a
minute is read **within 20 µs of true time between pulses**; without a fix, the crystal alone.
**Each sensor filtered onto its stream's grid** in that time: faster than the grid, averaged over
a grid step (a box) and interpolated; slower, interpolated. A 1920 Hz motion channel on its own
clock onto the 1000 Hz grid within 0.4 % of a 7 + 31 Hz shake; a 240 Hz barometer within 0.07 Pa;
every step once, none lost.

## The Zephyr project — `zephyr/`, for the nRF54LM20-DK; not yet run

Built with the nRF Connect SDK v3.4.0: 227 kB of its slot's 952 kB (24 %), 139 kB of RAM (27 %);
MCUboot 89 kB of its 96 kB; the firmware's version from `VERSION`, its commit from git at the
build.

| file | what |
|---|---|
| `CMakeLists.txt`, `prj.conf` | the app on the core: SPI, I2C, the UART's interrupts, the nPM1300 (its regulators and charger), the SD card on SPI with FAT, USB mass storage (the stack "next"), settings on NVS, PSA's AES-CCM on CRACEN |
| `boards/nrf54lm20dk_nrf54lm20a_cpuapp.overlay` | Goddard's parts at PINS.md's pins: the memory on SPI00 at 32 MHz as an SD slot, the motion sensor on SPI20, LoRa on SPI21, the barometer on I2C22, the field and the air on I2C23, the GNSS on UART24, the nPM1300 on I2C30 — its bucks not named, its load switches the GNSS and the sensors, the enable of the memory's regulator on P2.03, the charger at 3.50 V for LiFePO4; both I2C of the sensors at 400 kHz; a sleep state for every bus's pins, the GNSS's UART alone ever put to it; the NFC pads of P1.01 and P1.02 given to GPIO for SPI20 |
| `src/main.c` | the sensors' thread (the IMU's FIFO at its watermark, its own rate followed; the barometer and the field at 200 Hz; the air at 10 Hz; asleep and woken as the unit's logic says), **the fast stream assembled from five grids step by step**, the GNSS's fixes and pulse into the clock, the unit ticked at 1 kHz, the radio listened to as `unit_listening` says and on to a frame's end once its preamble is heard (2 s at most), the files per phase through MUF's writer, a full room going on in the next file, the boot log's twelve steps timed, each its own time, `BOOT.LOG` written as text; **the keeper**, below every other thread — the watchdog fed, the gauge served, the standing light, the GNSS's rail as the unit's logic says, the run's ends: off by the machine, by the magnet's 6 s, into the disk's run when the cable comes, never in a flight; **the disk's run** — on the cable the file system let go and USB switched on, nothing else started |
| `src/boot.c` | the boot log on the unit: RESETREAS read and cleared, the watchdog (10 s), the record written to the store after each step, the run before closed (`bootrun.c`), UTC and the processor's temperature written in, a run's own end, a fault's last words left in RAM and a soft reset |
| `src/power.[ch]` | the start's decision — switched on by the magnet still there, or by a restart the unit did not ask to be off by; the marks in GPREGRET[1]; ship mode, ten tries, then System OFF; never ship mode with the cable in; the rails; the charge's end by `CELL`; the gauge's state kept |
| `src/magnet.[ch]` | the magnet's holds from the PMIC's events: under 6 s, and 6 s and more |
| `src/smp_radio.[ch]` | SMP over the radio (RADIO.md, 7): a frame the unit's logic joined handed to MCUmgr as a request, its answer kept for the radio's thread, which sends it in fragments — one at a time, Ham's way |
| `partitions.dtsi`, `sysbuild.conf`, `sysbuild.cmake`, `sysbuild/` | the RRAM: MCUboot's 96 kB, two slots of 952 kB, the storage's 36 kB; MCUboot with its serial recovery on the USB port, NIC-SDK's VBUS gate built into it, kept with no image to start; the images signed (*The updates*) |
| NIC-SDK's `nrf/pmic.[ch]`, `light.[ch]`, `gauge.[ch]` (0.5.4, `NRF.md`) | the nPM1300 through the SDK's drivers and its registers; the light's patterns on its two LED drivers; Nordic's fuel gauge fed each second — not Tiros's files: taken into the build from NIC-SDK beside the repository |
| `src/bus_zephyr.c`, `radio_zephyr.c`, `crypto.c`, `gnss.c`, `store.c`, `files.c` | the drivers' bus on Zephyr's SPI and I2C; the SX1262's pins; AES-CCM with a 4 B tag by PSA; UBX from the UART, parsed in a thread of its own, and the pulse on the unit's clock, stopped and started again with its rail; the counts, the set, the settings' table and `PARAMS.TXT`'s CRC, the boot log's ring a record an entry, its slot the start's number mod 64, in settings; the fuel gauge's state, what the factory settings forget; FAT — each record in its room taken at its start, the head's mirror placed, the file cut after its end, at a start every record never ended cut after its last whole block; `TIROS.SET` read, kept, deleted; `TIROS.RST` found and deleted |

### The updates

**Two image slots, MCUboot moving them** (`SB_CONFIG_MCUBOOT_MODE_SWAP_USING_MOVE`). **The first
firmware** through the SWD pads. **Every later one** either way:

- **on the cable**, into MCUboot's serial recovery: with VBUS present at power-on — NIC-SDK's VBUS
  gate, its patch applied to MCUboot — MCUboot brings up a USB serial port, "Tiros recovery", and
  listens 3 s for a command; without VBUS it starts the firmware at once. A command within the 3 s
  keeps it there; with no image it can start, an upload cut short, it stays in the recovery for the
  next. The image sent from Ham's page opened from its file (*Firmware over the cable*, by Web
  Serial, a port allowed before taken the moment it appears), or `mcumgr --conntype serial
  --connstring dev=<the port> image upload zephyr.signed.bin`, then `reset`. MCUboot feeds the
  watchdog, which runs on through a soft reset;
- **by the radio through Ham**, the unit on the pad and on: Ham's page uploads the image to the
  unit's MCUmgr in frames of type 7, marks it for a test and restarts the unit (RADIO.md, 7) —
  some 4–5 min.

**A new image runs as a test** until it confirms itself: its run whole — the start's last step, or
in the disk's run a host listing the disk — the watchdog running; one that hangs before is taken
back by MCUboot at the next reset. The boot log's record says whether the image running is the one
kept. The images are signed with MCUboot's development key until Tiros has its own, given at the
build (`sysbuild.conf`). **MCUmgr's restart is a soft reset:** a file open then is cut at the next
start, as every record never ended.

**To be tried on the kit, the numbers chosen here:** the watchdog's 10 s against the card's
slowest start (`WATCHDOG_MS`); the GNSS's first answer waited for 1.5 s (`GNSS_WAIT_MS`); none set
in RESETREAS read as a power-on; ship mode taken at the first try; the PMIC's events for the
magnet. **The kit alone, no nPM1300 wired, runs as the unit** and never shows the disk: the
cable is seen by the PMIC. **The rails off:** the sensors' and the GNSS's — no current into an
unpowered part through a pin, to be measured; the sensors answering 45 ms after their rail at
ARM; each try of the GNSS a cold start of 28 s under an open sky (`parts.md`): whether
`GNSS_TRY_S`'s 60 s finds a fix lying in grass; the receiver's own standby with its rail kept,
a hot start of 1 s, is the other way (`parts.md`; UBX-RXM-PMREQ, UBX-21035062 R03, 3.16.6).
A plane flying level against `LAND_QUIET_S`: still and the height steady within 1 m for 60 s.

**The memory started anew at ARM, to be tried on the kit:** the time from ARM to the record's
first block — the card's or the SD NAND's start and the mount; the ticker's stack while it does
them (6 KB given); the watchdog's 10 s against a card that refuses.

**On the kit the three regulators are not there:** the nPM1300 EK has its bucks. The firmware
writes nothing to them, so the EK's own VSET resistors set what they give from power-on; the
memory is fed from one of them or from the DK, and P2.03 is left to be watched on a probe — it
goes high at the start.

**Not built, and why: the fuel gauge's cell model is the SDK sample's,** a Li-ion cell's: the
percent — the cell's blinks, the red under 20 % — is wrong for LiFePO4 until the cell's own
model is made with Nordic's nPM PowerUP; the cell empty is told by its voltage, 3.10 V for
10 s, for either kind of `CELL`.

**The Wio-SX1262's RF_SW on P0.04**, driven as Seeed's kit drives it; Able's card found by its
answer instead of the socket's switch.

**The room is taken by FatFs's own calls:** `f_expand`, one contiguous run
(`CONFIG_FS_FATFS_EXTRA_NATIVE_API`), else `f_lseek` past the end, which grows a file opened for
writing without writing it (FatFs's `ff.c`, `f_lseek`). Zephyr's own calls do not serve: its
`fs_seek` refuses to pass the end, its `fs_truncate` fills the growth a byte at a time
(`zephyr/subsys/fs/fat_fs.c`, `fatfs_seek`, `fatfs_truncate`). **Open, to be timed on the DK:** the
room's clusters are allocated with the record's lock held — for 2 GB in clusters of 32 kB the
FAT's 512 sectors written, twice — so at a change of phase the sensors' thread waits that long. A
file never ended is read back up to its last whole block at the next start: some 33 kB a second
of recording at 1000 Hz.

**Put right with the room:** the head's start was the day's second; it is µs since 1970, from the
GNSS's date, once the pulse holds the clock (0 before). An event was dated when the unit reported
it; it is dated as the unit dates it, the launch back-dated. The information stream was not
written; it is, each second — the IMU's temperature (256 per °C, 0 at 25 °C: ST DS14623 Rev 3,
Table 5), the cell, Ham's last signal, and the last pulse's second, step and place in
it.

**The boot log's ring kept a record an entry:** NVS takes at most 4032 B in one entry — a sector's
4096 B less four entries' heads of 16 B (`zephyr/subsys/kvss/nvs/nvs.c`, `nvs_write`) — and the
ring's 64 records are 4096 B; saved whole it was refused.

**Put right on the first build:** the nPM1300's names are `npm13xx` now (its header, its modes,
`CONFIG_NPM13XX_CHARGER`); PSA switched on as Nordic's own `aes_ccm` sample does
(`CONFIG_PSA_CRYPTO`); the DK's own sleep states taken off our buses; **the DK's console is UART20,
the same instance as SPI20, the motion sensor's — off, the log over the debugger's RTT** (on
Goddard nothing else is on instance 20); FatFs added to the fetch; the CAD's random from PSA. No
warning from our files; the one left is the DK's own defconfig's.

## The SDK, once — how it was fetched and built

- **nRF Connect SDK v3.4.2** (Zephyr 4.4.2), v3.4.0 the same way: `west` in a Python venv (`python3
  -m venv`, then `pip install west` in it — the system's pip fails on `docopt`'s wheel); `west init
  -m https://github.com/nrfconnect/sdk-nrf --mr v3.4.2`; `west config manifest.project-filter --
  '-.*,+zephyr,+nrfxlib,…'` with `+` before each of zephyr, nrfxlib, hal_nordic, mbedtls,
  oberon-psa-crypto, cmsis, cmsis_6, zcbor, segger, tinycrypt, trusted-firmware-m, psa-arch-tests,
  mcuboot and fatfs, commas between them; `west update --narrow -o=--depth=1` — **1.7 GB, fetched at
  the first try**; the Python packages from `zephyr/scripts/requirements-base.txt` and
  `nrf/scripts/requirements-build.txt`.
- **Zephyr SDK 1.0.1**, the minimal bundle and `toolchain_gnu_linux-x86_64_arm-zephyr-eabi` alone
  (their SHA-256 checked), the toolchain under the SDK's `gnu/`; `dtc` and `gperf` from the system
  (`apt-get update` first).
- Build: NIC-SDK's patch for MCUboot once, `west patch -b <NIC-SDK>/nrf/patches -l
  <NIC-SDK>/nrf/patches/patches.yml apply`, then `ZEPHYR_SDK_INSTALL_DIR=… west build -b
  nrf54lm20dk/nrf54lm20a/cpuapp --sysbuild zephyr` (NIC-SDK beside the repository).
