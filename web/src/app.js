/* Music Box v3.1.0 - the page */
const $ = (id) => document.getElementById(id);
const el = (t, p = {}, ...k) => { const e = document.createElement(t); for (const a in p) a in e ? e[a] = p[a] : e.setAttribute(a, p[a]); e.append(...k); return e; };
const store = { get(k) { try { return localStorage.getItem("musicbox." + k); } catch { return null; } }, set(k, v) { try { localStorage.setItem("musicbox." + k, v); } catch { /* a private window */ } } };
const b64 = (u) => { let s = ""; for (const x of u) s += String.fromCharCode(x); return btoa(s); };
const unb64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
const sx = (...b) => Engine.send({ t: "sx", d: Uint8Array.from([...HEAD, ...b]) });
const clampN = (v, a, b) => Math.max(a, Math.min(b, v));

const TEXTURE = [["Single comb", "One comb, one pluck a pin"], ["Mandolin", "Teeth in unison, singing"], ["Pianoforte", "A loud comb and a soft one"], ["Harp-Aeolian", "A second comb, an octave up"], ["Zither", "A tissue roll on the teeth"]];
const NP = PRESETS.length, NUSER = 24, SONG_BYTES = 3660;   /* (588 up to 2.2, when a tune had one turn) */
/* the presets' names up to 1.5, when a name had 23 characters */
const WERE = { "Blue Danube": "The Blue Danube", "Kleine Nachtmusik": "Eine kleine Nachtmusik", "Sugar Plum Fairy": "Dance of the Sugar Plum Fairy", "Brahms Lullaby": "Brahms' Lullaby" };

/* ---------------------------------------------------------------- state --- */
let song = null, frameNow = null, st = null, par = new Uint8Array(18), users = null, undoS = [], redoS = [], travelling = false, lastEdit = 0, lastSlot = -1;
let turnV = 0, follow = true;             /* the turn in the grid; it goes along with the music until another is chosen */
let tooth = 12, cur = { s: 0, t: 12 }, sel = null, clip = null, selecting = false;
const plucked = Array(TEETH).fill(0), seen = Array(TEETH).fill(-1);
let posAt = 0, pos = 0;

function onState(m) {
  if (m.st) {
    const was = st;
    st = m.st;
    posAt = performance.now(); pos = st[0] + st[1] / 2147483648;
    for (let t = 0; t < TEETH; t++) { if (st[16 + t] !== seen[t]) { if (seen[t] >= 0) plucked[t] = posAt; seen[t] = st[16 + t]; } }
    if (!was || was[2] !== st[2]) { $("play").textContent = st[2] ? "Stop" : "Play"; }
    if (!was || was[3] !== st[3] || was[4] !== st[4]) lists();
    if (!was || was[7] !== st[7] || was[8] !== st[8]) lights();
    if (!was || was[5] !== st[5]) keysMode();
  }
  if (m.fb) lcd(m.fb);
  if (m.song) newSong(m.song);
  if (m.par) { par = m.par; showPar(); store.set("par", b64(par)); }
  if (m.users) { users = m.users; store.set("tunes", b64(users)); lists(); }
  if (m.md) midiOut(m.md);
}

function newSong(frame) {
  const s = readSong(frame), slot = st ? st[3] : 0;
  if (slot !== lastSlot) { turnV = 0; follow = true; undoS = carry ? [carry] : []; redoS = []; sel = null; carry = null; }
  else if (frameNow && !travelling) {
    const only = song && s.pins.join() === song.pins.join() && s.tune.join() === song.tune.join(), now = Date.now();   /* a slider's drag is one change */
    if (!(only && now - lastEdit < 700)) undoS.push(frameNow);
    if (undoS.length > 200) undoS.shift();
    lastEdit = now; redoS = [];
  }
  travelling = false; lastSlot = slot; frameNow = frame; song = s;
  cur.s = Math.min(cur.s, s.pins.length - 1); turnV = Math.min(turnV, s.turns - 1);
  if (sel && sel[1] >= s.pins.length) sel = null;
  store.set("draft", b64(frame)); store.set("slot", slot); store.set("presets", NP);
  showSong(); sizeGrid(); drawGrid(); showTurns();
}
const put = (s) => Engine.send({ t: "sx", d: writeSong(s) });
const edit = (fn) => { const s = structuredClone(song); fn(s); put(s); };
function travel(from, to) { if (!from.length) return; to.push(frameNow); travelling = true; const f = from.pop(); if (b64(f) === b64(frameNow)) travelling = false; Engine.send({ t: "sx", d: f }); }

function showSong() {
  $("bpm").value = song.bpm; $("bpmv").textContent = song.bpm + " bpm";
  $("len").value = song.len; const sec = song.pins.length * 60 / (song.bpm * song.spb);
  $("lenv").textContent = `${song.len} · ${sec < 100 ? sec.toFixed(sec < 10 ? 1 : 0) + " s" : Math.floor(sec / 60) + ":" + String(Math.round(sec % 60)).padStart(2, "0")}`;
  if (document.activeElement !== $("name")) { $("name").value = title(); fitName(); }
  $("spb").value = song.spb;
  [...$("tex").children].forEach((b, i) => b.setAttribute("aria-pressed", i === song.tex));
  $("tname").textContent = `Tooth ${tooth + 1}: ${noteName(song.tune[tooth])}`;
  $("undo").disabled = !undoS.length; $("redo").disabled = !redoS.length;
}
/* the name's field is as wide as the name; where the window is too narrow for that, the name goes on to a second line */
function fitName() { const n = $("name"); n.style.width = `calc(${Math.max(20, n.value.length + 1)}ch + 26px)`; n.style.height = "auto"; n.style.height = n.scrollHeight + 2 + "px"; }
addEventListener("resize", fitName); document.fonts?.ready.then(fitName);
const title = () => { const p = st && st[3] < NP ? PRESETS[st[3]] : null; return p && p.name === song.name ? p.title : song.name; };

/* ---------------------------------------------------------------- the cylinder --- */
const cyl = $("cyl"), cylC = cyl.getContext("2d"); let C = cylC;
const PHI = 0.87, METAL = [["#4a2905", "#c98d2c", "#fff0bd"], ["#5b2416", "#d47f58", "#ffe4d2"], ["#432a0c", "#b9893a", "#ffecb8"], ["#3b404b", "#a8b2bd", "#fbfdff"], ["#4c330b", "#c49c48", "#fff4ce"]];
let W = 0, H = 0, hover = null, turned = 0;
/* the same sum as mb_pin_hand in the core: what is late to the ear looks late */
const hand = (s, t) => { let x = Math.imul(s * TEETH + t + 1, 2654435761); x ^= x >>> 15; x = Math.imul(x, 2246822519); x ^= x >>> 13; return x & 0x3FFFFFFF; };
/* The movement is laid out as a real one is (after Reuge's own drawing of a 72 and the photographs of 18 to 144 note ones):
   on one brass bedplate, the spring's barrel upright at the left, driving the toothed wheel on the cylinder's end; the governor
   in front of the barrel, its worm and fan off the same wheel; the stop lever; the comb under its screws; a bracket at the right.
   The box is tipped back 15 degrees, its top edge away. A place in it: x across, y down the bedplate toward us, z up from the
   floor. pt gives where that is on the screen, and how much nearer (larger) */
