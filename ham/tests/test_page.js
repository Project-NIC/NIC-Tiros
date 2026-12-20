// NIC-Tiros — Ham's page tested in Chromium against the made-up Ham (mock_ham.py): the lock,
// the field, a command, the flight, the finding, the Wi-Fi, a firmware by radio and over the cable
// (a made-up MCUboot recovery, mock_recovery.py, behind a stubbed Web Serial), a record read and
// exported.
const { chromium } = require("playwright");
const { spawn, execFileSync } = require("child_process");
const path = require("path"), fs = require("fs");
const here = __dirname, PORT = 8471;
let fails = 0, passes = 0;
const check = (ok, what) => { ok ? passes++ : (fails++, console.log("FAIL", what)); };
const crypto = require("crypto");
function mcubootImage(n) {          /* a made-up image signed as MCUboot's: its hash in its TLV */
  const body = Buffer.alloc(n, 0).map((_, i) => i * 31 + 7), hdr = Buffer.alloc(32);
  hdr.writeUInt32LE(0x96f3b83d, 0); hdr.writeUInt16LE(32, 8); hdr.writeUInt32LE(body.length, 12);
  const hash = crypto.createHash("sha256").update(Buffer.concat([hdr, body])).digest(), tlv = Buffer.alloc(40);
  tlv.writeUInt16LE(0x6907, 0); tlv.writeUInt16LE(40, 2); tlv.writeUInt16LE(0x10, 4); tlv.writeUInt16LE(32, 6); hash.copy(tlv, 8);
  return Buffer.concat([hdr, body, tlv]);
}

