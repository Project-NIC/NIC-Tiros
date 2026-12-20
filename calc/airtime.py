"""NIC-Tiros — the radio frames' time on air. Run: python3 calc/airtime.py
Writes calc/out/airtime.md. The formula: Semtech SX1261/2 datasheet rev 1.2, 6.1.4 (SF7-SF12;
explicit header, CRC on, coding rate 4/5, preamble 8 symbols; the low-data-rate optimisation on
where a symbol lasts 16.38 ms or more, as 6.1.1 advises). The frame sizes: RADIO.md.
"""
import math, os

here = os.path.dirname(os.path.abspath(__file__))
FRAMES = {"beacon": 26, "live": 22, "live + GNSS": 37, "command": 11, "answer": 17, "table piece (200 B)": 216,
          "SMP, an upload (180 B)": 216, "SMP, its answer": 29}
MODES = [(7, 250), (7, 125), (9, 125), (12, 125)]

def toa_ms(pl, sf, bw_khz, pre=8, cr=1, crc=1, header=1):
    ts = 2 ** sf / bw_khz                       # ms
    ldro = ts >= 16.38
    n = pre + 4.25 + 8 + math.ceil(max(8 * pl + 16 * crc - 4 * sf + 8 + 20 * header, 0) / (4 * (sf - 2 * ldro))) * (cr + 4)
    return n * ts

out = ["# NIC-Tiros — the frames' time on air (`calc/airtime.py`)", "",
       "Semtech SX1261/2 datasheet rev 1.2, 6.1.4: explicit header, CRC, CR 4/5, preamble 8.", "",
       "| frame | bytes | " + " | ".join(f"SF{s}/{b}" for s, b in MODES) + " |",
       "|---|---|" + "---|" * len(MODES)]
for name, pl in FRAMES.items():
    out.append(f"| {name} | {pl} | " + " | ".join(f"{toa_ms(pl, s, b):.1f} ms" for s, b in MODES) + " |")
out += ["", "## The live view on channel B, SF7/250 — no limit", "",
        "| rate | GNSS in | the channel busy |",
        "|---|---|---|"]
for hz in (5, 10, 20, 30):
    for every in (0, 10, 1):
        t = toa_ms(22, 7, 250) if every == 0 else ((every - 1) * toa_ms(22, 7, 250) + toa_ms(37, 7, 250)) / every
        gn = "never" if every == 0 else ("every frame" if every == 1 else f"every {every}th")
        out.append(f"| {hz} Hz | {gn} | {hz * t / 10:.0f} % |")
out += ["", "## The live view on channel A, SF12/125 — 10 % within any hour", "",
        "A frame no sooner than ten times its time on air, so the live view alone keeps the 10 %:", "",
        "| frame | bytes | on air | the next no sooner than |",
        "|---|---|---|---|"]
for name, pl in (("live", 22), ("live + GNSS", 37)):
    out.append(f"| {name} | {pl} | {toa_ms(pl, 12, 125):.0f} ms | {10 * toa_ms(pl, 12, 125) / 1000:.1f} s |")
pl, t = 546, toa_ms(216, 7, 250)
out += ["", f"A table of {pl} B (the 41 settings of today, by default) is {math.ceil(pl/200)} pieces, "
        f"{math.ceil(pl/200)*t:.0f} ms on channel B.",
        f"A beacon at SF12/125 every 60 s: {toa_ms(26,12,125)/600:.1f} % of the time; every 5 s: {toa_ms(26,12,125)/50:.0f} %."]
# a unit's firmware by the radio (RADIO.md, 7): the first request 137 B of the image, every other
# 180 B, each in a frame of 216 B, each answered in 29 B; the turns and Ham's page not counted
img = 226820                                   # Hamilton's signed image, hamilton/FIRMWARE.md
req = 1 + math.ceil((img - 137) / 180)
t = req * (toa_ms(216, 7, 250) + toa_ms(29, 7, 250)) / 1000
out += [f"A firmware of {img} B (Hamilton's image) is {req} requests, {t / 60:.1f} min on air on channel B."]
open(os.path.join(here, "out", "airtime.md"), "w").write("\n".join(out) + "\n")
print("\n".join(out))
