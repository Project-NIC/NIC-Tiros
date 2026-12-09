"""NIC-Tiros — the record's size. Run: python3 calc/record.py
Writes calc/out/record.md. The streams, their steps a block and rates: RECORD.md; the block of
512 B and the index block after every 200: NIC-SDK's MUF.md; the defaults: SETTINGS.md.
"""
import os, textwrap
import params as p

here = os.path.dirname(os.path.abspath(__file__))
BLOCK = 512
INDEX_EVERY = 200
# (stream, rate Hz, steps a block) — RECORD.md, "The streams"; the fast stream's rate is the variable
OTHERS = [("slow", 10, 80), ("position", 10, 21), ("information", 1, 28)]
FAST_STEPS = 17

def blocks_per_s(fast_hz):
    b = fast_hz / FAST_STEPS + sum(hz / n for _, hz, n in OTHERS)
    return b * (1 + 1 / INDEX_EVERY)

out = ["# NIC-Tiros — the record's size (`calc/record.py`)", "",
       "| the fast stream | blocks a second | kB/s | Baker's 128 MB | Able's 8 GB | Able's 32 GB |",
       "|---|---|---|---|---|---|"]
for hz in (1000, 500, 200, 100):
    b = blocks_per_s(hz); kbs = b * BLOCK / 1000
    baker_h = p.BAKER_MEMORY_MB * 1e6 / (kbs * 1000) / 3600
    out.append(f"| {hz} Hz | {b:.1f} | {kbs:.1f} | {baker_h:.1f} h | {8e9/(kbs*1000)/3600:.0f} h | {32e9/(kbs*1000)/3600:.0f} h |")
# a rocket's flight with the default table: 3 s of ring, 8 s up at REC_CLIMB, 60 s down at REC_DESC
ring, up, down = 3, 8, 60
mb = (blocks_per_s(1000) * (ring + up) + blocks_per_s(100) * down) * BLOCK / 1e6
out += ["", textwrap.fill(f"A rocket's flight with the default table — {ring} s of the ring and "
        f"{up} s up at 1000 Hz, {down} s down at 100 Hz: **{mb:.1f} MB**; Baker holds some "
        f"{p.BAKER_MEMORY_MB/mb:.0f} such flights.", 100)]
# the room a file takes when it opens: a sixteenth of the memory (RECORD.md, "The room ...")
kbs = blocks_per_s(1000) * BLOCK / 1000
baker_mb, card_mb = p.BAKER_MEMORY_MB / 16, [gb * 1000 / 16 for gb in p.ABLE_CARD_GB]
size = lambda mb: f"{mb:.0f} MB" if mb < 1000 else f"{mb / 1000:.0f} GB"
card = "; ".join(f"of {gb} GB {size(mb)}, some {mb * 1000 / kbs / 3600:.1f} h"
                 for gb, mb in zip(p.ABLE_CARD_GB, card_mb))
out += ["", textwrap.fill(f"The room a file takes, a sixteenth of the memory, at 1000 Hz: Baker's "
        f"{baker_mb:.0f} MB some {baker_mb * 1000 / kbs / 60:.1f} min; Able's card {card}.", 100)]
open(os.path.join(here, "out", "record.md"), "w").write("\n".join(out) + "\n")
print("\n".join(out))
