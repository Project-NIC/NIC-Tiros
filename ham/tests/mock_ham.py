#!/usr/bin/env python3
"""NIC-Tiros — a made-up Ham for the page's test: python3 tests/mock_ham.py STATES PORT
Serves page/index.html and Ham's API as ham/README.md's page uses it — the state replayed from ham_sim's
lines (Ham's real core), the lock by a challenge (no password at first: the page has one chosen, "tiros-ham-1234" in the test), the commands and
the Wi-Fi taken and written to stdout; a unit's MCUmgr for the firmware's SMP, its image taken and checked."""
import hashlib, http.server, json, os, secrets, sys, time, urllib.parse

states = open(sys.argv[1]).read().split("\n")[:-1]
PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "page", "index.html")
PW_HASH = ""   # none yet: the page asks for one, as Ham at its first start
start, nonces, tokens = time.time(), set(), set()
BUFFER = False           # Ham's buffer, a trial: off at every start
asked = set()            # the commands a unit "answered": 8 its table, 9 its boot log
TABLE = "NAME baker1\nREC_CLIMB 1000\nREC_DESC 100\nAPOGEE_M 3\n"
# a unit's boot log as Ham gives it: BOOT.LOG's lines, made by NIC-SDK's tools/bootlog.py with Hamilton's names
BOOTLOG = ('start=211 reset=pin fw=0.7.0 utc=2025-11-18T18:20:00Z cell=4000mV temp=20C steps=clocks:10,power:10,settings:10,card:5:absent,fs:10,motion:10,baro:10,mag:10,humidity:10,gnss:10,radio:10,usb:10 took=900ms end=watchdog phase=climb ran=40s\n'
           'start=212 reset=watchdog0 fw=0.7.0 utc=2025-11-18T21:06:40Z cell=4020mV temp=21C steps=clocks:10,power:10,settings:10,card:10,fs:10,motion:10,baro:10,mag:10,humidity:10,gnss:10,radio:10,usb:10 took=840ms\n')
LEAF = os.path.join(os.path.dirname(PAGE), "leaflet")

# a unit's MCUmgr, as much as the page's upload asks: CBOR both ways, the image by its offsets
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
    if isinstance(v, bool): return bytes([0xF5 if v else 0xF4])
    if isinstance(v, int): return hd(0, v)
    if isinstance(v, bytes): return hd(2, len(v)) + v
    if isinstance(v, str): return hd(3, len(v)) + v.encode()
    if isinstance(v, list): return hd(4, len(v)) + b"".join(map(cbor_enc, v))
    return hd(5, len(v)) + b"".join(cbor_enc(k) + cbor_enc(x) for k, x in v.items())
def tlv_hash(img):
    o = int.from_bytes(img[8:10], "little") + int.from_bytes(img[12:16], "little")
    if int.from_bytes(img[o:o + 2], "little") == 0x6908: o += int.from_bytes(img[o + 2:o + 4], "little")
    end, q = o + int.from_bytes(img[o + 2:o + 4], "little"), o + 4
    while q + 4 <= end:
        t, n = int.from_bytes(img[q:q + 2], "little"), int.from_bytes(img[q + 2:q + 4], "little")
        if t == 0x10: return bytes(img[q + 4:q + 4 + n])
        q += 4 + n
MCU = {"img": bytearray(), "len": 0, "sha": b"", "n": 0}

