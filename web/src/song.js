/* Music Box v3.1.1 - a tune: its SysEx form, MIDI files in and out, WAV */
const TEETH = 27, LO = 48, HI = 95, MIN_LEN = 20, MAX_LEN = 128, MAX_TURNS = 7, NAME = 39;
const NOTE = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
const noteName = (n) => NOTE[n % 12] + (Math.floor(n / 12) - 1);
const HEAD = [0x7D, 0x4D, 0x42];

/* a step's pins as notes, and the tooth for a note: one the tune does not use is tuned to it and put where it belongs, low to high,
 * as mb_tooth_for in firmware/core/mb_song.c does. -1: every tooth is in use */
const notesOf = (w, tune) => tune.filter((_, t) => w >>> t & 1);
function toothFor(s, note) {
  const at = s.tune.indexOf(note); if (at >= 0) return at;
  const used = s.pins.reduce((a, w) => a | w, 0); let best = -1;
  for (let t = 0; t < TEETH; t++) if (!(used >>> t & 1) && (best < 0 || Math.abs(s.tune[t] - note) < Math.abs(s.tune[best] - note))) best = t;
  if (best < 0) return -1;
  let to = best; while (to < TEETH - 1 && s.tune[to + 1] < note) to++;
  if (to === best) while (to > 0 && s.tune[to - 1] > note) to--;
  for (let t = best; t !== to; t += Math.sign(to - best)) {
    const n = t + Math.sign(to - best), lo = Math.min(n, t); s.tune[t] = s.tune[n];
    s.pins = s.pins.map((w) => { const two = (w >>> lo ^ w >>> lo + 1) & 1; return (w ^ (two << lo | two << lo + 1)) >>> 0; });
  }
  s.tune[to] = note; return to;
}

/* p: the whole frame without F0 / F7, as firmware/core/mb_song.c packs it */
function readSong(p) {
  /* format 1, up to 1.5: names of 24 bytes; format 3: more than one turn. pins: every turn's steps, one after the other */
  const d = p.subarray(5), len = d[1] + 1, T = d[0] === 1 ? 30 : 46, N = T + TEETH, turns = d[0] === 3 ? d[N] : 1, P = d[0] === 3 ? N + 1 : N;
  if (p[3] !== 2 || !(d[0] >= 1 && d[0] <= 3) || !(turns >= 1 && turns <= MAX_TURNS) || d.length !== P + 4 * len * turns + 1) return null;
  const s = { len, turns, spb: d[2], tex: d[3], bpm: d[4] | d[5] << 7, name: "", tune: [...d.subarray(T, N)], pins: [] };
  for (let i = 6; i < T && d[i]; i++) s.name += String.fromCharCode(d[i]);
  for (let i = 0; i < len * turns; i++) { const o = P + 4 * i; s.pins.push((d[o] | d[o + 1] << 7 | d[o + 2] << 14 | d[o + 3] << 21) >>> 0); }
  return s;
}
function writeSong(s, slot = 0x7F) {
  const name = s.name.normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/[’‘]/g, "'").replace(/[^ -~]/g, "?").slice(0, NAME);
  const turns = s.turns || 1, b = [turns > 1 ? 3 : 2, s.len - 1, s.spb, s.tex, s.bpm & 127, s.bpm >> 7];
  for (let i = 0; i <= NAME; i++) b.push(i < name.length ? name.charCodeAt(i) : 0);
  b.push(...s.tune); if (turns > 1) b.push(turns);
  for (let i = 0; i < s.len * turns; i++) for (let k = 0; k < 4; k++) b.push(((s.pins[i] || 0) >>> (7 * k)) & 127);
  b.push(b.reduce((a, x) => a + x, 0) & 127);
  return Uint8Array.from([...HEAD, 2, slot, ...b]);
}

