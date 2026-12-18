<div align="center">

# The board

**Goddard, the board of Baker and Able: the schematic as nets, the values and the parts.**

↑ [NIC-Tiros](README.md)

</div>

---

**Goddard** is one schematic for both units: **Baker** with the SD NAND, U3, soldered in, **Able**
with a microSD card in J3; the rest is the same, part for part. The board's outline is drawn with
the box; the schematic is written here as nets, part by part, with its values and its bill of
materials, for drawing in EasyEDA for JLCPCB's assembly, the parts by their LCSC codes. The
processor's pins are [`PINS.md`](PINS.md)'s; the parts and the supply's reasons
[`PARTS.md`](PARTS.md)'s, *The power tree*. Every pin of every part below is from its maker's sheet,
named where it is used.

## The inlet

**J1, the contact**, the M8 D-coded four-pole socket in the box's wall, soldered from inside and
potted, its four wires to four pads on the board ([`PARTS.md`](PARTS.md), *The contact — M8*):
pole 1 D+, 2 VBUS, 3 D−, 4 GND, the data on one pair, the supply on the other.

**D1, the TVS**, from VBUS to GND: SMF12A, one-way, its cathode on VBUS, at its band, its anode on
GND, at the pads where J1's wires land ([`PARTS.md`](PARTS.md), *The contact — M8*): standing off
12 V, breaking down at 13.3–14.7 V, clamping 19.9 V at 10.1 A, its forward drop 3.5 V at most at
25 A (Hongjiacheng's SMF sheet, Rev 2.2), under the 22 V U2's VBUS bears (nPM1300 PS v1.1,
table 5).

**D2, the ESD guard on the USB pair**, at J1's pads: Hongjiacheng's H5VUT2U in SOT-23, pins 1 and
2 to D+ and D−, 3 to GND, standing off 5.0 V, 0.6 pF from a line to GND, ±20 kV by contact (its
sheet, ESD-NOV.2023-A1). Nordic's reference leaves the USB's guards out and asks for them where the
connector meets ESD or overvoltage (the nRF54LM20A datasheet v1.0, under figure 189).

## U2 — the PMIC

**Nordic's nPM1300-QEAA**, QFN32 of 5 × 5 mm, the pad AVSS; the pins by its product specification
v1.1 (4490_483), table 35, its bucks unused and wired as its minimal configuration (9.3.3,
figure 58), both load switches in use.

| pin | name | net |
|---|---|---|
| 21 | VBUS | VBUS: C1 1 µF and C2 100 nF |
| 22 | VBUSOUT | VBUS_MOD, to U1's VBUS: C3 1 µF |
| 20 | VSYS | VSYS: C5 10 µF and C6 100 nF |
| 4 | PVDD | VSYS |
| 1, 32 | VOUT1, VOUT2 | VSYS |
| 3, 5 | SW1, SW2 | open |
| 2, 6 | PVSS1, PVSS2 | GND |
| 17, 16 | VSET1, VSET2 | GND |
| 19 | VBAT | BAT, the cell's plus: C7 2.2 µF |
| 18 | NTC | NTC, the cell's thermistor |
| 15 | SHPHLD | SHPHLD, Q1's drain |
| 7 | GPIO0 | PMIC_INT, to U1 P0.08 (29) |
| 8–11 | GPIO1–GPIO4 | open |
| 12 | VDDIO | +3V0: C8 100 nF |
| 13, 14 | SDA, SCL | PMIC_SDA, PMIC_SCL: U1 P0.07 (28) and P0.06 (27), R9 and R8 10 kΩ to +3V0 |
| 25 | LED0 | LED_R, through R17 1.5 kΩ to D3's red cathode |
| 26 | LED1 | LED_G, through R18 1.5 kΩ to D3's green cathode |
| 27 | LED2 | open |
| 23, 24 | CC1, CC2 | open: "If USB Type-C configuration is not used, CC1 and CC2 can be left floating" |
| 28 | LSIN1 | +3V0 |
| 29 | LSOUT1 | GNSS_EN, U13's enable alone |
| 30 | LSIN2 | +3V0 |
| 31 | LSOUT2 | +3V0_SEN, the sensors' supply |
| pad | AVSS | GND |

Its capacitors are the specification's (table 42), with 100 nF more at VBUS and at VSYS; what it
does with the cable, the cell, the off and the light is [`PARTS.md`](PARTS.md)'s, *The power
tree*. **Each load switch**: 200 mΩ typical, no maximum given, 100 mA, a soft start of 1.8 ms into
10 µF, off from a reset and switched over the TWI, its output pulled down through 2 kΩ once set so
(6.4.1, table 23).

**U8, the magnet's switch**, TI DRV5032ZE, SOT-23: pin 1 VCC on BAT with C9 100 nF, 2 OUT on
HALL_A, 3 GND (SLVSDC7H, table 5-1). **Q1, its guard**, AOS's AO3400A, SOT-23: pin 1 the gate on
BAT, 2 the source on HALL_A, 3 the drain on SHPHLD (AOS's sheet, Rev 3.1); **R25, 10 kΩ**, from
HALL_A to BAT. How they work is [`PARTS.md`](PARTS.md)'s, *The magnet's switch and its guard*.

**D3, the light**, Lite-On's LTST-C195KGJRKT, red and green in 1.6 × 1.5 mm: pads 1 and 2, the
anodes, on VSYS; pad 3, the green cathode, through R18 to U2's LED1; pad 4, the red cathode,
through R17 to U2's LED0 (Lite-On's sheet, the polarity drawing). U2's drivers sink 5 mA at most
(table 25), the anodes on VSYS as Nordic asks (6.5); 1.5 kΩ keeps the light near 1 mA from the
cell, its forward voltage taken as some 1.8 V, its brightness settled by eye on the kit.

**J2, the cell**, a JST SH of 1.0 mm, three pins, SM03B-SRSS-TB: BAT, NTC and GND, in the order of
the cell's lead ([`PARTS.md`](PARTS.md), *The power tree*). The cell comes made up with its
protection board, its lead and **a 10 kΩ NTC of B 3 380 K**, the one the charger is set for (nPM1300
PS v1.1, table 12): with no thermistor the NTC pin would have to be tied to GND and the function
disabled (6.2.5); left open it reads as a cell colder than TCOLD, under which nothing is charged.

**TC1, the SWD pads**, Tag-Connect's TC2030-NL footprint for its TC2030-CTX-NL cable, no part: 1
+3V0, 2 SWDIO (U1 32), 3 nRESET (U1 33), 4 SWDCLK (U1 31), 5 GND, 6 unconnected (Tag-Connect's
TC2030-CTX sheet); no paste on its pads, no track or via in its keep-out.

**TP1–TP3, the test pads**, bare copper: TP1 VSYS, TP2 +3V0_SD, TP3 VBUS.

### U5, U6 and U13 — the regulators

**TI TPS7A2030PDQNR**, 3.0 V, X2SON of 1 × 1 mm: 1 OUT, 2 GND, 3 EN, 4 IN, 5 the thermal pad,
joined to GND (SBVS338H, the pin functions). **U5, regulator A**, IN and EN on VSYS, always on:
+3V0. **U6, regulator B**, IN on VSYS, EN from U1 P2.03 (3), held low inside by 500 kΩ until the
processor drives it: +3V0_SD, the memory alone. **U13, regulator C**, IN on VSYS, EN on GNSS_EN,
load switch 1's output, which carries no current: +3V0_GNSS, the position alone
([`WHY.md`](WHY.md)). C13, C16 and C46, 1 µF, at their inputs; C14 1 µF and C15 100 nF at U5's
output; the memory's capacitors at U6's output (*The memory*), the position's at U13's (*U11*).

## U1 — the processor

**Nordic's nRF54LM20A-QGAA**, QFN52 of 6 × 6 mm; the pins by its datasheet v1.0 (4539_001),
table 82, the GPIO's use [`PINS.md`](PINS.md)'s.

| pin | name | net |
|---|---|---|
| 1 | P2.01 | MEM_SCK: U3 3 or J3 5 |
| 2 | P2.02 | MEM_DI: U3 5 or J3 3 |
| 3 | P2.03 | MEM_EN: U6 EN (3) |
| 4 | P2.04 | MEM_DO: U3 6 or J3 7 |
| 5 | P2.05 | MEM_CS: U3 2 or J3 2 |
| 6 | VDD | +3V0: C32 100 nF |
| 7 | P1.29 | LORA_DIO1: U4 12 |
| 8 | P1.30 | LORA_BUSY: U4 11 |
| 9 | P1.31 | LORA_NSS: U4 6 |
| 10 | P1.00 | IMU_CS: U7 12; R11 100 kΩ to +3V0_SEN |
| 11 | P1.01 | IMU_SDO: U7 1 |
| 12 | P1.02 | IMU_SDI: U7 14 |
| 13 | P1.03 | IMU_SCK: U7 13 |
| 14 | P1.04 | LORA_SCK: U4 4 |
| 15 | P1.05 | LORA_MOSI: U4 3 |
| 16 | P1.06 | LORA_MISO: U4 2 |
| 17 | VBUS | VBUS_MOD: C4 10 µF |
| 18 | DECUSB | C37 2.2 µF to GND |
| 19 | D+ | USB_DP: J1 pole 1; D2 pin 1 |
| 20 | D− | USB_DM: J1 pole 3; D2 pin 2 |
| 21 | TXRTUNE | R30 200 Ω 1 % to GND |
| 22 | P1.07 | BARO_SCL: U10 1; R26 2.2 kΩ to +3V0_SEN |
| 23 | P1.08 | BARO_SDA: U10 2; R27 2.2 kΩ to +3V0_SEN |
| 24 | P1.09 | IMU_INT1: U7 4 |
| 25 | P0.03 | MAG_INT: U9 15 |
| 26 | P0.04 | LORA_RFSW: U4 1 |
| 27 | P0.06 | PMIC_SCL: U2 14 |
| 28 | P0.07 | PMIC_SDA: U2 13 |
| 29 | P0.08 | PMIC_INT: U2 7 |
| 30 | P0.09 | BARO_INT: U10 5 |
| 31 | SWDCLK | TC1 4 |
| 32 | SWDIO | TC1 2 |
| 33 | nRESET | TC1 3; its pull-up inside the chip |
| 34 | ANT | the radio, unused and never started: left open, R33's pad to GND kept empty |
| 35 | VSS | GND |
| 36 | DECRF | DECA; C36 2.2 µF |
| 37, 38 | XC1, XC2 | X1, 32 MHz |
| 39 | P1.15 | GNSS_RXD: U11 H1 |
| 40 | P1.16 | AUX_SDA: U9 16, U12 1; R29 2.2 kΩ to +3V0_SEN |
| 41 | P1.18 | AUX_SCL: U9 1, U12 2; R28 2.2 kΩ to +3V0_SEN |
| 42 | VDD | +3V0: C30 10 µF and C31 100 nF |
| 43 | DCC | L1 4.7 µH to DECD |
| 44 | DECD | C34 2.2 µF; FB2 to DECA |
| 45 | VSS | GND |
| 46 | DECA | C35 2.2 µF; FB2 from DECD; DECRF |
| 47 | P1.19 | GNSS_TXD: U11 G1 |
| 48, 49 | P1.20, P1.21 | XL1, XL2: X2, 32.768 kHz |
| 50 | P1.24 | GNSS_PPS: U11 A7 |
| 51 | VDD | +3V0: C33 100 nF |
| 52 | P2.00 | LORA_NRST: U4 5 |
| 53, the pad | VSS | GND |

**Its supply parts** are those of Nordic's reference for this package, the nRF54LM20B-QGAA reference
package (4 layers, configuration 1, rev. 1.0: its bill and its netlist; the A's pins the same,
table 82): 10 µF and 100 nF at VDD's pin 42, 100 nF at pins 6 and 51; **L1, 4.7 µH**, from DCC to
DECD, in a larger case than the reference's 0603 for a lower resistance, 0.29 Ω at most against the
reference's 0.65 Ω ([`PARTS.md`](PARTS.md)); **C34 2.2 µF** at DECD; **FB2**, a 120 Ω bead at
100 MHz, from DECD to DECA; DECRF joined to DECA — "Must be connected to DECA" (table 82) — with
**C35 2.2 µF** at DECA's pin 46 and **C36 2.2 µF** at DECRF's pin 36. The datasheet's own reference
(figure 189, table 88) is drawn for the CSP98: 4.7 µF at DECD, and DECRF through 1.0 nH with 1.0 pF
beside it. **C37 2.2 µF** at DECUSB; **R30 200 Ω 1 %** at TXRTUNE, the chip setting its own 45 Ω on
the lines by it, "The data line does not need serial resistors" (8.27.1). VBUS: the reference's
2.2 Ω and 4.7 µF, here U2's VBUSOUT of 7.5 Ω and **C4 10 µF** (nPM1300 PS v1.1, 6.1.5).

**The crystals**, as the reference's, no load capacitors beside them, the chip's own used: **X1**,
32 MHz, SMD 2016, CL 8 pF, ±40 ppm in all; **X2**, 32.768 kHz, SMD 2012, CL 9 pF, ±20 ppm in all
(table 88).

**X1 is Epson's FA-128**, Q22FA12800025 (Epson's sheet FA-128_E_Ver1.3, *Specifications*): ESR
60 Ω at most, drive 100 µW at most — the most the chip gives (11.10.1). The datasheet's figure 17
allows 60 Ω at CL 8 pF up to a C0 of some 2.6 pF, read off its graph; Epson gives C0 as 0.70 pF
typical, with no maximum, where the graph allows some 100 Ω. Its ±10 ppm, ±10 ppm over
temperature and ±1 ppm a year hold from −20 to +75 °C; below, it runs (−40 to +105 °C) with no
tolerance given, and the ±40 ppm is Nordic's for Bluetooth LE, a radio not used here. **X2 is
TKD's K2012**, SF20WK32768D91T004 (TKD's sheet of the series, *K2012*): ESR 80 kΩ, C0 1.5 pF and
drive 0.5 µW at most, all within 11.10.2; ±20 ppm at 25 °C, ±3 ppm the first year, its turnover at
25 ± 5 °C and −0.035 ± 0.005 ppm/°C² — at −40 °C some 220 ppm slow at the worst, inside the
500 ppm beyond which the time line refuses a pulse ([`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md)).
The series sheet does not spell out the part number: its CL of 9 pF and its ±20 ppm are JLCPCB's
listing.

The 2.4 GHz radio is not used, so its matching network at ANT is not fitted — in Nordic's reference
L1, L2, L3, C8, C9 and C10, names of Nordic's, not this board's.

**The USB pair**, from J1's poles 1 and 3 to pins 19 and 20, D2 at the pads: a 90 Ω pair, short
and straight, kept twisted to the contact ([`PARTS.md`](PARTS.md), *The contact — M8*).

## U4 — the radio

**Seeed's Wio-SX1262**, the IPEX version, 11.6 × 11 mm, twelve pads (its datasheet V1.0): 1 RF_SW,
LORA_RFSW, high to receive; 2 MISO, LORA_MISO; 3 MOSI, LORA_MOSI; 4 SCK, LORA_SCK; 5 NRST,
LORA_NRST; 6 NSS, LORA_NSS; 7 GND; 8 VCC, +3V0, 1.8–3.6 V; 9 ANT, open, the IPEX socket used; 10
GND; 11 BUSY, LORA_BUSY; 12 DIO1, LORA_DIO1. **C11 10 µF and C12 100 nF** at VCC, the pair the
position has at its module (*U11*); Seeed's reference design shows none. A frame's 125 mA at +22 dBm
(Seeed's datasheet V1.0) comes from U5, its rise ramped over 200 µs by the firmware (SetTxParams,
SET_RAMP_200U: Semtech's SX1261/2 datasheet rev. 1.2, table 13-41), where U5 holds a step of 1 to
300 mA in 1 µs on 1 µF within some 60 mV (SBVS338H, figure 5-51); C11 is a reservoir at the module's
pads. No more than that on +3V0: with its input fallen, U5's output capacitors drive current back
through it, which TI allows at 5 % of its rated current, 15 mA, for a short time (SBVS338H, 6.3.7).
The 868 MHz antenna on the module's own socket ([`PARTS.md`](PARTS.md), *The 868 MHz antenna —
chosen*).

## U11 — the position

**u-blox's MIA-M10Q**, an LGA; the pins by its data sheet R08, table 10, and its
integration manual UBX-21028173 R05, 4 and the pin table:

| pin | name | net |
|---|---|---|
| B1 | VCC | +3V0_GNSS: C38 10 µF and C39 100 nF |
| J4 | V_IO | +3V0_GNSS |
| J6 | VIO_SEL | open: V_IO at 3.0 V, its 3.3 V range |
| J5 | V_BCKP | open: no backup supply |
| B9 | RF_IN | J4, the U.FL socket, a 50 Ω line: a passive antenna straight on (the manual, figure 37) |
| G1 | TXD | GNSS_TXD, U1 P1.19 (47) |
| H1 | RXD | GNSS_RXD, U1 P1.15 (39) |
| A7 | TIMEPULSE | GNSS_PPS, U1 P1.24 (50) — shared with SAFEBOOT_N inside through 1 kΩ: not to be held low at a start |
| C7 | SAFEBOOT_N | open |
| C4 | RESET_N | open, its pull-up inside; no capacitor on it (3.2.3.1) |
| A6 | EXTINT | open |
| A4 | RTC_I | open, the RTC not used |
| A5 | RTC_O | GND, the RTC not used |
| D1, E1 | SDA, SCL | open, the UART used |
| F7 | PIO6 | open |
| H9 | LNA_EN | open |
| C6 | VCC_RF | open, no active antenna |
| D2, E2 | reserved | joined to each other |
| F9, G7 | reserved | each to GND through 0 Ω, R31 and R32, for the dual-band version (the manual's R14, R15) |
| C1, C5, D9, E7, G9, J1–J3, J7 | reserved | open |
| the others | GND | GND |

**VCC and V_IO tied** on U13's output: V_IO no higher than VCC + 0.3 V (4.1.2), and its rise
within 25–35 000 µs/V (R08, table 12) — U13 starting in 750–1150 µs (SBVS338H), some 250–380 µs/V.
No more than 0.2 Ω in series with the supply (4.1.1), and up to 100 mA at the start (R08, under
table 17): U13 gives 300 mA. u-blox names no capacitor at either pin; C38 10 µF and C39 100 nF at
VCC. **J4, Hirose's U.FL-R-SMT-1(80)**, for the helix's coax; on Able for **W1**, the lead of
the SMA bulkhead in the box's wall, onto which the Maxtena M1516HCT-P-SMA screws from outside:
Kinghelm's KHB135-38(11)-28-A/3, an SMA socket (outer thread), as both antennas have the plug —
Ebyte's sheet "SMA-J", Maxtena's an inner thread in its picture. Kinghelm's drawing (rev. A)
gives no loss and no VSWR, nor that its I-PEX copy mates with Hirose's U.FL; its 12 mm of thread
is held against the box's wall when the box is chosen.

## The sensors

On +3V0_SEN, load switch 2's output, with the pull-ups of their two I2C buses
([`PARTS.md`](PARTS.md), *The power tree*); **R26–R29, 2.2 kΩ**: 1.36 mA at 3.0 V, under the 3 mA
of a fast-mode bus, and 400 kHz up to some 160 pF on a bus (NXP's UM10204), a bus of
centimetres; Memsic gives 2.7 kΩ for a bus under 10 cm (MMC5983MA Rev A).

**U7, the motion**, ST's LSM6DSV320X, LGA-14 of 2.5 × 3 mm (DS14623 Rev 3, table 2): 1 SDO,
IMU_SDO; 2, 3 GND; 4 INT1, IMU_INT1; 5 VDDIO, +3V0_SEN with C25 100 nF; 6, 7 GND; 8 VDD,
+3V0_IMU, through **FB1**, a 120 Ω bead, with C20 1 µF and C22 100 nF; 9 INT2, open, no free pin
for it; 10, 11 open; 12 CS, IMU_CS, R11 100 kΩ to +3V0_SEN, so that it stays in SPI while the
processor lets go; 13 SCK, IMU_SCK; 14 SDI, IMU_SDI. ST asks 100 nF at each supply pin (table 2);
the 1 µF besides.

**U9, the field**, Memsic's MMC5983MA, LGA-16, on AUX at 0x30 (Rev A, the pin
table): 1 SCL, AUX_SCL; 2 VDD, +3V0_SEN, with C40 1 µF and C41 100 nF; 4 SPI_CS to VDDIO, for
I2C; 5 SPI_SDO, an output, open; 9, 11 GND; 10 CAP, **C42 10 µF** to GND, for its
SET and RESET; 13 VDDIO, +3V0_SEN; 15 INT, MAG_INT; 16 SDA, AUX_SDA; 3, 6–8, 12, 14 NC.

**U10, the pressure**, Bosch's BMP585, LGA-8 of 3.25 × 3.25 mm, on BARO alone (DS003, table 26):
1 SCX, BARO_SCL; 2 SDX, BARO_SDA; 3 SDO to VDDIO, the address 0x47; 4 VDDIO, +3V0_SEN, C44
100 nF; 5 INT, BARO_INT; 6 VSS; 7 CSB to VDDIO, for I2C; 8 VDD, +3V0_SEN, C43 100 nF. Its port to
the outside as [`OPTIONS.md`](OPTIONS.md) has it.

**U12, the air**, Sensirion's SHT45-AD1F, DFN-4, on AUX at 0x44 (V7.3, 5.4): 1 SDA, AUX_SDA; 2
SCL, AUX_SCL; 3 VDD, +3V0_SEN, C45 100 nF (figure 1); 4 VSS. **On a thin tongue at a hole**
([`OPTIONS.md`](OPTIONS.md)), its die pad not soldered and no copper under it but its pads, the
copper keeping the heat from its heater (5.3). The heater at 110 mW, 55 mA at most, within load
switch 2's 100 mA ([`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md)).

