<div align="center">

# The boot log

**The log of a unit's last starts.**

↑ [NIC-Tiros](README.md)

</div>

---

**The last 64 starts, kept through power-off**: why the unit started, how each step of the start
went and how long it took, and how the run ended. **The record of 64 B and its line of text are
Project-NIC's, the same in every unit:**
[`BOOTLOG.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/BOOTLOG.md) in NIC-SDK, with what
they were taken from. This page holds what is Hamilton's own: where the log is kept, its names,
and the radio's piece.

## Where it is kept

- **In the processor's own RRAM, not on the card:** the card may be the very thing that fails.
  64 records × 64 B = 4 kB, a ring: a start's slot is its number mod 64. They lie in the store
  the settings lie in (Zephyr's NVS), a record an entry.
- **Written as the start goes:** first once the settings' store is up — the start's number is
  kept there — and again after each step, so **a start that hangs shows the step it hung in**:
  the watchdog ends it after 10 s, the next start marks that step as no answer in time, 8191 ms
  or more, and the watchdog's reset is that next record's cause. A start that hangs before the
  store is up leaves no record of its own, only the next one's cause. RRAM bears 10 000 writes of
  each 128-bit unit (nRF54LM20A datasheet v1.0, *nENDURANCE*); a start writes its record some 13
  times — once the store is up, after each later step, at the start's end, the time once the GNSS
  gives it, a host on the cable, the end — 80 B each with the entry's head, some 1.1 kB with the
  counts; the store's 36 kB are filled sector after sector, so each unit is written once in some
  30 starts: some 300 000 starts.
- **A run's end is written into its own record.** At an orderly off by the run itself, with what
  switched it off: a command, the cell, left alone. **After a fault by the next start,** from the
  last words the fault handler left in RAM — the reason, the address, the phase, the run's length
  — before it restarts the processor by a soft reset, which leaves RAM as it is. **A watchdog's
  or a pin's reset clears RAM** (the datasheet's Table 22): the next start takes the end from its
  own reset cause — the watchdog, a lockup written as a fault, a restart — and the phase from
  the processor's retained register (GPREGRET), which those resets leave; the run's length is
  then not known. After a power-off nothing is left, and the line says `end=unknown`.
- **Read out:** `BOOT.LOG` on the card, text, a start a line, the oldest first — written anew at
  every start, once the file system is mounted and before the disk is given to USB, so its last
  line is that start so far; over the radio the records themselves, below, and Ham prints the
  same lines.

## The twelve steps of a start

| # | the word | the step | good when |
|---|---|---|---|
| 0 | `clocks` | the clocks | the crystal runs |
| 1 | `power` | the power | the nPM1300 answers, the cell read |
| 2 | `settings` | the settings | the table in RRAM, its CRC good |
| 3 | `card` | the card | it answers and starts |
| 4 | `fs` | the file system | mounted, the free space known |
| 5 | `motion` | the motion sensor | it answers with its own name (WHO_AM_I) |
| 6 | `baro` | the barometer | the same |
| 7 | `mag` | the magnetometer | the same |
| 8 | `humidity` | the humidity sensor | its serial number read |
| 9 | `gnss` | the GNSS | it answers on its UART |
| 10 | `radio` | the radio | the SX1262 answers, its status good |
| 11 | `usb` | USB, in the disk's run on the cable | a computer lists the unit, whenever it does — its time from USB switched on; else not reached |

A step's time is its own: what is done between two steps is in the start's whole time only. A part
that gives no answer is written `absent`, one that answers wrongly `wrong`; a failed step does not
stop the start — a unit without its card still answers on the radio. The start is not kept waiting
for a computer: `usb` is written in when one lists the unit, after `took`.

On the cable the unit is the disk and starts none of its parts (`HAMILTON.md`): `motion` to
`radio` stay not reached, and `usb` is that run's alone. A unit woken and not switched on, off
the cable, ends its start after `settings`.

## The names of the bits and the bytes

**`reset`**, bytes 4–5: the processor's RESETREAS as read, bits 0–14 (nRF54LM20A datasheet v1.0,
5.8.11.1). None set is `power`: a power-on or a brown-out — to be confirmed on the kit.

| bit | the word | RESETREAS's field | | bit | the word | RESETREAS's field |
|---|---|---|---|---|---|---|
| 0 | `pin` | RESETPIN | | 8 | `system_off` | OFF |
| 1 | `watchdog0` | DOG0 | | 9 | `lpcomp` | LPCOMP |
| 2 | `watchdog1` | DOG1 | | 10 | `debug` | DIF |
| 3 | `ctrlap_soft` | CTRLAPSOFT | | 11 | `grtc` | GRTC |
| 4 | `ctrlap_hard` | CTRLAPHARD | | 12 | `nfc` | NFC |
| 5 | `ctrlap_pin` | CTRLAPPIN | | 13 | `tamper` | SECTAMPER |
| 6 | `soft` | SREQ | | 14 | `vbus` | VBUS |
| 7 | `lockup` | LOCKUP | | | | |

**`pmic`**, byte 6: the nPM1300's RSTCAUSE as read, bits 0–6, each by its field's own name in
small letters (nPM1300 product specification v1.1, 7.8.1.4): `shipmodeexit`,
`bootmonitortimeout`, `watchdogtimeout`, `longpresstimeout`, `thermalshutdown`, `vsyslow`,
`swreset`.

**`fatal`**, byte 23: Zephyr's fatal reason, K_ERR_… from 0: `cpu_exception`, `spurious_irq`,
`stack_chk_fail`, `kernel_oops`, `kernel_panic`.

**`phase`**, byte 50, the unit's own: the flight's phase the run ended in, as the radio's —
0 `on`, 1 `ready`, 2 `climb`, 3 `descent`, 4 `landed`. Byte 51 is not used.

**`end`**, as Hamilton writes it: `command` OFF by radio, `switch` the magnet held 6 s, `cell` the
cell empty, `alone` nothing heard for `IDLE_OFF_MIN`; `not_on` woken and not switched on — a
magnet brushed past, or the cable gone from a unit not switched on; `restart` its own — the cable
come or gone with the unit switched on, the factory settings; `fault`, `watchdog` and a `restart`
it did not ask for by the next start, above.

The image's two bits in byte 7 are not used: no update of the firmware is designed.

## Three starts, as `BOOT.LOG` holds them

A whole flight ended by the magnet, a start that hung at the card until the watchdog ended it,
and the start after it, whose card gave no answer in time and which still runs; each start is one
line, broken here to fit the page.

```log
start=1234 reset=pin fw=0.7.0 commit=c2156c34 utc=2027-03-14T09:21:07Z cell=3920mV temp=21C
  steps=clocks:3,power:12,settings:2,card:180,fs:95,motion:4,baro:4,mag:5,humidity:9,gnss:310,
  radio:22,usb:- took=650ms end=switch phase=landed ran=2210s
start=1235 reset=power pmic=shipmodeexit fw=0.7.0 commit=c2156c34 cell=3310mV temp=-4C
  steps=clocks:3,power:12,settings:2,card:8191+:timeout,fs:-,motion:-,baro:-,mag:-,humidity:-,
  gnss:-,radio:-,usb:- end=watchdog
start=1236 reset=watchdog1 fw=0.7.0 commit=c2156c34 cell=3300mV temp=-4C
  steps=clocks:3,power:12,settings:2,card:1500:timeout,fs:2:error,motion:4,baro:4,mag:5,
  humidity:9,gnss:310,radio:22,usb:- took=1890ms errno=5
```

## Over the radio — two additions to `RADIO.md`, into the room it left

| | | |
|---|---|---|
| command **9 LOG_GET** | u8 how many records, 0 all | channel B, signed |
| frame **type 6, a piece of the log** | head 6 B · CRC-32 of the whole 4 B · piece u8 · pieces u8 · up to 3 records 192 B · tag 4 B | 208 B; 64 records are 22 pieces, some 3.6 s at SF7/250 |
