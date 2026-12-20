<div align="center">

# The parts

**The parts against the requirements they meet.**

↑ [NIC-Tiros](README.md)

</div>

---

Each part named against the requirement it meets. **Sheet:** where its figures were read (the
maker's documents), or **to read** — nothing is built on a part whose
sheet is not read. The pins are in [`PINS.md`](PINS.md).

## Goddard — Baker and Able

| block | part | package | meets | sheet |
|---|---|---|---|---|
| processor | **Nordic nRF54LM20A** | QFN52, 6 × 6 mm | USB high-speed for the readout; sleep 4.3 µA with all RAM; 7 serial interfaces, 10 clock pins for the buses; −40 to +85 °C | read |
| power | **Nordic nPM1300** | QFN32, 5 × 5 mm | charging from the contact's 5 V (USB or any), 32–800 mA; dynamic power path (a weak source taken as it comes); the cell's gauge, LEDs, two load switches; **its two bucks not used**; IQ 0.8 µA | read |
| the 3.0 V | three **TI TPS7A2030** (TPS7A2030PDQNR), linear regulators | X2SON, 1 × 1 mm | 300 mA each; 3.0 V ±1.5 %; at most 140 mV lost at 300 mA; 6.5 µA with no load, 0.07 µA disabled; input 1.6–6.0 V, so the cable's 5 V taken | read |
| wake | **TI DRV5032ZE**, or the AJ at 9.5 mT for a weaker magnet — a Hall switch, open-drain, fed from the cell, on the nPM1300's SHPHLD through an AO3400A (*The power tree*) | SOT-23 / X2SON | a magnet held to the sealed case wakes the unit from the ship mode (370 nA); 1.6 µA typical at 3 V, 20 Hz; no glass to break — a reed (Coto CT05, 100 G) weighed, `WHY.md` | read (TI SLVSDC7H) |
| contact | **open until the box is designed**: four poles, sealed, Baker and Able alike, one cable; the candidate looked at **M8, D-coded, four poles** (IEC 61076-2-104), a panel socket, **male on the unit** | Ø 8 mm thread; some Ø 10–13 mm over its nut, 15–20 mm deep with its solder cups | USB 2.0 (VBUS, D+, D−, GND) and any 5 V; IP67 mated, capped when not; screwed on; soldered from inside and potted | **all plastic** — body and coupling nut; the pins **brass, gold-plated** or otherwise finished, **no iron or steel** beside the magnetometer (the nickel under the gold a few µm); to be found among the makers' parts |
| the wake's guard | **AOS AO3400A**, an N-channel MOSFET, 30 V, with 10 kΩ | SOT-23 | keeps the cable's 5 V on SHPHLD from the Hall switch's output (*The power tree*) | read (AOS Rev 3.1) |
| the contact's guard | **SMF12A**, a one-way TVS, 12 V (Hongjiacheng, R+O) | SOD-123FL | a surge on the contact's VBUS held under the nPM1300's 22 V (*The contact — M8*) | read (Hongjiacheng SMF Rev2.2) |
| motion | **ST LSM6DSV320X** | LGA-14 | ±16 g and ±320 g at once, gyro ±4000 °/s, to 7.68 kHz, FIFO 4.5 KB; 0.8 mA | read |
| magnetometer | **Memsic MMC5983MA** | MMC: LGA 3 × 3 mm; RM3100: three coils + its chip | both ±800 µT. MMC: 40 nT RMS, to 1000 Hz, SET/RESET, −40 to +105 °C. RM3100: 15–30 nT, three axes ~147–533 Hz, −40 to +85 °C | read both |
| pressure | **Bosch BMP585** | LGA-8, 3.25 × 3.25 mm | the apogee: 0.15–0.78 Pa RMS by OSR, to 622 Hz; gel-filled for the wet port; −40 to +85 °C | read |
| air | **Sensirion SHT45-AD1F** (with its membrane) | DFN 1.5 × 1.5 mm | humidity and temperature on the probe, ±1.0 %RH, ±0.1 °C, −40 to 125 °C; τ63 4 s / 2 s; the heater against dew and creep in cloud (Sensirion's note) | read |
| memory, Baker | **CS CSNP1GCR01-BOW** SD NAND, 1 Gbit | LGA-8, 8 × 6 × 0.75 mm | the whole flight; served as a card | read — operating −30 °C, **accepted**: the parts warm each other in an insulated box (`calc/out/numbers.md`, *heat*: some +4 to +19 K), and asleep the memory is switched off, its storage rated to −40 °C; standby < 200 µA, so switched off with its rail, regulator B (below) |
| memory, Able | **microSD socket** and **ATP's industrial microSDHC** | — | hours to days; **operating −40 to 85 °C**, non-operating −55 to 90 °C, vibration 6 Grms (its spec v1.0, §3.6) | read |
| position | **u-blox MIA-M10Q** | LGA53, 4.5 × 4.5 mm | position for the finding and Able's track; 4 g / 500 m/s limits; ~12 mA tracking; −40 to +85 °C | read |
| position antenna, Baker | **Maxtena M1516HCT-P-UFL** — fallback **Johanson 1575AT43A0040001E** | helix 33 × Ø 13.2 mm on a U.FL coax, the coax sealed where it leaves the box / chip 7 × 2 mm | circular, no ground plane, 3 g | read — whether it can be bought off a shelf, **to find out** |
| position antenna, Able | **Maxtena M1516HCT-P-SMA** on a bulkhead SMA through the box (Kinghelm KHB135-38(11)-28-A/3, its lead to the board's U.FL) | Ø 18.5 mm, IP67 with its O-ring | the same, screwed on outside | read |
| radio | **a SX1262 module with an antenna socket** — proposed **Seeed Wio-SX1262** with IPEX, 11.6 × 11 × 2.95 mm, 862–930 MHz, 22 dBm; else M5Stack's Stamp LoRa-1262 I, 14 × 10 × 2.4 mm, its socket IPEX-4 (MHF4) | LGA/stamp | LoRa 868 MHz; the chip's figures from Semtech's sheet: −124 / −137 dBm, 45 mA sending, 5.3 mA listening, 0.6 µA asleep | read — −40 to +85 °C; VCC 1.8–3.6 V, so straight from the LiFePO4 cell or a rail; 125 mA at 22 dBm; asleep 1.62 µA |
| radio antenna | **chosen** (below): Baker in a 20 mm body ETEILY ET-868HCA-5L10C-U, in 30–40 mm or the nose Linx ANT-868-WRT-UFL; Able Linx ANT-868-WRT-UFL inside its box; all on U.FL, nothing soldered | — | the link's margins in `calc/out/numbers.md` | — |
| cell, Able | **LTOPOW LFP103042, LiFePO4** | pouch 10 × 30 × 42 mm, 14 g | 720 mAh at 3.2 V; LiFePO4 for the shocks and its safety; charge 0–45 °C, **discharge −10 to 80 °C** — the cold limit is the cell's, not the electronics' | read (LTOPOW's product page) |
| cell, Baker | **LiFePO4, a cylindrical 10440** — (Ø 10 × 44 mm, AAA-sized, some 200 mAh as sellers give it), a steel can that bears the shocks better than a pouch; a narrow pouch if one is offered (LTOPOW's list has none under 25 mm wide) | — | Baker's energy (`calc/`); its steel can a soft-iron mass, kept from the magnetometer and calibrated | **to choose**, its sheet to read |
| clocks | a 32 MHz crystal (the nRF54LM20 needs it), a 32.768 kHz one | 2016, 2012 | the radio's clock; the time between GNSS fixes | read — below |

## The power tree — proposed

The nPM1300 charges the cell, puts the cable's 5 V or the cell on its system output VSYS, keeps
the ship mode, the gauge and the light, and switches two rails by its **two load switches of
100 mA** (its PS v1.1, 6.4). **Its two bucks are not used and no coil stands beside it:** the
3.0 V is made from VSYS by **three linear regulators, TI TPS7A2030**. The magnetometer needs
**2.8–3.6 V** (MMC5983MA, its specifications), the GNSS **1.76–3.6 V**, the LoRa module
**1.8–3.6 V**, the SD NAND 2.7–3.6 V — so one voltage, **3.0 V**, on every rail.

| rail | feeds | switched |
|---|---|---|
| regulator A, 3.0 V, from VSYS | the processor, the LoRa module (asleep 1.62 µA, so left on), the nPM1300's VDDIO; the inputs of both load switches | always on — its enable on VSYS |
| regulator B, 3.0 V, from VSYS | **the memory** alone, with its lines' pull-ups — SD NAND or Able's card: a card in SPI mode may draw **up to 100 mA** (ATP's spec, §4.2), more than a load switch should carry | by its enable, on the processor's P2.03 (`PINS.md`); off from a reset, the regulator holding its enable low until the pin is driven; on at a start, from ARM to the landing and while a file is open, off 5 s after |
| regulator C, 3.0 V, from VSYS | **the GNSS** alone (~15 mA acquiring, its Table 16): up to 100 mA as it starts and no more than 0.2 Ω before it, more than a load switch is given for (`WHY.md`) | by its enable, on load switch 1's output: off in on and, landed, between its tries (`GNSS_TRY_S`, `GNSS_EVERY_MIN`) — each try a cold start of 28 s; or the GNSS kept in software standby (120 nA at VCC) for a hot one of 1 s: to be tried |
| load switch 1, from regulator A | regulator C's enable alone, no current | as regulator C |
| load switch 2, from regulator A | the motion, field, pressure and air sensors, with the pull-ups of their two I2C buses | off in on, and landed unless the record goes on (`REC_LANDED`) |
| the cell | on a JST SH, three pins — plus, NTC, minus; made up with its protection board and a 10 kΩ NTC of B 3 380 K | the charge's end set for LiFePO4, the thermistor as the charger is set (`BOARD.md`, *J2*) |

At +22 dBm the LoRa module's 125 mA, the air sensor's heater, 55 mA at most, and the rest stay
within regulator A's 300 mA; the memory's 100 mA is regulator B's alone, the GNSS's regulator C's.

**The regulators** (TI TPS7A20, SBVS338H, its 5.3 to 5.5): input 1.6–6.0 V; 300 mA, limited at
360 mA at the least; the output within ±1.5 %; at most 140 mV lost at 300 mA; 6.5 µA with no
load, 0.07 µA disabled; the enable high above 0.9 V and low under 0.3 V, held low inside by
500 kΩ; a disabled output discharged through 150 Ω; started in 750 µs, 1150 µs at most. Each
has 1 µF at its input, against the sheet's 0.47 µF effective at the least (5.3, note 2);
regulator A 1 µF and 100 nF at its output, regulator C 10 µF and 100 nF at the GNSS; the
memory's rail 1 µF and 100 nF at Able's slot, 2.2 µF and 100 nF at Baker's SD NAND, whose
reference design asks 2.2 µF (CSNP1GCR01-BOW V1.1, 6). **From the cell** the nPM1300 passes to VSYS
through 160 mΩ (PS v1.1, 6.2.12, RONCHARGER): at 3.10 V, where the firmware switches off, and a full
300 mA the rail still stands above 2.9 V, and no part asks more than 2.8 V. **On the cable** the
regulators lose 2 V: the card's 100 mA is 0.2 W in regulator B, some 33 °C over the board
(166.1 °C/W, its 5.4), a +22 dBm frame's 125 mA 0.25 W in regulator A while the frame lasts.

**No part is fed through its lines:** every rail is 3.0 V from the same kind of regulator, so no
line stands above the supply of the part it goes to while both are on. With a rail off, the
processor's lines to its parts are held low or let go, never high, and the pull-ups hang on the
part's own switched rail — the two I2C buses' on load switch 2's output, the memory's on
regulator B's. At the boot too: SPI00, SPI20 and UART24 are set up only once their part's rail is
on (`zephyr,deferred-init`), since their drivers hold a chip select or TX high from their start
and u-blox allows no pin above V_IO + 0.3 V (MIA-M10Q R08, 4.1).

**The memory's regulator off:** the file system and the card are let go first, then the bus's
pins and the chip select, then the regulator; 10 ms are left for its rail to fall, and on again
the card is begun anew, 5 ms after the regulator — its start and a millisecond of steady supply
— and the file system mounted. A card that does not start is asked once at an arming, not again
in the flight.

**A load switch off** pulls its rail down through 2 kΩ; **on**, the rail rises under the
switch's soft start, 1.8 ms into 10 µF (nPM1300 PS v1.1, 6.4.1). The field sensor wants its
supply risen within 5 ms (MMC5983MA Rev A, *Supply Voltage Rise Time*), so the capacitors on the
sensors' rail stay about that size. From the rail on the firmware waits 45 ms before a word to
the sensors: the motion sensor's 40 ms from power to valid data (DS14623 Rev 3, table 4), the
field's 10 ms, the barometer's 2 ms (BMP585 DS003), the air's 1 ms (SHT4x V7.3).

**The nPM1300 with its bucks unused** is wired as its specification's minimal configuration (PS
v1.1, 9.3.3, figure 58): PVDD, VOUT1 and VOUT2 on VSYS, SW1 and SW2 open, PVSS1 and PVSS2 to ground,
VSET1 and VSET2 to ground — under 100 Ω a buck is off from power-on, and the pins are not to float
(6.3). Its capacitors are the specification's (table 42): 1 µF at VBUS, 1 µF at VBUSOUT, 10 µF at
VSYS, 2.2 µF at the cell, 100 nF at VDDIO — and 100 nF more at VBUS and at VSYS. VBUSOUT feeds the
processor's VBUS pin, 10 µF at that pin. Its GPIO0 is the interrupt to the processor (`PINS.md`);
GPIO1 to GPIO4 are left open.

**The magnet's switch and its guard.** The Hall switch has its VCC on the cell, 100 nF at it (TI:
at least 0.1 µF; SLVSDC7H, the pin functions), so that it works in ship mode. Its open drain bears
its own supply and 0.3 V over it, no more (SLVSDC7H, 6.1), while the nPM1300 pulls SHPHLD up
inside through 50 kΩ to the higher of VBAT and VBUS (PS v1.1, 7.5; RSHPHLD, table 33): to the
cable's 5 V while the cable is in. **An AO3400A stands between them** — its gate on the cell, its
source on the switch's output, held up to the cell by 10 kΩ, its drain on SHPHLD (AOS's sheet,
Rev 3.1). **With no magnet** the switch's output is open and the source stands at the cell as the
gate does: the MOSFET is off, its drain bears the cable's 5 V alone, rated for 30 V, and its
leakage, 5 µA at most at 55 °C (IDSS), lifts the source through 10 kΩ by 0.05 V at most. Off and
without the cable the drain stands at the cell too, so nothing flows through it and ship mode's
current stays as `calc/out/numbers.md` has it. **With the magnet there** the switch pulls its
output to 0.3 V at most at 1 mA (SLVSDC7H, 6.5): at the cell's 3.10 V, where the firmware
switches off, the gate stands 2.8 V over the source, past the 2.5 V at which AOS gives under
48 mΩ; at 2.1 V, the lowest the nPM1300 charges from, still 1.8 V, past the threshold of 1.45 V
at most. SHPHLD follows low. The switch then sinks SHPHLD's 0.11 mA (5.5 V through 50 kΩ) and
the resistor's 0.38 mA at the cell's 4.10 V, the highest any `CELL` charges it to, under 0.5 mA
in all and only while the magnet is held.

**The charger never decides alone:** after a reset the nPM1300 does not charge until the firmware
enables it, and its end is 3.60 V until set, the normal one and the warm one alike (nPM1300
PS v1.1, 6.2.1, 6.2.14.12, 6.2.14.13). A cell run flat and put on the cable is charged only once
the firmware has started and set the end by `CELL`: 3.50 V, or 4.10 V for `CELL lipo` alone —
that setting given wrongly to a LiFePO4 cell is the one way to overcharge it.

**A cell run flat:** on the cable the unit runs whatever the cell's state — the cable's 5 V
feeds the system (nPM1300 PS v1.1, 6.1) — so it starts, shows its disk and charges. Between
2.1 and 2.9 V the cell is charged at a tenth of the current, 10 mA here, for 10 min at most; not
above 2.9 V by then, the charger stops with an error, cleared by taking the cable out and putting
it in again (6.2.4, 6.2.7, 6.2.12). Under 2.1 V, its lowest for charging, the charger does not
charge and reports the cell low (6.2.12, VBATLOW; BCHGERRREASON); the SDK's driver can allow it
(`vbatlow-charge-enable`), not set here. The firmware switches the unit off under 3.10 V held 10 s
(`hamilton/`, *The cell empty*), and off it draws some 2 µA (`calc/out/numbers.md`): a unit
left empty for months may still run its cell down past repair — the cell is then changed, on its
connector. **Open:** the nPM1300 has no under-voltage cut-off of its own and counts on the
cell's protection (6.2.2); whether the cells chosen carry one, and the voltage below which each
is harmed, are not read in their sheets yet; with them, whether charging under 2.1 V is allowed.

## Order numbers — for drawing in EasyEDA

The rule: **JLCPCB's basic parts first, then the preferred extended**; a part named by its
maker's number and JLCPCB's (LCSC's) code. Those not found are filled in EasyEDA, which searches
LCSC itself; no stock is given. The ICs below are extended parts at best; the
passives (0402 resistors and capacitors, the ferrites) basic ones, a value missing made of basic
ones in parallel, a capacitor chosen by what it keeps at its working voltage.

| part | maker's number | from | LCSC |
|---|---|---|---|
| processor | **nRF54LM20A-QGAA-R7** (QFN52, reel; -R the smaller reel) | its datasheet v1.0 | **C52078760** — listed at LCSC (C52078754 is the CSP98's PAAA-R); DigiKey NRF54LM20A-QGAA-R7 |
| power | **nPM1300-QEAA-R7** (QFN32) | its PS v1.1 | **C7501206** |
| motion | **LSM6DSV320X** | ST DS14623 | **C26633007** |
| magnetometer | **MMC5983MA** | Memsic rev A | **C404329** (not the MMC5983MA-B, C17241892) |
| pressure | **BMP585**, Bosch sales number 0 273 017 038 | its DS003 | **C18184976** |
| air | **SHT45-AD1F-R2** | Sensirion V7.3 | **C5360602** (JLCPCB's parts list, 18 Nov 2026) |
| position | **MIA-M10Q-00B** (-01 or -02, the ROM's revision; -01B- another) | u-blox R08 | **C6990279** (the 00B) |
| memory, Baker | **CSNP1GCR01-BOW** | CS V1.1 | **C2691593** |
| memory, Able | **Same Sky MSD-4-A**, push-push, −40 to +85 °C, 5 000 cycles — none found among JLCPCB's basic parts | Same Sky MSD-4-A rev. 1.02 | **C22367949** |
| radio | **Seeed Wio-SX1262**, the IPEX version | Seeed V1.0 | Seeed's own; not at LCSC as far as known |
| contact | **open until the box is designed** (*The contact*) | the chosen maker's | panel-mounted and hand-wired, not placed by JLCPCB |
| GNSS socket | a U.FL receptacle (Hirose U.FL-R-SMT-1 or its LCSC equal) | — | in EasyEDA |
| cell | **JST SM03B-SRSS-TB** (SH, 3 pins, side entry) | JST's SR/SZ catalog | in EasyEDA |
| the 3.0 V regulators, three | **TI TPS7A2030PDQNR** (X2SON-4, 1 × 1 mm) | TI SBVS338H | **C5220164** |
| the wake's guard | **AO3400A** (SOT-23) | AOS Rev 3.1 | **C20917**, a basic part; its 10 kΩ 0402 **C25744**, basic |
| the contact's TVS | **SMF12A**, one-way (SOD-123FL) | Hongjiacheng (R+O) SMF Rev2.2 | **C19077506** |
| crystal 32 MHz | **Epson FA-128, Q22FA12800025**: SMD **2016**, **CL 8 pF**, ±10 ppm and ±10 ppm from −20 to +75 °C, ESR 60 Ω | the nRF54LM20 datasheet v1.0, §10.3, the reference BOM (X1); Epson FA-128_E_Ver1.3 | **C187794** |
| crystal 32.768 kHz | **TKD SF20WK32768D91T004**: SMD **2012**, **CL 9 pF**, **±20 ppm**, ESR 80 kΩ | the same (X2); TKD's sheet of the K2012 series | **C2838163** |
| the processor's own DC/DC coil | **Murata LQM21PN4R7MGRD**: **4.7 µH** ±20 % as the reference asks (its L1: 0603, 120 mA, 0.65 Ω) — **in a larger case, lower DC resistance** (the least voltage lost): 0805, 0.23 Ω ±25 %, 0.8 A at 85 °C | the same (L1); Murata JELF243B-0026J-01 | **C86090** |
| the processor's supply parts | as Nordic's reference for the QFN52 (nRF54LM20B-QGAA reference package, rev. 1.0): 10 µF and 100 nF at one VDD, 100 nF at each other; 2.2 µF at DECD; a 120 Ω bead from DECD to DECA; DECRF joined to DECA, 2.2 µF at each; 2.2 µF at DECUSB; 200 Ω 1 % from TXRTUNE to ground | the same | basic parts where they are |

## The 868 MHz antenna — chosen

All on the Wio-SX1262's **U.FL** socket, a bought antenna on its lead, nothing soldered.

| where | the antenna | size, lead | figures | why |
|---|---|---|---|---|
| **Baker in a 20 mm body** (inside some 17–18 mm) | **ETEILY ET-868HCA-5L10C-U**, a coil | 32 mm, Ø ~5; 10 cm of 1.13 mm coax, U.FL | 864–868 MHz; "3 dBi" the seller's — a coil is some −3 to −6 dB in truth | the only one that fits and comes on U.FL |
| **Baker in a 30–40 mm body, or in the nose** | **Linx ANT-868-WRT-UFL**, a dipole puck | Ø 19 × 10 mm; 216 mm, U.FL; its counterpoise in the lead, no ground plane | VSWR ≤ 1.4, peak 3.8 dBi, 48 % (its sheet) | the one professional piece with measured figures |
| **Able, in its sealed box** | **Linx ANT-868-WRT-UFL** under the lid | as above | as above | nothing through the wall; **should the reach not do**, Ebyte TX868-JZ-5 outside on a second SMA bulkhead (2.0 dBi, SWR ≤ 1.5, its sheet), the same Kinghelm lead as the GNSS's (C367438) to the module's socket |
| **Ham** | **Ebyte TX868-JZ-5** on each radio, through the box's wall | SMA; Kinghelm's U.FL–SMA bulkhead lead (C367438) to each module's IPEX | 2.0 dBi, SWR ≤ 1.5 (its sheet) | the two at least 12 dB apart ([`ham/BOARD.md`](ham/BOARD.md)); for finding, a rod in place of one, turned by hand |

The pattern in the rocket is not to be decided on paper: the first flight's log measures it — the
signal at Ham against the unit's attitude from its IMU.

## The 868 MHz antenna — the others weighed, by length

The builder chooses by the room in the rocket or the box; each step shorter costs some dB, and the
link has some 40–50 dB to spare (`calc/out/numbers.md`). Figures from makers' and distributors'
pages, their sheets to read before one is named; efficiencies from different test
boards, compared loosely.

| length | kind | examples | what it costs |
|---|---|---|---|
| 17–18 cm | half-wave rod on an SMA, for Able | Taoglas TI.08.A.0111 (168 mm); Novapart W5017 (179 mm, 0.9 dBi) | as the dipole, outside the box |
| ~17 cm | λ/2 wire dipole, two arms of ~8 cm on the module's IPEX | a wire, or a ready dipole on a U.FL lead | the reference, ~2 dBi, no ground plane |
| 15–16 cm | a ready wire or silicone dipole on IPEX (the drones' receivers') | RadioMaster Y (163 mm, ~1.2 g), RadioMaster and TBS T-dipoles | as the wire dipole |
| ~8 cm | λ/4 wire, the board as its counterweight | a wire | a little less; the small board a poor ground |
| 8 × 1 cm | a flexible printed antenna, stuck inside a non-conducting nose | Molex 211140-0100 (79 × 10 mm, IPEX, 100 mm lead) | — |
| ~5 cm | short rod on an SMA | **Ebyte TX868-JZ-5** (Ø 9 × 50 mm, 6 g, 2.0 dBi, SWR ≤ 1.5, its sheet read); Abracon AEACAC053010-S868 (53 mm, 2 dBi as listed) | — |
| a few cm | a helix (a coiled wire, "spring") | Linx ANT-868-CW-RH-SMA (−1.5 dBi); Linx ANT-868-VHETH (42 %, −3.8 dBi average) | some 3–5 dB |
| ~3 cm | a short rod on its own thin coax and IPEX | Sectron's 868 MHz rod, 30 mm of 1.13 mm coax | — |
| under 2 cm | a stub on an SMA | Linx ANT-868-NUB (average −2.9 dBi) | some 5 dB |
| on the board | SMD chips and loops, with a copper-free end | Pulse ILA.02 loop (10 × 3.2 × 0.5 mm, 60 %); Johanson 0868AT43A0020; Abracon AANI-CH-0211 (12 × 4 × 1.6 mm); Pulse W3016 (keep-out 11.5 × 7 mm); Vishay VJ5301M868 (35 × 5 mm, 1.96 dBi peak); Linx ANT-868-uSP410 (20 %) | some 2–7 dB; tuned on the board by measuring |

A wire need not be straight: it may follow the inside of the body, or be folded or coiled
(meander, helix) where the rocket is short — each fold costs a little and shifts the tuning.

## Ham

**A board of its own** ([`ham/BOARD.md`](ham/BOARD.md)): Fanstel's **WM02C20C** module — the
nRF54LM20A with the nRF7002, Wi-Fi at 2.4 and 5 GHz, Bluetooth LE, USB — two of Seeed's
**Wio-SX1262** modules (11.6 × 11 mm, 12 pads, IPEX), each on its own SPI, one for each channel
(`RADIO.md`, *The two channels*); **Nordic's nPM1300** charging a LiFePO4 cell, LTOPOW's
LFP103042, from a USB-C socket; one buck-boost, **TI's TPS63020** at 3.3 V, for the module and both
radios. Ham's worst draw 533 mA at 3.3 V — the module's Wi-Fi sending and both radios at +22 dBm.
The rest is software ([`ham/`](ham/README.md)), a box and two antennas.

## Open

1. **Baker's 10440:** sellers give some 200 mAh (Keeppower, Orange; a Russian spec 280 mAh at 0.2 C
   — promelec.ru), none a temperature range; a maker's own sheet to be had, and the cell made up
   with its protection, its NTC and its lead, as Able's LFP103042 is to be ordered too.
2. The 868 MHz antennas: chosen (above); ETEILY's own sheet still to be had — its figures are the
   seller's.
3. J1's maker: no all-plastic D-coded socket found yet; Binder's 86 6321 1120 00404 (D-coded, four
   contacts, soldered, IP67, −40 °C) has a housing of nickel-plated zinc.
4. The sheets marked "to read".

## The contact

**Open until the box is designed.** Whatever it is, it carries USB 2.0 on four poles — the data
on one pair, the supply on the other — and bears what follows. **The candidate looked at: an M8
D-coded four-pole socket**, the industry's small round connector:
cheap, made by many, an O-ring in its face, **soldered from inside and potted**, so
water past the seal stops at the potting. **Four poles are USB 2.0 exactly** — the data on one of
the D-coding's two pairs, **1 D+, 3 D−**, the supply on the other, **2 VBUS, 4 GND** — the record
out, the setting up, the charge and any 5 V (a power bank, the plane's supply). **Screwed on**, it
does not shake loose when a plane feeds Able in flight.

- **D-coded, not A-coded:** the coding keys a connector, not its pin count — a three-pole plug
  enters a four-pole socket of the same coding. Sensors and probes on M8 are mostly A-coded;
  Tiros's USB on D-coded never mates them, so a laptop's 5 V never reaches a sensor's rail.
- **A one-way TVS on VBUS**, the SMF12A, where the contact's wires land on the board: its cathode
  on VBUS, its anode on GND, the cathode at its band. It stands off 12 V, breaks down at
  13.3–14.7 V and holds 19.9 V at 10.1 A (10/1000 µs), under the nPM1300's 22 V at VBUS, its
  absolute maximum (PS v1.1, table 5); a negative pulse it holds at its forward drop, 3.5 V at
  25 A at the most (Hongjiacheng's SMF sheet, Rev2.2), where a two-way part would let it reach
  −13.3 V and more.
- **Male on the unit**, the fed side; the cable female; a cap on the unit
  when nothing is plugged.
- **All plastic, nothing magnetic:** the body and the coupling nut plastic, the pins **brass and
  gold-plated** (or otherwise finished) — **no iron, no steel**, the magnetometer being on the same
  board. The part is to be found against that; a stainless body is refused.
- **The speed:** the 480 Mbit/s of USB high speed is not what limits it — **the card is**, read in
  SPI mode at 32 MHz (`PINS.md`), some 3 MB/s at best: Able's 8 GB in some 45 min, Baker's 128 MB in
  under a minute. USB 2.0 bears a good deal; through the M8 it is to be tried. On full speed
  alone, if high speed should fail, some 1 MB/s — the 8 GB in some 2¼ hours.
- **The cable: half a metre at most**, the pairs kept twisted to the contact.
- **The room:** Baker's 20 mm body (17–18 mm inside) takes the socket **through an end**, not the
  side; Able's box anywhere.
- **The cable's ends:** M8 D-coded female to USB-C, the project's own — bought as an M8 cordset
  with open ends and a USB-C plug soldered on, or bought whole where offered.
