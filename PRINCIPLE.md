<div align="center">

# The principle

**The blocks, the links and the states of a unit; the physics and the sums.**

↑ [NIC-Tiros](README.md)

</div>

---

<p align="center"><img src="pictures/Goddard.jpg" width="500" alt="Goddard"/></p>

The blocks and what talks to what, over what; then the physics of each block and its rough
sums. The parts chosen are in [`PARTS.md`](PARTS.md). Much of it — the power, the magnet and the
light, the firmware's base, the record and the parts' rules — is taken from NIC-Strelka as it is,
because it suits a small sealed unit and we like it that way.

## The three units

- **Baker** — the small one, in a rocket; its log in memory soldered on the board.
- **Able** — the big one, on a plane; its log on a card that can be taken out. Otherwise Baker's
  blocks; the same firmware.
- **Ham** — on the ground: receives Baker and Able, shows them to a computer and a phone.

## Baker and Able: the blocks

| block | what it does | talks to the processor over |
|---|---|---|
| **processor** | reads the sensors, stamps every sample, writes the log, runs the radio, the states | — |
| **power** | the cell, its charging from USB, the rails, the cell's state, the LEDs and the magnet's switch, switching the others off | its own I2C bus + an interrupt |
| **memory** | the whole log at full rate | its own fast SPI bus |
| **motion** | acceleration (low and high range at once) and rotation | its own SPI bus + an interrupt |
| **pressure** | the air's pressure, through a port to the outside | its own I2C bus + an interrupt |
| **field and air** | the magnetic field; the air's humidity and temperature on a probe outside the body | one shared I2C bus |
| **position** | position, date and time; a pulse each second | a UART + the pulse into a timer's capture |
| **radio** | LoRa to Ham: the live view, the position, the commands | its own SPI bus + its busy and interrupt lines |
| **USB** | the log out as a disk; setting up; charging | the processor's USB |

Every sensor runs on its own clock; the processor stamps each sample on its one time axis,
which the position's pulse each second ties to true time. No common sample clock.

## Ham: the blocks

| block | what it does |
|---|---|
| **processor with Wi-Fi** | runs the radio, keeps what arrives, serves a web page |
| **radio** | LoRa to Baker and Able, a socket for an outside antenna |
| **power** | USB, and a cell to be carried out |
| **USB** | to a computer or a phone: a network adapter and a disk — what arrived, setting up, the Wi-Fi given |
| **Wi-Fi** | joins the user's network (the phone's hotspot); the browser shows the page, no app |
| **Bluetooth LE** | the Wi-Fi's name and password given from a phone or a computer |

## The links

| link | between | carries |
|---|---|---|
| **LoRa, 868 MHz** | Baker / Able ↔ Ham | two channels: the live view, commands and setting up on the low-power one; the position after landing, and the live view out of the near one's reach, on the 500 mW one, slow and robust; Ham hears both at once — [`RADIO.md`](RADIO.md). The unit listens a moment after each packet it sends. |
| **USB** | a unit ↔ a computer | the log as a disk; setting up; charging |
| **USB** | Ham ↔ a computer | what arrived; setting up |
| **Wi-Fi** | Ham ↔ a phone | over the phone's own network, the page: the live view, the position, the commands |
| **Bluetooth LE** | Ham ↔ a phone | the Wi-Fi given once (or the same over USB) |

## The states of a unit

| state | what runs |
|---|---|
| **off** | the power block's ship mode, nothing else; woken by a magnet held to the case or by the cable |
| **on the cable** | USB: the disk, setting up, charging |
| **on** | awake, listening for "make ready" |
| **ready** | the sensors and the position running; the last seconds kept in a ring |
| **climb**, **descent** | full rate into memory; the live view on the radio |
| **landed** | the sensors off; the position slowly, robustly, now and then; listening after each packet |

Set out in detail in [`hamilton/`](hamilton/README.md): **the launch, the top and the
landing** are found by the unit itself, each by conditions that are settings, the radio's START
and STOP beside them.

## The sums

