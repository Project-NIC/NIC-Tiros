#!/usr/bin/env python3
"""NIC-Tiros — a flight through Hamilton's machine written as Tiros's record with NIC-SDK's writer,
read back with NIC-SDK's reader: python3 tests/test_record.py [SDK]  (SDK: a checkout of
Project-NIC/NIC-SDK, 0.5 or later; by default NIC-SDK beside NIC-Tiros)."""
import os, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
sdk = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "..", "NIC-SDK"))
sys.path.insert(0, os.path.join(sdk, "tools"))
import muf

c = os.path.join(here, "..", "common")
tmp = tempfile.mkdtemp()
exe, path = os.path.join(tmp, "fly"), os.path.join(tmp, "S00042T01.MUFT")
subprocess.check_call(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2", "-I", os.path.join(sdk, "muf"), "-o", exe,
                       os.path.join(here, "fly.c"), os.path.join(sdk, "muf", "muf.c")] +
                      [os.path.join(c, f) for f in ("record.c", "hamilton.c", "settings.c", "crc32.c")] + ["-lm"])
subprocess.check_call([exe, path])
f = muf.read(path)
fails = 0
def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print("FAIL", what)

check(f["mark"] == "MUFT" and f["name"] == "baker1" and f["session"] == 42, "the head: MUFT, the unit's name")
check(sum(len(s["groups"]) for s in f["streams"]) == 22, "RECORD.md's 22 groups")
fast = f["steps"][0x10]
check(len(fast) == 80000 and fast[-1][0] == 79999, "the fast stream whole, 80 s at 1 kHz")
s10 = next(s for s in f["streams"] if s["kind"] == 0x10)
pa = muf.physical(s10, fast[0][1])["PRESS"]
check(abs(pa - 101325) < 1, "the pressure on the pad, 101 325 Pa (%.1f)" % pa)
ev = {v[1]: v[0] for _, v in f["steps"][0x13]}
print("  events:", ev)
check(ev.get(1) == 10 and ev.get(2) == 3000, "armed, then launched back-dated to 3.000 s")
check(7000 < ev.get(3, 0) < 8000 and 30000 < ev.get(4, 0) < 50000, "the top and the landing")
gnss = f["steps"][0x12]
check(len(gnss) == 800, "the position at 10 Hz")
s12 = next(s for s in f["streams"] if s["kind"] == 0x12)
top = max(muf.physical(s12, v)["GNSS_H"] for _, v in gnss)
print("  the top by the GNSS: %.1f m above the sea" % top)
check(380 < top < 400, "the top some 88 m over the pad at 300 m")
info = f["steps"][0x05]
check(len(info) == 80 and info[10][1][3] == 1763500010, "the time's ties once a second")
check(f["end"]["fast_steps"] == 80000, "the end")
# --- the room and the mirror: 8 MB taken, the file cut after its end, the head's blocks there again ---
ROOM = 16384
mpath = os.path.join(tmp, "S00043T01.MUFT")
subprocess.check_call([exe, mpath, str(ROOM)])
plain, img = open(path, "rb").read(), open(mpath, "rb").read()
heads = len(img) // 512 - len(plain) // 512
check(heads == 3 and img[:len(plain)] == plain, "the room's file the plain one, the mirror after its end")
check(img[-512 * heads:] == img[:512 * heads], "the head's blocks again in the file's last ones")
bad = os.path.join(tmp, "bad.MUFT")
open(bad, "wb").write(b"\xff" * 512 + img[512:])           # the head destroyed
fb = muf.read(bad)
check(fb["steps"] == f["steps"] and fb["table"] == f["table"] and fb["end"] == f["end"],
      "every step read through the mirror, the head destroyed")
# --- a room that fills: the file ended (18) and cut, the record going on in the next, lettered on ---
d = tempfile.mkdtemp()
subprocess.check_call([exe, os.path.join(d, "S00044T01.MUFT"), "1200"])
names = sorted(os.listdir(d), key=lambda n: (len(n), n))
parts = [muf.read(os.path.join(d, n)) for n in names]
check(names[:3] == ["S00044T01.MUFT", "S00044T01B.MUFT", "S00044T01C.MUFT"] and len(names) > 2,
      "the next files lettered B, C, … (%s)" % ", ".join(names))
check(all(q["end"]["why"] == 18 for q in parts[:-1]) and parts[-1]["end"]["why"] == 16,
      "every file but the last ended by the room full (18)")
check(sum(len(q["steps"][0x10]) for q in parts) == 80000, "the fast stream whole over the files")
check(all(parts[k + 1]["start_us"] == parts[k]["start_us"] + 1000 * len(parts[k]["steps"][0x10])
          for k in range(len(parts) - 1)), "each file begins the step after the last one's")
for n in names:
    b = open(os.path.join(d, n), "rb").read()
    check(len(b) // 512 <= 1200 and b[-512 * 3:] == b[:512 * 3], n + ": within its room, the mirror at its end")
# --- a file never ended (the cell gone at 40 s): left whole, cut at the next start ---
upath = os.path.join(tmp, "S00045T01.MUFT")
subprocess.check_call([exe, upath, str(ROOM), "40000"])
whole = open(upath, "rb").read()
check(len(whole) == ROOM * 512, "the unended file keeps its whole room")
broken = os.path.join(tmp, "S00046T01.MUFT")
open(broken, "wb").write(b"\xff" * 512 + whole[512:])      # its head destroyed as well
for q in (upath, broken):
    subprocess.check_call([exe, "cut", q])
    fq, b = muf.read(q), open(q, "rb").read()
    check(len(fq["steps"][0x10]) > 39900 and fq["end"] is None, "cut: every whole block read, no end")
    check(len(b) < len(whole) // 4 and b[-512 * 3:] == whole[:512 * 3], "cut after its last block, the mirror after")
before = open(upath, "rb").read()
subprocess.check_call([exe, "cut", upath])
check(open(upath, "rb").read() == before, "a file cut already is left as it is")
print("%d blocks; %s" % (os.path.getsize(path) // 512, "all good" if not fails else "%d failed" % fails))
sys.exit(1 if fails else 0)