## The memory

**U3, Baker's SD NAND**, CS's CSNP1GCR01-BOW, LGA-8 of 8 × 6 mm (its sheet V1.1, 2.1, in SPI
mode): 1 SDD2, R12 100 kΩ to +3V0_SD; 2 CD/SDD3, MEM_CS, R13; 3 SCLK, MEM_SCK; 4 VSS; 5 CMD,
MEM_DI, R14; 6 SDD0, MEM_DO, R15; 7 SDD1, R16; 8 VCC, +3V0_SD, **C29 2.2 µF** and C18 100 nF, as its
reference design asks 2.2 µF and pull-ups of 10–100 kΩ (6), nothing in the clock.

**J3, Able's microSD socket**, Same Sky's MSD-4-A, push-push, −40 to +85 °C (its sheet rev. 1.02;
[`PARTS.md`](PARTS.md)), its card-detect switch not
wired; the card's contacts in SPI mode (ATP's microSD sheet, table 2-0): 1 DAT2, R12 100 kΩ to
+3V0_SD; 2 CD/DAT3, MEM_CS, R13; 3 CMD, MEM_DI, R14; 4 VDD, +3V0_SD, **C17 1 µF** and C18 100 nF;
5 CLK, MEM_SCK; 6 VSS; 7 DAT0, MEM_DO, R15; 8 DAT1, R16; the shell to GND.