const TILT = 15 * Math.PI / 180, ST = Math.sin(TILT), CT = Math.cos(TILT), SP = Math.sin(PHI), CP = Math.cos(PHI);
const geo = () => {
  const n = song.len, L = W * .338, R = H * .225 * (0.36 + 0.64 * (n - 20) / 108), yt = H * .212, zt = H * .185;   /* the teeth's tips stay put; the cylinder grows away from them */
  return { n, L, X0: W * .082, tw: 2 * L / TEETH, R, yt, zt, zp: H * .03, yc: yt - R * SP, zc: zt - R * CP, D: Math.max(1.25 * W + H * .2, 2.7 * H), dth: 2 * Math.PI / n, long: H * .185 };
};
const pt = (g, x, y, z) => { const s = g.D / (g.D - z * CT - y * ST); return [W / 2 + x * s, H / 2 + (y * CT - z * ST) * s, s]; };
const on = (g, u, a, r = g.R) => pt(g, g.X0 + u, g.yc + r * Math.sin(a), g.zc + r * Math.cos(a));
const tooth3 = (g, u, y) => pt(g, g.X0 + u, g.yt + y, g.zt - y * .06);
const poly = (ps, c) => { C.beginPath(); ps.forEach((p, i) => i ? C.lineTo(p[0], p[1]) : C.moveTo(p[0], p[1])); C.closePath(); if (c) { C.fillStyle = c; C.fill(); } };
const rgb = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
const SKIN = METAL.map(([d, b, h]) => { const st = [[0, d], [.13, b], [.27, h], [.42, b], [.72, b], [1.001, d]].map(([v, c]) => [v, rgb(c)]); return Array.from({ length: 128 }, (_, i) => { const v = (Math.sin(-Math.PI / 2 + (i + .5) * Math.PI / 128) + 1) / 2, k = st.findIndex((x) => x[0] > v), [v0, c0] = st[k - 1], [v1, c1] = st[k], f = (v - v0) / (v1 - v0); return `rgb(${c0.map((x, j) => Math.round(x + (c1[j] - x) * f))})`; }); });
const disc = (g, x, y, z, r, n = 40) => Array.from({ length: n }, (_, i) => pt(g, x + r * Math.cos(i * 2 * Math.PI / n), y + r * Math.sin(i * 2 * Math.PI / n), z));
const across = (p, q, cs) => { const gr = C.createLinearGradient(p[0], p[1], q[0], q[1]); cs.forEach((c, i) => gr.addColorStop(i / (cs.length - 1), c)); return gr; };
const BRASSY = ["#f9e6ae", "#d8a548", "#a9752a", "#e2b55c", "#8f5f1f"], STEELY = ["#f5f8fa", "#b4bec6", "#7d8892", "#ccd4da", "#66717b"];
/* an upright round of metal, from height z0 to z1, its top polished */
function drum(g, x, y, z0, z1, r, top = BRASSY, side = ["#6f4a16", "#e5bb66", "#a06d25", "#573810"]) {
  const l = pt(g, x - r, y, z1), q = pt(g, x + r, y, z1), c = across(l, q, side), n = Math.max(2, Math.round((z1 - z0) / 3));
  for (let i = 0; i <= n; i++) poly(disc(g, x, y, z0 + (z1 - z0) * i / n, r), c);
  poly(disc(g, x, y, z1, r), across(pt(g, x - r * .7, y - r * .7, z1), pt(g, x + r * .7, y + r * .7, z1), top)); C.strokeStyle = "rgb(255 240 200/.5)"; C.lineWidth = .8; C.stroke();
}
function screw(g, x, y, z, r, a) {
  poly(disc(g, x + r * .15, y + r * .25, z, r * 1.12, 24), "rgb(10 6 3/.45)"); drum(g, x, y, z, z + r * .35, r, STEELY, ["#59636d", "#dfe5e9", "#59636d"]);
  const p = pt(g, x - r * .92 * Math.cos(a), y - r * .92 * Math.sin(a), z + r * .35), q = pt(g, x + r * .92 * Math.cos(a), y + r * .92 * Math.sin(a), z + r * .35);
  C.strokeStyle = "#2c3237"; C.lineWidth = Math.max(1, r * .24); C.beginPath(); C.moveTo(p[0], p[1]); C.lineTo(q[0], q[1]); C.stroke();
}
const turnTo = (a) => ((a - (TILT - Math.PI / 2)) % (2 * Math.PI) + 2 * Math.PI) % (2 * Math.PI) + TILT - Math.PI / 2;
/* a toothed wheel seen from its edge, on a shaft that runs across: from x0 to x1, its middle at (y, z) */
function edge(g, x0, x1, y, z, r, teeth, a, hue = 41) {
  const A0 = TILT - Math.PI / 2, at = (x, k, q = r) => pt(g, x, y + q * Math.sin(k), z + q * Math.cos(k)), w = Math.PI / teeth;
  poly([...Array(17)].map((_, i) => at(x0, A0 + i * Math.PI / 16, r * .96)).concat([...Array(17)].map((_, i) => at(x1, A0 + Math.PI - i * Math.PI / 16, r * .96))), hue ? "#5e3d10" : "#444c53");
  for (let i = 0; i < teeth; i++) { const k = turnTo(a + i * 2 * w); if (k > A0 + Math.PI - w) continue; const v = Math.cos(k - TILT); poly([at(x0, k), at(x1, k), at(x1, k + w), at(x0, k + w)], `hsl(${hue || 205} ${hue ? 66 : 8}% ${(hue ? 32 : 40) + 38 * v}%)`); }
}
/* a shaft: across the plate, or toward us */
const rodX = (g, x0, x1, y, z, r) => { const p = pt(g, x0, y, z), q = pt(g, x1, y, z); C.fillStyle = across([0, p[1] - r], [0, p[1] + r], ["#f4f7f9", "#98a3ac", "#4d565e"]); C.fillRect(p[0], p[1] - r, q[0] - p[0], 2 * r); };
const rodY = (g, x, y0, y1, z, r) => { const p = pt(g, x, y0, z), q = pt(g, x, y1, z); poly([[p[0] - r, p[1]], [p[0] + r, p[1]], [q[0] + r, q[1]], [q[0] - r, q[1]]], across([p[0] - r, 0], [p[0] + r, 0], ["#6a757f", "#f4f7f9", "#59636c"])); };
/* a flat plate of metal with a cut edge we can see: pts [x, y] at height z, t thick */
function slab(g, pts, z, t, top, side) { const lo = pts.map(([x, y]) => pt(g, x, y, z - t)), hi = pts.map(([x, y]) => pt(g, x, y, z)); poly(lo, side); for (let i = 0; i < pts.length; i++) { const j = (i + 1) % pts.length; poly([lo[i], lo[j], hi[j], hi[i]], side); } poly(hi, top); }
const rounded = (x0, y0, x1, y1, r) => [[x1 - r, y0 + r, -1], [x1 - r, y1 - r, 0], [x0 + r, y1 - r, 1], [x0 + r, y0 + r, 2]].flatMap(([x, y, q]) => [0, 1, 2, 3, 4].map((i) => [x + r * Math.cos((q + i / 4) * Math.PI / 2), y + r * Math.sin((q + i / 4) * Math.PI / 2)]));
/* how far everything has turned since the page opened; it never jumps when the tune comes round */
let spin = 0, spinAt = 0;
const BX = () => -W * .378, BR = () => Math.min(H * .172, W * .082);
function barrel(g) {                      /* turned by its spring: the great wheel round its foot, the housing, and on top the ratchet that holds the winding */
  const x = BX(), y = -H * .035, b = BR(), a = -spin * 2 / 3, zg = g.zp + H * .035, zh = H * .17;
  poly(disc(g, x + b * .1, y + b * .2, g.zp + 1, b * 1.24), "rgb(20 10 2/.38)");
  const N = 60, rim = (z, c) => { const o = []; for (let i = 0; i < N * 4; i++) { const k = a + (i - .5) * Math.PI / (2 * N), q = b * 1.17 * (i % 4 > 1 ? .945 : 1); o.push(pt(g, x + q * Math.cos(k), y + q * Math.sin(k), z)); } poly(o, c); };
  rim(zg - H * .014, "#553709"); rim(zg - H * .006, "#7c531a"); rim(zg, across(pt(g, x - b, y - b, zg), pt(g, x + b, y + b, zg), BRASSY));
  drum(g, x, y, zg, zh, b); drum(g, x, y, zh, zh + H * .008, b * .86);
  for (let i = 0; i < 3; i++) { const k = a + i * 2 * Math.PI / 3; poly(disc(g, x + b * .73 * Math.cos(k), y + b * .73 * Math.sin(k), zh + H * .008, b * .055, 16), "#3f290b"); }
  const z = zh + H * .016, rr = b * .56, o = [];
  for (let i = 0; i < 22; i++) { const k = i * 2 * Math.PI / 22; o.push(pt(g, x + rr * Math.cos(k), y + rr * Math.sin(k), z), pt(g, x + rr * .86 * Math.cos(k + .03), y + rr * .86 * Math.sin(k + .03), z)); }
  poly(o.map(([X, Y]) => [X + 1.5, Y + 3]), "rgb(30 16 4/.5)"); poly(o, across(pt(g, x - rr, y - rr, z), pt(g, x + rr, y + rr, z), STEELY)); C.strokeStyle = "rgb(40 46 52/.5)"; C.lineWidth = .7; C.stroke();
  slab(g, [[x + b * .30, y - b * .88], [x + b * .42, y - b * .90], [x + b * .50, y - b * .60], [x + b * .34, y - b * .46]], z + 2, 2, "#c9d2d8", "#59636c"); screw(g, x + b * .37, y - b * .80, z + 2, b * .085, .6);
  drum(g, x, y, z, z + H * .012, b * .20); const q = b * .10; slab(g, [[x - q, y - q], [x + q, y - q], [x + q, y + q], [x - q, y + q]], z + H * .035, H * .024, "#e9eef1", "#808b94");
}
function governor(g) {
  const x0 = BX(), H1 = H * .01, zs = H * .088, ys = H * .205, xl = x0 - W * .012, xr = g.X0 - g.L - W * .012, f = spin * 80;
  /* its cock, a casting screwed to the plate */
  slab(g, [[x0 - W * .058, ys + H * .015], [x0 - W * .045, ys - H * .012], [x0 + W * .035, ys - H * .012], [x0 + W * .055, ys + H * .03], [x0 + W * .055, ys + H * .165], [x0 + W * .02, ys + H * .185], [x0 - W * .058, ys + H * .185]], H * .062, H * .032, across(pt(g, x0 - W * .06, ys, 0), pt(g, x0 + W * .06, ys + H * .2, 0), BRASSY), "#5c3d10");
  screw(g, x0 + W * .036, ys + H * .055, H * .062, H * .0165, .5); screw(g, x0 + W * .036, ys + H * .135, H * .062, H * .0165, 1.9);
  /* off the wheel on the cylinder's end: a pinion, its shaft, and the wheel that turns the worm */
  rodX(g, xl - W * .012, xr, ys, zs, Math.max(1.6, H * .006)); edge(g, xr - W * .013, xr, ys, zs, H * .030, 12, -spin * 4); edge(g, xl - W * .006, xl + W * .006, ys, zs, H * .042, 20, -spin * 4);
  /* the worm, its thread always running along it, and the fan it spins */
  const zw = zs + H * .046, y0 = ys - H * .05, y1 = ys + H * .062, rw = Math.max(2.4, H * .0105), y2 = ys + H * .165;
  rodY(g, xl, y0 - H * .012, y2, zw, Math.max(1.2, H * .004)); rodY(g, xl, y0, y1, zw, rw * .8);
  const p = pt(g, xl, y0, zw), q = pt(g, xl, y1, zw), T = 9; C.lineWidth = Math.max(1, H * .0042); C.strokeStyle = "#39424a";
  for (let i = 0; i < T; i++) { const k = (((i + f / (2 * Math.PI)) % T) + T) % T / T, Y = p[1] + (q[1] - p[1]) * k; C.beginPath(); C.moveTo(p[0] - rw, Y - rw * .35); C.lineTo(p[0] + rw, Y + rw * .35); C.stroke(); }
  for (const y of [y0 - H * .014, y2]) slab(g, [[xl - W * .008, y - H * .009], [xl + W * .008, y - H * .009], [xl + W * .008, y + H * .009], [xl - W * .008, y + H * .009]], zw + H1, H * .06, "#e0b45e", "#6b4715");
  const v = Math.cos(f), fw = Math.max(1.5, Math.abs(v) * W * .021), a = pt(g, xl, y1 + H * .018, zw + H1), b = pt(g, xl, y2 - H * .02, zw + H1), lit = Math.round(62 + 26 * Math.sin(f));
  C.fillStyle = `hsl(44 58% ${lit}%/.93)`; C.fillRect(a[0] - fw, a[1], fw * 2, b[1] - a[1]); C.strokeStyle = "rgb(70 44 10/.6)"; C.lineWidth = .8; C.strokeRect(a[0] - fw, a[1], fw * 2, b[1] - a[1]); rodY(g, xl, y1 + H * .018, y2 - H * .02, zw + H1, Math.max(1, H * .003));
}
function lever(g) {                       /* start and stop: a blade of steel past the end of the comb and off the front of the plate */
  const x = g.X0 - g.L - W * .020, w = W * .0062, o = [[-1.0, .232], [.2, .222], [1.0, .25], [1.9, .272], [1.1, .30], [1.1, .41], [.6, .455], [-.6, .455], [-1.1, .40], [-1.0, .30]].map(([a, b]) => [x + a * w, b * H + H * .02]);
  poly(o.map(([a, b]) => pt(g, a + 4, b + 5, H * .07)), "rgb(20 10 2/.35)"); slab(g, o, H * .115, 3, across(pt(g, x - w, 0, H * .115), pt(g, x + w, 0, H * .115), ["#8d98a1", "#f3f6f8", "#9aa5ae"]), "#4d565e");
}
const ahead = () => st && st[2] ? pos + Math.min(0.08, (performance.now() - posAt) / 1000) * song.bpm * song.spb / 60 : st ? st[0] : 0;
/* the case: walnut, grown once for each size of the window */
const wood = document.createElement("canvas");
function grow() {
  const w = wood.width = Math.max(1, Math.round(W)), h = wood.height = Math.max(1, Math.round(H)), c = wood.getContext("2d"), im = c.createImageData(w, h), d = im.data;
  let r = 7; const rnd = () => ((r = r * 16807 % 2147483647) / 2147483647), pore = Float32Array.from({ length: h }, () => rnd() * .16);
  for (let y = 0, o = 0; y < h; y++) for (let x = 0; x < w; x++, o += 4) {
    const v = y * .034 + 1.1 * Math.sin(x * .0042 + 1) + .5 * Math.sin(x * .011 + y * .004) + .10 * Math.sin(x * .05 + y * .02), k = v + .9 * Math.exp(-(((x - w * .72) / 190) ** 2) - ((y - h * .22) / 60) ** 2) * 3;
    const ring = (k * 1.15 % 1 + 1) % 1, g = .24 + .42 * ring * ring + .13 * Math.sin(k * 23) + pore[(y + Math.round(3 * Math.sin(x * .013))) % h | 0] * (.4 + .6 * Math.sin(x * .021 + y) ** 2) + rnd() * .05;
    d[o] = 38 + 108 * g; d[o + 1] = 23 + 70 * g; d[o + 2] = 14 + 42 * g; d[o + 3] = 255;
  }
  c.putImageData(im, 0, 0);
}

