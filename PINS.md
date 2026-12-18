<div align="center">

# The processor's pins

**The processor's pins, for drawing the board.**

↑ [NIC-Tiros](README.md)

</div>

---

For drawing Goddard's board in EasyEDA. The nRF54LM20A in its **QFN52** (6 × 6 mm): 32 GPIO —
P0 six, P1 twenty, P2 six; USB, SWD, the antenna and the 32 MHz crystal on pins of their own.
From its datasheet v1.0, Table 82 and §10.1.2: **every SPI SCK and I2C SCL on a clock pin**, the
data lines on pins close to it; serial instance 00 on P2 alone (the fast SPI), 20–24 on P1, 30 on
P0. **To check against Nordic's QFN52 reference layout** before the board is drawn.

| port, pin | QFN52 pin | what | bus |
|---|---|---|---|
| P2.01 · clock | 1 | memory SCK | SPI00, 32 MHz — the SD NAND or the card |
| P2.02 | 2 | memory SDO (MOSI) | SPI00 |
| P2.04 | 4 | memory SDI (MISO) | SPI00 |
| P2.05 | 5 | memory CS | SPI00 |
| P2.00 | 52 | LoRa NRESET | out |
| P2.03 | 3 | the memory's regulator, its enable | out, high for on |
| P1.03 · clock | 13 | motion SCK | SPI20 |
| P1.02 | 12 | motion SDO (MOSI) → the sensor's data input, SDI | SPI20 (the pin's NFC use, NFC2, switched off) |
| P1.01 | 11 | motion SDI (MISO) ← the sensor's data output, SDO | SPI20 (the pin's NFC use, NFC1, switched off) |
| P1.00 | 10 | motion CS | SPI20 |
| P1.09 | 24 | motion INT1 | in |
| P1.04 · clock | 14 | LoRa SCK | SPI21 |
| P1.05 | 15 | LoRa MOSI | SPI21 |
| P1.06 | 16 | LoRa MISO | SPI21 |
| P1.31 | 9 | LoRa NSS | SPI21 |
| P1.30 | 8 | LoRa BUSY | in |
| P1.29 | 7 | LoRa DIO1 | in |
| P1.07 · clock | 22 | pressure SCL | I2C22, the barometer alone |
| P1.08 | 23 | pressure SDA | I2C22 |
| P1.18 · clock | 41 | field and air SCL | I2C23, the magnetometer and the humidity sensor |
| P1.16 | 40 | field and air SDA | I2C23 |
| P1.15 | 39 | GNSS TX → its RXD | UART24 |
| P1.19 | 47 | GNSS RX ← its TXD | UART24 |
| P1.24 · clock | 50 | GNSS time pulse (PPS) | in, a timer's capture through GPIOTE20 |
| P1.20, P1.21 | 48, 49 | the 32.768 kHz crystal | XL1, XL2 |
| P0.06 · clock | 27 | power SCL | I2C30, the nPM1300 alone |
| P0.07 · clock | 28 | power SDA | I2C30 |
| P0.08 | 29 | the nPM1300's interrupt, from its GPIO0 | in, GPIOTE30 |
| P0.09 | 30 | pressure INT | in |
| P0.03 · clock | 25 | field INT | in |
| P0.04 · clock | 26 | LoRa RF_SW — the module's pin 1, high to receive, low to send (as Seeed's kit drives it) | out |
| D+, D− | 19, 20 | USB, the M8 contact's poles 1 and 3 (one pair) | — |
| XC1, XC2 | 37, 38 | the 32 MHz crystal | — |
| ANT | 34 | the radio, unused — left open, a pad to GND kept empty ([`BOARD.md`](BOARD.md)) | — |

**SDO and SDI are the processor's names** — its data out and its data in: the processor's SDO
goes to a part's SDI, the processor's SDI to the part's SDO.
**P1.01 and P1.02 are the NFC antenna's pins** (NFC1, NFC2; the datasheet's Table 82 and its NFCT
chapter) and are NFC from reset: the firmware switches the pads to GPIO before SPI20 is used. As
GPIO they carry 5 pF each and leak a little into each other while at different levels.

**Count:** P2 six of six, P1 twenty of twenty, P0 six of six; serial instances seven of seven. **Not
on the processor:** the LEDs and the magnet's Hall switch (the nPM1300's own pins); the rails
switched through the nPM1300 over I2C — its load switch 1 enabling the GNSS's regulator, its load
switch 2 for the sensors; the regulator of the processor and LoRa always on
([`PARTS.md`](PARTS.md), *The power tree*). **The GNSS's RESET_N is left open:** it has its own pull-up and is to be left open for
normal operation (the MIA-M10Q integration manual, UBX-21028173 R05, 3.2.3.1); the receiver is
started anew by its rail. **Able's card is found by its answer**; the socket's card-detect switch is
not wired, P0.04 being the LoRa module's RF_SW. The humidity sensor has no interrupt; the GNSS's
EXTINT, not needed, left open.
