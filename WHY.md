<div align="center">

# Why not

**The graveyard: what was weighed and set aside, and why.**

↑ [NIC-Tiros](README.md)

</div>

---

## One radio in Ham, and modes to set

**One SX1262 in Ham, switched between the channels** — B while a unit was on the pad or flying, A
once all had landed: set aside. A receiver hears one spreading factor, the one set before (Semtech
SX1261/2 rev 1.2, 6.1.1.1); listening on one channel it missed the other, and a unit flown out of
B's reach was looked for on A only after a minute's silence. **The channels' modes set in the
table** (`LIVE_MODE`, `BEACON_MODE`) and **the commands' channel** (`LINK_CHANNEL`) went with it:
Ham would have had to follow every unit's settings. **Semtech's SX1302,** a gateway's chip — eight
125 kHz channels each hearing every spreading factor at once and one of 250 or 500 kHz (Semtech's
product page) — set aside: a gateway's board for what two SX1262 do. **What holds:** two SX1262
in Ham, each channel in one fixed mode, both heard at once (`RADIO.md`, *The two channels*).

## A bought board for Ham, its log and its tables

**Seeed's XIAO ESP32-S3 & Wio-SX1262 kit** — one bought board, chosen at first for simplicity: set
aside once Ham needed two radios at once. The second radio wired beside it on a carrier, sharing
the kit's SPI; its Wi-Fi at 2.4 GHz alone; its charger 100 mA; a project on ESP-IDF apart from the
units' Zephyr. **What holds:** a board of Ham's own — Fanstel's WM02C20C, the units' nRF54LM20A
with the nRF7002 for the Wi-Fi at 2.4 and 5 GHz; two Wio-SX1262, each on its own SPI; the
nPM1300 — on the units' Zephyr ([`ham/BOARD.md`](ham/BOARD.md)). **Ham's log**, every frame
written into a file in its flash, set aside: Ham is a converter between the radio and the page,
on a cell or on the cable, and keeps nothing; one trial stays, the buffer, off unless the page
switches it on. **The tables kept in Ham** set aside: the page keeps them, in the browser or in a
file.

## The standing station

A weather station standing in an orchard for months, in the weather and in the gardener's way, is a
different use, set aside; with it went Able's sun and its connector for an outside sensor.

## The hardware

Every figure names its maker's document where it is used.

- **The rocket's own radio link over Wi-Fi and directional antennas** — at 500 m the free-space
  loss is small; what loses a link is the antennas' nulls (a wire along the rocket is blind along
  its axis, a vertical antenna blind straight up). LoRa at 868 MHz with plain antennas has tens
  of dB to spare (`calc/out/numbers.md`).
- **433 MHz** — the EU band allows ~10 mW there against 500 mW at 869.40–869.65 MHz, and its
  antenna is twice as long; the older SX1278 serves 433 MHz only and draws more.
- **Bluetooth and Wi-Fi on Baker and Able** — a short reach where one should stand far from a
  rocket or a plane being started; the start, the setting up and the position go over LoRa, the
  log over USB. Wi-Fi is Ham's alone, for the phone.
- **Espressif's C5, C6, C61, C3** (their sheets) — USB only as a serial port, never a disk; no SD
  host; one general SPI to share. **The classic ESP32** — no USB at all. **The S3** — older. **The
  S31** — everything, but far more than a unit asleep on a field needs.
- **One-chip LoRa (STM32WL)** — no USB: the log could leave only over a UART and an adapter.
- **The STM32H5** (its sheet, Table 33) — asleep with its RAM kept 0.15–0.27 mA, fifty to a
  hundred times the U5's; USB full-speed only.