const box = document.createElement("canvas");
function buildCase() {                    /* what never moves is drawn once for each size of the window */
  const g = geo(), d = Math.min(2, devicePixelRatio || 1), keep = C; box.width = Math.round(W * d); box.height = Math.round(H * d); box.of = W + "x" + H;
  C = box.getContext("2d"); C.setTransform(d, 0, 0, d, 0, 0);
  /* the case: its rim at the picture's edge, walls going down, and the floor */
  C.drawImage(wood, 0, 0, W, H);
  const bw = W * .457, bh = H * .428, f0 = pt(g, -bw, -bh, 0), f1 = pt(g, bw, -bh, 0), f2 = pt(g, bw, bh, 0), f3 = pt(g, -bw, bh, 0);
  let gr = C.createLinearGradient(0, 0, 0, f0[1]); gr.addColorStop(0, "rgb(255 220 170/.16)"); gr.addColorStop(1, "rgb(8 4 2/.42)"); poly([[0, 0], [W, 0], f1, f0], gr);
  poly([[0, 0], f0, f3, [0, H]], "rgb(8 4 2/.58)"); poly([[W, 0], f1, f2, [W, H]], "rgb(8 4 2/.34)");
  C.save(); poly([f0, f1, f2, f3]); C.clip(); C.drawImage(wood, f3[0], f0[1], f2[0] - f3[0], f2[1] - f0[1]);
  gr = C.createLinearGradient(0, f0[1], 0, H * .8); gr.addColorStop(0, "rgb(8 4 2/.66)"); gr.addColorStop(.3, "rgb(8 4 2/.40)"); gr.addColorStop(1, "rgb(8 4 2/.72)"); C.fillStyle = gr; C.fillRect(0, 0, W, H); C.restore();
  C.strokeStyle = "rgb(0 0 0/.55)"; C.lineWidth = 2; C.beginPath(); C.moveTo(0, 0); C.lineTo(f0[0], f0[1]); C.lineTo(f1[0], f1[1]); C.lineTo(W, 0); C.moveTo(f0[0], f0[1]); C.lineTo(f3[0], f3[1]); C.moveTo(f1[0], f1[1]); C.lineTo(f2[0], f2[1]); C.stroke();
  C.fillStyle = "rgb(255 224 176/.30)"; C.fillRect(0, 0, W, 2);
  const px = W * .447, y0 = -H * .292, y1 = H * .468, z = g.zp;
  C.save(); C.shadowColor = "rgb(0 0 0/.7)"; C.shadowBlur = 16 * d; C.shadowOffsetY = 8 * d; poly(rounded(-px, y0, px, y1, H * .03).map(([x, y]) => pt(g, x, y, z)), "#7a5117"); C.restore();
  slab(g, rounded(-px, y0, px, y1, H * .03), z, H * .03, across(pt(g, -px, y0, z), pt(g, px * .7, y1, z), ["#efd08a", "#c99840", "#b07c2e", "#d8ab53", "#a87429", "#c6943d"]), "#5e3e12");
  C.save(); poly(rounded(-px, y0, px, y1, H * .03).map(([x, y]) => pt(g, x, y, z))); C.clip(); for (let y = 0; y < H; y += 2) { C.fillStyle = `rgb(${y * 7 % 5 > 2 ? "255 240 200" : "70 40 5"}/${.03 + .035 * (y * 13 % 7) / 7})`; C.fillRect(0, y, W, 1); } C.restore();   /* brushed along its length */
  for (const [x, y] of [[-px + H * .035, y1 - H * .04], [px - H * .035, y1 - H * .04]]) { poly(disc(g, x, y, z, H * .014, 24), "#3a250b"); poly(disc(g, x, y + H * .003, z, H * .009, 24), "#1c1107"); }
  C = keep;
}
/* the page opens as the FM-1 does: the lid, shut, then back on its hinges, by the same sum as lid_draw in the core */
const lidC = document.createElement("canvas"), still = matchMedia("(prefers-reduced-motion:reduce)");
let lidAt = still.matches ? -1 : 0;      /* 0 not begun, -1 open */
const openLid = () => { if (lidAt >= 0) { lidAt = -1; Engine.send({ t: "open" }); } };
function buildLid() {
  const d = Math.min(2, devicePixelRatio || 1), c = lidC.getContext("2d", (lidC.width = Math.round(W * d), lidC.height = Math.round(H * d), undefined)), q = H * .06, brass = c.createLinearGradient(0, 0, W * .6, H); lidC.of = W + "x" + H;
  c.setTransform(d, 0, 0, d, 0, 0); c.save(); c.translate(W, H); c.rotate(Math.PI); c.drawImage(wood, 0, 0, W, H); c.restore();
  let gr = c.createLinearGradient(0, 0, 0, H); gr.addColorStop(0, "rgb(255 220 170/.20)"); gr.addColorStop(1, "rgb(8 4 2/.16)"); c.fillStyle = gr; c.fillRect(0, 0, W, H);
  ["#f6dc98", "#c48f39", "#f0cd80", "#a87429", "#e2b55c"].forEach((x, i) => brass.addColorStop(i / 4, x));
  c.lineWidth = 2.5; c.strokeStyle = "rgb(10 5 2/.6)"; c.beginPath(); c.roundRect(q + 1, q + 1.5, W - 2 * q, H - 2 * q, 8); c.stroke(); c.strokeStyle = brass; c.beginPath(); c.roundRect(q, q, W - 2 * q, H - 2 * q, 8); c.stroke();
  c.lineWidth = 1; c.beginPath(); c.roundRect(q + 7, q + 7, W - 2 * q - 14, H - 2 * q - 14, 5); c.stroke();
  const fs = Math.min(H * .30, W * .19); c.font = `600 ${fs}px "Grenze Gotisch", serif`; c.textAlign = "center"; c.textBaseline = "middle"; c.fillStyle = "rgb(10 5 2/.7)"; c.fillText("Music Box", W / 2 + 2, H * .47 + 2.5); c.fillStyle = brass; c.fillText("Music Box", W / 2, H * .47); c.font = `300 ${Math.max(11, fs * .13)}px "DM Mono", monospace`; c.fillStyle = "rgb(10 5 2/.7)"; c.fillText($("ver").textContent, W / 2 + 1, H * .47 + fs * .62 + 1); c.fillStyle = "#f6dc98"; c.fillText($("ver").textContent, W / 2, H * .47 + fs * .62);
  const y = H * .84, r = H * .032; c.fillStyle = "rgb(10 5 2/.5)"; c.beginPath(); c.arc(W / 2 + 1.5, y + 2, r, 0, 7); c.fill(); c.fillStyle = brass; c.beginPath(); c.arc(W / 2, y, r, 0, 7); c.fill(); c.fillStyle = "#1a0d05"; c.beginPath(); c.arc(W / 2, y - r * .2, r * .28, 0, 7); c.fill(); c.fillRect(W / 2 - r * .11, y - r * .1, r * .22, r * .66);
}
function drawLid() {
  if (lidAt < 0) return;
  if (lidC.of !== W + "x" + H) buildLid();
  const t = performance.now() - (lidAt ||= performance.now()), k = clampN((t - 900) / 1600, 0, 1); if (k >= 1) { lidAt = -1; return; }
  const a = 1.5 * k * k * (3 - 2 * k), s = Math.sin(a), c = Math.cos(a), D = H * 2.17, d = lidC.width / W, at = (v) => { const m = D / (D - v * s); return [H / 2 + (v * c - H / 2) * m, m]; }, [end, me] = at(H), rim = H * .055 * s * me;
  C.fillStyle = `rgb(8 4 2/${.8 * (1 - k)})`; C.fillRect(0, 0, W, H);
  if (end > -rim) {
    const w = W * me, gr = C.createLinearGradient(0, end + rim, 0, end + rim + H * .2); gr.addColorStop(0, `rgb(8 4 2/${.75 * Math.min(1, 3 * s)})`); gr.addColorStop(1, "rgb(8 4 2/0)"); C.fillStyle = gr; C.fillRect(0, end + rim, W, H * .2);
    for (let y = 0; y < end; y++) { const inv = (Y) => D * Y / (D * c + (Y - H / 2) * s), v0 = inv(y), v1 = Math.min(H, inv(y + 1)), m = D / (D - v0 * s); if (v0 >= H) break; C.drawImage(lidC, 0, v0 * d, lidC.width, Math.max(1, (v1 - v0) * d), W / 2 - W * m / 2, y, W * m, 1.6); }
    C.fillStyle = `rgb(255 214 160/${.22 * s})`; C.fillRect(0, 0, W, end);
    C.drawImage(wood, 0, H * .4, W, H * .055, W / 2 - w / 2, end, w, rim + .5); C.fillStyle = "rgb(255 206 150/.22)"; C.fillRect(0, end, W, rim); C.fillStyle = "rgb(255 226 180/.7)"; C.fillRect(0, end, W, 1.5);
  }
}
function drawCyl() {
  if (!song || !W) return;
  if (box.of !== W + "x" + H) buildCase();
  const g = geo(), { n, L, tw, R, dth, long } = g, now = performance.now(), M = METAL[song.tex], p = ahead(), A0 = TILT - Math.PI / 2;
  const seg = (a, c, w = 1) => { const q = on(g, -L, a), r = on(g, L, a); C.strokeStyle = c; C.lineWidth = w; C.beginPath(); C.moveTo(q[0], q[1]); C.lineTo(r[0], r[1]); C.stroke(); };
  const ring = (u, c, w) => { C.strokeStyle = c; C.lineWidth = w; C.beginPath(); for (let i = 0; i <= 18; i++) { const q = on(g, u, A0 + i * Math.PI / 18); if (i) C.lineTo(q[0], q[1]); else C.moveTo(q[0], q[1]); } C.stroke(); };
  C.clearRect(0, 0, W, H);
  let gr;
  C.save(); C.beginPath(); C.roundRect(0, 0, W, H, 12); C.clip(); C.drawImage(box, 0, 0, W, H);
  { let d = p - spinAt; spinAt = p; const all = song.pins.length; if (d < -all / 2) d += all; else if (d > all / 2) d -= all; spin += d * dth; }
  barrel(g);
  /* the shadow the cylinder throws on them, its arbor, and the bed plate in front */
  { const y0 = pt(g, 0, g.yc - R, g.zc)[1] - 34, y1 = pt(g, 0, g.yt, 20)[1] + 30, l = pt(g, g.X0 - L, g.yc, g.zc), v = pt(g, g.X0 + L, g.yc, g.zc); gr = C.createLinearGradient(0, y0, 0, y1); gr.addColorStop(0, "rgb(5 2 1/0)"); gr.addColorStop(.35, "rgb(24 12 2/.42)"); gr.addColorStop(.85, "rgb(24 12 2/.5)"); gr.addColorStop(1, "rgb(5 2 1/0)"); C.fillStyle = gr; C.fillRect(l[0], y0, v[0] - l[0], y1 - y0); }
  /* the arbor, the bracket that carries its far end, and the wheel on the near one */
  const xe = g.X0 + L, xb = xe + W * .022, m0 = Math.max(2, R * .13);
  slab(g, rounded(xb - W * .008, g.yc - H * .135, xb + W * .018, g.yc + H * .135, H * .012), H * .066, H * .036, across(pt(g, xb, g.yc - H * .13, 0), pt(g, xb, g.yc + H * .13, 0), BRASSY), "#5c3d10");
  screw(g, xb + W * .005, g.yc - H * .108, H * .066, H * .016, .7); screw(g, xb + W * .005, g.yc + H * .108, H * .066, H * .016, 2.2);
  rodX(g, xe, xb + W * .01, g.yc, g.zc, m0); slab(g, [[xb - W * .003, g.yc - H * .035], [xb + W * .010, g.yc - H * .035], [xb + W * .010, g.yc + H * .035], [xb - W * .003, g.yc + H * .035]], g.zc + H * .03, H * .05, "#e6bd6a", "#6b4715");
  rodX(g, BX() + BR() * .9, g.X0 - L, g.yc, g.zc, m0); edge(g, g.X0 - L - W * .0215, g.X0 - L - W * .0085, g.yc, g.zc, R * 1.02 + 2, 40, -spin);
  /* the cylinder: strips of light from top to foot */
  for (let i = 0; i < 128; i++) { const a0 = A0 + i * Math.PI / 128, a1 = Math.min(A0 + Math.PI, a0 + Math.PI / 128 * 2.2); poly([on(g, -L, a0), on(g, L, a0), on(g, L, a1), on(g, -L, a1)], SKIN[song.tex][i]); }
  ring(-L, "rgb(255 236 190/.5)", 1.5); ring(L, "rgb(40 20 0/.5)", 1.5);
  if (song.tex === 1) for (let t = 3; t < TEETH; t += 3) ring(-L + t * tw, "rgb(70 20 10/.35)", 1);
  if (song.tex === 2) ring(-L + 9 * tw, "rgb(40 20 0/.75)", 3);
  /* what is on it */
  const k0 = Math.ceil((PHI - TILT - 1.5) / dth), k1 = Math.floor((PHI - TILT + 1.5) / dth), base = Math.floor(p), fr = p - base, all = song.pins.length;
  /* as a turn ends the cylinder moves along by a little, and the next one's pins, a little to the side till then, come under the teeth */
  const lap = Math.floor(p / n), left = (lap + 1) * n - p, along = lap + (left < 1.5 ? 1 - left / 1.5 : 0);
  const pw = Math.max(3, Math.min(9, tw * .42)), ph = Math.max(2.5, Math.min(6, R * dth * .55));
  for (let k = k0 - 1; k <= k1 + 1; k++) {
    const a = PHI - (k - fr) * dth; if (a < TILT - 1.5 || a > TILT + 1.5) continue;
    const s = ((base + k) % all + all) % all, aside = song.turns > 1 ? (Math.floor((base + k) / n) - along) * tw * .5 : 0, z = Math.cos(a - TILT), bits = song.pins[s];
    if (sel && s >= sel[0] && s <= sel[1]) poly([on(g, -L, a - dth / 2), on(g, L, a - dth / 2), on(g, L, a + dth / 2), on(g, -L, a + dth / 2)], "rgb(20 150 140/.35)");
    if (s % n === 0) seg(a, "rgb(255 250 230/.75)"); else if (s % song.spb === 0) seg(a, `rgb(50 20 0/${.28 * z})`);
    for (let t = 0; t < TEETH; t++) {
      if (!(bits >>> t & 1)) continue;
      const hd = hand(s, t), old = par[17] / 127, high = 1 + old * .45 * ((hd >> 10 & 1023) / 511.5 - 1);
      const q = on(g, -L + (t + .5) * tw + aside + old * tw * .10 * ((hd >> 20) / 511.5 - 1), a - old * .55 * dth * (hd & 1023) / 1023, R + 4 * high);
      const h = Math.max(1.5, (ph * z + 1) * high) * q[2], hot = k === 0 && st && st[2] && fr < .6;
      const soft = song.tex === 2 && t < 9 ? .65 : 1, parts = song.tex === 1 ? [[-.32, .9], [-.11, .3], [.11, -.3], [.32, -.9]] : [[0, 0]];
      for (const [dx, dy] of parts) {
        const w = (song.tex === 1 ? pw * .42 : pw) * soft * q[2], X = q[0] + dx * tw - w / 2, Y = q[1] + dy * ph * z;
        C.fillStyle = `rgb(40 14 0/${.55 * z})`; C.fillRect(X + 1, Y + h * .4, w, h);
        C.fillStyle = hot ? "#46d3c5" : `hsl(42 90% ${52 + 44 * z}%)`; C.fillRect(X, Y - h / 2, w, h);
      }
    }
  }
  if (hover && hover.on) { const a = PHI - hover.k * dth, h = Math.max(dth / 2, 5 / R), u = -L + hover.t * tw; poly([on(g, u + 1, a - h), on(g, u + tw - 1, a - h), on(g, u + tw - 1, a + h), on(g, u + 1, a + h)]); C.strokeStyle = "#46d3c5"; C.lineWidth = 2; C.stroke(); }
  governor(g);
  /* the comb: each tooth from its tip under the pins to the steel, and the steel screwed to its block */
  const T = (u, y) => tooth3(g, u, y), root = (t) => long * (.58 - .28 * t / 27), e0 = -L - tw * .1, e1 = L + tw * .1, at = (u, y, z) => pt(g, g.X0 + u, g.yt + y, z);
  poly([T(e0, long * .3), T(e1, long * .2), at(e1, long + H * .012, g.zp), at(e0, long + H * .012, g.zp)], "rgb(20 10 2/.45)");
  poly([T(e0, long), T(e1, long), at(e1, long, g.zp), at(e0, long, g.zp)], "#96682a");
  for (let t = 0; t < TEETH; t++) {
    const since = now - plucked[t], rg = plucked[t] && since < 700 ? Math.exp(-since / 200) : 0, dy = rg * 4 * Math.sin(since / 9), y1 = root(t + .5) + 2;
    const gap = song.tex === 2 && t < 9 ? -tw * .16 : 0, u = -L + t * tw + tw * .10 + gap, w = tw * .80, q0 = T(u, y1), q1 = T(u + w, y1);
    gr = C.createLinearGradient(q0[0], 0, q1[0], 0); gr.addColorStop(0, "#f3f7f9"); gr.addColorStop(.6, "#aab5bd"); gr.addColorStop(1, "#6a7580");
    poly([T(u + w * .26, 4 + dy), T(u + w * .74, 4 + dy), T(u + w * .80, 12 + dy), T(u + w, 20 + dy), q1, q0, T(u, 20 + dy), T(u + w * .20, 12 + dy)], gr);
    if (rg > .02) { C.globalAlpha = Math.min(1, rg * 1.3); C.fillStyle = "#46d3c5"; C.fill(); C.globalAlpha = 1; }
    if (song.tex === 3) poly([T(u + w * .30, 1 + dy), T(u + w * .70, 1 + dy), T(u + w * .70, long * .26), T(u + w * .30, long * .26)], rg > .02 ? "#46d3c5" : "#e8b956");
  }
  poly([T(e0, root(0)), T(e1, root(27)), T(e1, long), T(e0, long)], across(T(0, root(27)), T(0, long), ["#c3ccd3", "#9aa6af", "#b6c0c8", "#87939d"])); C.strokeStyle = "rgb(255 255 255/.5)"; C.lineWidth = 1; C.beginPath(); { const q = T(e0, root(0)), v = T(e1, root(27)); C.moveTo(q[0], q[1]); C.lineTo(v[0], v[1]); } C.stroke();
  if (song.tex === 2) { const u = -L + 9 * tw - tw * .08; poly([T(u - 1, root(9)), T(u + 1.5, root(9)), T(u + 1.5, long), T(u - 1, long)], "#39424a"); }   /* two combs */
  [.7, 2.0, .1, 2.6, .5].forEach((a, i) => { const f = (i + .5) / 5, u = -L + 2 * L * f; screw(g, g.X0 + u, g.yt + long * (.835 - .10 * f), g.zt - long * .05, H * .0175, a); });
  if (song.tex === 4) { const q = T(-L - 8, long * .27), r = T(L + 8, long * .27), v = C.createLinearGradient(0, q[1] - 6, 0, q[1] + 6); v.addColorStop(0, "#fff"); v.addColorStop(1, "#dcae9f"); C.strokeStyle = v; C.lineWidth = Math.max(6, H * .022); C.lineCap = "round"; C.beginPath(); C.moveTo(q[0], q[1]); C.lineTo(r[0], r[1]); C.stroke(); C.lineCap = "butt"; }
  lever(g);
  /* the name, engraved on the plate, and the notes on the comb */
  const f0 = at(0, long, g.zp)[1], f1 = pt(g, 0, H * .468, g.zp)[1]; C.textAlign = "center"; C.textBaseline = "middle"; const eng = (px) => { C.font = `600 ${px}px "Grenze Gotisch", serif`; }, fs = clampN((f1 - f0) * .66, 11, 27); eng(fs); const name = title() + (song.turns > 1 ? `, turn ${lap % song.turns + 1} of ${song.turns}` : ""); { const w = C.measureText(name).width; if (w > 2 * L) eng(fs * 2 * L / w); }
  C.fillStyle = "rgb(255 238 190/.7)"; C.fillText(name, W / 2 + g.X0, (f0 + f1) / 2 + 2); C.fillStyle = "#3a250b"; C.fillText(name, W / 2 + g.X0, (f0 + f1) / 2 + 1);
  if (tw > 24) { C.font = '400 10.5px "DM Mono", monospace'; C.fillStyle = "#20272c"; for (let t = 0; t < TEETH; t++) { const q = T(-L + (t + .5) * tw, root(t + .5) + 9); C.fillText(noteName(song.tune[t]), q[0], q[1]); } }
  drawLid();
  C.restore();
}
/* the tooth and the step under the pointer: the drawing above, backwards */
function under(e) {
  const r = cyl.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top, g = geo(), { L, R, tw, n, dth } = g;
  let a = TILT, u = 0, v = 0;
  for (let i = 0; i < 14; i++) {         /* across the line of sight the cylinder is a circle: sin(a - TILT) is how far down it we are */
    const d = (g.zc + R * Math.cos(a)) * CT + (g.yc + R * Math.sin(a)) * ST, s = g.D / (g.D - d);
    v = ((y - H / 2) / s - (g.yc * CT - g.zc * ST)) / R; a = TILT + Math.asin(clampN(v, -1, 1)); u = (x - W / 2) / s - g.X0;
  }
  const t = Math.floor((u + L) / tw);
  if (Math.abs(v) < .998 && a < PHI + 4 / R && t >= 0 && t < TEETH) { const p = ahead(), s = Math.round(p + (PHI - a) / dth); const all = song.pins.length; return { t, k: s - p, s: ((s % all) + all) % all, on: true }; }
  const q0 = tooth3(g, 0, 0), q1 = tooth3(g, 0, g.long), f = (y - q0[1]) / (q1[1] - q0[1]);
  if (f > 0 && f < 1.12) { const c = Math.floor(((x - W / 2) / (q0[2] + (q1[2] - q0[2]) * f) - g.X0 + L) / tw); if (c >= 0 && c < TEETH) return { t: c, comb: true }; }
  return null;
}
cyl.addEventListener("pointermove", (e) => {
  if (lidAt >= 0) return;
  hover = song && e.pointerType !== "touch" ? under(e) : null;
  $("tip").hidden = !hover;
  if (hover) { const r = cyl.getBoundingClientRect(); $("tip").textContent = hover.comb ? noteName(song.tune[hover.t]) : `${noteName(song.tune[hover.t])}, ${stepName(hover.s)}`; $("tip").style.left = clampN(e.clientX - r.left + 14, 0, W - 120) + "px"; $("tip").style.top = Math.max(0, e.clientY - r.top - 36) + "px"; }
});
cyl.addEventListener("pointerleave", () => { hover = null; $("tip").hidden = true; });
cyl.addEventListener("click", (e) => { if (lidAt >= 0) return openLid(); const h = song && under(e); if (!h) return; Engine.start(); if (h.comb) return pluck(h.t); togglePin(h.s, h.t); });
cyl.addEventListener("wheel", (e) => { if (!st || st[2] || Math.abs(e.deltaY) < Math.abs(e.deltaX)) return; if (!e.altKey && !e.shiftKey) return; e.preventDefault(); turned += e.deltaY; const d = Math.trunc(turned / 40); if (d) { turned -= d * 40; Engine.start(); Engine.send({ t: "enc", e: 0, d }); } }, { passive: false });
const pluck = (t) => { tooth = t; showSong(); sx(10, t, 100); };
function togglePin(s, t, on = !(song.pins[s] >>> t & 1)) { cur = { s, t }; tooth = t; if (s < 128) sx(9, s, t, on ? 1 : 0); else sx(14, s & 127, s >> 7, t, on ? 1 : 0); if (on) sx(10, t, 100); }