(async () => {
  const srv = spawn("python3", [path.join(here, "mock_ham.py"), path.join(here, "states.jsonl"), String(PORT)]);
  let out = ""; srv.stdout.on("data", d => out += d);
  await new Promise(r => setTimeout(r, 600));
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 390, height: 800 }, acceptDownloads: true });
  const errs = []; p.on("pageerror", e => errs.push(e.message));
  // Web Serial stubbed: the port's bytes to and from the made-up recovery
  const rec = spawn("python3", [path.join(here, "mock_recovery.py")]);
  let recOut = ""; rec.stderr.on("data", d => recOut += d);
  await p.exposeFunction("toRecovery", s => { rec.stdin.write(Buffer.from(s, "latin1")); });
  rec.stdout.on("data", d => p.evaluate(s => window.fromRecovery(s), d.toString("latin1")).catch(() => {}));
  await p.addInitScript(() => {
    let push;                         /* streams new at each open, as a real port's */
    const port = { close: async () => {}, open: async () => {
      port.readable = new ReadableStream({ start(c) { push = c; } });
      port.writable = new WritableStream({ write: ch => window.toRecovery(String.fromCharCode(...ch)) }); } };
    window.fromRecovery = s => { try { push.enqueue(Uint8Array.from(s, c => c.charCodeAt(0))); } catch (e) {} };
    Object.defineProperty(navigator, "serial", { value: { requestPort: async () => port, addEventListener() {} } });
  });
  try {
    await p.goto(`http://127.0.0.1:${PORT}/`);
    await p.waitForSelector("#login.on");
    check(true, "the lock first");
    // the page's SHA-256 against Python's
    for (const s of ["", "abc", "tiros-ham-1234", "x".repeat(200)]) {
      const js = await p.evaluate(s => sha256(new TextEncoder().encode(s)), s);
      const py = execFileSync("python3", ["-c", "import hashlib,sys;print(hashlib.sha256(sys.argv[1].encode()).hexdigest())", s]).toString().trim();
      check(js === py, `SHA-256 of ${s.length} characters`);
    }
    await p.waitForFunction(() => document.getElementById("ltitle").textContent.includes("Choose"));
    check(true, "the first start: a password to be chosen");
    await p.fill("#pw", "short"); await p.click("#go"); await p.waitForTimeout(300);
    check((await p.textContent("#lerr")) === "too short", "a short password refused");
    await p.fill("#pw", "tiros-ham-1234"); await p.click("#go");
    await p.waitForSelector("#field.on");
    check(true, "the password chosen and the page opened");
    await p.reload(); await p.waitForSelector("#login.on"); await p.waitForTimeout(300);
    await p.fill("#pw", "wrong-password-1"); await p.click("#go"); await p.waitForTimeout(300);
    check(await p.isVisible("#login.on") && (await p.textContent("#lerr")) === "refused", "a wrong password refused");
    await p.fill("#pw", "tiros-ham-1234"); await p.click("#go");
    await p.waitForSelector("#field.on");
    await p.waitForFunction(() => document.querySelectorAll("#units .card").length === 2, null, { timeout: 8000 });
    check(true, "two units on the field");
    check((await p.textContent("#hset")).includes("set 4711"), "the set in the bar");
    await p.click("#units .card >> text=ARM >> nth=0").catch(() => {});
    await p.click("[data-cmd='1'][data-t='255']"); await p.waitForTimeout(300);
    check(out.includes('"cmd": "1"') && out.includes('"target": "255"'), "ARM all sent");
    // STOP needs a hold: a short press sends nothing — ten of them, the cards drawn anew meanwhile,
    // and nothing a second after the last
    const before = out.length;
    for (let i = 0; i < 10; i++) {
      await p.locator("#units [data-cmd='4']").first().hover();
      await p.mouse.down(); await p.waitForTimeout(200); await p.mouse.up(); await p.waitForTimeout(170);
    }
    await p.waitForTimeout(1300);
    check(out.length === before, "STOP not sent on a touch");
    // a unit forgotten: a touch does nothing, a hold of a second asks Ham
    await p.locator("#units [data-forget]").first().hover();
    await p.mouse.down(); await p.waitForTimeout(200); await p.mouse.up(); await p.waitForTimeout(1300);
    check(!out.includes("/api/forget"), "a unit not forgotten on a touch");
    await p.locator("#units [data-forget]").first().hover();
    await p.mouse.down(); await p.waitForTimeout(1300); await p.mouse.up(); await p.waitForTimeout(300);
    check(out.includes('/api/forget {"unit": "1"}'), "a unit forgotten after a hold");
    await p.screenshot({ path: path.join(here, "page-field.png") });
    // the flight: unit 1 climbs after 10 s of the replay
    await p.click("nav [data-v='flight']");
    await p.waitForFunction(() => +document.getElementById("fh").textContent > 50, null, { timeout: 20000 });
    const h = +(await p.textContent("#fh")), v = +(await p.textContent("#fv"));
    console.log(`  in flight: ${h} m, ${v} m/s`);
    check(h > 50 && Math.abs(v) < 200, "the height and the speed shown");
    await p.waitForFunction(() => document.getElementById("fev").textContent.includes("launched"), null, { timeout: 5000 });
    check(true, "the launch among the events");
    await p.screenshot({ path: path.join(here, "page-flight.png") });
    // the finding
    await p.click("nav [data-v='find']"); await p.waitForTimeout(700);
    check(/N, .* E/.test(await p.textContent("#dfix")), "the last fix shown");
    check(/^(geo:|https:\/\/maps\.apple)/.test(await p.getAttribute("#maps", "href")), "open in maps leads to the phone's map");
    // the map: OpenStreetMap's tiles stubbed, the track and the last fix drawn
    const wmsAsked = [];
    await p.route(/tile\.openstreetmap\.org|cuzk\.cz/, r => { if (/WMS/i.test(r.request().url())) wmsAsked.push(r.request().url()); r.fulfill({ status: 200, contentType: "image/png", body: Buffer.alloc(0) }); });
    await p.click("#m2");
    await p.waitForSelector("#map.leaflet-container", { timeout: 8000 });
    await p.waitForTimeout(1200);
    check(await p.$$eval("#map path.leaflet-interactive", e => e.length) >= 2, "the map: the track and the last fix");
    check((await p.textContent("#map .leaflet-control-attribution")).startsWith("Leaflet") && !(await p.$("#map .leaflet-control-attribution svg")), "the attribution: the name alone");
    await p.screenshot({ path: path.join(here, "page-map.png") });
    await p.hover("#map .leaflet-control-layers"); await p.click("text=ČÚZK orthophoto"); await p.click("text=ČÚZK cadastre"); await p.waitForTimeout(800);
    check(wmsAsked.some(u => /ORTOFOTO\/MapServer\/WMSServer.*REQUEST=GetMap.*CRS=EPSG%3A3857/i.test(u)), "the orthophoto asked of ČÚZK's WMS, in Web Mercator");
    check(wmsAsked.some(u => /wms\.asp.*LAYERS=KN.*TRANSPARENT=true/i.test(u)), "the cadastre over it, transparent");
    await p.click("text=ČÚZK ZABAGED"); await p.click("text=ČÚZK contours (close up)"); await p.waitForTimeout(800);
    check(wmsAsked.some(u => /ZABAGED_POLOHOPIS.*LAYERS=6%2C5%2C9%2C2%2C.*%2C78&/i.test(u)), "ZABAGED's planimetry, the few layers chosen");
    check(wmsAsked.some(u => /ZABAGED_VRSTEVNICE.*LAYERS=0.*TRANSPARENT=true/i.test(u)), "ZABAGED's contours over it");
    await p.click("#m1");
    // a unit's table and boot log
    await p.click("nav [data-v='field']"); await p.waitForTimeout(600);
    await p.click("#units [data-unit='1']");
    await p.waitForSelector("#unit.on");
    await p.click("#uread");
    await p.waitForFunction(() => document.getElementById("utab").value.includes("REC_CLIMB"), null, { timeout: 5000 });
    check(out.includes('"cmd": "8"') && out.includes('"target": "1"'), "TABLE_GET sent, the table read");
    await p.fill("#utab", "NAME baker1\nREC_CLIMB 9000\n"); await p.click("#usend"); await p.waitForTimeout(300);
    check((await p.textContent("#ures")).includes("line 2 refused"), "a value out of range refused, its line named");
    await p.fill("#utab", "NAME baker1\nREC_CLIMB 800"); await p.click("#usend"); await p.waitForTimeout(300);
    check(out.includes('/api/table {"target": "1", "text": "NAME baker1\\nREC_CLIMB 800\\n"}'), "the table sent whole, its last line ended");
    p.once("dialog", d => d.accept("launch")); await p.click("#ukeep");
    await p.fill("#utab", "NAME other\n"); await p.selectOption("#ukept", "launch");
    check((await p.inputValue("#utab")) === "NAME baker1\nREC_CLIMB 800", "a table kept by the browser and taken back");
    // a unit's firmware by SMP through Ham: a made-up image signed as MCUboot's, its hash in its TLV
    {
      await p.setInputFiles("#fwfile", { name: "zephyr.signed.bin", mimeType: "application/octet-stream", buffer: mcubootImage(1000) });
      await p.click("#fwsend");
      await p.waitForFunction(() => /^sent|error|not /.test(document.getElementById("fwres").textContent), null, { timeout: 15000 });
      check((await p.textContent("#fwres")).startsWith("sent"), "the firmware sent: " + await p.textContent("#fwres"));
      check(out.includes("/api/smp upload 1072 sha good"), "the image whole, a lost answer asked again, its SHA-256 good");
      check(out.includes("/api/smp test hash good") && out.includes("/api/smp reset"), "marked for a test by its TLV's hash, restarted");
    }
    await p.click("#ulogget");
    await p.waitForFunction(() => document.getElementById("ulog").textContent.includes("start=211"), null, { timeout: 5000 });
    check((await p.textContent("#ulog")).includes("card:5:absent") && (await p.textContent("#ulog")).includes("end=watchdog phase=climb") && (await p.$$("#ulog .bl")).length === 2, "the boot log's two lines: a card absent, a run the watchdog ended in the climb");
    await p.screenshot({ path: path.join(here, "page-unit.png") });
    // Ham's Wi-Fi
    await p.click("nav [data-v='unitv']");
    await p.fill("#ssid", "my phone"); await p.fill("#wpass", "secret-pass"); await p.click("#wifi"); await p.waitForTimeout(300);
    check(out.includes('/api/wifi {"ssid": "my phone"}') && !out.includes("secret-pass"), "the network given (the password not logged)");
    await p.fill("#snum", "7");
    const [ds] = await Promise.all([p.waitForEvent("download"), p.click("#setdl")]);
    check(/^set = 4711\r\nkey = [0-9A-F]{32}\r\nnumber = 7\r\n$/.test(fs.readFileSync(await ds.path(), "utf8")), "TIROS.SET for unit 7");
    check((await p.textContent("#hcell")).startsWith("Ham's cell 3.31 V"), "Ham's own cell shown");
    check(!(await p.isChecked("#buf")) && await p.isDisabled("#logdl"), "the buffer off at first, nothing to download");
    await p.click("#buf"); await p.waitForFunction(() => !document.getElementById("logdl").disabled, null, { timeout: 3000 });
    const [dlog] = await Promise.all([p.waitForEvent("download"), p.click("#logdl")]);
    check(fs.readFileSync(await dlog.path(), "utf8").startsWith("1000,-71,8,"), "the buffer switched on and its lines downloaded with the token");
    // Ham's own firmware: Ham restarted into its recovery, the image sent over the cable
    p.once("dialog", d => d.accept()); await p.click("#crec"); await p.waitForTimeout(300);
    check(out.includes("/api/recovery") && (await p.textContent("#crecres")).startsWith("Ham waits"), "Ham asked to restart into its recovery");
    const img = mcubootImage(5000), sha = crypto.createHash("sha256").update(img).digest("hex");
    await p.setInputFiles("#cfile", { name: "ham.signed.bin", mimeType: "application/octet-stream", buffer: img });
    await p.click("#csend");
    await p.waitForFunction(() => /^sent|error|no |not |the upload/.test(document.getElementById("cres").textContent), null, { timeout: 15000 });
    check((await p.textContent("#cres")).startsWith("sent"), "the firmware sent over the cable: " + await p.textContent("#cres"));
    check(recOut.includes(`recovery upload ${img.length} sha256 ${sha}`) && recOut.includes("recovery reset"),
      "the recovery took the image whole, byte for byte, and restarted");
    check(!/too long|too big|crc bad|does not read/.test(recOut), "every line and frame as MCUboot reads them: " + recOut.trim());
    recOut = ""; await p.click("#cleave");
    await p.waitForFunction(() => /^restarted|error|no |not /.test(document.getElementById("cres").textContent), null, { timeout: 5000 });
    check((await p.textContent("#cres")).startsWith("restarted") && recOut.includes("recovery reset") && !recOut.includes("upload"),
      "the recovery left without a firmware");
    // a record: Hamilton's made-up flight written by NIC-SDK's writer, read in the page
    await p.click("nav [data-v='record']");
    await p.setInputFiles("#rfile", path.join(here, "S00042T01.MUFT"));
    await p.waitForFunction(() => document.querySelectorAll("#chans .chip").length > 0, null, { timeout: 10000 });
    const info = await p.textContent("#rinfo");
    console.log("  " + info);
    check(/80\.0 s/.test(info) && /1000 Hz/.test(info) && /800 fixes/.test(info), "the record: 80 s at 1 kHz, 800 fixes");
    const chips = await p.$$eval("#chans .chip", c => c.map(x => x.textContent));
    check(chips.includes("ACC z") && chips.includes("PRESS") && chips.includes("GYRO x"), "its channels by the groups' names");
    await p.click("#chans >> text=PRESS");       /* a second unit, on its own scale */
    const [dl] = await Promise.all([p.waitForEvent("download"), p.click("#csv")]);
    const csv = fs.readFileSync(await dl.path(), "utf8").split("\n");
    const cols = csv[0].split(",");
    check(cols[0] === "t_s" && cols.includes("ACC z [g]") && csv.length > 80000, "the CSV of the whole window, the channels shown");
    const pa = +csv[1].split(",")[cols.indexOf("PRESS [Pa]")];
    check(Math.abs(pa - 101325) < 1, `the pressure on the pad in the CSV (${pa})`);
    const [dg] = await Promise.all([p.waitForEvent("download"), p.click("#gpx")]);
    const gpx = fs.readFileSync(await dg.path(), "utf8");
    check((gpx.match(/<trkpt/g) || []).length === 800, "the GPX: 800 points");
    await p.click("[data-z='tx+']"); await p.click("[data-z='tx+']");
    check((await p.textContent("#rwin")).includes("30.000 … 50.000"), "zoomed twice about the middle");
    await p.screenshot({ path: path.join(here, "page-record.png") });
    // the same flight in a room of 1200 blocks: five files on one time line, the same values
    const five = fs.readdirSync(here).filter(n => /^S00043T01[A-Z]?\.MUFT$/.test(n)).map(n => path.join(here, n));
    await p.setInputFiles("#rfile", five);
    await p.waitForFunction(() => /^5 files/.test(document.querySelector("#rinfo").textContent), null, { timeout: 10000 });
    const info5 = await p.textContent("#rinfo");
    console.log("  " + info5);
    check(/80\.0 s/.test(info5) && /4 events/.test(info5) && /1000 Hz/.test(info5), "a full room's five files: 80 s on one time line, 4 events");
    const [d5] = await Promise.all([p.waitForEvent("download"), p.click("#csv")]);
    const csv5 = fs.readFileSync(await d5.path(), "utf8").split("\n"), c5 = csv5[0].split(",");
    const z1 = csv.slice(1).map(l => l.split(",")[cols.indexOf("ACC z [g]")]), z5 = csv5.slice(1).map(l => l.split(",")[c5.indexOf("ACC z [g]")]);
    check(z1.length === z5.length && z1.every((v, i) => v === z5[i]), "the five files' ACC z the one file's, step by step");
    check(errs.length === 0, "no script errors: " + errs.join("; "));
    check(await p.evaluate(() => document.documentElement.scrollWidth) <= 390, "no sideways scroll at a phone's width");
  } catch (e) { fails++; console.log("FAIL", e.message); }
  await b.close(); srv.kill(); rec.kill();
  console.log(`${passes} passed, ${fails} failed`);
  process.exit(fails ? 1 : 0);
})();
