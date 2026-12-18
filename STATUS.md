<div align="center">

# Status

**Concept 0.7:** the pages, the sums and the parts chosen, the firmware's core in plain C tested
on a computer; no board drawn, nothing built.

↑ [NIC-Tiros](README.md)

</div>

---

Nothing is built and nothing has run on hardware, and the board is not drawn. How a unit works is
in [`PRINCIPLE.md`](PRINCIPLE.md).

## What is closed

- what the units must do ([`REQUIREMENTS.md`](REQUIREMENTS.md)), how they work
  ([`PRINCIPLE.md`](PRINCIPLE.md)), their parts and their pins ([`PARTS.md`](PARTS.md),
  [`PINS.md`](PINS.md)), and the board's every part, pin, net and value, for drawing it
  ([`BOARD.md`](BOARD.md)),
- the radio and its frames ([`RADIO.md`](RADIO.md)), the record ([`RECORD.md`](RECORD.md)), the
  settings ([`SETTINGS.md`](SETTINGS.md)), the boot log ([`BOOTLOG.md`](BOOTLOG.md)), the units'
  states ([`hamilton/`](hamilton/README.md)) and Ham, the receiver ([`ham/`](ham/README.md)),
- the firmware's core in plain C: the frames, the settings, the machine, the boot log, airtime, the
  last fix, the record; `make test` on a computer ([`firmware/`](firmware/README.md)),
- the units' drivers, their logic, the time line and the Zephyr project
  ([`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md)), and Ham's core, its page and its ESP-IDF
  project ([`ham/FIRMWARE.md`](ham/FIRMWARE.md)); `make test` on a computer, built for the
  boards and not run on them.

## What is open

- the board, to be drawn, and the points left open in its page, each settled before a board is
  built ([`BOARD.md`](BOARD.md#open)): the termination of the processor's unused ANT pin, the
  capacitors at the radio, the air sensor's capacitor and regulator A's load at every part's
  maximum,
- the parts still open in [`PARTS.md`](PARTS.md#open): Baker's 10440 and its maker's sheet, the
  868 MHz antenna maker's own sheet, the small parts by their codes, and a reference layout for
  the processor's QFN52 package, which Nordic has not published,
- the cell's model for the fuel gauge, made from the cell itself; until then an empty cell is told
  by its voltage,
- what the pages mark **open**, and a part whose sheet is not yet read, **to read**.

## Awaiting measurement

What only a built unit can tell:

- the drivers on the parts, the power and the magnet, the disk's run on the cable, the files per
  phase and at a full room,
- the room's allocation timed, and the numbers chosen in the firmware tried: the watchdog's 10 s,
  the GNSS's 1.5 s,
- Ham on its board.

## What anyone can check

The pages cite their sources, so a reader with the datasheets can check any number, and
`tools/check.py` holds the byte tables, the settings, the frames and the links to each other. A
wrong number, a misread datasheet or a broken link goes into
[Issues](https://github.com/Project-NIC/NIC-Tiros/issues); a question, an alternative or "we tried
that and it failed" into [Discussions](https://github.com/Project-NIC/NIC-Tiros/discussions). How a
change comes in is in [`CONTRIBUTING.md`](CONTRIBUTING.md).
