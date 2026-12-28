/* Music Box v2.2.1 - the page, used as a person would: node tests/web_test.js [stock.fwsc]   (needs puppeteer-core and Chrome) */
const pp = require("puppeteer-core"), fs = require("fs"), http = require("http"), path = require("path"), os = require("os");
const root = path.join(__dirname, "../web/dist"), dl = fs.mkdtempSync(path.join(os.tmpdir(), "mb-"));
let bad = 0; const ok = (c, t) => { if (!c) bad++; console.log(c ? "ok  " : "FAIL", t); }, wait = (ms) => new Promise((r) => setTimeout(r, ms));
(async () => {
  const sv = http.createServer((q, r) => { r.setHeader("content-type", "text/html"); r.end(fs.readFileSync(path.join(root, "index.html"))); }).listen(8123);
  const b = await pp.launch({ executablePath: process.env.CHROME || "/usr/bin/google-chrome", headless: "new", args: ["--no-sandbox"] }), p = await b.newPage(), errs = [];
  p.on("pageerror", (e) => errs.push(e.message)); p.on("console", (m) => { if (m.type() === "error" && !/Failed to load resource/.test(m.text())) errs.push(m.text()); if (m.type() === "warn" || m.type() === "warning") errs.push(m.text()); });
  const cdp = await p.createCDPSession(); await cdp.send("Browser.setDownloadBehavior", { behavior: "allow", downloadPath: dl });
  /* a second core plays the FM-1 on the other end of a MIDI cable */
  await p.evaluateOnNewDocument(() => { navigator.requestMIDIAccess = async () => window.fakeMidi ||= (() => { const i = { name: "Music Box FM-1", onmidimessage: null }, o = { name: "Music Box FM-1", sent: [], send(d) { this.sent.push([...d]); window.unitGets?.([...d]); } }; window.fakeIn = i; return { inputs: new Map([["a", i]]), outputs: new Map([["a", o]]) }; })(); });
  await p.setViewport({ width: 1280, height: 900 }); await p.goto("http://localhost:8123/"); await wait(800);
  const draft = () => p.evaluate(() => { const s = atob(localStorage.getItem("musicbox.draft")), d = [...s].map((c) => c.charCodeAt(0)).slice(5), len = d[1] + 1, pins = []; for (let i = 0; i < len; i++) { const o = 73 + 4 * i; pins.push((d[o] | d[o + 1] << 7 | d[o + 2] << 14 | d[o + 3] << 21) >>> 0); } return { len, tex: d[3], spb: d[2], bpm: d[4] | d[5] << 7, tune: d.slice(46, 73), pins, name: String.fromCharCode(...d.slice(6, 46)).replace(/\0.*/s, "") }; });
  const txt = (s) => p.$eval(s, (e) => e.textContent), count = (s) => s.pins.reduce((a, w) => a + w.toString(2).replace(/0/g, "").length, 0);
  let s0 = await draft(); ok(s0.name === "Fur Elise" && count(s0) === 110, "opens on Für Elise"); ok(!/\*/.test(await txt("#save")), "and it is not marked as changed");
  { const v = fs.readFileSync(path.join(__dirname, "../firmware/core/mb.h"), "utf8").match(/MB_VERSION "([^"]+)"/)[1]; ok(await txt("#ver") === "v" + v, "the page shows the firmware's own version, " + await txt("#ver")); }
  ok(await p.$eval(".by", (e) => e.textContent.trim()) === "Made with <3 by tecgirl" && await p.$eval(".by a", (e) => e.href) === "https://tecgirl.me/", "the byline, and its link");
  /* the lid: a click opens it, and pins nothing; then it is out of the way */
  await p.click("#cyl"); await wait(200); ok(!/\*/.test(await txt("#save")) && count(await draft()) === 110, "a click on the shut lid opens it, and adds no pin");
  { await p.click("#presets li:nth-child(7) button"); await wait(300); const f = await p.$eval("#name", (e) => [e.value, e.scrollWidth <= e.clientWidth && e.scrollHeight <= e.clientHeight]); ok(f[0] === "Dance of the Sugar Plum Fairy" && f[1], "the longest name shows whole"); await p.click("#presets li:nth-child(1) button"); await wait(300); await p.evaluate(() => scrollTo(0, 0)); }
  /* sound */
  await p.click("#play"); await wait(1500); ok(await txt("#play") === "Stop", "Play turns to Stop"); ok(errs.length === 0, "sound runs in the worklet " + errs); await p.click("#play"); await wait(200);
  ok(await txt("#roomv") === "31", "Room starts at 31"); await p.evaluate(() => { const a = document.querySelector("#room"); a.value = 127; a.dispatchEvent(new Event("input")); }); await wait(200); ok(await txt("#roomv") === "100", "and goes to 100");
  /* the cylinder: a click pins, a second click unpins */
  await p.click("#rew"); await wait(150); const r = await (await p.$("#cyl")).boundingBox();
  await p.mouse.click(r.x + r.width * .25, r.y + r.height * .4); await wait(200); let s1 = await draft(); ok(Math.abs(count(s1) - 110) === 1, "a click on the cylinder changes one pin");
  await p.mouse.click(r.x + r.width * .25, r.y + r.height * .4); await wait(200); ok(JSON.stringify((await draft()).pins) === JSON.stringify(s0.pins), "the same click again puts it back");
  /* grid: draw, phrase copy and paste, undo, redo */
  await p.click("#fresh"); await wait(200); await p.click("#fresh"); await wait(900); ok((await draft()).name === "New Tune", "New tune, after asking about the changes");
  const g = async () => (await p.$("#grid")).boundingBox(); let q = await g(); const cw = (q.width - 46) / 64, at = (s, t) => [q.x + 46 + (s + .5) * cw, q.y + 22 + (26 - t + .5) * 17];
  for (const [s, t] of [[0, 14], [2, 16], [4, 18]]) { await p.mouse.click(...at(s, t)); await wait(60); }
  await wait(150); ok(count(await draft()) === 3, "three clicks, three pins");
  await p.mouse.move(...at(20, 5)); await p.mouse.down(); await p.mouse.move(...at(25, 5), { steps: 12 }); await p.mouse.up(); await wait(200); ok(count(await draft()) === 9, "a drag draws six more");
  await p.click("#tsel"); q = await g(); await p.mouse.move(...at(0, 10)); await p.mouse.down(); await p.mouse.move(...at(4, 10), { steps: 5 }); await p.mouse.up(); await p.click("#copy"); q = await g();
  await p.keyboard.down("Shift"); await p.mouse.click(...at(8, 10)); await p.keyboard.up("Shift"); await p.click("#paste"); await wait(200); let s2 = await draft(); ok(s2.pins[8] === 1 << 14 && s2.pins[10] === 1 << 16 && s2.pins[12] === 1 << 18, "a phrase copied from step 1, pasted at step 9");
  await p.click("#undo"); await wait(150); ok(count(await draft()) === 9, "Undo"); await p.click("#redo"); await wait(150); ok(count(await draft()) === 12, "Redo");
  await p.click("#tup"); await wait(150); let s3 = await draft(); ok(s3.tune.filter((n, i) => n !== s2.tune[i]).length === 1, "one tooth up a semitone");
  await p.evaluate(() => { const l = document.querySelector("#len"); l.value = 20; l.dispatchEvent(new Event("input")); }); await wait(200); ok((await draft()).len === 20, "length 20"); await p.screenshot({ path: "/tmp/mb/short.png" });
  await p.evaluate(() => { const l = document.querySelector("#len"); l.value = 128; l.dispatchEvent(new Event("input")); }); await wait(200); let s4 = await draft(); ok(s4.len === 128 && s4.pins[22] === 1 << 5, "length 128, and what fell off is back");
  await p.click("#tex button:nth-child(4)"); await wait(200); ok((await draft()).tex === 3, "Harp-Aeolian"); await p.screenshot({ path: "/tmp/mb/long.png" });
  /* save, and find it after a reload */
  await p.focus("#name"); await p.$eval("#name", (e) => e.select()); await p.keyboard.type("Robin's Tune"); await p.keyboard.press("Enter"); await wait(150); await p.click("#save"); await wait(300); ok((await txt("#yours")).includes("Robin's Tune"), "Save puts it under Yours");
  const kept = await draft(); await p.reload(); await wait(900); ok((await txt("#yours")).includes("Robin's Tune") && JSON.stringify(await draft()) === JSON.stringify(kept) && !/\*/.test(await txt("#save")), "it is all there after a reload");
  /* files */
  await p.click("#xmid"); await p.click("#xbox"); await wait(500); const mids = fs.readdirSync(dl); ok(mids.includes("Robins Tune.mid") && mids.includes("Robins Tune.musicbox.json"), "MIDI and tune file saved: " + mids);
  await p.click("#presets li:nth-child(2) button"); await wait(200); ok((await draft()).name === "Canon in D", "a preset from the tune sheet");
  await (await p.$("#fmid")).uploadFile(path.join(dl, "Robins Tune.mid")); await wait(400); ok(/of 12 notes fit/.test(await txt("#msum")), "MIDI import: " + await txt("#msum")); await p.screenshot({ path: "/tmp/mb/import.png" });
  await p.click("#mgo"); await wait(400); let s5 = await draft(); const heard = (s) => s.pins.slice(0, 26).map((w) => s.tune.filter((_, t) => w >>> t & 1).join()).join("|"); ok(s5.spb && count(s5) === 12, "pinned, " + count(s5) + " pins");
  await (await p.$("#fbox")).uploadFile(path.join(dl, "Robins Tune.musicbox.json")); await wait(400); ok(heard(await draft()) === heard(kept), "the tune file opens the same");
  await p.select("#turns", "1"); await p.click("#xwav"); for (let i = 0; i < 60 && !fs.readdirSync(dl).some((f) => f.endsWith(".wav")); i++) await wait(500); const wav = fs.readdirSync(dl).find((f) => f.endsWith(".wav")); await wait(300); ok(wav && fs.statSync(path.join(dl, wav)).size > 1e6, "WAV saved");
  /* the FM-1's panel: the arpeggiator, SEL held in EDIT, knobs */
  await p.click("#karp"); await wait(300); ok(await p.$eval("#karp", (e) => e.getAttribute("aria-pressed")) === "true", "the arpeggiator's page"); await p.keyboard.down("KeyZ"); await p.keyboard.down("KeyC"); await wait(600); await (await p.$("#panel")).screenshot({ path: "/tmp/mb/panel.png" }); await p.keyboard.up("KeyZ"); await p.keyboard.up("KeyC");
  await p.click("#kteeth"); await wait(200); const bpm = (await draft()).bpm; await p.focus("#knobs .knob:nth-child(1)"); await p.keyboard.press("ArrowUp"); await wait(200); ok((await draft()).bpm === bpm + 1, "KNOB1 turns the tempo"); await p.focus("#kl .knob:nth-child(1)"); await p.keyboard.press("ArrowDown"); ok(await txt("#volv") === "77%", "MASTER turns the volume");
  { const k = await p.$$("#kb div"), press = async (n) => { const r = await k[n].boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height * .3); await p.mouse.down(); await wait(120); await p.mouse.up(); await wait(200); }, B = (n) => p.$$eval("#btns button, #octs button", (b, n) => b.find((x) => x.textContent.startsWith(n)).scrollIntoView({ block: "center" }), n);
    const click = async (n) => { await B(n); const h = await p.evaluateHandle((n) => [...document.querySelectorAll("#btns button, #octs button")].find((x) => x.textContent.startsWith(n)), n); const r = await h.boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height / 2); await p.mouse.down(); await wait(90); await p.mouse.up(); await wait(200); };
    const at = async () => { const d = await draft(), c = d.pins.map((w) => d.tune.filter((_, t) => w >>> t & 1)); return c; };
    await click("EDIT"); const was = await at(); await press(1); const one = await at(); await click("OCT+"); await press(1); const two = await at(), flat = (x) => x.flat().sort((a, b) => a - b).join(), add = (x, y) => { const l = x.flat(); for (const n of y.flat()) l.splice(l.indexOf(n), 1); return l.join(); };
    ok(add(one, was) === "54" && add(two, one) === "66", "the first sharp key pins F♯3, and F♯4 after OCT+: " + add(one, was) + ", " + add(two, one)); await press(1); await click("OCT−"); await press(1); ok(flat(await at()) === flat(was), "and the same keys take them out again"); await click("HOME"); }
  { const k = await p.$$("#kb div"); for (const i of [1, 26]) { const r = await k[i].boundingBox(); await p.mouse.move(r.x + r.width / 2, r.y + r.height / 2); await p.mouse.down(); await wait(120); ok(await k[i].evaluate((e) => e.classList.contains("down")), `key ${i + 1} is under the pointer`); await p.mouse.up(); } }
  /* a cable */
  await p.click("#lk"); await wait(200); await p.evaluate(() => { const say = (b) => window.fakeIn.onmidimessage({ data: Uint8Array.from([0xF0, ...b, 0xF7]) }); window.unitGets = (d) => { if (d[4] === 2) { window.unitSong = d; say([0x7D, 0x4D, 0x42, 3, 0x7F, 0]); } if (d[4] === 1) say(window.unitSong.slice(1, -1)); }; say([0x7D, 0x4D, 0x42, 5, 0, 0, 0, 49, 48, 48, 18, ...Array(18).fill(0)]); }); await wait(100); ok(/Connected to Music Box 1.0.0/.test(await txt("#lksay")), await txt("#lksay"));
  const sent = heard(await draft()); await p.click("#lkput"); await wait(200); ok(/^Sent/.test(await txt("#lksay")), "a tune sent"); await p.click("#presets li:nth-child(4) button"); await wait(100); await p.click("#presets li:nth-child(4) button"); await wait(300); await p.click("#lkget"); await wait(300); ok(heard(await draft()) === sent, "and fetched back the same");
  /* the installer refuses what is not a package */
  /* the installer: nothing to find when the page carries its firmware; a wrong file never replaces it */
  ok(/no firmware in it yet/.test(await txt("#fwis")) && await p.$eval("#fwgo", (e) => e.disabled), "a page without firmware says so");
  await p.$eval("#fwback", (e) => { e.open = true; }); fs.writeFileSync(path.join(dl, "x.fwsc"), Buffer.alloc(5000, 7)); await (await p.$("#fw")).uploadFile(path.join(dl, "x.fwsc")); await wait(300); await p.click("#fwok"); ok(await p.$eval("#fwgo", (e) => e.disabled) && /not a sound/.test(await txt("#fwsay")), "a wrong file: " + await txt("#fwsay"));
  if (process.argv[2]) {
    await (await p.$("#fw")).uploadFile(process.argv[2]); await wait(500); ok(!await p.$eval("#fwgo", (e) => e.disabled), "a real package: " + await txt("#fwsay") + " Button: " + await txt("#fwgo"));
    const page = fs.readFileSync(path.join(root, "index.html"), "utf8").replace('<script type="application/octet-stream" id="wasm">', '<script type="application/octet-stream" id="firmware">' + fs.readFileSync(process.argv[2]).toString("base64") + "</script>\n$&"), q = await b.newPage(), sv2 = http.createServer((_, r) => { r.setHeader("content-type", "text/html"); r.end(page); }).listen(8124);
    await q.goto("http://localhost:8124/"); await wait(900); ok(/already in this page/.test(await q.$eval("#fwis", (e) => e.textContent)) && await q.$eval("#fwgo", (e) => e.disabled), "a page carrying a package has it ready, and waits for the tick");
    await q.click("#fwok"); ok(!await q.$eval("#fwgo", (e) => e.disabled), "ticked: Install, with no file chosen");
    await q.$eval("#fwback", (e) => { e.open = true; }); await (await q.$("#fw")).uploadFile(path.join(dl, "x.fwsc")); await wait(300); ok(!await q.$eval("#fwgo", (e) => e.disabled) && /will not be used/.test(await q.$eval("#fwsay", (e) => e.textContent)), "a wrong file there: the page's own stays"); await q.close(); sv2.close(); await p.bringToFront();
  }
  for (const w of [360, 720, 1280]) { await p.setViewport({ width: w, height: 800 }); await wait(250); ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `no sideways scroll at ${w}`); }
  ok(!errs.length, "no errors on the page " + errs.join(" | ")); await b.close(); sv.close(); console.log(bad ? `FAILED: ${bad}` : "PASSED"); process.exit(bad ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