/* ---------------------------------------------------------------- the grid --- */
const grid = $("grid"), G = grid.getContext("2d"), LAB = 46, TOP = 22;
let cw = 16, rh = 17, gw = 0, gh = 0, painting = null;
function sizeGrid() {
  const room = $("gw").clientWidth - LAB - 2; cw = Math.max(15, room / song.len); gw = Math.round(LAB + cw * song.len); gh = TOP + rh * TEETH + 4;
  const d = Math.min(2, devicePixelRatio || 1), w = Math.round(gw * d), h = Math.round(gh * d);
  if (grid.width !== w || grid.height !== h) { grid.width = w; grid.height = h; grid.style.width = gw + "px"; grid.style.height = gh + "px"; }
  G.setTransform(d, 0, 0, d, 0, 0);
}
const SHARP = [1, 3, 6, 8, 10];
function drawGrid() {
  if (!song) return;
  G.clearRect(0, 0, gw, gh); G.font = '400 11px "DM Mono", monospace'; G.textBaseline = "middle";
  const y = (t) => TOP + (TEETH - 1 - t) * rh;
  const o = turnV * song.len;            /* the first step of the turn on show */
  for (let s = 0; s < song.len; s++) {
    if (sel && o + s >= sel[0] && o + s <= sel[1]) { G.fillStyle = "#bff0ea"; G.fillRect(LAB + s * cw, TOP, cw + .5, rh * TEETH); }
    else if (Math.floor(s / song.spb) % 2) { G.fillStyle = "#eceae5"; G.fillRect(LAB + s * cw, TOP, cw + .5, rh * TEETH); }
    if (s % song.spb === 0 && (song.spb * cw > 26 || s % (song.spb * 4) === 0)) { G.fillStyle = "#5d5b57"; G.textAlign = "left"; G.fillText(s / song.spb + 1, LAB + s * cw + 2, TOP / 2); }
  }
  for (let t = 0; t < TEETH; t++) {
    const on = t === tooth; G.fillStyle = on ? "#28292c" : SHARP.includes(song.tune[t] % 12) ? "#cdcac4" : "#e2dfd9"; G.fillRect(0, y(t), LAB - 4, rh - 1);
    G.fillStyle = on ? "#e2dfd9" : "#1d1e20"; G.textAlign = "right"; G.fillText(noteName(song.tune[t]), LAB - 10, y(t) + rh / 2);
    G.fillStyle = "#dddad4"; G.fillRect(LAB, y(t) + rh - 1, gw, 1);
  }
  const px = (st ? st[0] : 0) - o; G.fillStyle = "rgb(70 211 197/.35)"; if (px >= 0 && px < song.len) G.fillRect(LAB + px * cw, TOP, cw, rh * TEETH);
  song.pins.slice(o, o + song.len).forEach((w, s) => { for (let t = 0; t < TEETH; t++) if (w >>> t & 1) { G.fillStyle = s === px && st[2] ? "#0f8f84" : "#b57714"; G.beginPath(); G.roundRect(LAB + s * cw + 1.5, y(t) + 1.5, cw - 3, rh - 4, 4); G.fill(); } });
  if (document.activeElement === grid && cur.s >= o && cur.s < o + song.len) { G.strokeStyle = "#0f8f84"; G.lineWidth = 2; G.strokeRect(LAB + (cur.s - o) * cw + 1, y(cur.t) + 1, cw - 2, rh - 3); }
}
const cellAt = (e) => { const r = grid.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top; const c = Math.floor((x - LAB) / cw); return { s: c < 0 || c >= song.len ? -1 : turnV * song.len + c, col: c, t: TEETH - 1 - Math.floor((y - TOP) / rh), label: x < LAB }; };
grid.addEventListener("pointerdown", (e) => {
  const c = cellAt(e); Engine.start();
  if (c.t < 0 || c.t >= TEETH) { if (c.t < TEETH || c.label || c.s < 0) return; }
  if (c.label) return pluck(c.t);
  if (c.s < 0) return;
  if (selecting || e.shiftKey || c.t >= TEETH) { const a = e.shiftKey && sel ? sel[0] : c.s; painting = { a, sel: true }; sel = [Math.min(a, c.s), Math.max(a, c.s)]; cur.s = c.s; }
  else { if (e.pointerType === "touch") { painting = { touch: c, x: e.clientX, y: e.clientY }; return; } painting = { on: !(song.pins[c.s] >>> c.t & 1), done: new Set([c.s * 32 + c.t]) }; togglePin(c.s, c.t, painting.on); }
  try { grid.setPointerCapture(e.pointerId); } catch { /* gone already */ }
  drawGrid(); showSong();
});
grid.addEventListener("pointermove", (e) => {
  if (!painting || painting.touch) return;
  const c = cellAt(e), s = turnV * song.len + clampN(c.col, 0, song.len - 1);
  if (painting.sel) { sel = [Math.min(painting.a, s), Math.max(painting.a, s)]; drawGrid(); return; }
  const k = c.s * 32 + c.t; if (c.label || c.t < 0 || c.t >= TEETH || c.s < 0 || painting.done.has(k)) return;
  painting.done.add(k); togglePin(c.s, c.t, painting.on);
});
grid.addEventListener("pointerup", (e) => { const p = painting; painting = null; if (p?.touch && Math.hypot(e.clientX - p.x, e.clientY - p.y) < 10) togglePin(p.touch.s, p.touch.t); });
grid.addEventListener("pointercancel", () => { painting = null; });
grid.addEventListener("focus", drawGrid); grid.addEventListener("blur", drawGrid);
grid.addEventListener("keydown", (e) => {
  const mv = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, 1], ArrowDown: [0, -1] }[e.key];
  if (mv) {
    e.preventDefault();
    const a = cur.s; cur = { s: clampN(cur.s + mv[0], 0, song.pins.length - 1), t: clampN(cur.t + mv[1], 0, TEETH - 1) }; tooth = cur.t;
    if (e.shiftKey && mv[0]) { painting = null; const o = sel ? (sel[0] === a ? sel[1] : sel[0]) : a; sel = [Math.min(o, cur.s), Math.max(o, cur.s)]; }
    showSong(); view(Math.floor(cur.s / song.len)); $("hint").textContent = `${noteName(song.tune[cur.t])}, ${stepName(cur.s)}: ${song.pins[cur.s] >>> cur.t & 1 ? "pinned" : "empty"}`;
    const x = LAB + cur.s % song.len * cw; if (x < $("gw").scrollLeft + LAB || x > $("gw").scrollLeft + $("gw").clientWidth - 2 * cw) $("gw").scrollLeft = x - $("gw").clientWidth / 2;
  } else if (e.key === "Enter" || e.key === " ") { e.preventDefault(); e.stopPropagation(); Engine.start(); togglePin(cur.s, cur.t); }
  else if (e.key === "Escape") { sel = null; drawGrid(); }
  else if (e.key === "Delete" || e.key === "Backspace") { e.preventDefault(); $("clear").click(); }
});
/* where the last click was, if that is on show: else the start of the turn that is */
const span = () => { if (!sel && Math.floor(cur.s / song.len) !== turnV) cur.s = turnV * song.len; return sel || [cur.s, cur.s]; }, say = (t) => { $("hint").textContent = t; }, stepsW = (n) => `${n} step${n === 1 ? "" : "s"}`;
$("tsel").onclick = () => { selecting = !selecting; $("tsel").setAttribute("aria-pressed", selecting); $("tsel").classList.toggle("on", selecting); say(selecting ? "Drag across the grid to select a phrase." : "Click to pin again."); if (!selecting) { sel = null; drawGrid(); } };
$("copy").onclick = () => { const [a, b] = span(); clip = song.pins.slice(a, b + 1).map((w) => notesOf(w, song.tune)); say(`Copied ${stepsW(clip.length)}. Click where it should start, then Paste.`); if (selecting) { selecting = false; $("tsel").classList.remove("on"); $("tsel").setAttribute("aria-pressed", false); } sel = null; cur.s = b + 1 < song.pins.length ? b + 1 : 0; drawGrid(); };
$("cut").onclick = () => { const [a, b] = span(); $("copy").onclick(); cur.s = a; edit((s) => { for (let i = a; i <= b; i++) s.pins[i] = 0; }); say(`Cut ${stepsW(clip.length)}.`); };
$("paste").onclick = () => { if (!clip) return say("Nothing copied yet. Select a phrase first."); const a = span()[0], n = Math.min(clip.length, song.pins.length - a); sel = null; edit((s) => { for (let i = 0; i < n; i++) s.pins[a + i] = 0; for (let i = 0; i < n; i++) for (const m of clip[i]) { const t = toothFor(s, m); if (t >= 0) s.pins[a + i] = (s.pins[a + i] | 1 << t) >>> 0; } }); cur.s = (a + n) % song.pins.length; say(`Pasted ${stepsW(n)} at ${stepName(a)}${n < clip.length ? "; the rest ran past the end" : ""}.`); };
$("clear").onclick = () => { const [a, b] = span(); edit((s) => { for (let i = a; i <= b; i++) s.pins[i] = 0; }); say(`Cleared ${stepsW(b - a + 1)}.`); };
$("undo").onclick = () => travel(undoS, redoS); $("redo").onclick = () => travel(redoS, undoS);
$("spb").append(...[1, 2, 3, 4, 6, 8, 12].map((n) => el("option", { value: n }, String(n)))); $("spb").onchange = (e) => edit((s) => { s.spb = +e.target.value; });
const semis = (d) => { const n = clampN(song.tune[tooth] + d, LO, HI); edit((s) => { s.tune[tooth] = n; }); Engine.start(); sx(10, tooth, 100); };
$("tdn").onclick = () => semis(-1); $("tup").onclick = () => semis(1);
$("scale").onchange = (e) => {
  const m = +e.target.value; e.target.value = ""; if (!m) return;
  let lo = song.tune[0], t; const make = (r) => { const o = []; for (let n = r; n <= HI && o.length < TEETH; n++) if (m >> ((n - r) % 12) & 1) o.push(n); return o; };
  while ((t = make(lo)).length < TEETH && lo > LO) lo--;
  while (t.length < TEETH) t.push(HI);
  edit((s) => { s.tune = t; }); say(`The comb now runs from ${noteName(t[0])} to ${noteName(t[26])}. The pins stay on their teeth.`);
};