/* ---------------------------------------------------------------- MIDI files --- */
function readMidi(buf) {
  const d = new DataView(buf), n = d.byteLength;
  const tag = (o) => String.fromCharCode(d.getUint8(o), d.getUint8(o + 1), d.getUint8(o + 2), d.getUint8(o + 3));
  if (n < 14 || tag(0) !== "MThd") throw new Error("That is not a MIDI file.");
  const div = d.getUint16(12);
  if (div & 0x8000) throw new Error("This MIDI file counts in video frames, not beats. Export it again with musical time.");
  let o = 8 + d.getUint32(4);
  const tracks = [], tempos = [], meters = [];
  while (o + 8 <= n) {
    const id = tag(o), end = Math.min(n, o + 8 + d.getUint32(o + 4));
    o += 8;
    if (id === "MTrk") {
      let t = 0, run = 0, name = "";
      const byCh = {}, open = {};
      const vlq = () => { let v = 0, b, k = 0; do { if (o >= end) return v; b = d.getUint8(o++); v = v * 128 + (b & 127); } while (b & 128 && ++k < 4); return v; };
      while (o < end) {
        t += vlq();
        if (o >= end) break;
        let st = d.getUint8(o);
        if (st & 128) o++; else st = run;
        if (st === 0xFF) {
          const ty = d.getUint8(o++), l = vlq();
          if (o + l > end) break;
          if (ty === 3 && !name) for (let i = 0; i < l; i++) name += String.fromCharCode(d.getUint8(o + i));
          if (ty === 0x51 && l === 3) tempos.push([t, d.getUint8(o) << 16 | d.getUint8(o + 1) << 8 | d.getUint8(o + 2)]);
          if (ty === 0x58 && l >= 2) meters.push([t, d.getUint8(o), 2 ** d.getUint8(o + 1)]);
          o += l;
          if (ty === 0x2F) break;
        } else if (st === 0xF0 || st === 0xF7) { const l = vlq(); o += l; }
        else if (st & 128) {
          run = st;
          const k = st & 0xF0, ch = st & 15, a = o < end ? d.getUint8(o++) & 127 : 0, b = k === 0xC0 || k === 0xD0 ? 0 : o < end ? d.getUint8(o++) & 127 : 0;
          if (k === 0x90 && b) (byCh[ch] ||= []).push({ t: t / div, n: a, v: b });
        } else break;                    /* data without a status: damaged from here on */
      }
      for (const ch in byCh) tracks.push({ name: name.trim() || `Track ${tracks.length + 1}`, ch: +ch, notes: byCh[ch] });
    }
    o = end;
  }
  if (!tracks.length) throw new Error("There are no notes in that file.");
  tempos.sort((a, b) => a[0] - b[0]);
  return { tracks, bpm: Math.min(300, Math.max(20, Math.round(60e6 / (tempos[0]?.[1] || 500000)))), beats: meters[0] ? meters[0][1] * 4 / meters[0][2] : 4 };
}

/* the grid that puts the notes nearest the lines, the coarser one when it is about as good */
function bestGrid(notes) {
  let best = 4, score = 1e9;
  for (const g of [1, 2, 3, 4, 6, 8, 12]) {
    let e = 0;
    for (const x of notes) e += Math.abs(x.t * g - Math.round(x.t * g)) / g;
    e = e / notes.length + g * 0.004;
    if (e < score) { score = e; best = g; }
  }
  return best;
}

/* steps a turn, and turns, for so many steps: one turn if they fit, else whole bars to a turn, as few turns as will do and little left over */
function windings(steps, bar) {
  if (steps <= MAX_LEN) return { len: Math.max(MIN_LEN, steps), turns: 1 };
  let best = { len: Math.max(MIN_LEN, Math.floor(MAX_LEN / bar) * bar || MAX_LEN), turns: MAX_TURNS };
  if (Number.isInteger(bar)) for (let len = Math.floor(MAX_LEN / bar) * bar; len >= MIN_LEN; len -= bar) { const turns = Math.ceil(steps / len); if (turns <= best.turns) best = { len, turns }; }
  else best.len = MAX_LEN, best.turns = Math.min(MAX_TURNS, Math.ceil(steps / MAX_LEN));
  return best;
}

/* notes: [{t in beats, n}], from beat `from`: a tune for 27 teeth. -> { song, kept, total, moved, shift } */
function arrange(notes, { from = 0, spb, len, turns = 1, bpm, name, tex = 0, shift = null }) {
  const steps = len * turns;
  const cells = new Map();
  for (const x of notes) {
    const s = Math.round((x.t - from) * spb);
    if (s >= 0 && s < steps) cells.set(s * 128 + x.n, { s, n: x.n });
  }
  const all = [...cells.values()], total = all.length;
  if (shift === null) {                  /* the transposition that needs the least folding: octaves first, then keys */
    let best = -1;
    for (const d of [0, 12, -12, 24, -24, 5, -5, 7, -7, 2, -2, 3, -3, 4, -4, 1, -1, 6, 17, -17, 19, -19, 36, -36]) {
      const ok = all.filter((x) => x.n + d >= LO && x.n + d <= HI).length;
      if (ok > best) { best = ok; shift = d; }
    }
  }
  let moved = 0;
  const use = new Map(), top = new Map();
  for (const x of all) {
    let m = x.n + shift;
    while (m < LO) { m += 12; }
    while (m > HI) { m -= 12; }
    if (m !== x.n + shift) moved++;
    x.m = m;
    if (!top.has(x.s) || top.get(x.s) < m) top.set(x.s, m);
  }
  for (const x of all) use.set(x.m, (use.get(x.m) || 0) + (top.get(x.s) === x.m ? 3 : 1));   /* the melody counts most */
  let tune = [...use].sort((a, b) => b[1] - a[1]).slice(0, TEETH).map((x) => x[0]);
  const have = new Set(tune);
  let kept = 0;
  const pins = Array(steps).fill(0);
  for (const x of all) if (!have.has(x.m)) { const alt = tune.find((n) => (n - x.m) % 12 === 0); if (alt === undefined) x.m = -1; else { x.m = alt; moved++; } }
  const pcs = new Set(tune.map((n) => n % 12)), mid = tune.length ? tune.reduce((a, b) => a + b, 0) / tune.length : 72;
  for (const n of [...Array(HI - LO + 1).keys()].map((i) => i + LO).filter((n) => !have.has(n)).sort((a, b) => (pcs.has(b % 12) - pcs.has(a % 12)) || Math.abs(a - mid) - Math.abs(b - mid)))
    if (tune.length < TEETH) tune.push(n);
  tune.sort((a, b) => a - b);
  for (const x of all) if (x.m >= 0) { kept++; pins[x.s] = (pins[x.s] | 1 << tune.indexOf(x.m)) >>> 0; }
  return { song: { name, len, turns, spb, bpm, tex, tune, pins }, kept, total, moved, shift };
}

