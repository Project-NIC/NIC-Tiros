<div align="center">

# Status

**Concept 0.9:** the pages, the sums and the parts chosen, the firmware written, tested on a
computer and built for the boards; it waits for boards to run on, and the drawn boards come after
0.9.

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
  ([`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md)), and Ham's core, its page and its Zephyr
  project ([`ham/FIRMWARE.md`](ham/FIRMWARE.md)); `make test` on a computer, built for the
  boards and not run on them,
- a unit's firmware by SMP: MCUboot's two slots, over the cable by its recovery and over the radio
  through Ham, on the pad ([`RADIO.md`](RADIO.md), 7;
  [`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md), *The updates*),
- Ham's own board, its every part, pin and value ([`ham/BOARD.md`](ham/BOARD.md)).

## What is open

- the boards, the units' and Ham's, to be drawn from their pages,
- the parts still open in [`PARTS.md`](PARTS.md#open): Baker's 10440 and its maker's sheet, both
  cells made up with their NTC and lead, the 868 MHz antenna maker's own sheet,
- the cell's model for the fuel gauge, made from the cell itself; until then an empty cell is told
  by its voltage,
- SF10 or SF12 on channel A — SF12 for now, LoRaWAN's own there ([`RADIO.md`](RADIO.md)),
- J1, the contact, left open until the box is designed, its four wires landing on four pads
  ([`BOARD.md`](BOARD.md)),
- the units' own signing key: the images are signed with MCUboot's development key until then
  ([`hamilton/FIRMWARE.md`](hamilton/FIRMWARE.md)),
- what the pages mark **open**, and a part whose sheet is not yet read, **to read**.

## Awaiting measurement

What only a built unit can tell:

- the drivers on the parts, the power and the magnet, the disk's run on the cable, the files per
  phase and at a full room,
- the room's allocation timed, and the numbers chosen in the firmware tried: the watchdog's 10 s,
  the GNSS's 1.5 s,
- Ham on its board: its two antennas' isolation, 12 dB at least, and the numbers of the channel
  in flight (`firmware/common/listen.h`),
- a unit's update by SMP, over the cable and over the radio, and its time — some 4–5 min for its 227
  kB by the sums ([`calc/out/airtime.md`](calc/out/airtime.md)).

## What anyone can check

The pages cite their sources, so a reader with the datasheets can check any number, and
`tools/check.py` holds the byte tables, the settings, the frames and the links to each other. A
wrong number, a misread datasheet or a broken link goes into
[Issues](https://github.com/Project-NIC/NIC-Tiros/issues); a question, an alternative or "we tried
that and it failed" into [Discussions](https://github.com/Project-NIC/NIC-Tiros/discussions). How a
change comes in is in [`CONTRIBUTING.md`](CONTRIBUTING.md).
