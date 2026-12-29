/* Music Box v3.1.1 - the core (the same C as on the FM-1) in the page.
   Until the first sound it runs here, silently; then its whole memory moves into an AudioWorklet and carries on there. */
function makeCore(instance, memory) {
  const ex = instance.exports;
  if (memory) {
    const want = memory.byteLength, have = ex.memory.buffer.byteLength;
    if (want > have) ex.memory.grow((want - have) / 65536);
    new Uint8Array(ex.memory.buffer).set(new Uint8Array(memory));
  } else ex.w_init();
  const u8 = (p, n) => new Uint8Array(ex.memory.buffer, p, n);
  let rev = -1, writes = ex.w_writes(), pw = ex.w_par_writes();
  const core = {
    ex,
    memory: () => ex.memory.buffer.slice(0),
    render(n) { ex.w_render(n); return [new Float32Array(ex.memory.buffer, ex.w_l(), n), new Float32Array(ex.memory.buffer, ex.w_r(), n)]; },
    do(m) {
      if (m.t === "sx") { u8(ex.w_in(), m.d.length).set(m.d); ex.w_sysex(m.d.length); }
      else if (m.t === "btn") ex.w_btn(m.m);
      else if (m.t === "keys") ex.w_keys(m.m);
      else if (m.t === "enc") ex.w_enc(m.e, m.d);
      else if (m.t === "midi") ex.w_midi(m.a, m.b, m.c);
      else if (m.t === "open") ex.w_open();
      else if (m.t === "rew") ex.w_rewind();
      else if (m.t === "new") ex.w_new();
      else if (m.t === "users") { if (m.d.length === ex.w_users_size()) { u8(ex.w_users(), m.d.length).set(m.d); ex.w_users_look(); } }
    },
    /* run the panel to time ms; what changed since the last call */
    poll(ms, draw) {
      ex.w_input(ms >>> 0);
      const s = { st: new Int32Array(ex.memory.buffer, ex.w_state(), 43).slice() };
      if (draw) { ex.w_draw(); s.fb = new Uint16Array(ex.memory.buffer, ex.w_fb(), 57600).slice(); }
      if (s.st[6] !== rev) { rev = s.st[6]; s.song = core.pack(-1); }
      if (ex.w_writes() !== writes) { writes = ex.w_writes(); s.users = u8(ex.w_users(), ex.w_users_size()).slice(); }
      if (ex.w_par_writes() !== pw || draw) { pw = ex.w_par_writes(); s.par = u8(ex.w_params(), 18).slice(); }
      let n = ex.w_sx_n(); if (n) s.sx = u8(ex.w_sx(), n).slice();
      n = ex.w_md_n(); if (n) s.md = u8(ex.w_md(), n).slice();
      return s;
    },
    pack(slot) { const p = ex.w_pack(slot), n = u8(p, 2), len = n[0] | n[1] << 8; return len ? u8(p + 2, len).slice() : null; },
  };
  return core;
}

function workletMain(makeCore) {
  registerProcessor("music-box", class extends AudioWorkletProcessor {
    constructor() {
      super();
      this.k = 0;
      this.port.onmessage = async (e) => {
        const m = e.data;
        if (m.t === "init") {
          const r = await WebAssembly.instantiate(m.wasm, {});
          this.core = makeCore(r.instance, m.mem);
          this.t0 = m.ms - currentTime * 1000;
          this.port.postMessage({ ready: 1 });
        } else if (this.core) this.core.do(m);
      };
    }
    process(_, out) {
      if (!this.core) return true;
      const o = out[0], n = o[0].length, [l, r] = this.core.render(n);
      o[0].set(l);
      if (o[1]) o[1].set(r);
      if (++this.k % 6 === 0) this.port.postMessage(this.core.poll(this.t0 + currentTime * 1000, this.k % 12 === 0));
      return true;
    }
  });
}

const Engine = {
  mode: "local", core: null, wasm: null, queue: [], on: () => {}, ctx: null, gain: null, volume: 0.8,
  async load(bytes) { this.wasm = bytes; this.core = makeCore((await WebAssembly.instantiate(bytes, {})).instance); },
  async spare() { return makeCore((await WebAssembly.instantiate(this.wasm, {})).instance); },
  send(m) { if (this.mode === "local" || this.mode === "script") this.core.do(m); else if (this.mode === "moving") this.queue.push(m); else this.node.port.postMessage(m); },
  setVolume(v) { this.volume = v; if (this.gain) this.gain.gain.setTargetAtTime(v * v, this.ctx.currentTime, 0.02); },
  /* from a click: the browser allows sound then */
  start() {
    if (this.ctx) { if (this.ctx.state === "suspended") this.ctx.resume(); return this.started; }
    return (this.started = this.begin());
  },
  async begin() {
    const ctx = this.ctx = new (window.AudioContext || window.webkitAudioContext)({ sampleRate: 44100, latencyHint: "interactive" });
    ctx.resume();
    this.gain = ctx.createGain(); this.gain.gain.value = this.volume * this.volume; this.gain.connect(ctx.destination);
    try {
      if (!ctx.audioWorklet) throw new Error("no AudioWorklet");
      const url = URL.createObjectURL(new Blob([`${makeCore}\n(${workletMain})(makeCore);`], { type: "text/javascript" }));
      await ctx.audioWorklet.addModule(url);
      const node = this.node = new AudioWorkletNode(ctx, "music-box", { numberOfInputs: 0, outputChannelCount: [2] });
      await new Promise((ok, no) => {
        const late = setTimeout(() => no(new Error("the sound thread did not answer")), 4000);
        node.port.onmessage = (e) => {
          if (e.data.ready) { clearTimeout(late); this.mode = "worklet"; this.queue.splice(0).forEach((m) => node.port.postMessage(m)); ok(); }
          else this.on(e.data);
        };
        this.mode = "moving";
        node.port.postMessage({ t: "init", wasm: this.wasm, mem: this.core.memory(), ms: performance.now() });
      });
      node.connect(this.gain);
    } catch (err) {                      /* the older way, on the page's own thread */
      console.warn("Music Box: sound without a worklet:", err.message);
      this.mode = "script";
      this.queue.splice(0).forEach((m) => this.core.do(m));
      const sp = this.node = ctx.createScriptProcessor(1024, 0, 2);
      sp.onaudioprocess = (e) => { const [l, r] = this.core.render(1024); e.outputBuffer.getChannelData(0).set(l); e.outputBuffer.getChannelData(1).set(r); };
      sp.connect(this.gain);
    }
  },
  frame(ms, draw) { if (this.mode === "local" || this.mode === "script") this.on(this.core.poll(ms, draw)); },
};
