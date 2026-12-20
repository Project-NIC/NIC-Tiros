#!/usr/bin/env python3
"""NIC-Tiros — a made-up MCUboot serial recovery for the page's test: python3 tests/mock_recovery.py
SMP's serial lines read on stdin as MCUboot's boot_serial.c reads them — 6 9 begins a frame, 4 20
goes on, each line base64; the frame's length, the frame, its CRC-16 (CCITT from 0, Python's
binascii.crc_hqx) — the image's upload answered by its offsets and the restart, on stdout; what it
took told on stderr: the image's length and SHA-256, the restart, and anything MCUboot would refuse
(a line over 127 B, more than 8 lines or 1024 B a frame, a bad CRC, a field it does not read)."""
import base64, binascii, hashlib, sys


def cbor_dec(b, p=0):
    h = b[p]; p += 1; t, ai = h >> 5, h & 31
    n = ai if ai < 24 else int.from_bytes(b[p:p + (1 << (ai - 24))], "big")
    p += 0 if ai < 24 else 1 << (ai - 24)
    if t == 0: return n, p
    if t in (2, 3): v = bytes(b[p:p + n]); return (v if t == 2 else v.decode()), p + n
    if t == 5:
        o = {}
        for _ in range(n): k, p = cbor_dec(b, p); o[k], p = cbor_dec(b, p)
        return o, p
    return ai == 21, p


def cbor_enc(v):
    hd = lambda t, n: bytes([t << 5 | n]) if n < 24 else bytes([t << 5 | 26]) + n.to_bytes(4, "big")
    if isinstance(v, int): return hd(0, v)
    return hd(5, len(v)) + b"".join(hd(3, len(k)) + k.encode() + cbor_enc(x) for k, x in v.items())


def say(*a):
    print("recovery", *a, file=sys.stderr, flush=True)


def answer(f, ans):
    body = cbor_enc(ans)
    pkt = bytes([(f[0] & ~7) | ((f[0] & 7) + 1), 0, len(body) >> 8, len(body) & 255, f[4], f[5], f[6], f[7]]) + body
    all_ = (len(pkt) + 2).to_bytes(2, "big") + pkt + binascii.crc_hqx(pkt, 0).to_bytes(2, "big")
    out = b"".join((b"\x04\x14" if o else b"\x06\x09") + base64.b64encode(all_[o:o + 90]) + b"\n"
                   for o in range(0, len(all_), 90))
    sys.stdout.buffer.write(out); sys.stdout.buffer.flush()


img, size, acc, nlines = bytearray(), 0, b"", 0
while True:
    raw = sys.stdin.buffer.readline()
    if not raw: break
    if len(raw) > 127: say("line too long", len(raw))
    line = raw.rstrip(b"\n")
    if line[:2] == b"\x06\x09": acc, nlines = b"", 0
    elif line[:2] != b"\x04\x14": continue
    nlines += 1
    acc += base64.b64decode(line[2:])
    if len(acc) < 2 or len(acc) != int.from_bytes(acc[:2], "big") + 2: continue
    pkt, acc = acc[2:], b""
    if nlines > 8 or len(pkt) + 2 > 1024: say("frame too big", nlines, len(pkt) + 2)
    if binascii.crc_hqx(pkt, 0): say("crc bad"); continue
    f = pkt[:-2]
    group, cmd = f[4] << 8 | f[5], f[7]
    req, _ = cbor_dec(f, 8) if len(f) > 8 else ({}, 0)
    if (group, cmd) == (1, 1):
        if set(req) - {"image", "data", "len", "off"}: say("a field MCUboot does not read", sorted(req))
        if req["off"] == 0: img, size = bytearray(), req["len"]
        if req["off"] == len(img): img += req["data"]
        answer(f, {"rc": 0, "off": len(img)})
        if len(img) == size: say("upload", size, "sha256", hashlib.sha256(img).hexdigest())
    elif (group, cmd) == (0, 5):
        answer(f, {"rc": 0}); say("reset")
    else:
        answer(f, {"rc": 8})