/* ---------------------------------------------------------------- the FM-1 --- */
const L2 = $("lcd").getContext("2d"), img = L2.createImageData(240, 240);
function lcd(fb) { const d = img.data; for (let i = 0, o = 0; i < 57600; i++, o += 4) { const c = fb[i]; d[o] = (c >> 11) * 255 / 31; d[o + 1] = (c >> 5 & 63) * 255 / 63; d[o + 2] = (c & 31) * 255 / 31; d[o + 3] = 255; } L2.putImageData(img, 0, 0); }
const BTN = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY\nSTOP", "REC", "OCT−", "OCT+"], KNOB = ["SELECT", "ALGORITHM", "PRESETS", "KNOB1", "KNOB2", "KNOB3", "KNOB4"], btnE = [];
let held = 0, sticky = 0, keys = 0;
const sendBtn = () => Engine.send({ t: "btn", m: held | sticky }), sendKeys = () => Engine.send({ t: "keys", m: keys });
BTN.forEach((n, i) => {
  const b = el("button", { type: "button", ariaLabel: n.replace("\n", " / ") }, n), down = (e) => { if (e.button) return; Engine.start(); if (i === 1 && st && (st[5] === 1 || st[5] === 6)) { sticky ^= 2; btnE[1].classList.toggle("held", !!sticky); } else { held |= 1 << i; } sendBtn(); };
  b.addEventListener("pointerdown", down);
  const up = () => { if (held >> i & 1) { setTimeout(() => { held &= ~(1 << i); sendBtn(); }, 40); } };
  b.addEventListener("pointerup", up); b.addEventListener("pointerleave", up); b.addEventListener("pointercancel", up);
  b.addEventListener("keydown", (e) => { if ((e.key === "Enter" || e.key === " ") && !e.repeat) { e.preventDefault(); e.stopPropagation(); down({}); } });
  b.addEventListener("keyup", (e) => { if (e.key === "Enter" || e.key === " ") up(); });
  if (i === 1) b.title = "In EDIT, SEL stays held until you click it again";
  btnE.push(b); $(i > 11 ? "octs" : "btns").append(b);
});
const tap = (i) => { Engine.start(); held |= 1 << i; sendBtn(); setTimeout(() => { held &= ~(1 << i); sendBtn(); }, 70); };
const pointers = {};
/* where they sit on the panel: MASTER and SELECT over PRESETS and ALGORITHM, then the four on the right; -1 is MASTER */
[-1, 0, 2, 1, 3, 4, 5, 6].forEach((i) => {
  const n = i < 0 ? "MASTER" : KNOB[i];
  let ang = 0, drag = null, acc = 0;
  const dot = el("i"), k = el("div", { className: "knob", tabIndex: 0, role: "spinbutton", ariaLabel: "Knob " + n }, n, dot);
  if (i < 0) pointers.master = dot;
  const turn = (d) => { if (!d) return; if (i < 0) { setVol(clampN(+$("vol").value + d * 3, 0, 100)); return; } Engine.start(); ang += d * 15; dot.style.transform = `rotate(${ang}deg)`; Engine.send({ t: "enc", e: i, d }); };
  k.addEventListener("wheel", (e) => { e.preventDefault(); acc -= e.deltaY; const d = Math.trunc(acc / 30); acc -= d * 30; turn(clampN(d, -6, 6)); }, { passive: false });
  k.addEventListener("pointerdown", (e) => { drag = e.clientY; k.setPointerCapture(e.pointerId); });
  k.addEventListener("pointermove", (e) => { if (drag === null) return; const d = Math.trunc((drag - e.clientY) / 9); if (d) { drag -= d * 9; turn(d); } });
  k.addEventListener("pointerup", () => { drag = null; }); k.addEventListener("pointercancel", () => { drag = null; });
  k.addEventListener("keydown", (e) => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key]; if (d) { e.preventDefault(); turn(d); } });
  $(i < 3 ? "kl" : "knobs").append(k);
});
const BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25], kd = [];
{ let w = 0; for (let k = 0; k < TEETH; k++) { const b = BLACK.includes(k), d = el("div", { className: b ? "b" : "w" }); d.style.left = 1.9 + (b ? (w - .5) * 6.08 : w++ * 6.08) + "%"; d.dataset.k = k; kd.push(d); $("kb").append(d); } }
const fingers = new Map(), pressK = (id, k) => { const was = fingers.get(id); if (was === k) return; if (k === null) fingers.delete(id); else fingers.set(id, k); if (was != null && ![...fingers.values()].includes(was)) { keys &= ~(1 << was); kd[was].classList.remove("down"); } if (k !== null) { Engine.start(); keys |= 1 << k; kd[k].classList.add("down"); } sendKeys(); };
const keyAt = (e) => { const d = document.elementFromPoint(e.clientX, e.clientY); return d?.dataset?.k !== undefined && d.parentNode === $("kb") ? +d.dataset.k : null; };
$("kb").addEventListener("pointerdown", (e) => { e.preventDefault(); $("kb").setPointerCapture(e.pointerId); pressK("p" + e.pointerId, keyAt(e)); });
$("kb").addEventListener("pointermove", (e) => { if (fingers.has("p" + e.pointerId)) { const k = keyAt(e); if (k !== null) pressK("p" + e.pointerId, k); } });
for (const t of ["pointerup", "pointercancel"]) $("kb").addEventListener(t, (e) => pressK("p" + e.pointerId, null));
const CODE = {}; "KeyZ KeyS KeyX KeyD KeyC KeyF KeyV KeyB KeyH KeyN KeyJ KeyM Comma KeyL Period Semicolon Slash Digit2 KeyQ KeyW Digit3 KeyE Digit4 KeyR KeyT Digit6 KeyY".split(" ").forEach((c, i) => { CODE[c] = i; });
const typing = (e) => /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName) && !/^(range|checkbox|file)$/.test(e.target.type) || document.querySelector("dialog[open]");
addEventListener("keydown", (e) => {
  if (typing(e)) return;
  if (e.ctrlKey || e.metaKey) { const a = { z: e.shiftKey ? "redo" : "undo", y: "redo", c: "copy", x: "cut", v: "paste" }[e.key.toLowerCase()]; if (a && !(a === "copy" && String(getSelection()))) { e.preventDefault(); $(a).click(); } return; }
  if (e.altKey || e.repeat) return;
  if (e.code === "Space" && !/^(BUTTON|SUMMARY)$/.test(e.target.tagName) && e.target.type !== "checkbox") { e.preventDefault(); $("play").click(); }
  else if (e.code in CODE) pressK(e.code, CODE[e.code]);
});
addEventListener("keyup", (e) => { if (fingers.has(e.code)) pressK(e.code, null); });
addEventListener("blur", () => { for (const id of [...fingers.keys()]) pressK(id, null); if (held) { held = 0; sendBtn(); } });
function lights() { btnE.forEach((b, i) => b.classList.toggle("lit", !!(st[7] >> i & 1))); kd.forEach((d, i) => d.classList.toggle("lit", !!(st[8] >> i & 1))); }
function keysMode() { const m = st[5] === 4 ? 1 : st[5] === 5 ? 2 : 0; ["kteeth", "ksynth", "karp"].forEach((id, i) => { $(id).setAttribute("aria-pressed", i === m); $(id).style.background = i === m ? "var(--paper)" : ""; $(id).style.color = i === m ? "var(--ink)" : ""; }); if (st[5] !== 1 && sticky) { sticky = 0; btnE[1].classList.remove("held"); sendBtn(); } }
$("kteeth").onclick = () => tap(6); $("ksynth").onclick = () => tap(2); $("karp").onclick = () => { if (st[5] !== 5 || !par[4]) tap(8); };
const SL = [["Decay", 0], ["Brightness", 1], ["Age", 17], ["Attack", 15], ["Damper", 10], ["Detune", 16], ["Arp gate", 9]];
SL.forEach(([n, id]) => { const b = el("b"), i = el("input", { type: "range", min: 0, max: 127, id: "p" + id }); i.oninput = () => { sx(6, id, +i.value); b.textContent = Math.round(i.value / 1.27); }; $("sliders").append(el("label", { className: "sl", htmlFor: "p" + id }, el("span", {}, n + " ", b), i)); });
$("room").oninput = (e) => sx(6, 2, +e.target.value); $("whirr").oninput = (e) => sx(6, 3, +e.target.value);
function showPar() { if (!$("room").matches(":active")) $("room").value = par[2]; $("roomv").textContent = Math.round(par[2] / 1.27); if (!$("whirr").matches(":active")) $("whirr").value = par[3]; $("whirrv").textContent = `±${Math.floor((par[3] * 15 + 63) / 127)} bpm`; for (const [, id] of SL) { const i = $("p" + id); if (document.activeElement !== i || !i.matches(":active")) i.value = par[id]; i.parentNode.querySelector("b").textContent = Math.round(par[id] / 1.27); } }

