<div align="center">

<img src="pictures/NIC-Tiros.jpg" width="600" alt="Tiros"/>

☆ N.I.C. ☆

# NIC-Tiros

**English** · [Čeština](README.cs.md) · [Русский](README.ru.md)

**A flight recorder that is found again** — a small unit that records what a model rocket or a
model plane goes through, sends a live view of it while it can, and then tells where it is until
it is found. Built from ordinary parts, at a fraction of what such trackers are sold for.

[![License: MIT](https://img.shields.io/badge/License-MIT-red.svg)](https://opensource.org/licenses/MIT)
[![License: CERN-OHL-P v2](https://img.shields.io/badge/License-CERN--OHL--P%20v2-red.svg)](https://ohwr.org/cern_ohl_p_v2.txt)
![Version: 0.9 — concept](https://img.shields.io/badge/version-0.9%20concept-blue.svg)

</div>

> ⚠️ **Concept 0.9:** the design is settled to its detail — the radio's frames, the settings, the
> boot log, the firmware's states, Ham's page and its own board — the antennas chosen, the contact
> left open until the box; the firmware is written, tested on a computer and built for the boards, a
> unit's update by SMP among it, and it waits for boards to run on. The drawn boards come after 0.9.

## What it is

**What it does.** A unit that records what it goes through — acceleration, rotation, the magnetic
field, the air's pressure, temperature and humidity — into its own memory, sends a live view of it
while it can, and then tells where it is until it is found.

**For whom.** Model rocketeers and model fliers who want to know what their rocket or plane did
and to find it afterwards.

**How we know it works.**
- After a flight the whole record is in memory, and the top of a rocket's flight can be read from
  it.
- What was sent during the flight reached the ground, and a lost piece of it lost nothing, since
  the memory holds it all.
- The unit is found by the position it reports.

**What it is not.** It steers nothing: it measures and reports. It is no guidance of any kind. It
is no weather station.

## The parts

| unit | for | what sets it apart |
|---|---|---|
| **Baker** | a model rocket, a body of 20–40 mm | short; its memory soldered beside the processor; a 10440 LiFePO4 cell |
| **Able** | a model plane, a drone, anything that flies long | a microSD card; a larger cell |
| **Ham** | the ground | receives both over LoRa, shows them on a computer or in a phone's browser, and leads you to a lost unit |

<p align="center"><img src="pictures/Able.jpg" width="400" alt="Able"/>
<img src="pictures/Baker.jpg" width="400" alt="Baker"/></p>

Baker and Able are the same idea — **a narrow board, the GNSS antenna out of one end, the LoRa wire
out of the other, a sealed contact in an end or on the side, the cell on a connector** —
one construction, **Goddard**, and one firmware, **Hamilton**. Their housings, **Mercury**
and **Gemini**, are a recommendation to the builder, not a drawn box: a cigar, a tin, whatever the
model has room for.

## How it works

Every sensor runs on its own clock and is filtered onto one common grid; the whole record is written
at full rate into the unit's own memory, in **MUF**
([`MUF.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/MUF.md)), Project-NIC's record format —
blocks of a sector, each with its CRC, every stream and value described in the file's head; Tiros's
profile in [`RECORD.md`](RECORD.md). The radio carries a live view in flight and, after landing, the
last good position — slowly and robustly — until the unit is found. Two channels at 868 MHz: the
low-power one, free of any duty limit, for everything on the field; the 500 mW one for the beacon
and the live view out of the near one's reach — Ham hears both at once. A unit is made ready over
the radio and finds its own launch, top and landing; every threshold is a setting, and the whole
table of settings is sent to it at once, only from close by or on the cable. The frames that command
are signed with the set's key, given on the cable and never sent on the air. Every unit keeps a log
of its last 64 starts, so a unit that will not start says why. **Finding it:** the last fix brings
you near, and Ham's whip — its own null, or your body as a shade — leads you the last metres, a fox
hunt. The record leaves over USB, as a disk.

## Where to find what

The pages are in English.

| page | what |
|---|---|
| [`STATUS.md`](STATUS.md) | what is closed, what is open, what only a built unit can tell |
| [`COMPATIBILITY.md`](COMPATIBILITY.md) | what runs on which system and browser, from which version, and why not elsewhere |
| [`REQUIREMENTS.md`](REQUIREMENTS.md) | what is measured, the ranges, the radio, the power, the environment |
| [`PRINCIPLE.md`](PRINCIPLE.md), [`calc/`](calc/) | the blocks, the links and the states of a unit; the physics and the sums, as scripts, their results in `calc/out/` |
| [`PARTS.md`](PARTS.md) | the parts against the requirements they meet |
| [`PINS.md`](PINS.md) | the processor's pins, for drawing the board |
| [`BOARD.md`](BOARD.md) | the board: every part, pin, net and value, and its bill of materials, for drawing it |
| [`MUF.md`](https://github.com/Project-NIC/NIC-SDK/blob/main/MUF.md), [`RECORD.md`](RECORD.md) | the record format and Tiros's profile in it |
| [`hamilton/`](hamilton/README.md) | the firmware's states and what moves a unit between them; the drivers, the unit's logic and the Zephyr project ([`FIRMWARE.md`](hamilton/FIRMWARE.md), `make test`) |
| [`SETTINGS.md`](SETTINGS.md) | every setting, its default and its range |
| [`RADIO.md`](RADIO.md) | the radio's channels, frames and key, byte by byte |
| [`BOOTLOG.md`](BOOTLOG.md) | the log of the last starts |
| [`firmware/`](firmware/README.md) | Hamilton's core in plain C, tested on a computer: the frames, the settings, the states, the record (`make test`) |
| [`ham/`](ham/README.md), [`ham/mockup.html`](ham/mockup.html) | Ham, the receiver: what it does and its page, the page to click through; its core, its page, its Zephyr project ([`FIRMWARE.md`](ham/FIRMWARE.md), `make test`) and its board ([`BOARD.md`](ham/BOARD.md)) |
| [`OPTIONS.md`](OPTIONS.md) | the tree of what was chosen and what else was weighed |
| [`WHY.md`](WHY.md) | what was taken in and then left, and why |
| [`NAMES.md`](NAMES.md) | the names, and what they come from |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | how a change comes in |
| [`tools/check.py`](tools/check.py) | the consistency check: the byte tables, the settings, the sums and the links agree; run on every change |

## Open

What is closed, what is open and what only a built unit can tell is in [`STATUS.md`](STATUS.md). No
board is drawn and nothing has run on hardware; the drawn boards come after 0.9. What is not known
is marked **open** in the pages, and a part whose sheet is not yet read **to read**.

The software under the MIT licence, see [LICENSE](LICENSE); the hardware design, the pages and the
pictures, under the CERN-OHL-P v2, see [LICENSE-HW](LICENSE-HW).

## Acknowledgements

To the AI assistant Claude (Anthropic), for its great help with this project.

Vive la résistance ! ✊
