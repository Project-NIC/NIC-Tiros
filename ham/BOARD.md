# Ham's board

Ham is one board of its own: Fanstel's **WM02C20C** module — the nRF54LM20A with the nRF7002
beside it, Wi-Fi at 2.4 and 5 GHz, Bluetooth LE, a high-speed USB — two of Seeed's
**Wio-SX1262** modules, each on its own SPI, one for each channel (`RADIO.md`, *The two
channels*), Nordic's **nPM1300** charging a LiFePO4 cell from the USB-C socket, and one
buck-boost giving every part its 3.3 V. Drawn in EasyEDA from this page; the firmware's
devicetree, `zephyr/boards/nrf54lm20dk_nrf54lm20a_cpuapp.overlay`, holds the same pins
([`FIRMWARE.md`](FIRMWARE.md)). Ham keeps nothing: no card, no memory beyond the module's own.

## The supply

**J1, the USB-C socket**, HRO's TYPE-C-31-M-12, 16 pins, 5 A, 20 V (its drawing, rev A, its
pin table): A4, A9, B4, B9 VBUS; A1, A12, B1, B12 GND; A5 CC1, B5 CC2; A6 and B6 D+, A7 and B7
D− — each pair joined at the socket; A8 and B8, SBU1 and SBU2, open; the shell to GND.

**D1, the TVS at the inlet**, VBUS to GND: Hongjiacheng's SMF12A, its cathode on VBUS — standing
off 12 V, clamping 19.9 V at 10.1 A (its sheet, Rev 2.2), under the 22 V the nPM1300's VBUS
bears (the nPM1300 product specification v1.1, table 5). **D2, the ESD guard on the USB pair**:
Hongjiacheng's H5VUT2U, pins 1 and 2 on D+ and D−, 3 on GND, 0.6 pF a line (its sheet,
ESD-NOV.2023-A1).

**U2, the nPM1300-QEAA** (QFN32, 5 × 5 mm), wired as its full reference configuration (the
product specification v1.1, 9.3, figure 54) with its bucks and load switches unused:

| pin | name | Ham |
|---|---|---|
| 21 | VBUS | VBUS: C1 1 µF, C2 100 nF |
| 22 | VBUSOUT | VBUS_MOD, to U1's VBUS: C3 1 µF |
| 20 | VSYS | VSYS: C5 10 µF, C6 100 nF |
| 4 | PVDD | VSYS |
| 1, 32 | VOUT1, VOUT2 | VSYS |
| 3, 5 | SW1, SW2 | open |
| 2, 6 | PVSS1, PVSS2 | GND |
| 17, 16 | VSET1, VSET2 | GND |
| 19 | VBAT | BAT, the cell's plus: C7 2.2 µF |
| 18 | NTC | NTC, the cell's 10 kΩ thermistor |
| 15 | SHPHLD | S1 to GND |
| 7 | GPIO0 | PMIC_INT, to P0.00 |
| 8–11 | GPIO1–GPIO4 | open |
| 12 | VDDIO | +3V3: C8 100 nF |
| 13, 14 | SDA, SCL | P0.03 and P0.04, R8 and R9 10 kΩ to +3V3 |
| 25 | LED0 | through R17 1.5 kΩ to D3's red cathode |
| 26 | LED1 | through R18 1.5 kΩ to D3's green cathode |
| 27 | LED2 | open |
| 23, 24 | CC1, CC2 | J1's A5 and B5 |
| 28–31 | LSIN1, LSOUT1, LSIN2, LSOUT2 | GND |
| pad | AVSS | GND |

- **CC1 and CC2 straight to the socket**: the nPM1300 holds its own pull-downs Rd and reads from
  them what the source offers — "These pins must be connected directly to the USB connector"
  (6.1.3). No resistor of the board's.
- **The USB's current** limited to 500 mA, USB 2.0's own, by the devicetree; the power path
  feeds VSYS first and charges the cell from what is left (6.2.10).
- **The cell**: LTOPOW's LFP103042, LiFePO4, 720 mAh, with its protection and its NTC, on J2,
  JST's S3B-PH-SM4-TB; charged to 3.5 V at 200 mA; 1 A drawn from it at most.
- **The off is ship mode** (7.4): S1 held 2 s off the cable, and the firmware enters it; a press
  of S1, or the cable, wakes Ham. On the cable Ham simply runs.
- **D3**, Lite-On's LTST-C195KGJRKT, red and green: the charger's own light — red its fault,
  green its charge.