/* ---------------------------------------------------------------- transport, textures, lists --- */
$("play").onclick = async () => { const on = !(st && st[2]); await Engine.start(); sx(7, on ? 1 : 0); };
$("rew").onclick = () => { const on = st[2]; if (on) sx(7, 0); Engine.send({ t: "rew" }); if (on) sx(7, 1); };
$("bpm").oninput = (e) => edit((s) => { s.bpm = +e.target.value; });
$("len").oninput = (e) => { const len = +e.target.value; edit((s) => { const n = len * s.turns; while (s.pins.length < n) s.pins.push((tail[s.pins.length] || []).reduce((w, m) => { const t = s.tune.indexOf(m); return t < 0 ? w : (w | 1 << t) >>> 0; }, 0)); s.pins.forEach((w, i) => { tail[i] = notesOf(w, s.tune); }); s.pins.length = n; s.len = len; }); };
const tail = [];                          /* a shorter cylinder keeps what fell off, for growing back */
function setVol(v) { $("vol").value = v; $("volv").textContent = v + "%"; pointers.master.style.transform = `rotate(${v * 2.7 - 135}deg)`; Engine.setVolume(v / 100); store.set("vol", v); }
$("vol").oninput = (e) => setVol(+e.target.value);
TEXTURE.forEach(([n, d], i) => $("tex").append(el("button", { type: "button", onclick: () => edit((s) => { s.tex = i; }) }, n, el("small", {}, d))));
/* ---------------------------------------------------------------- turns --- */
const stepName = (s) => song.turns > 1 ? `turn ${Math.floor(s / song.len) + 1}, step ${s % song.len + 1}` : `step ${s + 1}`;
function view(t) { t = clampN(t, 0, song.turns - 1); if (t !== turnV) { turnV = t; showTurns(); } drawGrid(); }
function showTurns() {
  const n = song.turns; $("tabs").replaceChildren(...Array.from({ length: n }, (_, i) => el("button", { type: "button", ariaPressed: String(i === turnV), ariaLabel: `Turn ${i + 1} of ${n}`, onclick: () => { follow = !(st && st[2]); sel = null; cur.s = i * song.len; view(i); $("tabs").children[i].focus(); } }, String(i + 1))));
  $("tabs").hidden = $("tdel").hidden = n < 2; $("tadd").disabled = $("tdup").disabled = n >= MAX_TURNS;
}
const turnsTo = (fn, to, what) => { sel = null; tail.length = 0; edit((s) => { fn(s); s.turns = s.pins.length / s.len; }); turnV = Math.max(0, to); cur.s = turnV * song.len; follow = !(st && st[2]); say(what); };
$("tadd").onclick = () => turnsTo((s) => s.pins.push(...Array(s.len).fill(0)), song.turns, `Turn ${song.turns + 1} is empty, ready to pin.`);
$("tdup").onclick = () => { const a = turnV * song.len; turnsTo((s) => s.pins.splice(a + s.len, 0, ...s.pins.slice(a, a + s.len)), turnV + 1, `Turn ${turnV + 2} is a copy of turn ${turnV + 1}.`); };
$("tdel").onclick = () => { const a = turnV * song.len; turnsTo((s) => s.pins.splice(a, s.len), turnV - 1, `Turn ${turnV + 1} is gone. Undo brings it back.`); };