function midiFile(s) {
  const TPB = 480, step = TPB / s.spb, ev = [];
  s.pins.forEach((w, i) => { for (let t = 0; t < TEETH; t++) if (w >>> t & 1) ev.push([Math.round(i * step), 1, s.tune[t]], [Math.round((i + 1) * step), 0, s.tune[t]]); });
  ev.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
  const out = [], vlq = (v) => { const b = [v & 127]; while (v >>= 7) b.unshift(v & 127 | 128); out.push(...b); };
  const nm = [...new TextEncoder().encode(s.name)].slice(0, 100), us = Math.round(60e6 / s.bpm);
  out.push(0, 0xFF, 3, nm.length, ...nm, 0, 0xFF, 0x51, 3, us >> 16 & 255, us >> 8 & 255, us & 255, 0, 0xC0, 10);   /* General MIDI 11: music box */
  let at = 0;
  for (const [t, on, n] of ev) { vlq(t - at); at = t; out.push(on ? 0x90 : 0x80, n, on ? 100 : 0); }
  vlq(Math.max(0, Math.round(s.pins.length * step) - at)); out.push(0xFF, 0x2F, 0);
  const l = out.length;
  return Uint8Array.from([77, 84, 104, 100, 0, 0, 0, 6, 0, 0, 0, 1, TPB >> 8, TPB & 255, 77, 84, 114, 107, l >>> 24, l >> 16 & 255, l >> 8 & 255, l & 255, ...out]);
}

function wavFile(l, r, rate) {
  const n = l.length, b = new DataView(new ArrayBuffer(44 + n * 4)), w = (o, s) => [...s].forEach((c, i) => b.setUint8(o + i, c.charCodeAt(0)));
  w(0, "RIFF"); b.setUint32(4, 36 + n * 4, true); w(8, "WAVEfmt "); b.setUint32(16, 16, true); b.setUint16(20, 1, true); b.setUint16(22, 2, true);
  b.setUint32(24, rate, true); b.setUint32(28, rate * 4, true); b.setUint16(32, 4, true); b.setUint16(34, 16, true); w(36, "data"); b.setUint32(40, n * 4, true);
  const q = (x) => Math.max(-32768, Math.min(32767, Math.round(x * 32767)));
  for (let i = 0; i < n; i++) { b.setInt16(44 + i * 4, q(l[i]), true); b.setInt16(46 + i * 4, q(r[i]), true); }
  return new Uint8Array(b.buffer);
}

/* the machine itself, faster than time: the tune so many times through, then the last notes ringing out */
async function renderSong(core, frame, par, turns, onPct) {
  core.do({ t: "sx", d: frame });
  par.forEach((v, i) => core.do({ t: "sx", d: Uint8Array.from([...HEAD, 6, i, i === 4 || i === 12 || i === 13 ? 0 : v]) }));   /* no arpeggio, MIDI out or MIDI clock */
  /* it stops where the cylinder has come round, not by the clock: Whirr and Age do not turn it evenly */
  const s = readSong(frame), most = Math.round(turns * s.pins.length * 60 * 44100 / (s.bpm * s.spb) * 1.1) + 44100 * 6, TAIL = 44100 * 4;
  const L = new Float32Array(most + TAIL), R = new Float32Array(most + TAIL);
  let end = most, step = -1, gone = -1, i = 0, tick = 0;
  core.do({ t: "sx", d: Uint8Array.from([...HEAD, 7, 1]) });
  while (i < end + TAIL) {
    const on = end === most && i < most, n = Math.min(on ? 32 : 256, (on ? most : end + TAIL) - i), [l, r] = core.render(n);
    L.set(l, i); R.set(r, i); i += n;
    if (on) {
      const at = new Int32Array(core.ex.memory.buffer, core.ex.w_state(), 2);
      if (at[0] !== step) { step = at[0]; gone++; }
      if (i >= most || (gone >= turns * s.pins.length - 1 && at[1] > 0.9 * 2 ** 31)) { end = i; core.do({ t: "sx", d: Uint8Array.from([...HEAD, 7, 0]) }); }
    }
    if (i > tick) { tick = i + 65536; onPct(Math.min(1, i / (end + (end === most ? 0 : TAIL)))); await new Promise((ok) => setTimeout(ok)); }
  }
  const all = end + TAIL;
  for (let k = all - 22050; k < all; k++) { const f = (all - k) / 22050; L[k] *= f; R[k] *= f; }
  return wavFile(L.subarray(0, all), R.subarray(0, all), 44100);
}