**Every number is in `calc/`:** the inputs in
`calc/params.py`, each with its source, the results in `calc/out/numbers.md`, made by
`python3 calc/budget.py` and never typed by hand. Inputs marked as assumptions there are to be read
in their sheets.

## The record
All the sensors at full rate make a stream of some tens of kB a second, motion the most of it.
Baker's soldered memory holds an hour of it at the full rate — hundreds of flights
(`calc/out/record.md`); Able's card, days. While ready, the last seconds are kept in a ring in
RAM and written at the launch.

## The readout
The narrow place is the bus to the memory, not the USB: the fast SPI gives a few MB a second; a
full-speed USB would give less than half of it. Baker's memory empties in under a minute, a
gigabyte of Able's in minutes; Able's card in a computer's reader is faster still.

## The radio
LoRa's time on air (Semtech's formula, AN1200.13) sets what can be sent: in the fast mode a live
packet of some tens of bytes takes tens of milliseconds, so some tens a second; in the slow,
robust mode a short position packet takes over a second. A whole flight sent without pause is
within the 10 % band's hour; a position once a minute is too, but not within a 1 % band.
The link in open air leaves tens of dB to spare at a kilometre; lying in grass, an allowance of
some 20 dB is taken from it — to be measured.

## The energy
Landed, the unit sleeps with its RAM kept and wakes once a minute to send its position and listen a
moment: the transmission dominates. At the common EU power Baker's small cell lasts some days,
Able's larger one weeks; at the transceiver's top power, a third of that. Off, in the power block's
ship mode, the cell lasts years.

## The pad and the flight
Ready on the pad with everything running and the radio listening, the unit draws some tens of mA:
half an hour there costs a tenth of Baker's cell; the flight and the descent with the live view, a
few mAh more. **Landed** (`hamilton/`): the impact's spike and then stillness; the GNSS takes its
fix and is switched off, the last position sent from then on. Not read yet: Able's
card's write current (`calc/params.py`).

## The pressure port and the apogee
`calc/pressure.py`, its picture `calc/out/apogee.svg` — a sketch, since every rocket and motor
differs. Laminar flow through a hole of 0.5–2 mm into a chamber of a few to a hundred cm³ lags by
microseconds to some milliseconds: the port does not decide the apogee's timing. What does is how
flat the pressure is at the top — within a quarter of a second of it the rocket is only some 0.3 m
lower — against the barometer's noise; fused with the accelerometer, the top is found to some
tenths of a second. The real flow round a hole lags more than the laminar sum; the order stands.

## The contact's magnets and the magnetometer
`calc/magnet.py`, a dipole sketch with an assumed Ø 3 × 2 mm magnet (the real ones asked of the
seller). A fixed offset is calibrated out (hard iron); what is not is its drift with temperature —
NdFeB loses some 0.12 % a kelvin. Within ~15 mm the magnetometer saturates; at 20 mm the offset is
some seven times the Earth's field and its drift over 20 K some 9° of heading; at **50 mm and
beyond, under half a degree**. So the magnetometer at the board's far end from the contact, some
5 cm and more; the pair's opposite poles help a little; the offset calibrated with the unit
assembled; the drift measured on the bench.

## Warmth
Working, a unit dissipates some 0.1–0.2 W; inside a few millimetres of foam that keeps it some
degrees to some twenty above the air (`calc/out/numbers.md`, *heat*) — enough to keep the parts
rated to −30 °C working in −40 °C air. Asleep there is no warmth; the memory is then
switched off and only stored.

## The buses
The shared I2C (the field and the air's humidity) and the barometer's own run at a few per cent
of 400 kHz.

## Done here
The record, the readout, the radio and the bands, the energy landed, on the pad and in flight, the
GNSS, the FIFO and the RAM ring, the buses, the pressure port — all in `calc/`.

## Elsewhere

The parts — [`PARTS.md`](PARTS.md). The pins, the frames byte by byte — [`PINS.md`](PINS.md),
[`RADIO.md`](RADIO.md) and the rest, every frame set out as a byte table.
