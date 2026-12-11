<div align="center">

# Hamilton's states

**The firmware's states, and what moves a unit between them.**

↑ [NIC-Tiros](../README.md)

</div>

---

<p align="center"><img src="../pictures/Hamilton.jpg" width="500" alt="Hamilton"/></p>

The firmware of Baker and Able as a machine of states. **Copied from the professionals:** the
amateur rocketry's flight computers (Altus Metrum's TeleMega: *pad, boost, coast, drogue, main,
landed*), cut to what a unit without charges needs; ArduPilot's and PX4's *land detector* (landed
when still). **One machine, one default table; no profiles built in**: a profile is the user's own —
a table of settings named and kept in Ham ("rocket C6", "glider", …) and sent to the unit whole
(`RADIO.md`, 5); the unit holds one table. Every way of flying is reached by the settings below,
none by a mode. Every threshold is a setting (`SETTINGS.md`); every change of state is an event in
the record (`RECORD.md`, `EVENT`) and the phase in every radio frame (`RADIO.md`).

## The states

| # | the state | what runs | what it records |
|---|---|---|---|
| — | **off** | nothing: the nPM1300's ship mode, as NIC-Strelka's — 370 nA (nPM1300 PS v1.1); no radio, no listening. Woken by a magnet held to the case (the Hall switch on its SHPHLD pin) or by the cable's 5 V | nothing |
| 0 | **on** | awake, the sensors, the GNSS and the memory off; the radio listening all the time on channel B for ARM, TABLE_GET, LOG_GET, OFF (`RADIO.md`, *When a unit listens*) | nothing |
| 1 | **ready** | the sensors, the GNSS; the live view if `LIVE_READY_HZ`; listening all the time | the ring: the last `PRE_S` seconds in RAM, or at `REC_READY` |
| 2 | **climb** — the flight up to its top, or the whole flight if no top is looked for | everything; the live view, listening `LISTEN_MS` after each frame | at `REC_CLIMB`, the ring written first |
| 3 | **descent** — after the top | everything; the live view, listening `LISTEN_MS` after each frame | at `REC_DESC` |
| 4 | **landed** | the GNSS for a try of `GNSS_TRY_S` — off sooner at a fix within `BEACON_ACC_M` — and again every `GNSS_EVERY_MIN`; the sensors and the memory off unless it records; the beacon, listening `LISTEN_MS` after each, the radio asleep between | at `REC_LANDED`, 0: the file closed |

## The changes

