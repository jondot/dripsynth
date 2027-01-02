// The sound side of the page. It runs in an AudioWorklet, or in the page itself where the browser
// has none. All the sound comes from drip.wasm; this only passes bytes and messages.
// What a message is about. Each is four numbers: one of these, and three that go with it.
const T_PARAM = 1, T_NOTE = 2, T_MIDI = 3, T_DEEP = 4, T_BEND = 5, SAY_MOST = 480000;

class DripSound {
  constructor(bytes, rate) {
    const w = new WebAssembly.Instance(new WebAssembly.Module(bytes), {}).exports;
    w.__wasm_call_ctors?.();
    this.w = w;
    this.size = w.drip_telemetry_size();
    const block = n => {
      const at = w.blood_alloc(n, 16) >>> 0;
      new Uint8Array(w.memory.buffer, at, n).fill(0);
      return at;
    };
    this.engine = block(w.drip_engine_size());
    this.left = block(4096 * 4);
    this.right = block(4096 * 4);
    this.tele = block(this.size * 4 + 16);
    w.drip_engine_init(this.engine, rate);
  }
  take(all) {
    const { w, engine } = this;
    if (all.say) return this.learn(all.say);
    for (let i = 0; i < all.length; i += 4) {
      const kind = all[i], a = all[i + 1], b = all[i + 2], c = all[i + 3];
      if (kind === T_PARAM) w.drip_param(engine, a, b);
      if (kind === T_NOTE) w.drip_note(engine, a, b);
      if (kind === T_MIDI) w.drip_midi_apply(engine, a, b, c);
      if (kind === T_DEEP) w.drip_deep(engine, a, b);
      if (kind === T_BEND) w.drip_bend(engine, a);
    }
  }
  // what the parrot says on the keys; nothing, when it is empty
  learn({ rate, pitch, loud, data }) {
    const { w } = this, n = Math.min(data.length, SAY_MOST);
    this.said ??= w.blood_alloc(SAY_MOST * 4, 16) >>> 0;
    new Float32Array(w.memory.buffer, this.said, n).set(data.subarray(0, n));
    w.drip_say(this.engine, rate, pitch, loud, this.said, n);
  }
  render(left, right) {
    const { w } = this, n = left.length;
    w.drip_render(this.engine, this.left, n, this.right, n);
    left.set(new Float32Array(w.memory.buffer, this.left, n));
    right.set(new Float32Array(w.memory.buffer, this.right, n));
  }
  telemetry() {
    this.w.drip_telemetry(this.engine, this.tele, this.size);
    this.w.drip_song_clock(this.engine, this.tele + this.size * 4, 4); // the tapes follow the song
    return new Float32Array(this.w.memory.buffer, this.tele, this.size + 4).slice();
  }
}

// Makes the song in `values`, all of the panel and then all that lies deeper, into WAV files: one for
// each of `parts`, which are 0 to 3, or -1 for all at once. A generator, so that whoever runs it can
// breathe in between: it gives how far it is, from 0 to 1, and at the end the files, as lists of bytes.
function* dripBounce(bytes, rate, values, parts, said) {
  const w = new WebAssembly.Instance(new WebAssembly.Module(bytes), {}).exports;
  w.__wasm_call_ctors?.();
  const size = w.drip_bounce_size(), room = 1 << 15, files = [];
  const song = w.blood_alloc(size, 16) >>> 0, out = w.blood_alloc(room, 16) >>> 0, all = w.blood_alloc(values.length * 4, 16) >>> 0;
  new Float32Array(w.memory.buffer, all, values.length).set(values);
  for (const [i, part] of parts.entries()) {
    new Uint8Array(w.memory.buffer, song, size).fill(0);
    if (!w.drip_bounce_begin(song, rate, all, values.length, part)) throw new Error('nothing to play');
    if (said) {
      const n = Math.min(said.data.length, SAY_MOST), at = w.blood_alloc(n * 4 + 16, 16) >>> 0;
      new Float32Array(w.memory.buffer, at, n).set(said.data.subarray(0, n));
      w.drip_bounce_say(song, said.rate, said.pitch, said.loud, at, n);
      w.blood_free(at, n * 4 + 16, 16);
    }
    const file = [new Uint8Array(44)];
    let long = 0;
    for (let n; (n = w.drip_bounce_step(song, out, room)) > 0; long += n) {
      file.push(new Uint8Array(w.memory.buffer, out, n).slice());
      yield (i + w.drip_bounce_progress(song)) / parts.length;
    }
    w.drip_wave_head(long, rate, out, 44);
    file[0].set(new Uint8Array(w.memory.buffer, out, 44));
    files.push(file);
  }
  return files;
}

if (typeof registerProcessor === 'function') {
  registerProcessor('drip', class extends AudioWorkletProcessor {
    constructor(options) {
      super();
      this.sound = new DripSound(options.processorOptions.bytes, sampleRate);
      // a message with a time waits for it, so that a tape and the band start on the same sample
      this.later = [];
      this.port.onmessage = e => { if (e.data.m) this.later.push(e.data); else this.sound.take(e.data); };
      this.blocks = 0;
    }
    process(_, [out]) {
      while (this.later.length && this.later[0].at <= currentTime + 1e-4) this.sound.take(this.later.shift().m);
      this.sound.render(out[0], out[1] ?? out[0]);
      if (++this.blocks % 6 === 0) this.port.postMessage({ tele: this.sound.telemetry(), t: currentTime + 128 / sampleRate });
      return true;
    }
  });
  // what the microphone hears, with the time it was heard
  registerProcessor('ear', class extends AudioWorkletProcessor {
    constructor() { super(); this.all = new Float32Array(1024); this.n = 0; }
    process([[x]]) {
      if (!x) return true;
      this.all.set(x, this.n);
      this.n += x.length;
      if (this.n === 1024) { this.port.postMessage({ x: this.all.slice(), t: currentTime + 128 / sampleRate - 1024 / sampleRate }); this.n = 0; }
      return true;
    }
  });
}