$("name").onchange = (e) => { const v = e.target.value.replace(/\s+/g, " ").trim(); if (v && v !== title()) edit((s) => { s.name = v; }); };
$("name").onkeydown = (e) => { if (e.key === "Enter") { e.preventDefault(); e.target.blur(); } };
$("name").oninput = fitName;
const userSong = (i) => { if (!users || !users[i * SONG_BYTES + 40]) return null; let s = ""; for (let k = 0; k < NAME && users[i * SONG_BYTES + k]; k++) s += String.fromCharCode(users[i * SONG_BYTES + k]); return { name: s, len: users[i * SONG_BYTES + 40], turns: users[i * SONG_BYTES + 43] || 1 }; };
let armed = -1;
/* a tune of yours deleted, and brought back: its place in the browser's copy as it was. The machine is only touched if that tune is on it */
let gone = null;
function drop(i, name) {
  const here = st[3] === NP + i; gone = { i, name, bytes: users.slice(i * SONG_BYTES, (i + 1) * SONG_BYTES), here, was: here && st[4] ? frameNow : null };
  tail.length = 0; sx(15, i); $("undel").hidden = false; $("undelt").textContent = `Deleted “${name}”.`; $("undelgo").hidden = false; $("undelgo").focus();
}
$("undelgo").onclick = () => {
  if (!gone) return; const { i, name, bytes, here, was } = gone; gone = null; $("undelgo").hidden = true;
  if (userSong(i)) { $("undelt").textContent = `Another tune has been saved there since: “${name}” can’t come back.`; return; }
  users = users.slice(); users.set(bytes, i * SONG_BYTES); Engine.send({ t: "users", d: users }); store.set("tunes", b64(users)); $("undelt").textContent = `“${name}” is back.`;
  if (here && st[3] === NP + i && !st[4]) { sx(8, NP + i); if (was) Engine.send({ t: "sx", d: was }); }
  lists();
};
function load(slot) { if (st[4] && armed !== slot) { armed = slot; say("“" + title() + "” is not saved. Choose the tune again to leave it."); lists(); setTimeout(() => { if (armed === slot) { armed = -1; lists(); } }, 5000); return; } armed = -1; tail.length = 0; sx(8, slot); }
function lists() {
  if (!st) return;
  const row = (slot, name, note) => el("li", {}, el("button", { type: "button", onclick: () => load(slot), ariaCurrent: String(st[3] === slot) }, name, el("span", {}, armed === slot ? "not saved: choose again to leave" : note)));
  $("presets").replaceChildren(...PRESETS.map((p, i) => row(i, p.title, `${p.by}, ${p.year}`)));
  const y = []; for (let i = 0; i < NUSER; i++) { const s = userSong(i); if (s) { const r = row(NP + i, s.name, s.turns > 1 ? `${s.turns} turns of ${s.len}` : stepsW(s.len)); r.append(el("button", { type: "button", className: "del", ariaLabel: `Delete ${s.name}`, onclick: () => drop(i, s.name) }, "Delete")); y.push(r); } }
  $("yours").replaceChildren(...y); $("yours").hidden = !y.length; $("noyours").hidden = !!y.length;
  $("save").textContent = st[4] ? "Save *" : "Save";
}
$("save").onclick = () => { if (st[3] < NP && Array.from({ length: NUSER }, (_, i) => userSong(i)).every(Boolean)) return say("All 24 places are full. Open one of yours, then save over it."); tap(7); };
$("fresh").onclick = () => { if (st[4] && armed !== -2) { armed = -2; $("fresh").textContent = "Leave unsaved changes?"; setTimeout(() => { armed = -1; $("fresh").textContent = "New tune"; }, 4000); return; } armed = -1; $("fresh").textContent = "New tune"; Engine.send({ t: "new" }); $("gw").scrollIntoView({ block: "center", behavior: matchMedia("(prefers-reduced-motion:reduce)").matches ? "auto" : "smooth" }); };

/* ---------------------------------------------------------------- files --- */
let dl = null; const inFrame = !!(self.claude && self.claude.use);
if (inFrame) self.claude.use("downloads").then((d) => { dl = d; }).catch(() => {});
async function saveFile(name, data, type) {
  const blob = new Blob([data], { type });
  if (dl) { try { await dl.save({ filename: name, data: blob }); return $("exsay").textContent = `Saved ${name}.`; } catch (e) { return $("exsay").textContent = `Not saved: ${e.message || "it was declined"}.`; } }
  const a = el("a", { href: URL.createObjectURL(blob), download: name }); document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); $("exsay").textContent = `Saved ${name}.`;
}
const fname = () => title().replace(/[^\p{L}\p{N} _-]/gu, "").trim() || "Tune";
$("xmid").onclick = () => saveFile(fname() + ".mid", midiFile({ ...song, name: title() }), "audio/midi");
$("xbox").onclick = () => saveFile(fname() + ".musicbox.json", JSON.stringify({ format: "music-box-tune", version: 1, ...song, tune: song.tune, pins: song.pins }), "application/json");
/* as often as was asked, up to ten minutes of sound */
const times = () => { const want = +$("turns").value, sec = song.pins.length * 60 / (song.bpm * song.spb); return Math.max(1, Math.min(want, Math.floor(600 / sec))); };
$("xwav").onclick = async () => { const b = $("xwav"); b.disabled = true; try { const w = await renderSong(await Engine.spare(), frameNow, par, times(), (p) => { $("exsay").textContent = `Playing it through: ${Math.round(p * 100)}%`; }); const n = times(), less = n < +$("turns").value; await saveFile(fname() + ".wav", w, "audio/wav"); if (less) $("exsay").textContent += ` It plays ${n === 1 ? "once" : n + " times"} through: ten minutes is the most.`; } catch (e) { $("exsay").textContent = "The sound could not be made: " + e.message; } b.disabled = false; };
$("fbox").onchange = async (e) => {
  const f = e.target.files[0]; e.target.value = ""; if (!f) return;
  try { const s = JSON.parse(await f.text()); if (s.format !== "music-box-tune" || !Array.isArray(s.tune) || s.tune.length !== TEETH || !Array.isArray(s.pins) || !(s.len >= MIN_LEN && s.len <= MAX_LEN)) throw 0;
    adopt({ name: String(s.name || "Tune"), len: s.len | 0, turns: clampN(s.turns | 0, 1, MAX_TURNS), spb: clampN(s.spb | 0, 1, 12), tex: clampN(s.tex | 0, 0, 4), bpm: clampN(s.bpm | 0, 20, 300), tune: s.tune.map((n) => clampN(n | 0, LO, HI)), pins: s.pins.slice(0, (s.len | 0) * clampN(s.turns | 0, 1, MAX_TURNS)).map((w) => (w & 0x7FFFFFF) >>> 0) }); $("exsay").textContent = `Opened ${f.name}. Press Save to keep it.`;
  } catch { $("exsay").textContent = "That is not a Music Box tune file."; }
};
/* a tune from outside goes to a new place of yours, never over the one on the machine */
let carry = null;                         /* Undo brings back what was there */
function adopt(s) { carry = st[4] ? frameNow : null; Engine.send({ t: "new" }); tail.length = 0; put(s); tap(6); }

let mid = null, before = null;
$("fmid").onchange = async (e) => {
  const f = e.target.files[0]; e.target.value = ""; if (!f) return;
  try { mid = readMidi(await f.arrayBuffer()); } catch (err) { $("exsay").textContent = err.message; $("exsay").scrollIntoView({ block: "center" }); return; }
  $("mname").value = f.name.replace(/\.midi?$/i, "").slice(0, NAME);
  $("mtracks").replaceChildren(...mid.tracks.map((t, i) => el("label", {}, el("input", { type: "checkbox", checked: t.ch !== 9, id: "mt" + i, onchange: () => plan(true) }), `${t.name} (${t.notes.length} notes${t.ch === 9 ? ", drums" : ""})`)));
  $("mspb").replaceChildren(...[1, 2, 3, 4, 6, 8, 12].map((n) => el("option", { value: n }, String(n))));
  $("mshift").replaceChildren(el("option", { value: "" }, "best fit"), ...Array.from({ length: 49 }, (_, i) => 24 - i).map((n) => el("option", { value: n }, n > 0 ? "+" + n : String(n))));
  $("mfrom").value = 1; plan(true); $("mdlg").showModal();
};
let planned = null;
function plan(fresh) {
  const notes = mid.tracks.flatMap((t, i) => $("mt" + i).checked ? t.notes : []);
  if (!notes.length) { planned = null; $("msum").textContent = "Choose at least one track."; $("mgo").disabled = $("mhear").disabled = true; return; }
  const last = Math.max(...notes.map((n) => n.t)), first = Math.min(...notes.map((n) => n.t));
  if (fresh === true) { $("mspb").value = bestGrid(notes); $("mfrom").value = Math.floor(first / mid.beats) + 1; }
  $("mfrom").max = Math.floor(last / mid.beats) + 1;
  const spb = +$("mspb").value, from = (Math.max(1, $("mfrom").value | 0) - 1) * mid.beats, need = Math.max(1, Math.ceil(Math.ceil((last - from + .01) / mid.beats) * mid.beats * spb));
  /* the whole of it, in as many turns as that takes; steps a turn chosen by hand stay, and the turns follow */
  if (fresh === true || fresh === "mspb" || fresh === "mfrom") { const w = windings(need, mid.beats * spb); $("mlen").value = w.len; $("mturns").value = w.turns; }
  else if (fresh === "mlen") $("mturns").value = clampN(Math.ceil(need / clampN($("mlen").value | 0, MIN_LEN, MAX_LEN)), 1, MAX_TURNS);
  const len = clampN($("mlen").value | 0, MIN_LEN, MAX_LEN), turns = clampN($("mturns").value | 0, 1, MAX_TURNS), sh = $("mshift").value;
  planned = arrange(notes, { from, spb, len, turns, bpm: mid.bpm, name: $("mname").value || "Tune", tex: song.tex, shift: sh === "" ? null : +sh });
  const beats = len * turns / spb, a = planned;
  $("msum").textContent = a.total ? `${a.kept} of ${a.total} notes fit in ${+(beats / mid.beats).toFixed(1)} bars${turns > 1 ? `, on ${turns} turns` : ""}${a.shift ? `, ${Math.abs(a.shift)} semitones ${a.shift > 0 ? "up" : "down"}` : ""}${a.moved ? `, ${a.moved} moved by an octave` : ""}.${last - from > beats ? ` The file goes on for another ${Math.ceil((last - from - beats) / mid.beats)} bars${turns < MAX_TURNS ? "; add turns to fit more" : spb > 1 ? "; fewer steps a beat would fit more" : ""}.` : ""}` : "There are no notes in this stretch. Start at another bar.";
  $("mgo").disabled = $("mhear").disabled = !a.kept;
}
for (const id of ["mfrom", "mlen", "mturns", "mspb", "mshift", "mname"]) $(id).addEventListener("input", () => plan(id));
let hearing = null;
async function hush() { if (hearing) { hearing.stop(); hearing = null; } $("mhear").textContent = "Listen"; }
$("mhear").onclick = async () => { if (hearing) return hush(); $("mhear").textContent = "Stop"; await Engine.start(); sx(7, 0); const w = await renderSong(await Engine.spare(), writeSong(planned.song), par, 1, () => {}); if (!$("mdlg").open || $("mhear").textContent !== "Stop") return; const b = await Engine.ctx.decodeAudioData(w.buffer); hearing = Engine.ctx.createBufferSource(); hearing.buffer = b; hearing.connect(Engine.gain); hearing.onended = hush; hearing.start(); };
$("mdlg").addEventListener("close", hush); $("mno").onclick = () => $("mdlg").close();
$("mgo").onclick = () => { adopt(planned.song); $("mdlg").close(); $("exsay").textContent = "Pinned. Press Save to keep it."; offer(planned.song); scrollTo({ top: 0, behavior: "smooth" }); Engine.start(); };

