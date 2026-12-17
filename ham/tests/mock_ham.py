#!/usr/bin/env python3
"""NIC-Tiros — a made-up Ham for the page's test: python3 tests/mock_ham.py STATES PORT
Serves page/index.html and Ham's API as ham/README.md's page uses it — the state replayed from ham_sim's
lines (Ham's real core), the lock by a challenge (no password at first: the page has one chosen, "tiros-ham-1234" in the test), the commands and
the Wi-Fi taken and written to stdout."""
import hashlib, http.server, json, os, secrets, sys, time, urllib.parse

states = open(sys.argv[1]).read().split("\n")[:-1]
PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "page", "index.html")
PW_HASH = ""   # none yet: the page asks for one, as Ham at its first start
start, nonces, tokens = time.time(), set(), set()
asked = set()            # the commands a unit "answered": 8 its table, 9 its boot log
TABLE = "NAME baker1\nREC_CLIMB 1000\nREC_DESC 100\nAPOGEE_M 3\n"
# a unit's boot log as Ham gives it: BOOT.LOG's lines, made by NIC-SDK's tools/bootlog.py with Hamilton's names
BOOTLOG = ('start=211 reset=pin fw=0.7.0 utc=2025-11-18T18:20:00Z cell=4000mV temp=20C steps=clocks:10,power:10,settings:10,card:5:absent,fs:10,motion:10,baro:10,mag:10,humidity:10,gnss:10,radio:10,usb:10 took=900ms end=watchdog phase=climb ran=40s\n'
           'start=212 reset=watchdog0 fw=0.7.0 utc=2025-11-18T21:06:40Z cell=4020mV temp=21C steps=clocks:10,power:10,settings:10,card:10,fs:10,motion:10,baro:10,mag:10,humidity:10,gnss:10,radio:10,usb:10 took=840ms\n')
LEAF = os.path.join(os.path.dirname(PAGE), "leaflet")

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
        if p == "/api/state": return self.send(200, states[int((time.time() - start) * 4) % len(states)])
        if p == "/api/log": return self.send(200, "1000,-71,8,01671201ff05...\n", "text/plain")
        if p == "/api/table": return self.send(200, json.dumps({"whole": "8" in asked, "text": TABLE if "8" in asked else ""}))
        if p == "/api/bootlog": return self.send(200, BOOTLOG if "9" in asked else "", "text/plain")
        if p == "/api/set":
            n = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query).get("number", ["0"])[0]
            if not n.isdigit() or not 1 <= int(n) <= 63: return self.send(400, '{"error":"the unit\'s number, 1-63"}')
            return self.send(200, "set = 4711\r\nkey = 74697260732D746573742D6B65792100\r\nnumber = %s\r\n" % n, "text/plain")
        self.send(404, '{"error":"no"}')
    def do_POST(self):
        global PW_HASH
        p = urllib.parse.urlparse(self.path).path
        form = dict(urllib.parse.parse_qsl(self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()))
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
        if p == "/api/cmd": asked.add(form.get("cmd"))
        if p == "/api/forget" and not (form.get("unit", "").isdigit() and 1 <= int(form["unit"]) <= 63):
            return self.send(400, '{"error":"the unit\'s number, 1-63"}')
        if p in ("/api/cmd", "/api/wifi", "/api/forget"):
            print(p, json.dumps({k: v for k, v in form.items() if k != "pass"}), flush=True)
            return self.send(200, '{"ok":true}')
        self.send(404, '{"error":"no"}')

http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), H).serve_forever()