- **The STM32U535 / U585** (their sheets) — sound: asleep with the RAM 2.2 / 4.3 µA, USB, SDMMC,
  the same 7 × 7 mm. Set aside for the **nRF54LM20** (its sheet): a smaller package (QFN52,
  6 × 6 mm), a high-speed USB — the readout bounded by the card's bus, some three times the U5's
  full-speed (`calc/out/numbers.md`) — 512 KB of RAM, Zephyr with the drivers for every block
  (checked in Zephyr's tree), and a toolchain and a power chip (the nPM1300) already
  brought up on the bench; its radio unused, which costs nothing asleep. Its seven serial
  interfaces and ten clock pins were counted against the blocks before it was chosen
  in the parts.
- **Modules for the processor** — a 10 × 14 mm module and its antenna's clearance would
  not fit a 20 mm body: the chip goes on the board bare.
- **An active GNSS helix (Ø 18 × 50 mm)** — the passive Maxtena M1516HCT is smaller (Ø 13.2 ×
  33 mm as the U.FL one), needs no feed nor current, and its SMA version screws onto a sealed box;
  the active one is set aside with the MIA-M10C it wanted. **A cable through the box's wall** —
  harder to seal than a bulkhead SMA. **The Linx flexible antenna** — linear and wider.
- **A multi-band RTK GNSS** (u-blox's NEO-F9P, Unicore's UM960 and their class) — it would hold
  a fix in gorges, valleys and forest and reach centimetres with a network's corrections, but it
  draws far more than the MIA-M10Q and wants a multi-band antenna. A unit for that is a project of
  its own; Tiros keeps one band.
- **PNI's RM3100** — lower noise (15–30 nT against 40), but three coils and a chip against a
  3 × 3 mm package, and a third of the speed on three axes; the MMC5983MA is good enough and
  undoes a strong field's mark by its SET/RESET.

## Power from outside

A solar panel as a second input, for long flights, was weighed and set aside. Able, sealed, takes
**any 5 V through its one sealed contact**, not only a USB host, and no second input; the sun is no
requirement of Tiros: a solar add-on module may feed that input, and balloons that float for weeks
are another device.

## The states

- **The launch given by START, the motion as a fallback:** set aside. The launch, the top and the
  landing are the unit's own finding ([`hamilton/`](hamilton/README.md)), each condition a setting
  that 0 switches off, START and STOP beside them.
- **Profiles in the firmware:** set aside. One machine and one default table; a rocket's or a
  plane's way is the user's own table.
- **A stored unit listening on the radio now and then:** set aside. No one leaves a unit asleep to
  send and hear; stored is off, the nPM1300's ship mode, 370 nA, woken by a magnet on a Hall switch
  or by the cable; once woken, the unit is on and hears ARM.
- **A reed switch for waking** (Coto CT05, 6 mm of glass; Standex MK24) — it draws nothing where
  the Hall switch draws 1.6 µA, but against the ship mode's 370 nA both last years and the cell's
  own self-discharge is the larger; the reed's glass is rated 100 G (CT05) or 30 g for 11 ms
  (MK24), which a rocket's landing may pass, while the Hall switch is solid. **The Hall switch
  kept;** a cheap board's own leakage would swallow the difference anyway. The
  nPM1300's 10 s hold on SHPHLD is left on: the
  rescue of a unit that hangs in its sealed case.

## No sound and no finding light on the unit

A buzzer was named for the last metres, a setting for it and a command, BEEP, that sounded it and
blinked the light orange. All of it is out:

- **What fits is quiet.** A sounder of 12 mm driven from the cell gives 85 dBA at 10 cm at the
  least (Same Sky CEM-1203(42), its datasheet rev. 1.05: 3.5 V, 35 mA, Ø 12 × 8.5 mm, 1.5 g), and
  sound falls 20 dB with every tenfold distance: some 45 dB at 10 m. A beeper sold for rockets
  gives 108 dB at 10 cm by raising its cell's voltage to 12 V (Lucid Technologies RB02, its
  user's manual of 17 Oct 2024).
- **It would sit behind walls.** The unit is sealed in its housing, and the housing lies in the
  model's body. That beeper is tied to the recovery cord, thrown out with the parachute, and
  lies outside once down.
- **A hole and a magnet.** A sounder wants a sound hole under a membrane in the housing, and a
  magnetic one holds a permanent magnet beside the magnetometer.

**What holds:** a unit is found by its position over the radio, by Ham's arrow and by the
signal's strength; its light shows its state and nothing else. Sound and a flash for the last
metres are the work of a separate device tied to the model, none of the unit's.

## The nPM1300's bucks set aside: two linear regulators

The 3.0 V was to come from the nPM1300's two bucks. It comes from two linear regulators on its
system output instead, TI TPS7A2030, and the bucks and their two coils are left out
(`PARTS.md`, *The power tree*).

- **The voltage is the same on every rail:** a regulator holds its output within ±1.5 %, a buck
  of the nPM1300 within ±5 % with 50 mV of ripple in its saving mode, or 5 mV in the quiet mode
  that costs more current (PS v1.1, 6.3.6). Rails that differ feed a part through its lines.
- **Less is lost near the cell's end:** at most 140 mV at 300 mA, less at the currents drawn
  here, so the rail holds further down the cell.
- **More current in one place:** 300 mA a regulator against a buck's 200 mA, which the LoRa
  module's 125 mA at +22 dBm shared with everything else.
- **Two coils fewer** and one switching source fewer beside the magnetometer and the radios'
  inputs — the processor's own converter and its coil stay; two parts of 1 × 1 mm in the
  coils' place.
- **What it costs:** 6.5 µA more while the unit is on; nothing in efficiency on a LiFePO4 cell,
  which stands a few tenths of a volt over 3.0 V, and some tenth on a lithium-polymer one; on
  the cable 2 V lost as heat in the regulators, 0.2 W with a card writing.
- **A buck as a switch,** set aside. Fed as the specification draws it, from the cell's and
  the cable's side, it would pass the cell's voltage or 5 V to the rail. Fed from behind a
  regulator it would stand in dropout, its upper transistor on, and lose 100 mV at 1 mA and some
  300 mV at 200 mA (PS v1.1, 6.3.6 and figure 35): the memory's 100 mA would be left near 2.8 V,
  the SD NAND's least being 2.7 V. The specification gives a buck no input but VSYS, and its
  output goes through the coil either way.

## The GNSS on a regulator of its own, not on a load switch

The GNSS was fed through the nPM1300's load switch 1. It is fed by a third TI TPS7A2030 from
VSYS, regulator C, the load switch's output only its enable (`PARTS.md`, *The power tree*).

- **The series resistance:** u-blox asks "Do not add series resistance greater than 0.2 Ω on the
  supply line to avoid voltage ripple due to the dynamic current conditions" (the MIA-M10Q
  integration manual, UBX-21028173 R05, 4.1.1). The load switch has 200 mΩ typical, given at
  3.3 V on its input alone, no maximum (nPM1300 PS v1.1, table 23); here its input is 3.0 V.
- **The start:** "The inrush current can go up to 100 mA at startup" (the MIA-M10Q data sheet,
  R08, under table 17) — the load switch's 100 mA at most (table 23). The regulator gives 300 mA,
  limited at 360 mA at the least (SBVS338H).
- **The nPM1300's load switch as an LDO,** set aside: 50 mA at most (table 24).
- **The firmware is unchanged:** it switches load switch 1 as before; the GNSS comes some 1 ms
  later, the regulator's start, 750–1150 µs. Disabled, the regulator draws 0.07 µA.