The pull-ups on +3V0_SD, not +3V0, so that a memory switched off is not fed through its lines
([`PARTS.md`](PARTS.md), *The power tree*); U6 beside the memory.

## The nets

| net | from | to | capacitors |
|---|---|---|---|
| VBUS | J1 pole 2 | D1; U2 VBUS (21); TP3 | C1 1 µF and C2 100 nF at U2 |
| USB_DP, USB_DM | J1 poles 1 and 3 | D2 pins 1 and 2; U1 D+ (19) and D− (20) | — |
| VBUS_MOD | U2 VBUSOUT (22) | U1 VBUS (17) | C3 1 µF at U2; C4 10 µF at U1 |
| VSYS | U2 VSYS (20), with PVDD (4), VOUT1 (1) and VOUT2 (32) | U5 IN (4) and EN (3); U6 IN (4); U13 IN (4); D3's anodes; TP1 | C5 10 µF and C6 100 nF at U2; C13 1 µF at U5; C16 1 µF at U6; C46 1 µF at U13 |
| BAT | the cell's plus through J2 | U2 VBAT (19); U8 VCC (1); Q1's gate (1); R25 | C7 2.2 µF at U2; C9 100 nF at U8 |
| NTC | the cell's thermistor through J2 | U2 NTC (18) | — |
| HALL_A | U8 OUT (2) | Q1's source (2); R25 | — |
| SHPHLD | Q1's drain (3) | U2 SHPHLD (15) | — |
| +3V0 | U5 OUT (1) | U1 VDD (6, 42, 51); U4 VCC (8); U2 VDDIO (12), LSIN1 (28) and LSIN2 (30); R8, R9; TC1 1 | C14 1 µF and C15 100 nF at U5; C30 10 µF and C31 100 nF at U1 42; C32 and C33 100 nF at U1 6 and 51; C11 10 µF and C12 100 nF at U4; C8 100 nF at U2 |
| +3V0_SD | U6 OUT (1), its EN (3) from U1 P2.03 | U3 VCC (8) or J3 VDD (4); R12–R16; TP2 | C18 100 nF, with C29 2.2 µF at U3 or C17 1 µF at J3 |
| GNSS_EN | U2 LSOUT1 (29), load switch 1 | U13 EN (3) | — |
| +3V0_GNSS | U13 OUT (1), regulator C | U11 VCC (B1) and V_IO (J4) | C38 10 µF and C39 100 nF at U11 |
| +3V0_SEN | U2 LSOUT2 (31), load switch 2 | FB1; U7 VDDIO (5); U9 VDD (2), VDDIO (13) and SPI_CS (4); U10 VDD (8), VDDIO (4), SDO (3) and CSB (7); U12 VDD (3); R11, R26–R29 | C25 100 nF at U7; C40 1 µF and C41 100 nF at U9; C43 and C44 100 nF at U10; C45 100 nF at U12 |
| +3V0_IMU | FB1 from +3V0_SEN | U7 VDD (8) | C20 1 µF and C22 100 nF at U7 |
| DCC, DECD, DECA, DECRF | U1 43, 44, 46, 36 | L1, FB2; DECRF joined to DECA | C34 2.2 µF at DECD; C35 2.2 µF at DECA; C36 2.2 µF at DECRF |
| GND | one plane | every ground above; the cell's minus through J2 | — |