| from | to | when | |
|---|---|---|---|
| off | on | the magnet held to the case, or the cable's 5 V | the boot log's record |
| on | ready | ARM by radio, or at once on waking (`ARM_BY`) | event 1 armed |
| ready | on | DISARM | |
| on, ready, landed | off | OFF by radio, the magnet held 6 s, or `IDLE_OFF_MIN` in on with nothing heard — the ship mode | |
| ready | climb | **a launch:** the acceleration departs from 1 g by `LAUNCH_G` (any axis, any way — a rocket's motor, a plane's run, a hand's throw) for `LAUNCH_MS`, **then confirmed** by the height rising `LAUNCH_UP_M` within `LAUNCH_UP_S`; not confirmed, a bump: still ready. Or START | event 2 launched, **at the step the acceleration first departed** — found in the ring |
| climb | descent | **the top:** the height `APOGEE_M` below its highest | event 3 apogee, at the highest point's step |
| climb, descent | landed | **a landing:** the impact's spike over `LAND_G`, then still — the acceleration near 1 g, the pressure steady — for `LAND_STILL_S` | event 4 landed, at the spike's step (with no spike looked for, the stillness's first) |
| climb, descent | landed | **a landing with no blow** — a tree, a soft fall: no spike come, still and the height steady for `LAND_QUIET_S`, the height known | event 4 landed, at the stillness's first step |
| climb, descent | landed | STOP, `SESSION_MAX_S` reached, or the cell empty — the file closed in good order | event 4 landed |
| ready | ready | `SESSION_MAX_S` with no launch: the session given up, the ring dropped | event 17 of the session's end |
| landed | ready | ARM again — a new session, a new file | event 1 armed |
| landed | on | DISARM | |
| on, ready, landed | **the disk** | the cable in: the unit a USB disk, as Strelka's; recording stopped | — |
| climb, descent | — | **the cable never stops a flight** | — |

## The power, the magnet and the light — as NIC-Strelka's

Taken from NIC-Strelka's `FIRMWARE.md` (*The PMIC*, *The magnets and the light*), so that a
Belka and a Tiros are handled alike; one magnet, A, where Strelka's Belka has two.

- **Off is the nPM1300's ship mode,** 370 nA, entered once the cable is out; the magnet held
  96 ms, or the cable, brings the unit back as from power-on. Should the PMIC not take it, the
  processor goes into its own System OFF.
- **The magnet at its mark on the case,** on a Hall switch on the PMIC's SHPHLD (`PARTS.md`):

| the magnet | what it does |
|---|---|
| off, put on | the board starts; the firmware keeps it on only while the magnet is still there — a magnet brushed past does nothing |
| off, held until the light shows | on |
| on, a short hold | shows the cell's state, as Strelka's |
| on, held 6 s | off when let go: the record closed, the ship mode |
| held 10 s, on or off | the PMIC's own restart, the firmware not asked — the rescue of a unit that hangs in its sealed case; left on, as Strelka's |

- **The cable wakes it but does not switch it on:** it idles on the cable — the disk, the charge,
  the PMIC's green while it charges — the magnet switches it on, and the cable leaving takes an
  idle unit back into ship mode.
- **On the cable the unit is the disk and nothing else,** a run of its own: the radio, the
  sensors and the GNSS off, the file system let go to the computer — a disk has one master. A
  unit switched on — before the cable came, or on it by the magnet held until the light shows
  green for 2 s — starts again as the unit when the cable leaves, and takes what was put on its
  disk at that start; the magnet held 6 s on the cable switches it off again. A record open when
  the cable comes is closed first, its end *a command*.
- **A restart keeps a unit on** — the watchdog's, a lockup's, an update's — as the reset's cause
  says; only a start from ship mode asks for the magnet or the cable. The boot log keeps why
  (`BOOTLOG.md`).
- **The light, red and green from the PMIC,** Strelka's patterns: a blink of 50 ms every 10 s on
  and waiting; two blinks every 5 s ready or recording; red blinks under 20 %; on the cable the
  PMIC's own — green charging, dark charged, red its fault.
- **The charge and the gauge** as Strelka's: LiFePO4 to 3.50 V, or by `CELL` a lithium-polymer
  cell to 4.10 V (`SETTINGS.md`); no charge under 0 °C; Nordic's fuel gauge, its state kept
  through the off and once an hour.
- **The cell empty:** under 3.10 V for 10 s (LiFePO4, as Strelka's Belka) — the record closed,
  its end saying *the cell low*, and **the unit goes off**, as Strelka's: a full cell beacons
  for days, and a unit not found in that time is not saved by its last millivolts.
- **The factory settings** by a file put on the unit's disk on the cable, `TIROS.RST`, taken and
  deleted as `TIROS.SET` is — one magnet has no second for Strelka's two-magnet hold. Whatever
  the file holds: the set, its key and the unit's number forgotten, the table back to its first
  values, the gauge's state forgotten, and the unit started again, its light green for 2 s. The
  records stay, and with them what names them and what must not run backwards: the session's
  number, the boot log, and the frames' count — the same key given again never meets a count
  already used.

**Finding,** in landed: the beacon every 5 s for `BEACON_FAST_MIN`, then every `BEACON_EVERY_S`;
Ham's POWER and PING answered (`RADIO.md`); the sliding hour's account kept. The beacon tells
one place, the last fix within `BEACON_ACC_M`: a worse one is not written over it, so with the
sky hidden on the ground the place told is the descent's last good one. The GNSS is not left
running: a try at the landing, then one every `GNSS_EVERY_MIN` — a unit carried away tells its
new place at the next try that sees the sky.

**Every condition is a setting, and 0 switches it off**: a condition
off is not looked for — `LAUNCH_UP_M 0` launches on the acceleration alone, `APOGEE_M 0` has no
descent, `LAND_G 0` lands on stillness alone, `LAND_QUIET_S 0` never without the spike; all off,
a flight starts by START and ends by STOP or the time. Nothing for rockets, nothing for planes:
the same conditions, other numbers.
**The height** from `HEIGHT_BY`: the barometer, the GNSS, or either. **The times are back-dated**:
the 3 s ring holds the moment the acceleration first departed, so the confirmation comes later
and the launch's time is still the true one.

**Where the times go:** the record's event stream (`RECORD.md`, stream 0x13): `EVENT` 2, 3, 4 with
`T_STEP`, the fast stream's step it fell in — one number each, on the record's time line; the
same events in the live view's bits.

## Settings

`LAUNCH_G`, `LAUNCH_MS`, `LAUNCH_UP_M`, `LAUNCH_UP_S`, `APOGEE_M`, `LAND_G`, `LAND_STILL_S`,
`HEIGHT_BY`, `IDLE_OFF_MIN` — their defaults and ranges in [`SETTINGS.md`](../SETTINGS.md), *Finding
the phases*.