class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, body, ctype="application/json"):
        b = body.encode() if isinstance(body, str) else body
        self.send_response(code); self.send_header("Content-Type", ctype); self.send_header("Content-Length", str(len(b)))
        self.end_headers(); self.wfile.write(b)
    def authed(self):
        if self.headers.get("X-Ham-Token") in tokens: return True
        self.send(401, '{"error":"locked"}'); return False
    def do_GET(self):
        p = urllib.parse.urlparse(self.path).path
        if p in ("/", "/index.html"): return self.send(200, open(PAGE, "rb").read(), "text/html; charset=utf-8")
        if p.startswith("/leaflet/"):
            f = os.path.join(LEAF, os.path.basename(p))
            return self.send(200, open(f, "rb").read(), "text/css" if f.endswith(".css") else "application/javascript")
        if p == "/api/challenge":
            n = secrets.token_hex(16); nonces.add(n); return self.send(200, json.dumps({"nonce": n, "set_pw": not PW_HASH}))
        if not self.authed(): return
        if p == "/api/state":
            s = json.loads(states[int((time.time() - start) * 4) % len(states)])
            s["ham"] = {"cell_v": 3.31, "charging": False, "buffer": BUFFER, "ip": ""}   # as web.c adds it
            return self.send(200, json.dumps(s))
        if p == "/api/log":
            if not BUFFER: return self.send(409, '{"error":"the buffer is off"}')
            return self.send(200, "1000,-71,8,01671201ff05...\n", "text/plain")
        if p == "/api/table": return self.send(200, json.dumps({"whole": "8" in asked, "text": TABLE if "8" in asked else ""}))
        if p == "/api/bootlog": return self.send(200, BOOTLOG if "9" in asked else "", "text/plain")
        if p == "/api/set":
            n = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query).get("number", ["0"])[0]
            if not n.isdigit() or not 1 <= int(n) <= 63: return self.send(400, '{"error":"the unit\'s number, 1-63"}')
            return self.send(200, "set = 4711\r\nkey = 74697260732D746573742D6B65792100\r\nnumber = %s\r\n" % n, "text/plain")
        self.send(404, '{"error":"no"}')
    def smp(self, f):
        """an SMP request as Ham relays it to a unit; the third upload's answer lost once, as on the air"""
        op, group, seq, cmd = f[0], f[5], f[6], f[7]
        req, _ = cbor_dec(f, 8) if len(f) > 8 else ({}, 0)
        if op != 0x0A or int.from_bytes(f[2:4], "big") != len(f) - 8: return self.send(409, '{"error":"not sent"}')
        if (group, cmd) == (1, 1):
            if req["off"] == 0: MCU.update(img=bytearray(), len=req["len"], sha=req["sha"])
            if req["off"] == len(MCU["img"]): MCU["img"] += req["data"]
            MCU["n"] += 1
            if MCU["n"] == 3: return self.send(504, '{"error":"no answer"}')
            ans = {"off": len(MCU["img"])}
            if len(MCU["img"]) == MCU["len"]:
                print("/api/smp upload", MCU["len"], "sha", "good" if hashlib.sha256(MCU["img"]).digest() == MCU["sha"] else "bad", flush=True)
        elif (group, cmd) == (1, 0):
            good = req.get("hash") == tlv_hash(MCU["img"]) and req.get("confirm") is False
            print("/api/smp test hash", "good" if good else "bad", flush=True)
            ans = {"images": [{"slot": 1, "hash": req.get("hash", b""), "pending": good}]}
        elif (group, cmd) == (0, 5):
            print("/api/smp reset", flush=True); ans = {}
        else:
            ans = {"err": {"group": group, "rc": 8}}
        body = cbor_enc(ans)
        self.send(200, bytes([0x0B, 0, len(body) >> 8, len(body) & 255, 0, group, seq, cmd]) + body, "application/octet-stream")
    def do_POST(self):
        global PW_HASH, BUFFER
        p = urllib.parse.urlparse(self.path).path
        raw = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if p == "/api/smp":
            if not self.authed(): return
            return self.smp(raw)
        form = dict(urllib.parse.parse_qsl(raw.decode()))
        if p == "/api/password":
            if PW_HASH and not self.authed(): return
            PW_HASH = form.get("sha", ""); return self.send(200, '{"ok":true}')
        if p == "/api/login":
            for n in list(nonces):
                if hashlib.sha256((n + PW_HASH).encode()).hexdigest() == form.get("answer"):
                    nonces.discard(n); t = secrets.token_hex(16); tokens.add(t)
                    return self.send(200, json.dumps({"token": t}))
            return self.send(403, '{"error":"refused"}')
        if not self.authed(): return
        if p == "/api/table":
            for i, line in enumerate(form.get("text", "").split("\n"), 1):
                if line.startswith("REC_CLIMB ") and not 0 <= int(line.split()[1]) <= 4000:
                    return self.send(422, json.dumps({"error": "line %d refused (3)" % i}))
            print(p, json.dumps(form), flush=True); return self.send(200, '{"ok":true}')
        if p == "/api/buffer":
            BUFFER = form.get("on") == "1"; return self.send(200, json.dumps({"buffer": BUFFER}))
        if p == "/api/cmd": asked.add(form.get("cmd"))
        if p == "/api/forget" and not (form.get("unit", "").isdigit() and 1 <= int(form["unit"]) <= 63):
            return self.send(400, '{"error":"the unit\'s number, 1-63"}')
        if p == "/api/recovery":
            print(p, flush=True); return self.send(200, '{"ok":true}')
        if p in ("/api/cmd", "/api/wifi", "/api/forget"):
            print(p, json.dumps({k: v for k, v in form.items() if k != "pass"}), flush=True)
            return self.send(200, '{"ok":true}')
        self.send(404, '{"error":"no"}')
    def smp(self, f):
        """an SMP request as Ham relays it to a unit; the third upload's answer lost once, as on the air"""
        op, group, seq, cmd = f[0], f[5], f[6], f[7]
        req, _ = cbor_dec(f, 8) if len(f) > 8 else ({}, 0)
        if op != 0x0A or int.from_bytes(f[2:4], "big") != len(f) - 8: return self.send(409, '{"error":"not sent"}')
        if (group, cmd) == (1, 1):
            if req["off"] == 0: MCU.update(img=bytearray(), len=req["len"], sha=req["sha"])
            if req["off"] == len(MCU["img"]): MCU["img"] += req["data"]
            MCU["n"] += 1
            if MCU["n"] == 3: return self.send(504, '{"error":"no answer"}')
            ans = {"off": len(MCU["img"])}
            if len(MCU["img"]) == MCU["len"]:
                print("/api/smp upload", MCU["len"], "sha", "good" if hashlib.sha256(MCU["img"]).digest() == MCU["sha"] else "bad", flush=True)
        elif (group, cmd) == (1, 0):
            good = req.get("hash") == tlv_hash(MCU["img"]) and req.get("confirm") is False
            print("/api/smp test hash", "good" if good else "bad", flush=True)
            ans = {"images": [{"slot": 1, "hash": req.get("hash", b""), "pending": good}]}
        elif (group, cmd) == (0, 5):
            print("/api/smp reset", flush=True); ans = {}
        else:
            ans = {"err": {"group": group, "rc": 8}}
        body = cbor_enc(ans)
        self.send(200, bytes([0x0B, 0, len(body) >> 8, len(body) & 255, 0, group, seq, cmd]) + body, "application/octet-stream")

http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), H).serve_forever()