/* ---------------------------------------------------------------- MIDI ports, and a real FM-1 --- */
let access = null, unit = null, waiting = null;
const lk = (t) => { $("lksay").textContent = $("sosay").textContent = t; };
const midiWhy = () => !navigator.requestMIDIAccess ? "This browser has no MIDI. Use Chrome or Edge on a computer." : "The browser refused MIDI here. Open the downloaded copy of this page in Chrome or Edge, and allow MIDI when it asks.";
const openMidi = () => access ? Promise.resolve(access) : navigator.requestMIDIAccess({ sysex: true }).then((a) => (access = a));
function wire() {
  for (const i of access.inputs.values()) i.onmidimessage = (e) => {
    const d = e.data; if (writing) return;
    if (d[0] === 0xF0) { if (d[1] === 0x7D && d[2] === 0x4D && d[3] === 0x42) fromUnit(d.subarray(1, -1), i); return; }
    if (unit && i === unit.in && d[0] < 0xF0) return;     /* the FM-1's own playing is not played twice */
    Engine.start(); Engine.send({ t: "midi", a: d[0], b: d[1] || 0, c: d[2] || 0 });
  };
}
function fromUnit(p, input) {
  if (p[3] === 5) { const out = [...access.outputs.values()].find((o) => o.name === input.name) || null; if (out) { unit = { in: input, out, v: p[7] - 48 }; $("lkput").disabled = $("lkget").disabled = false; lk(`Connected to your FM-1, running Music Box ${String.fromCharCode(p[7])}.${String.fromCharCode(p[8])}.${String.fromCharCode(p[9])}.`); } }
  else if (p[3] === 2) { const s = readSong(p); if (s) { clearTimeout(waiting); adopt(s); lk(`Fetched “${s.name}”. Press Save to keep it here.`); } }
  else if (p[3] === 11) {                 /* a long tune comes in parts, each one asked for */
    const k = p[4], n = p[5]; if (!k) coming = []; if (!coming || k !== coming.length) return; coming.push(...[p.slice(6)]);
    if (k + 1 < n) { lk(`Fetching: ${k + 1} of ${n}…`); late(); toUnit(13, 0x7F, k + 1); }
    else { const f = Uint8Array.from(coming.flatMap((x) => [...x])); coming = null; clearTimeout(waiting); if (f[3] === 2) fromUnit(f, input); }
  } else if (p[3] === 12 && going) {      /* and goes in parts, each one after the last was taken */
    if (p[5] || p[4] !== going.k) { going = null; clearTimeout(waiting); return lk("Part of the tune was lost on the way. Try again."); }
    going.k++; part();
  }
  else if (p[3] === 3) { clearTimeout(waiting); going = null; lk(p[5] === 0 ? "Sent. It is on the FM-1’s cylinder now; press SAVE there to keep it." : "The FM-1 did not take it. Try again."); }
}
$("lk").onclick = async () => {
  try { await openMidi(); } catch { return lk(midiWhy()); }
  Engine.start(); wire(); access.onstatechange = wire; unit = null; $("lkput").disabled = $("lkget").disabled = true;
  for (const o of access.outputs.values()) try { o.send([0xF0, ...HEAD, 4, 0xF7]); } catch { /* a port that takes no SysEx */ }
  lk("Looking for an FM-1…"); setTimeout(() => { if (!unit) { const n = [...access.inputs.values()].map((i) => i.name); lk(n.length ? `No FM-1 running Music Box answered. These play the box: ${n.join(", ")}.` : "No MIDI devices are connected."); } }, 1200);
};
const PART = 480; let going = null, coming = null;     /* an FM-1 takes 640 bytes at once: a longer tune is sent, and fetched, in parts */
const toUnit = (...b) => unit.out.send([0xF0, ...HEAD, ...b, 0xF7]);
const late = () => { clearTimeout(waiting); waiting = setTimeout(() => { going = coming = null; lk("The FM-1 did not answer. Check the cable and press Connect MIDI again."); }, 2500); };
function part() { const { f, k } = going, n = Math.ceil(f.length / PART); lk(`Sending: ${k + 1} of ${n}…`); late(); toUnit(11, k, n, ...f.subarray(k * PART, (k + 1) * PART)); }
function putUnit() {
  if (song.turns > 1 && unit.v < 3) return lk(`This tune has ${song.turns} turns. The FM-1 needs Music Box 3.0 or later for that: install it below, then send again.`);
  if (song.turns > 1) { going = { f: writeSong(song), k: 0 }; return part(); }
  lk("Sending…"); late(); unit.out.send([0xF0, ...writeSong(song), 0xF7]);
}
$("lkput").onclick = putUnit;
$("lkget").onclick = () => { lk("Fetching…"); late(); coming = null; if (unit.v >= 3) toUnit(13, 0x7F, 0); else toUnit(1, 0x7F); };
/* just imported: straight on to the FM-1, looking for it first */
function offer(s) { $("sowhat").textContent = `“${s.name}” is on the cylinder.`; $("sosay").textContent = ""; $("sendon").hidden = false; }
$("sono").onclick = () => { $("sendon").hidden = true; };
$("sogo").onclick = async () => { if (!unit) { await $("lk").onclick(); for (let i = 0; i < 13 && access && !unit; i++) await new Promise((r) => setTimeout(r, 100)); } if (unit) putUnit(); };
function midiOut(md) { if (!access || writing) return; for (const o of access.outputs.values()) if (!unit || o !== unit.out) for (let i = 0; i < md.length; i += 3) try { o.send(md.subarray(i, i + 3)); } catch { /* unplugged */ } }

/* ---------------------------------------------------------------- the installer --- */
let writing = false, pkg = null;
const fw = (t) => { $("fwsay").textContent = t; }, bar = (p) => { $("fwm").hidden = false; $("fwm").firstChild.style.width = clampN(p, 0, 100) + "%"; };
const ready = () => { $("fwgo").disabled = !pkg || !$("fwok").checked || writing; $("fw").disabled = $("fwmine").disabled = writing; $("fwgo").textContent = pkg && pkg.stock ? "Install M-Vave’s firmware" : pkg && !pkg.ours ? "Install this firmware" : "Install Music Box"; $("fwmine").hidden = !own || pkg === own; };
$("fwok").onchange = ready;
/* a package, read through and checked before anything may be written */
async function open(raw) {
  const product = FM1.productOf(raw), image = FM1.logicalImage(raw); FM1.checkUfw(image);
  const sha = await FM1.sha256hex(raw), stock = FM1.IS_STOCK(product), ours = /^FM-1_27/.test(product);
  if (stock) FM1.stockChecksum(product, raw.length, sha);
  return { image, product, stock, sha, ours };
}
/* Music Box's own package comes inside the page: tools/build_web.py --firmware puts it there */
let own = null;
(async () => {
  const b = $("firmware"); let why = "";
  if (b) try { own = pkg = await open(unb64(b.textContent.trim())); } catch (err) { why = err.message || String(err); }
  $("fwis").textContent = own ? `Music Box ${$("ver").textContent} is already in this page. Plug the FM-1 into this computer by USB, open this page in Chrome or Edge, and press Install. It replaces the firmware on the FM-1.`
    : b ? "The firmware in this page is damaged, so it will not be installed. Get the page again. " + why
    : "This copy of the page has no firmware in it yet. The page that comes out of a finished GitHub build has it inside, ready to install.";
  ready();
})();
$("fwmine").onclick = () => { pkg = own; fw(""); ready(); };
$("fw").onchange = async (e) => {
  const f = e.target.files[0]; e.target.value = ""; if (!f) return;
  try { pkg = await open(new Uint8Array(await f.arrayBuffer())); fw(pkg.ours ? "That is Music Box. Ready." : pkg.stock ? `M-Vave’s own firmware, ${pkg.product}. Ready.` : `${pkg.product}: this is neither Music Box nor M-Vave’s firmware. It can still be installed.`); }
  catch (err) { pkg = own; fw("That file is not a sound FM-1 package, so it will not be used. " + (err.message || "")); }
  ready();
};
addEventListener("beforeunload", (e) => { if (writing) { e.preventDefault(); e.returnValue = ""; } });
const WHY = { notfound: "No FM-1 was found. Check the USB cable, and close other programs that use it.", model: "The device that answered is not an FM-1.", stopped: "The FM-1 stopped asking. Replug it and press Install again to go on.", lost: "The FM-1 was disconnected. Plug it back in and press Install again.", noloader: "The FM-1 did not come back in update mode. Replug it and press Install again.", noreturn: "It is written, but the FM-1 did not come back. Switch it off and on.", foreign: "The FM-1 is in the update mode of M-Vave’s own firmware. Finish that update with their updater first.", open: "This FM-1 runs a firmware that will not hand over. Put M-Vave’s own firmware back first." };
$("fwgo").onclick = async () => {
  try { await openMidi(); } catch { return fw(midiWhy()); }
  writing = true; ready(); sx(7, 0); $("fwlog").textContent = ""; bar(0);
  const { image, product, stock, sha } = pkg, log = (t) => { $("fwlog").append(t + "\n"); };
  try {
    const up = new FM1.Updater(access, log), ent = FM1.ufwEntries(image), fl = ent[0], ld = ent[100], CHECK = 0x800 + (ld ? ld.len - 0x20 : 0), WRITE = fl && fl.len > 0x4000 && fl.len <= 0x100000 ? 0x420 + fl.len * 2 - 0x4000 : image.length, all = CHECK + WRITE;
    const step = (k, a, b, pct) => { if (k !== "write" || pct == null) log(`${k} ${a ?? ""}`);
      if (k === "start") fw("Starting. Keep the cable in."); if (k === "verify") { bar(Math.min(b, CHECK) / all * 100); fw("The FM-1 is checking the package."); } if (k === "loader") fw("The FM-1 is restarting in update mode.");
      if (k === "write") { bar(Math.min(99, (CHECK + (pct == null ? b : pct / 100 * WRITE)) / all * 100)); fw("Writing. Do not unplug the FM-1."); } if (k === "reboot") fw("Written. The FM-1 is restarting."); };
    const ota = await up.find((id) => /^ota-/i.test(id.model));
    if (ota) { ota.link.close(); if (!await up.resume(image, step, product)) throw Object.assign(new Error("stopped"), { code: "stopped" }); } else await up.install(image, product, step, sha);
    bar(100); fw(stock ? "Done. M-Vave’s firmware is back." : "Done. The FM-1 is ready.");
  } catch (e) { log(String(e.stack || e)); if (e.code === "mismatch" && stock) { bar(100); fw("Done. M-Vave’s firmware is back."); } else fw(WHY[e.code] || "It stopped: " + e.message); }
  writing = false; ready(); wire();
};

/* ---------------------------------------------------------------- begin --- */
const fit = () => { const r = cyl.getBoundingClientRect(), d = Math.min(2, devicePixelRatio || 1); W = r.width; H = r.height; cyl.width = Math.round(W * d); cyl.height = Math.round(H * d); C.setTransform(d, 0, 0, d, 0, 0); if (wood.width !== Math.round(W) || wood.height !== Math.round(H)) grow(); if (song) { sizeGrid(); drawGrid(); } };
const ro = new ResizeObserver(fit); ro.observe(cyl); ro.observe($("gw"));
let fc = 0, lastStep = -1;
function tick(ms) { requestAnimationFrame(tick); Engine.frame(ms, ++fc % 2 === 0); drawCyl(); if (st && st[0] !== lastStep) { lastStep = st[0]; const t = song ? Math.floor(st[0] / song.len) : 0; if (st[2] && follow && !painting && !selecting && t !== turnV && t < song.turns) { turnV = t; showTurns(); } drawGrid(); if (st[2] && $("gw").scrollWidth > $("gw").clientWidth + 4 && !painting) { const x = LAB + st[0] % song.len * cw, g = $("gw"); if (Math.floor(st[0] / song.len) === turnV) if (x < g.scrollLeft + LAB || x > g.scrollLeft + g.clientWidth - cw * 3) g.scrollLeft = x - LAB - 8; } } }
Engine.on = onState;
(async () => {
  await Engine.load(unb64($("wasm").textContent.trim()));
  if (lidAt < 0) Engine.send({ t: "open" });
  const t = store.get("tunes"), p = store.get("par"), d = store.get("draft"), v = store.get("vol");
  if (t) try { let u = unb64(t); const was = u.length / NUSER; if (was === 572 || was === 588) { const w = new Uint8Array(NUSER * SONG_BYTES), nm = was - 548; for (let i = 0; i < NUSER; i++) { const o = i * was, d = i * SONG_BYTES; w.set(u.subarray(o, o + nm), d); w.set(u.subarray(o + nm, o + was), d + 40); if (w[d + 40]) w[d + 43] = 1; } u = w; } Engine.send({ t: "users", d: users = u }); } catch { /* damaged: none */ }
  if (p) try { unb64(p).forEach((x, i) => { if (i < 18 && i !== 4 && i !== 13) sx(6, i, x & 127); }); } catch { /* defaults */ }
  setVol(v ? clampN(+v || 0, 0, 100) : 80);
  if (d) try { const s = readSong(unb64(d)); if (s) { const was = store.get("slot") | 0, np = store.get("presets") | 0 || 10; sx(8, clampN(was >= np ? was - np + NP : was, 0, NP + NUSER - 1)); if (WERE[s.name] && (store.get("slot") | 0) < np) s.name = WERE[s.name]; if (b64(Engine.core.pack(-1)) !== b64(writeSong(s))) put(s); } } catch { /* the first tune */ }
  requestAnimationFrame(tick); document.fonts?.ready.then(() => { lidC.of = ""; drawGrid(); });
})();