The signals' nets are in U1's table.

## The load

**Regulator A, U5, 300 mA**, every part at its most at once: a LoRa frame at +22 dBm, 125 mA
(Seeed's sheet V1.0, typical, no maximum given; the SX1262 itself 118 mA, Semtech's rev. 1.2,
table 3-6); the air sensor's heater at "110 mW", 55 mA at most, and its measurement, 0.5 mA at most
(SHT4x V7.3, table 4); the processor some 15 mA, its datasheet giving typical figures alone: the CPU
at 128 MHz writing its RRAM 3.5 mA, the RNG 1.9 mA, the SAADC 1.3 mA and TEMP 0.31 mA (nRF54LM20
v1.0, 11.2.1), some 7 mA, the serial buses and the pins' switching in the rest; the IMU 0.9 mA, its
gyroscope with the low-g accelerometer 0.67 mA and its high-g one 0.225 mA, typical (DS14623 rev 3,
table 4); the magnetometer 0.45 mA at BW=00, typical (rev A); the barometer 0.26 mA at its peak, at
most (DS003, table 4); the pull-ups with every line low, 6.0 mA: R26–R29 1.36 mA each, R8 and R9
0.3 mA each. **Some 205 mA**, under U5's 300 mA and its limit of 360 mA at the least (SBVS338H,
5.5). The USB's own supply comes from VBUS through the chip's USB regulator (DECUSB), not from +3V0.
At 205 mA U5 drops some 95 mV, 140 mV at most at 300 mA (5.5): with the PMIC's 160 mΩ from the cell,
+3V0 holds 3.0 V at the full load, the memory and the position starting at once, from a cell of some
3.16 V and up; below that, to the firmware's 3.10 V, it sags by some 60 mV during a frame, within
every part's range. **Load switch 2, 100 mA**: the heater's 55 mA, the sensors' some 2 mA and the
AUX and BARO pull-ups' 5.5 mA, some 63 mA. **Regulator B, U6, 300 mA**: the memory's 100 mA at the
most (ATP's sheet, 4.2). **Regulator C, U13, 300 mA**: the position, up to 100 mA at its start (R08,
under table 17), acquiring 8.5–14.5 mA at VCC and some 2.4 mA at V_IO, typical (table 16).

