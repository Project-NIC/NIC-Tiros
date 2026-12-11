// NIC-Tiros — the setting-up page over Bluetooth, tested with a Ham made up in the browser
// (navigator.bluetooth stubbed): the writes in their order, the password's answer, the address read.
const { chromium } = require("playwright");
const { execFileSync } = require("child_process");
const path = require("path");
let fails = 0, passes = 0;
const check = (ok, what) => { ok ? passes++ : (fails++, console.log("FAIL", what)); };

(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 390, height: 800 } });
  const errs = []; p.on("pageerror", e => errs.push(e.message));
  await p.addInitScript(() => {
    const dec = v => new TextDecoder().decode(v);
    window.ble = { writes: [], reads: 0, filters: null };
    const chr = n => ({
      readValue: async () => { ble.reads++; return new TextEncoder().encode(n === "01" ? "0123456789abcdef0123456789abcdef" : (ble.reads > 3 ? "172.20.10.5 ham.local" : "- ham.local")); },
      writeValueWithResponse: async v => { ble.writes.push([n, dec(v)]); },
    });
    navigator.bluetooth = { requestDevice: async o => { ble.filters = o; return { name: "Ham 4711",
      gatt: { connect: async () => ({ getPrimaryService: async () => ({ getCharacteristic: async u => chr(u.slice(6, 8)) }) }), disconnect: () => {} } }; } };
  });
  await p.goto("file://" + path.join(__dirname, "..", "page", "setup.html"));
  await p.fill("#ssid", "my phone"); await p.fill("#pass", "hotspot-pass"); await p.fill("#pw", "tiros-ham-1234");
  await p.click("#go");
  await p.waitForFunction(() => document.getElementById("out").textContent.includes("on your network"), null, { timeout: 15000 });
  const ble = await p.evaluate(() => window.ble);
  const want = execFileSync("python3", ["-c", "import hashlib;n='0123456789abcdef0123456789abcdef';print(hashlib.sha256((n+hashlib.sha256(b'tiros-ham-1234').hexdigest()).encode()).hexdigest())"]).toString().trim();
  check(ble.filters.optionalServices[0] === "7f1a0000-6e69-4354-8972-6f7348616d00", "Ham's service asked for");
  check(JSON.stringify(ble.writes.map(w => w[0])) === '["02","03","04","05"]', "the answer, the name, the password, apply — in order");
  check(ble.writes[0][1] === want, "the answer: SHA-256 of the nonce and the password's SHA-256");
  check(ble.writes[1][1] === "my phone" && ble.writes[2][1] === "hotspot-pass", "the network given");
  check((await p.textContent("#out")).includes("172.20.10.5"), "Ham's address read back");
  check(await p.inputValue("#pass") === "", "the password cleared");
  check(errs.length === 0, "no script errors: " + errs.join("; "));
  await p.screenshot({ path: path.join(__dirname, "page-setup.png") });
  // a browser without Web Bluetooth
  const q = await b.newPage(); await q.goto("file://" + path.join(__dirname, "..", "page", "setup.html"));
  check(await q.isVisible("#nobt") && await q.isDisabled("#go"), "no Web Bluetooth: told, the button off");
  await b.close();
  console.log(`${passes} passed, ${fails} failed`);
  process.exit(fails ? 1 : 0);
})();