**U3, the buck-boost at 3.3 V**, TI's TPS63020DSJR (VSON-14, 3 × 4 mm), from VSYS for the module
and both radios — the one rail, +3V3. TI's circuit for 3.3 V (SLVS916I, 8.2, table 4): L1
1.5 µH, C9 and C10 10 µF at VIN, C11 100 nF at VINA, C12–C14 22 µF at VOUT; R1 1 MΩ from VOUT to
FB and R2 180 kΩ from FB to GND, 500 mV × (1 + 1000/180) = 3.28 V (equation 3); EN on VIN; PG
open; PS/SYNC on VIN, power save off (the pin table): the converter always switching at its
2.4 MHz, a steady ripple beside two receivers, at a few milliamperes' cost. 2 A at 3.3 V for VIN
over 2.5 V (its features); VIN 1.8–5.5 V, 7 V at the most (6.1) — VSYS carries VBUS while the
cable is in, cut by the nPM1300 above 5.5 V. **L1**, Murata's DFE252012P-1R5M=P2: 1.5 µH, 3.5 A
by saturation, 60 mΩ (Murata's DFE252012P sheet); its peak at Ham's worst, 0.53 A out at 3.3 V
from a cell at 3.0 V, is 0.69 A (SLVS916I, equation 2), 0.83 A with a fifth more.

**At the module**, FB2, Murata's BLM18PG121SN1D (120 Ω at 100 MHz), from +3V3 to U1's VDD, with
C15 100 µF and C16 100 nF at the module's VDD pads. **At each radio module**, C17 and C19 10 µF,
C18 and C20 100 nF at its VCC (pad 8) — the board's own choice, the module's sheet naming none.

**Ham's worst draw** at 3.3 V: the module 283 mA, the nRF7002's peak sending (Fanstel's WM02C
specification v1.00), and both radios sending at +22 dBm, 125 mA each (Seeed's Wio-SX1262 sheet
V1.0) — 533 mA, some 0.63 A from the cell at 3.0 V, under the 1 A allowed; from the cable some
0.4 A at 5 V.

## The module — U1, Fanstel WM02C20C

Its pads by Fanstel's BM20C specification v1.00 (the WM20 column); P1.04–P1.14 serve the nRF7002
inside and are not on the board.

| pad | pin | Ham |
|---|---|---|
| B8, C7, C8 | VDD | +3V3, behind FB2 |
| H7 | VBUS | VBUS_MOD, from U2's VBUSOUT; C4 10 µF at the pad |
| G7, G6 | D+, D− | J1's D+ and D−, D2 beside them |
| J3, K3 | SWDIO, SWDCLK | TC1's pads 2 and 4 |
| G2 | /RESET | TC1's pad 3 |
| A5 | P0.00 | PMIC_INT |
| E7, C2 | P0.03, P0.04 | SDA, SCL |
| C3 | P3.04 | radio A's SCK — a clock pin |
| H2 | P3.05 | radio A's MOSI |
| D8 | P3.06 | radio A's MISO |
| C9 | P3.07 | radio A's NSS |
| D4 | P3.08 | radio A's NRST |
| K7 | P3.09 | radio A's BUSY |
| K2 | P3.10 | radio A's DIO1 |
| D5 | P3.11 | radio A's RF_SW |
| A7 | P3.03 | radio B's SCK — a clock pin |
| D7 | P3.02 | radio B's MOSI |
| E6 | P3.01 | radio B's MISO |
| K5 | P3.00 | radio B's NSS |
| G3 | P1.28 | radio B's NRST |
| F7 | P1.29 | radio B's BUSY |
| J5 | P1.30 | radio B's DIO1 |
| K9 | P1.31 | radio B's RF_SW |
| all GND | GND | GND |

Every other pad open. **The SPIs**: radio A on SPIM21, radio B on SPIM20, each at 8 MHz; a SPIM's
clock on one of the nRF54LM20A's clock pins (its datasheet v1.0, the pin assignments), P3.03 and
P3.04 among them. The Wi-Fi's own SPI, SPIM22, stays inside the module. **TC1**, Tag-Connect's
TC2030-NL footprint: 1 +3V3, 2 SWDIO, 3 /RESET, 4 SWDCLK, 5 GND, 6 open (Tag-Connect's
TC2030-CTX sheet), no paste on its pads — the first programming;
after it the firmware comes over the USB cable ([`FIRMWARE.md`](FIRMWARE.md)).

## The radios — M1 and M2, Seeed Wio-SX1262

Each 11.6 × 11 × 2.95 mm, 12 pads, its antenna on its IPEX socket (Seeed's Wio-SX1262 sheet
V1.0): **M1 channel A**, **M2 channel B**. Pad 1 RF_SW — high to receive, low the rest; 2 MISO;
3 MOSI; 4 SCK; 5 NRST, low to reset; 6 NSS; 7 and 10 GND; 8 VCC, 3.3 V (1.8–3.6 V); 9 ANT, not
connected on the IPEX build; 11 BUSY; 12 DIO1. Its TCXO is fed from the SX1262's DIO3 at 1.8 V,
200 mV under VCC at least, as the sheet asks. **Each lead** a U.FL to SMA bulkhead,
Kinghelm's C367438, through the box's wall; **each antenna** Ebyte's TX868-JZ-5, 2.0 dBi, SWR
1.5 at the most (its sheet) — channel B's 7 dBm into it stays under 5 mW e.r.p. (`RADIO.md`).
**The two antennas at least 12 dB apart**: Ham sends 22 dBm on A while B listens, and an SX1262
takes 10 dBm at its input at the most (Semtech SX1261/2 rev 1.2, table 3-2) — to be measured on the
first board.

## The parts

| ref | part | value | package | at JLCPCB |
|---|---|---|---|---|
| U1 | Fanstel WM02C20C | the nRF54LM20A with the nRF7002 | 10.0 × 24.0 mm | from Fanstel |
| U2 | Nordic nPM1300-QEAA | the PMIC | QFN32, 5 × 5 mm | extended, C7501206 |
| U3 | TI TPS63020DSJR | buck-boost, +3V3 | VSON-14, 3 × 4 mm | extended, C15483 |
| L1 | Murata DFE252012P-1R5M=P2 | 1.5 µH, 3.5 A, 60 mΩ | 2.5 × 2.0 mm | extended, C161084 |
| M1, M2 | Seeed Wio-SX1262 | the 868 MHz radio, IPEX | 11.6 × 11 mm, 12 pads | from Seeed |
| J1 | HRO TYPE-C-31-M-12 | USB-C, 16 pins | SMD, right angle | extended, C165948 |
| J2 | JST S3B-PH-SM4-TB | the cell, 3 pins, 2 mm | SMD, right angle | extended, C265101 |
| S1 | XKB TS-1187A-B-A-B | the button, 5.1 × 5.1 mm | SMD | basic, C318884 |
| D1 | Hongjiacheng SMF12A | one-way TVS, 12 V | SOD-123FL | preferred, C19077506 |
| D2 | Hongjiacheng H5VUT2U | ESD on the USB pair | SOT-23 | preferred, C20615824 |
| D3 | Lite-On LTST-C195KGJRKT | red and green | 1.6 × 1.5 mm | extended, C125104 |
| FB2 | Murata BLM18PG121SN1D | 120 Ω at 100 MHz | 0603 | basic, C14709 |
| R1 | resistor | 1 MΩ 1 % | 0402 | basic, C26083 |
| R2 | resistor | 180 kΩ 1 % | 0402 | extended, C25760 |
| R8, R9 | resistor | 10 kΩ 1 % | 0402 | basic, C25744 |
| R17, R18 | resistor | 1.5 kΩ 1 % | 0402 | basic, C25867 |
| C15 | capacitor | 100 µF 6.3 V X5R | 1206 | basic, C15008 |
| C4, C5, C9, C10, C17, C19 | capacitor | 10 µF 50 V X5R | 1206 | basic, C13585 |
| C12–C14 | capacitor | 22 µF 25 V X5R | 0805 | basic, C45783 |
| C7 | capacitor | 2.2 µF 16 V X5R | 0603 | basic, C23630 |
| C1, C3 | capacitor | 1 µF 50 V X7R | 0805 | basic, C28323 |
| C2, C6, C8, C11, C16, C18, C20 | capacitor | 100 nF 50 V X7R | 0402 | basic, C307331 |
| TC1 | Tag-Connect TC2030-NL | pads | — | copper only |
| — | the cell, with its protection and a 10 kΩ NTC | LiFePO4, LTOPOW LFP103042, 720 mAh | — | bought elsewhere |
| — | the leads, two | U.FL to SMA bulkhead | — | Kinghelm, C367438 |
| — | the antennas, two | Ebyte TX868-JZ-5, 868 MHz, SMA | — | bought elsewhere |

## Open

1. M1 and M2's order number: Seeed's sheet lists 113110064 and 102010710 on its last page; the
   bare module's to be confirmed with Seeed when ordered.
2. The two antennas' isolation, 12 dB at least, to be measured on the first board in its box.
3. The module's VBUS regulator's draw, as on every nRF54LM20A board: published nowhere, to be
   measured.