## The bill of materials

| ref | part | case | LCSC | Baker | Able |
|---|---|---|---|---|---|
| U1 | Nordic nRF54LM20A-QGAA-R7 | QFN52 | C52078760 | ✔ | ✔ |
| U2 | Nordic nPM1300-QEAA-R7 | QFN32 | C7501206 | ✔ | ✔ |
| U3 | CS CSNP1GCR01-BOW | LGA-8 | C2691593 | ✔ | — |
| U4 | Seeed Wio-SX1262, IPEX | stamp | Seeed's own | ✔ | ✔ |
| U5, U6, U13 | TI TPS7A2030PDQNR | X2SON-4 | C5220164 | ✔ | ✔ |
| U7 | ST LSM6DSV320X | LGA-14 | C26633007 | ✔ | ✔ |
| U8 | TI DRV5032ZEDBZR | SOT-23 | C266118 | ✔ | ✔ |
| U9 | Memsic MMC5983MA | LGA-16 | C404329 | ✔ | ✔ |
| U10 | Bosch BMP585 | LGA-8 | C18184976 | ✔ | ✔ |
| U11 | u-blox MIA-M10Q-00B | LGA | C6990279 | ✔ | ✔ |
| U12 | Sensirion SHT45-AD1F-R2 | DFN-4 | C5360602 | ✔ | ✔ |
| Q1 | AOS AO3400A | SOT-23 | C20917 | ✔ | ✔ |
| D1 | SMF12A, one-way | SOD-123FL | C19077506 | ✔ | ✔ |
| D2 | Hongjiacheng H5VUT2U | SOT-23 | C20615824 | ✔ | ✔ |
| D3 | Lite-On LTST-C195KGJRKT | 1.6 × 1.5 mm | C125104 | ✔ | ✔ |
| X1 | Epson FA-128, Q22FA12800025: 32 MHz, CL 8 pF, ±10 ppm at 25 °C, ±10 ppm from −20 to +75 °C; ESR 60 Ω at most, C0 0.70 pF typical, drive 100 µW at most | 2016 | C187794 | ✔ | ✔ |
| X2 | TKD SF20WK32768D91T004: 32.768 kHz, CL 9 pF, ±20 ppm at 25 °C; ESR 80 kΩ, C0 1.5 pF and drive 0.5 µW at most | 2012 | C2838163 | ✔ | ✔ |
| L1 | Murata LQM21PN4R7MGRD: 4.7 µH ±20 %, 0.23 Ω ±25 %, 0.8 A at 85 °C and 0.6 A at 125 °C (Murata JELF243B-0026J-01, 3); the reference's L1 asks 120 mA and 0.65 Ω at most (table 88) | 0805 | C86090 | ✔ | ✔ |
| FB1, FB2 | Murata BLM18PG121SN1D, 120 Ω | 0603 | C14709 | ✔ | ✔ |
| J1 | M8 D-coded four-pole socket, wired to four pads | — | by hand | ✔ | ✔ |
| J2 | JST SM03B-SRSS-TB | SH 3 | C160403 | ✔ | ✔ |
| J3 | Same Sky MSD-4-A, microSD, push-push, −40 to +85 °C | — | C22367949 | — | ✔ |
| J4 | Hirose U.FL-R-SMT-1(80) | U.FL | C88374 | ✔ | ✔ |
| W1 | Kinghelm KHB135-38(11)-28-A/3: a waterproof SMA female bulkhead in the box's wall, 12 mm of thread, its sealing ring, washer and nut; 135 mm of 1.13 mm coax to an I-PEX plug on J4 | — | C367438 | — | ✔ |
| TC1 | Tag-Connect TC2030-NL | pads | — | ✔ | ✔ |
| TP1–TP3 | test pads | pads | — | ✔ | ✔ |
| R8, R9, R25 | 10 kΩ | 0402 | C25744 | ✔ | ✔ |
| R11–R16 | 100 kΩ | 0402 | C25741 | ✔ | ✔ |
| R17, R18 | 1.5 kΩ | 0402 | C25867 | ✔ | ✔ |
| R26–R29 | 2.2 kΩ | 0402 | C25879 | ✔ | ✔ |
| R30 | 200 Ω 1 % | 0402 | C25087 | ✔ | ✔ |
| R31, R32 | 0 Ω | 0402 | C17168 | ✔ | ✔ |
| R33 | the pad, not fitted | 0402 | — | — | — |
| C4, C5, C11, C30, C38, C42 | 10 µF 50 V | 1206 | C13585 | ✔ | ✔ |
| C7, C34–C37 | 2.2 µF 16 V | 0603 | C23630 | ✔ | ✔ |
| C29 | 2.2 µF 16 V | 0603 | C23630 | ✔ | — |
| C1, C3, C13, C14, C16, C20, C40, C46 | 1 µF 50 V | 0805 | C28323 | ✔ | ✔ |
| C17 | 1 µF 50 V | 0805 | C28323 | — | ✔ |
| C2, C6, C8, C9, C12, C15, C18, C22, C25, C31–C33, C39, C41, C43–C45 | 100 nF 50 V | 0402 | C307331 | ✔ | ✔ |

The codes are LCSC's own pages; whether JLCPCB holds each as a basic or an extended part is seen in
EasyEDA when the parts are placed.

## Open

None.
