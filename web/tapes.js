// The parrot: tapes that play along, and sounds of your own on the keys.
// The panel asks with kind 40, and is told with drip_tape_set. The numbers match core/tape.blood.
const makeTapes = h => {
  const { w, panel, block, values, deep, tell } = h;
  const STATE = 0, KIND = 1, LANES = 2, AT = 3, BPM = 4, SURE = 5, LOUD = 6, STYLE = 7, BARS = 8, SECONDS = 9, FROM = 10, TO = 11, NOTE = 12, SAID = 13, WHAT = 20, OFF = 30;
  const REC = 40, REC_TIME = 41, REC_WAIT = 42, REC_BARS = 43, REC_LEVEL = 44, MOUTH = 45, TAPS = 46, CLOCK = 47, TEMPO = 48, TUNE = 49, OPEN = 50, SEATS = 51, ABLE = 52;
  const EMPTY = 0, FULL = 1, PLAYS = 2, WAITS = 3, LOADS = 4, VOICE = 0, BEAT = 1, BASS = 2, MUSIC = 3, SONG = 4;
  const RATE = 48000, SHORT = 3.5, LONGEST = 90, G_MODE = 2208, G_ON = 2209, SAYS = 2218, STARTS = 2246, LISTENS = 2247;
  const keys = [null, null, null, null], live = [null, null, null, null];
  const set = (key, what, value) => w.drip_tape_set(panel, key, what, value);
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

  // ---- heavy work goes to workers, or is done here where there are none
  let jobs = 0;
  const pool = [];
  const job = (name, ...args) => new Promise((yes, no) => {
    const here = () => setTimeout(() => { try { yes(({ dripListen, dripGroove, dripStyle, dripSing })[name](...args)); } catch (e) { no(e); } }, 30);
    try {
      let one = pool.find(p => !p.busy);
      if (!one) {
        const code = document.getElementById('sound').textContent + '\n' + document.getElementById('dsp').textContent
          + '\nonmessage = e => { const [name, args] = e.data; postMessage(({ dripListen, dripGroove, dripStyle, dripSing })[name](...args)); };';
        const url = URL.createObjectURL(new Blob([code], { type: 'text/javascript' }));
        one = { worker: new Worker(url) };
        if (pool.length < 4) pool.push(one);
      }
      one.busy = ++jobs;
      one.worker.onmessage = e => { one.busy = 0; if (!pool.includes(one)) one.worker.terminate(); yes(e.data); };
      one.worker.onerror = e => { e.preventDefault?.(); const i = pool.indexOf(one); if (i >= 0) pool.splice(i, 1); one.worker.terminate(); here(); };
      one.worker.postMessage([name, args]);
    } catch { here(); }
  });

  // ---- what the panel shows of a key
  const PEAKS = 240, peaksAt = block(PEAKS * 4), nameAt = block(64);
  const show = key => {
    const t = keys[key];
    if (!t) { set(key, STATE, EMPTY); set(key, LANES, 0); return; }
    set(key, KIND, t.kind); set(key, LANES, t.lanes.length); set(key, SAID, t.said ? 1 : 0);
    set(key, BPM, t.bpm || 0); set(key, SURE, t.sure ? 1 : 0); set(key, LOUD, t.loud); set(key, STYLE, t.style); set(key, BARS, t.bars || 0);
    set(key, SECONDS, t.seconds); set(key, FROM, t.from); set(key, TO, t.to); set(key, NOTE, t.kind && t.pitch ? Math.round(t.pitch) : 0);
    t.lanes.forEach((l, i) => { set(key, WHAT + i, l.what); set(key, OFF + i, l.off ? 1 : 0); });
    const name = new TextEncoder().encode(t.name.slice(0, 22));
    new Uint8Array(w.memory.buffer, nameAt, name.length).set(name);
    w.drip_tape_name(panel, key, nameAt, name.length);
    set(key, STATE, t.kind ? (on === key ? PLAYS : FULL) : live[key] ? (live[key].waits ? WAITS : PLAYS) : FULL);
  };
  const waves = key => keys[key].lanes.forEach((l, i) => {
    const n = l.data[0].length, peaks = new Float32Array(PEAKS);
    let top = 0;
    for (let k = 0; k < PEAKS; k++) {
      const a = Math.floor(k * n / PEAKS), b = Math.floor((k + 1) * n / PEAKS), step = Math.max(1, Math.floor((b - a) / 300));
      let m = 0;
      for (const c of l.data) for (let j = a; j < b; j += step) m = Math.max(m, Math.abs(c[j]));
      top = Math.max(top, peaks[k] = m);
    }
    new Float32Array(w.memory.buffer, peaksAt, PEAKS).set(peaks.map(v => v / (top || 1)));
    w.drip_tape_wave(panel, key, i, peaksAt, PEAKS);
  });

  // ---- where sound goes
  let bus = null, own = null, echo = null, room = null, roomOf = -1, ears = null;
  const ready = async () => {
    h.wake();
    for (let i = 0; i < 400 && !(h.ready && h.audio?.state === 'running'); i++) await sleep(15);
    if (!h.audio) throw new Error('no sound');
    if (bus) return;
    const a = h.audio;
    bus = a.createGain(); bus.connect(a.destination);
    ears = a.createAnalyser(); ears.fftSize = 512;
    // your own sound goes through the echo and the space of the panel, like every other
    own = a.createGain(); own.connect(bus); own.connect(ears);
    const line = a.createDelay(3), back = a.createGain(), wet = a.createGain(), hall = a.createConvolver(), far = a.createGain();
    own.connect(line); line.connect(back); back.connect(line); line.connect(wet); wet.connect(bus);
    own.connect(hall); hall.connect(far); far.connect(bus);
    echo = { line, back, wet }; room = { hall, far };
  };
  const ECHO = [1, 2, 3, 4, 6, 8];
  const tune = () => {
    if (!bus) return;
    const t = h.audio.currentTime, to = (p, v) => p.setTargetAtTime(v, t, 0.03);
    to(bus.gain, clamp((values[0] / 0.8) ** 2, 0, 1.6));
    to(echo.line.delayTime, Math.min(2.9, ECHO[Math.min(5, Math.floor(values[28] * 5.999))] * 15 / (now.bpm || 100)));
    to(echo.wet.gain, values[29] * 0.6); to(echo.back.gain, values[29] * 0.6); to(room.far.gain, values[30] * 0.9);
    if (Math.abs(roomOf - values[31]) > 0.02) {
      roomOf = values[31];
      const long = 0.6 + roomOf * 3, n = Math.round(long * h.audio.sampleRate), b = h.audio.createBuffer(2, n, h.audio.sampleRate);
      for (let c = 0; c < 2; c++) { const d = b.getChannelData(c); let s = 0; for (let i = 0; i < n; i++) { s += (Math.random() * 2 - 1 - s) * 0.45; d[i] = s * Math.exp(-5.5 * i / n) * 0.22; } }
      room.hall.buffer = b;
    }
  };
  const bufferOf = l => {
    if (l.buffer) return l.buffer;
    const d = l.styled ?? l.data, b = h.audio.createBuffer(d.length, d[0].length, RATE);
    d.forEach((c, i) => b.copyToChannel(c, i));
    return l.buffer = b;
  };

  // ---- the clock of the band: where its bar was, and when
  let now = { t: 0, phase: 0, bpm: 0, runs: false }, ahead = 0;
  let song = null, sung = false, until = 0; // where the song is, whether it plays the tapes, and a change that is on its way
  const clock = (tele, t) => {
    if (t < ahead) return; // from before what is already on its way
    now = { t, phase: tele[458], bpm: tele[5], runs: tele[4] > 0.5 && tele[448] > 0.5 };
    song = null;
    if (tele[448] < 1.5) return;
    const [part, next, from, rows] = tele.subarray(-4), row = tele[451] + part;
    now.phase = row / 16 % 1;
    if (now.runs && tele[449] >= 0) song = { place: tele[449], bars: row / 16, next, from: from / 16, left: (rows - part) / 16 };
  };
  const barOf = bpm => 240 / bpm;
  const phaseAt = t => { const p = now.phase + (t - now.t) / barOf(now.bpm); return p - Math.floor(p); };
  const nextBar = after => { const bar = barOf(now.bpm), zero = now.t - now.phase * bar; return zero + Math.ceil((after - zero) / bar - 1e-4) * bar; };
  const grid = t => Math.ceil(t * h.audio.sampleRate / 128) * 128 / h.audio.sampleRate;
  const playing = () => live.some(Boolean);
  const friends = () => [0, 1, 2].some(i => deep[G_ON + i] > 0.1);

  // ---- tapes
  const sync = t => t.sure && t.bpm > 0;
  const span = t => {
    if (!sync(t)) return [0, t.seconds];
    const bar = barOf(t.bpm), first = t.first % bar, n = Math.max(1, Math.floor((t.seconds - first) / bar + 0.06));
    t.bars = n;
    return [first, Math.min(t.seconds, first + n * bar)];
  };
  const songs = t => t.tuned = t.root >= 0 ? ((t.minor ? t.root : t.root + 9) % 12 + 17) % 12 - 5 : 0; // the friends play in c minor, moved
  // Puts the lanes on, from `from` seconds of the tape at `when`.
  const roll = (key, when, from, rate) => {
    const t = keys[key], a = h.audio, old = live[key], [zero, end] = span(t);
    if (old) hush(old, when);
    const out = a.createGain();
    out.gain.setValueAtTime(0, when); out.gain.linearRampToValueAtTime(t.loud ** 1.6 * 1.25, when + (from > zero + 0.01 ? 0.012 : 0.002));
    out.connect(bus);
    const voices = t.lanes.map((l, i) => {
      const s = a.createBufferSource(), g = a.createGain();
      s.buffer = bufferOf(l); s.loop = true; s.loopStart = zero; s.loopEnd = end; s.playbackRate.value = rate;
      g.gain.value = l.off ? 0 : 1;
      s.connect(g); g.connect(out);
      if (l.what === VOICE || l.what === SONG || t.lanes.length === 1) g.connect(ears);
      s.start(when, from);
      return { s, g };
    });
    live[key] = { out, voices, rate, at: when, pos: from, zero, end, waits: when - a.currentTime > 0.15 };
    set(key, STATE, live[key].waits ? WAITS : PLAYS);
  };
  const hush = (v, when = h.audio.currentTime) => {
    v.out.gain.cancelScheduledValues(when); v.out.gain.setTargetAtTime(0, when, 0.012);
    for (const { s } of v.voices) s.stop(when + 0.1);
  };
  const where = (v, t) => { // how far the tape is at a time
    let p = v.pos + (t - v.at) * v.rate;
    if (t < v.at) return v.pos;
    const n = v.end - v.zero;
    return p < v.end ? p : v.zero + (p - v.zero) % n;
  };
  const speed = (v, rate) => {
    const t = h.audio.currentTime;
    if (t < v.at) { v.rate = rate; for (const { s } of v.voices) s.playbackRate.value = rate; return; }
    v.pos = where(v, t); v.at = t; v.rate = rate;
    for (const { s } of v.voices) s.playbackRate.setValueAtTime(rate, t);
  };
  const play = async (key, { from = null, fresh = false, seam = false, keep = false } = {}) => {
    const t = keys[key];
    if (!t || t.kind) return;
    await ready();
    if (keys[key] !== t) return;
    const a = h.audio, alone = !live.some((v, i) => v && i !== key), runs = now.runs && !fresh;
    const [zero] = span(t);
    if (seam && runs) { // goes on right where a recording ended
      const when = grid(a.currentTime + 0.03);
      roll(key, when, zero + phaseAt(when) * barOf(t.bpm), now.bpm / t.bpm);
      set(key, SEATS, 1); h.drain();
      return;
    }
    const when = runs ? nextBar(a.currentTime + 0.12) : grid(a.currentTime + 0.08);
    // the band goes by the song; what joins later goes by the band
    const leads = sync(t) && alone && !keep, bpm = leads ? Math.round(t.bpm) : now.bpm || 60 + values[35] * 120;
    const lead = () => { if (leads) { set(key, TEMPO, bpm); if (!t.said) set(key, TUNE, songs(t)); } };
    roll(key, when, from ?? zero, sync(t) ? bpm / t.bpm : 1);
    if (runs) { set(key, SEATS, 1); h.drain(); h.at(when, lead); }
    else {
      if (values[34] > 0.5) { set(key, CLOCK, 0); h.drain(); }
      h.at(when, () => { lead(); set(key, SEATS, 1); set(key, CLOCK, 1); });
      now = { t: when, phase: 0, bpm, runs: true };
      ahead = when + 0.004;
    }
    show(key);
  };
  // ---- in the song: the parrot's row says which tape plays at each place
  const PAT = 5448, ORDER = 5464, BIRD = 5503, ROW = 5504;
  const many = () => { let n = 0; while (n < 32 && Math.round(deep[ORDER + n] * 16) > 0) n++; return n; };
  const barsOf = i => 4 - Math.round(deep[PAT + Math.max(0, Math.round(deep[ORDER + i] * 16) - 1)] * 3);
  const tapeAt = i => {
    const k = Math.floor(Math.round(deep[ROW + (i >> 2)] * 624) / 5 ** (i % 4)) % 5 - 1;
    return deep[BIRD] < 0.5 && keys[k]?.kind === 0 ? k : -1;
  };
  const singing = () => { for (let i = many() - 1; i >= 0; i--) if (tapeAt(i) >= 0) return true; return false; };
  // A tape runs on over the places that follow each other, so where it is depends only on where the song is.
  const spotAt = (key, place, bars, bpm) => {
    for (let i = place - 1; i >= 0 && tapeAt(i) === key; i--) bars += barsOf(i);
    const t = keys[key], [zero, end] = span(t), s = bars * barOf(sync(t) ? t.bpm : bpm);
    return zero + (s + 1e-6) % (end - zero);
  };
  const turnTo = (key, when, place, bars) => {
    live.forEach((v, k) => { if (v && k !== key) { hush(v, when); live[k] = null; show(k); } });
    if (key >= 0) roll(key, when, spotAt(key, place, Math.max(0, bars), now.bpm), sync(keys[key]) ? now.bpm / keys[key].bpm : 1);
    sung = key >= 0;
  };
  const sing = t => {
    if (!song) { if (sung) turnTo(-1, t); until = 0; return; }
    if (!bus) { ready().catch(() => {}); return; }
    if (t < until) return;
    const bar = barOf(now.bpm), edge = now.t + song.left * bar, at = grid(t + 0.05), on = live.findIndex(Boolean);
    // how far a tape is from where it would be, the short way round
    const off = (key, place, bars, when) => { const v = live[key], n = v.end - v.zero, d = Math.abs(where(v, when) - spotAt(key, place, bars, now.bpm)) % n; return Math.min(d, n - d); };
    const over = at >= edge, place = over ? song.next : song.place, bars = over ? song.from + (at - edge) / bar : song.bars + (at - now.t) / bar;
    const want = tapeAt(place);
    if (want !== on || (on >= 0 && off(on, place, bars, at) > 0.3)) { turnTo(want, at, place, bars); until = at + 0.05; return; }
    if (over || edge - t > 0.3) return;
    const next = tapeAt(song.next);
    if (next === on && (on < 0 || off(on, song.next, song.from, edge) < 0.15)) return;
    turnTo(next, grid(edge), song.next, song.from);
    until = edge + 0.06;
  };
  // The tapes along the whole song, for a file of it: two channels, or null where the parrot rests.
  const along = async () => {
    if (!singing()) return null;
    const bpm = 60 + values[35] * 120, n = many(), runs = [];
    let bar = 0;
    for (let i = 0; i < n; bar += barsOf(i++)) { const k = tapeAt(i), last = runs.at(-1); if (k >= 0 && k === last?.k && last.to === bar) last.to += barsOf(i); else if (k >= 0) runs.push({ k, from: bar, to: bar + barsOf(i) }); }
    const o = new OfflineAudioContext(2, Math.ceil(bar * barOf(bpm) * RATE), RATE);
    for (const { k, from, to } of runs) {
      const t = keys[k], [zero, end] = span(t), g = o.createGain(), a = from * barOf(bpm), b = to * barOf(bpm);
      g.gain.setValueAtTime(0, a); g.gain.linearRampToValueAtTime(t.loud ** 1.6 * 1.25 * 0.766, a + 0.002);
      g.gain.setTargetAtTime(0, Math.max(a, b - 0.03), 0.008);
      g.connect(o.destination);
      for (const l of t.lanes) if (!l.off) {
        const s = o.createBufferSource(), d = l.styled ?? l.data, x = o.createBuffer(d.length, d[0].length, RATE);
        d.forEach((c, i) => x.copyToChannel(c, i));
        s.buffer = x; s.loop = true; s.loopStart = zero; s.loopEnd = end; s.playbackRate.value = sync(t) ? bpm / t.bpm : 1;
        s.connect(g); s.start(a, zero); s.stop(b);
      }
    }
    const made = await o.startRendering();
    return [made.getChannelData(0), made.getChannelData(1)];
  };
  // Lays them over a wave file, or makes one of them alone, like the head of the one given.
  const blend = async (pieces, tape, alone = false) => {
    const file = new Uint8Array(await new Blob(pieces).arrayBuffer()), x = new Int16Array(file.buffer, 44, (file.length - 44) >> 1), sum = new Float32Array(x.length);
    let top = 0;
    for (let i = 0; i < x.length; i++) { sum[i] = (alone ? 0 : x[i] / 32768) + (tape[i & 1][i >> 1] ?? 0); top = Math.max(top, Math.abs(sum[i])); }
    const by = Math.min(1, 0.98 / top) * 32767;
    for (let i = 0; i < x.length; i++) x[i] = Math.round(sum[i] * by);
    return [file];
  };
  const stop = (key, seats = true) => {
    const v = live[key];
    if (!v) return;
    hush(v);
    live[key] = null;
    taps = []; set(key, TAPS, 0);
    show(key);
    if (seats) set(key, SEATS, 0);
    h.drain();
    if (!playing() && !friends()) { set(key, CLOCK, 0); h.drain(); }
  };
  // The speed or the first beat of a tape that plays was wrong: the band starts again with its next bar.
  const again = key => {
    const t = keys[key], v = live[key];
    span(t); show(key); changed(key);
    if (!v || !sync(t)) return;
    const a = h.audio, bar = barOf(t.bpm), bpm = Math.round(t.bpm), p = where(v, a.currentTime + 0.1);
    const [zero, end] = span(t);
    let to = zero + Math.ceil((p - zero) / bar) * bar;
    const when = grid(a.currentTime + 0.1 + (to - p) / v.rate);
    if (to >= end - 0.01) to = zero;
    roll(key, when, to, bpm / t.bpm);
    h.at(Math.max(0.001, when - 0.012), () => set(key, CLOCK, 0));
    h.at(when, () => { set(key, TEMPO, bpm); set(key, TUNE, songs(t)); set(key, CLOCK, 1); });
    now = { t: when, phase: 0, bpm, runs: true }; ahead = when + 0.004;
  };
  let taps = [], tapKey = -1;
  const tap = key => {
    const t = keys[key], v = live[key], at = h.audio?.currentTime ?? 0;
    if (!v) { play(key); return; }
    if (tapKey !== key || (taps.length && at - taps[taps.length - 1][0] > 2.2)) taps = [];
    tapKey = key;
    taps.push([at, where(v, at - (h.audio.outputLatency || 0.02))]);
    set(key, TAPS, taps.length);
    if (taps.length < 4) return;
    const n = taps.length, each = (taps[n - 1][0] - taps[0][0]) / (n - 1) * v.rate; // in the time of the tape
    let bpm = 60 / each;
    while (bpm < 60) bpm *= 2;
    while (bpm > 180) bpm /= 2;
    // what was heard before is finer than a hand, when they agree
    const heard = [1, 2, 0.5].map(k => (t.heard?.bpm || 0) * k).find(b => Math.abs(b / bpm - 1) < 0.045);
    const spb = 60 / (heard || Math.round(bpm));
    // the first tap is the one
    let first = 0;
    taps.forEach(([, p], i) => { first += p - i * each; });
    first /= n;
    if (heard) { const f = t.heard.first; first = f + Math.round((first - f) / spb) * spb; }
    t.bpm = heard || Math.round(bpm); t.first = ((first % (spb * 4)) + spb * 4) % (spb * 4); t.sure = true;
    clearTimeout(tap.wait);
    tap.wait = setTimeout(() => { taps = []; set(key, TAPS, 0); again(key); }, each * 1000 / v.rate * 1.4);
  };

  // ---- a sound of your own, on the keys
  // The engine plays it, like any sound of the panel, so the arpeggio, the chords and the knobs work
  // on it too. Which key it is lies with the other deep values.
  let on = -1;
  const ring = (key, pitch, level = 0.9, when = 0) => {
    const t = keys[key], a = h.audio, l = t.lanes[0], s = a.createBufferSource(), g = a.createGain(), at = when || a.currentTime;
    s.buffer = bufferOf(l);
    s.playbackRate.value = 2 ** ((pitch - (t.pitch || 60)) / 12);
    const n = s.buffer.duration, long = Math.max(0.03, (t.to - t.from) * n);
    g.gain.setValueAtTime(0, at); g.gain.linearRampToValueAtTime((0.35 + 0.65 * level) * t.loud ** 1.6 * 1.3, at + 0.004);
    s.connect(g); g.connect(own);
    s.start(at, t.from * n, long);
    return { s, g, ends: at + long / s.playbackRate.value };
  };
  const said = () => {
    const t = keys[on];
    if (!t?.kind) return { rate: RATE, pitch: 60, loud: 0, data: new Float32Array(0) };
    const x = (t.lanes[0].styled ?? t.lanes[0].data)[0];
    return { rate: RATE, pitch: t.pitch || 60, loud: t.loud ** 1.6 * 1.3, data: x.slice(Math.floor(t.from * x.length), Math.ceil(t.to * x.length)) };
  };
  const teach = () => { if (on >= 0) h.say(said()); };
  const turned = () => { // the panel chose another key, or none
    const was = on;
    on = Math.round(deep[SAYS] * 4) - 1;
    if (was !== on && was >= 0) show(was);
    if (on >= 0) show(on);
    teach();
  };
  const wear = key => { h.put(SAYS, (key + 1) / 4); turned(); }; // -1 gives the keys back to the synth

  // ---- making keys
  const fill = (key, t) => {
    keys[key] = Object.assign({ kind: 0, lanes: [], name: 'tape', bpm: 0, first: 0, sure: false, loud: 0.8, style: 0, from: 0, to: 1, pitch: 0, root: -1, minor: 1, said: false }, t);
    keys[key].seconds = keys[key].lanes[0].data[0].length / RATE;
    span(keys[key]); show(key); waves(key); changed(key);
  };
  const even = (data, to = 0.13) => { // all about as loud as the band
    let e = 0, top = 0, n = 0;
    for (const c of data) for (let i = 0; i < c.length; i += 7) { const v = Math.abs(c[i]); if (v > 0.004) { e += v * v; n++; } top = Math.max(top, v); }
    const by = Math.min(to / Math.sqrt(e / (n || 1) || 1), 0.95 / (top || 1), 12);
    return by;
  };
  const scale = (data, by) => { for (const c of data) for (let i = 0; i < c.length; i++) c[i] *= by; return data; };
  // where a sound starts and ends, as parts of it
  const edges = x => {
    let top = 0;
    for (const v of x) top = Math.max(top, Math.abs(v));
    const loud = top * 0.07, n = 240;
    let a = 0, b = x.length;
    const e = i => { let m = 0; for (let j = i; j < i + n; j++) m = Math.max(m, Math.abs(x[j] ?? 0)); return m; };
    while (a < x.length && e(a) < loud) a += n;
    while (b > a + n && e(b - n) < loud * 0.7) b -= n;
    return [Math.max(0, a - 480) / x.length, Math.min(x.length, b + 1200) / x.length];
  };
  const asSound = (key, x, more = {}) => {
    const [from, to] = edges(x);
    fill(key, { kind: 1, lanes: [{ what: VOICE, data: scale([x], even([x], 0.2)) }], name: 'my sound', from, to, pitch: dripPitch(x.subarray(Math.floor(from * x.length), Math.ceil(to * x.length)), RATE), ...more });
  };
  const styled = async key => {
    const t = keys[key], n = Math.round(t.pitch) || 57;
    for (const l of t.lanes) if (t.said || t.kind || l.what === VOICE) {
      const s = t.style ? await Promise.all(l.data.map(c => job('dripStyle', c, RATE, t.style, t.kind ? n : 45))) : null;
      if (keys[key] !== t) return;
      l.styled = s; l.buffer = null;
    }
    changed(key);
  };

  // ---- recording
  let rec = null, mic = null;
  const silence = () => { mic?.stream.getTracks().forEach(t => t.stop()); try { mic?.node.disconnect(); mic?.src.disconnect(); } catch {} mic = null; };
  const over = () => { rec = null; silence(); set(0, REC, 0); set(0, REC_BARS, 0); set(0, REC_WAIT, 0); set(0, REC_LEVEL, 0); };
  const line = () => {
    rec.long = [0, 1, 2, 4][Math.round(deep[LISTENS] * 3)];
    const waits = now.runs && deep[STARTS] < 0.5;
    rec.band = waits || (rec.long > 0 && !rec.keys);
    rec.bpm = now.runs ? now.bpm : Math.round(60 + values[35] * 120);
    rec.from = waits ? nextBar(h.audio.currentTime + 0.45) : rec.band ? h.audio.currentTime : 0;
    rec.all = []; set(0, REC_BARS, rec.band ? 0.01 : 0);
  };
  const record = async (key, hand, keysToo, page) => { // for the keys, or for the band
    if (rec) return;
    const mine = rec = { key, hand, keys: keysToo, page, all: [], live: 0, band: false, from: 0 };
    try {
      const stream = navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: now.runs, noiseSuppression: false, autoGainControl: true } });
      await ready();
      const s = await stream;
      if (rec !== mine) return s.getTracks().forEach(t => t.stop());
      const a = h.audio, src = a.createMediaStreamSource(s);
      let node;
      const got = (x, t) => {
        if (rec !== mine) return;
        mine.all.push([x, t]);
        let m = 0;
        for (const v of x) m = Math.max(m, Math.abs(v));
        if ((mine.n = (mine.n || 0) + 1) % 3 === 0) { set(0, REC_LEVEL, Math.min(1, Math.max(m, mine.m || 0) * 1.6)); mine.m = 0; } else mine.m = Math.max(m, mine.m || 0);
      };
      try { node = new AudioWorkletNode(a, 'ear', { numberOfOutputs: 1 }); node.port.onmessage = e => got(e.data.x, e.data.t); }
      catch { node = a.createScriptProcessor(1024, 1, 1); node.onaudioprocess = e => got(e.inputBuffer.getChannelData(0).slice(), a.currentTime - 1024 / a.sampleRate); }
      const mute = a.createGain(); mute.gain.value = 0;
      src.connect(node); node.connect(mute); mute.connect(a.destination);
      mic = { stream: s, src, node };
      mine.live = a.currentTime;
      line();
      set(0, REC_TIME, 0); set(key, REC, key + 1);
    } catch (e) {
      if (rec === mine) over();
      tell(e?.name === 'NotFoundError' ? 'No microphone found here, so the parrot says something itself.' : 'The microphone is off, so the parrot says something itself.');
      if (!keys[key]) { await hello(key); repeat(key); }
    }
  };
  // a whole-number length of bars is worth waiting for
  const finish = async (held = false) => {
    const r = rec;
    if (!r || r.ending) return;
    if (!r.live) return over();
    const a = h.audio, late = (a.outputLatency || 0.01) + (a.baseLatency || 0.005) + 0.012;
    let from = r.live, to = a.currentTime, bars = 0;
    if (r.band && !held) {
      if (to < r.from) return over();
      bars = r.long || Math.max(1, Math.round((to - r.from) / barOf(r.bpm)));
      from = r.from; to = from + bars * barOf(r.bpm);
      r.ending = true;
      while (rec === r && a.currentTime < to + late + 0.03) await sleep(10);
      if (rec !== r) return;
      from += late; to += late;
    }
    const x = new Float32Array(Math.round((to - from) * RATE)), by = a.sampleRate / RATE;
    // the pieces, each where it was heard
    let raw = new Float32Array(Math.round((to - from) * a.sampleRate) + 2048);
    for (const [y, t] of r.all) { const at = Math.round((t - from) * a.sampleRate); for (let i = Math.max(0, -at); i < y.length && at + i < raw.length; i++) raw[at + i] = y[i]; }
    if (by !== 1) raw = resample(raw, by);
    x.set(raw.subarray(0, x.length));
    over();
    let top = 0;
    for (const v of x) top = Math.max(top, Math.abs(v));
    if (x.length < RATE * 0.12 || top < 0.006) return tell('The parrot heard nothing. Come a little closer and try again.');
    const short = x.length < RATE * (SHORT + 0.01);
    if (r.page && x.length <= RATE * 10) { const was = keys[r.key]; asSound(r.key, x, { name: was?.said ? was.name : word(r.key), said: true, style: was?.kind ? was.style : 0 }); repeat(r.key); }
    else if (bars && !(r.keys && short)) {
      for (let i = 0; i < 480; i++) { x[i] *= i / 480; x[x.length - 1 - i] *= i / 480; }
      fill(r.key, { lanes: [{ what: VOICE, data: scale([x], even([x])) }], name: word(r.key), said: true, bpm: r.bpm, first: 0, sure: true });
      play(r.key, { seam: true });
    } else if (short || held) { asSound(r.key, x, { name: word(r.key), said: true }); repeat(r.key); }
    else {
      const found = await job('dripListen', x, RATE);
      fill(r.key, { lanes: [{ what: VOICE, data: scale([x], even([x])) }], name: word(r.key), said: true, heard: found });
      play(r.key);
    }
  };
  const word = key => 'voice ' + (key + 1);
  // says it back once, then it is on the keys
  const repeat = async key => { if (!keys[key]?.kind) return; wear(key); await ready(); await sleep(260); const t = keys[key]; if (!t?.kind) return; ring(key, t.pitch || 60); };

  // ---- what is on the tapes from the start, all of it made here
  const DEMO = 11, DEMO_BARS = 8;
  const grooveOf = n => { // the values of a song, from a panel nobody sees
    const p = block(w.drip_panel_size()), out = block(16), row = block(74 * 4), v = new Float32Array(74), d = new Float32Array(deep.length).fill(-1e9);
    w.drip_panel_init(p); w.drip_preset(0, row, 74);
    v.set(new Float32Array(w.memory.buffer, row, 74)); v.forEach((x, i) => w.drip_panel_param(p, i, x));
    w.drip_tape_song(p, n);
    for (let kind; (kind = w.drip_panel_poll(p, out, 2)) !== 0;) { const [a, b] = new Float32Array(w.memory.buffer, out, 2); if (kind === 1) v[a] = b; if (kind === 10) d[a] = b; }
    for (const [at, size] of [[p, w.drip_panel_size()], [out, 16], [row, 74 * 4]]) w.blood_free(at, size, 16);
    return [v, d];
  };
  const TUNE_ = [ // beat, how many, note over c, vowels
    [0, 1, 7, 'a', 'a', 'l'], [1, .5, 7, 'a', 'a', 'l'], [1.5, 1, 10, 'a', 'a', 'l'], [2.5, 1.2, 7, 'a', 'o', 'l'], [4, .5, 5, 'a', 'a', 'l'], [4.5, .5, 7, 'a', 'a', 'l'], [5, 2.4, 3, 'u', 'u', 'n'],
    [8, 1, 3, 'a', 'a', 'l'], [9, .5, 5, 'a', 'a', 'l'], [9.5, 1, 7, 'a', 'a', 'l'], [10.5, 1.2, 5, 'a', 'o', 'l'], [12, .5, 3, 'a', 'a', 'l'], [12.5, .5, 0, 'a', 'a', 'l'], [13, 2.6, 0, 'u', 'u', 'n'],
    [16, 1, 7, 'a', 'a', 'l'], [17, .5, 10, 'a', 'a', 'l'], [17.5, 1, 12, 'a', 'a', 'l'], [18.5, 1.2, 10, 'a', 'o', 'l'], [20, .5, 7, 'a', 'a', 'l'], [20.5, .5, 5, 'a', 'a', 'l'], [21, 2.4, 7, 'u', 'i', 'n'],
    [24, .5, 3, 'a', 'a', 'l'], [24.5, .5, 5, 'a', 'a', 'l'], [25, .5, 7, 'a', 'a', 'l'], [25.5, 1, 5, 'a', 'a', 'l'], [26.5, 1.2, 3, 'a', 'o', 'l'], [28, 3.2, 0, 'u', 'u', 'n'],
  ];
  const demo = async key => {
    keys[key] = null;
    set(key, STATE, LOADS); set(key, AT, 0.1);
    const [v, d] = grooveOf(DEMO), bpm = 60 + v[35] * 120, up = Math.round(d[2215] * 24) - 12, spb = 60 / bpm, long = DEMO_BARS * 4 * spb;
    let done = 0.1;
    const far = x => { set(key, AT, done += 0.22); return x; };
    const [beat, bass, music, voice] = await Promise.all([0, 1, 2].map(p => job('dripGroove', h.bytes, RATE, v, d, long, p).then(far))
      .concat(job('dripSing', TUNE_.map(([at, n, k, a, b, c]) => [at * spb, n * spb * 0.92, 60 + up + k, a, b, c]), long, RATE).then(far)));
    const by = even(bass, 0.12);
    scale([voice], even([voice], 0.1)); scale(beat, even(beat, 0.14)); scale(bass, by); scale(music, even(music, 0.09));
    let top = 0; // together they leave room for the band
    for (let i = 0; i < voice.length; i++) for (const c of [0, 1]) top = Math.max(top, Math.abs(voice[i] + beat[c][i] + bass[c][i] + music[c][i]));
    demo.top = top;
    if (top > 0.85) for (const l of [[voice], beat, bass, music]) scale(l, 0.85 / top);
    fill(key, { name: 'corner shop', demo: true, bpm, first: 0, sure: true, root: (up + 12) % 12, minor: 1, lanes: [
      { what: VOICE, data: [voice] }, { what: BEAT, data: beat }, { what: BASS, data: bass }, { what: MUSIC, data: music }] });
  };
  const hello = async key => {
    const x = await job('dripSing', [[0.02, 0.2, 60, 'e', 'e', 'h'], [0.22, 0.42, 62, 'o', 'u', 'l']], 0.85, RATE, 1.2);
    asSound(key, x, { name: 'hello', said: true, demo: true });
  };

  // ---- files
  const laneOf = name => /vocal|vox|voice|sing|acap/i.test(name) ? VOICE : /drum|beat|perc|kick/i.test(name) ? BEAT : /bass/i.test(name) ? BASS : /guitar|piano|keys|music|other|inst|back|chord|synth|melod|karaoke|minus/i.test(name) ? MUSIC : SONG;
  const WORDS = /\b(vocals?|vox|voice|singing|acapella|drums?|beat|percussion|bass|guitar|piano|keys|music|others?|instrumental|backing|track|chords|synth|stems?|no_vocals|minus one|karaoke)\b/gi;
  const isSound = f => /^audio\//.test(f.type) || /\.(mp3|wav|m4a|aac|ogg|oga|opus|flac|aiff?|webm|mp4)$/i.test(f.name);
  const decode = async data => {
    const b = await new OfflineAudioContext(2, 8, RATE).decodeAudioData(data.slice().buffer);
    return Array.from({ length: Math.min(2, b.numberOfChannels) }, (_, i) => b.getChannelData(i).slice());
  };
  const room4 = () => {
    for (const k of [target, 0, 1, 2, 3]) if (k >= 0 && !keys[k] && !busy.has(k)) return k;
    return -1;
  };
  let target = -1;
  const busy = new Set();
  const pack = async files => { // [name, bytes] of one song, or of its parts
    const key = room4();
    target = -1;
    if (key < 0) return tell('All four keys are full. Remove one first.');
    busy.add(key); set(key, STATE, LOADS); set(key, AT, 0.05);
    try {
      let lanes = [];
      for (const [i, [name, bytes]] of files.entries()) {
        lanes.push({ what: laneOf(name), file: name, bytes, data: await decode(bytes) });
        set(key, AT, 0.1 + 0.6 * (i + 1) / files.length);
      }
      if (lanes.length > 1) for (const l of lanes) if (l.what === SONG) l.what = MUSIC;
      // one of each kind; what comes twice is laid on top, and a whole song next to its parts is left out
      const long = Math.max(...lanes.map(l => l.data[0].length)), few = lanes.length > 2 && long > RATE * 150, kinds = [];
      lanes.sort((a, b) => a.what - b.what);
      for (const l of lanes) {
        if (few && l.data.length > 1) l.data = [mixDown(l.data)];
        l.data = l.data.map(c => { if (c.length === long) return c; const d = new Float32Array(long); d.set(c); return d; });
        const same = kinds.find(k => k.what === l.what);
        if (!same) { kinds.push({ what: l.what, data: l.data, from: [[l.file, l.bytes]] }); continue; }
        same.data.forEach((c, i) => { const d = l.data[i] ?? l.data[0]; for (let j = 0; j < long; j++) c[j] += d[j]; });
        same.from.push([l.file, l.bytes]);
      }
      const mix = new Float32Array(long);
      for (const l of kinds) { const m = mixDown(l.data); for (let i = 0; i < long; i++) mix[i] += m[i]; }
      const by = even([mix], 0.13);
      kinds.forEach(l => scale(l.data, by)); scale([mix], by);
      const name = files[0][0].replace(/^.*\//, '').replace(/\.\w+$/, '').replace(/_/g, ' ').replace(WORDS, '').replace(/[()[\]]/g, '').replace(/[\s-]+$|^[\s-]+/g, '').replace(/\s+/g, ' ').trim().toLowerCase() || 'song';
      if (long < RATE * SHORT) { asSound(key, mix, { name, file: files }); w.drip_tape_set(panel, key, OPEN, 1); repeat(key); return; }
      const heard = await job('dripListen', mix, RATE);
      const sure = heard.sure > 1.1 && heard.pulse > 0.35;
      if (deep[G_MODE] < 0.1) h.put(G_MODE, 1); // a song plays with the band
      fill(key, { lanes: kinds, name, heard: sure ? heard : null, bpm: sure ? heard.bpm : 0, first: heard.first, sure, root: sure && heard.match > 0.45 ? heard.root : -1, minor: heard.minor });
      set(key, OPEN, 1);
      tell(sure ? 'The band follows the song. Let it play, or hand a part to a friend.' : 'The parrot can’t find the beat. Tap along, and the band joins in.');
      play(key);
    } catch { keys[key] = null; show(key); tell('The parrot can’t read that file.'); } finally { busy.delete(key); }
  };
  const unzip = async data => {
    const v = new DataView(data.buffer, data.byteOffset, data.length), out = [];
    let end = data.length - 22;
    while (end >= 0 && v.getUint32(end, true) !== 0x06054b50) end--;
    if (end < 0) return out;
    for (let n = Math.min(64, v.getUint16(end + 10, true)), at = v.getUint32(end + 16, true); n-- && v.getUint32(at, true) === 0x02014b50;) {
      const how = v.getUint16(at + 10, true), size = v.getUint32(at + 20, true), a = v.getUint16(at + 28, true), from = v.getUint32(at + 42, true);
      const name = new TextDecoder().decode(data.subarray(at + 46, at + 46 + a)), start = from + 30 + v.getUint16(from + 26, true) + v.getUint16(from + 28, true);
      let body = data.slice(start, start + size);
      if (how === 8) body = new Uint8Array(await new Response(new Blob([body]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer());
      if (!name.endsWith('/') && !/(^|\/)(\.|__MACOSX)/.test(name)) out.push(new File([body], name));
      at += 46 + a + v.getUint16(at + 30, true) + v.getUint16(at + 32, true);
    }
    return out;
  };
  // Takes what is for the parrot, and gives back the rest.
  const take = async list => {
    const rest = [], sounds = [];
    for (const f of list) {
      if (f.size > 120 << 20) { rest.push(f); continue; }
      if (/\.zip$/i.test(f.name)) { try { rest.push(...await take(await unzip(new Uint8Array(await f.arrayBuffer())))); } catch { rest.push(f); } continue; }
      if (isSound(f)) { sounds.push([f.name, new Uint8Array(await f.arrayBuffer())]); continue; }
      if (f.size > 8 && new TextDecoder().decode(new Uint8Array(await f.slice(0, 8).arrayBuffer())) === 'dripall1') { try { await open(new Uint8Array(await f.arrayBuffer())); } catch { tell('That file is broken, or from a newer drip.'); } continue; }
      rest.push(f);
    }
    if (sounds.length) pack(sounds.slice(0, 12));
    return rest;
  };

  // ---- all of it in one file: the song, every knob, the tapes and your voice
  const to16 = x => { const o = new Int16Array(x.length); for (let i = 0; i < x.length; i++) o[i] = clamp(Math.round(x[i] * 32767), -32768, 32767); return new Uint8Array(o.buffer); };
  const NAMES = ['kind', 'name', 'bpm', 'first', 'sure', 'loud', 'style', 'from', 'to', 'pitch', 'root', 'minor', 'said', 'demo'];
  const wrapped = async (song = new Uint8Array(), more = {}) => {
    const parts = [], put = b => { parts.push(b); return b.length; };
    const head = { ...more, song: put(song), on, tapes: keys.map((t, k) => t && {
      ...Object.fromEntries(NAMES.map(n => [n, t[n]])), plays: !!live[k] && !sung,
      lanes: t.lanes.map(l => t.demo ? { what: l.what, off: l.off } : l.from ? { what: l.what, off: l.off, files: l.from.map(([n, b]) => [n, put(b)]) } : { what: l.what, off: l.off, raw: l.data.map(c => put(to16(c))) }),
    }) };
    const text = new TextEncoder().encode(JSON.stringify(head)), top = new Uint8Array(12);
    top.set(new TextEncoder().encode('dripall1')); new DataView(top.buffer).setUint32(8, text.length, true);
    return new Uint8Array(await new Blob([top, text, ...parts]).arrayBuffer());
  };
  const share = async () => {
    const moved = {};
    deep.forEach((v, i) => { if (v !== h.rests[i]) moved[i] = v; });
    const all = await wrapped(same(h.song(), blank) ? undefined : h.song() ?? undefined, { values: [...values].map((v, i) => i === 34 ? 0 : v), deep: moved });
    tell('The song, the tapes and your voice, all in one file.');
    share.last = all;
    await h.deliver(((singing() && h.songName()) || (keys.find(Boolean)?.name ?? 'drip')).replace(/[^\p{L}\p{N} -]/gu, '') + '.dripall', all);
  };
  const unwrap = data => {
    const n = new DataView(data.buffer, data.byteOffset).getUint32(8, true), head = JSON.parse(new TextDecoder().decode(data.subarray(12, 12 + n)));
    let at = 12 + n;
    const cut = n => { at += n; return data.slice(at - n, at); };
    return { head, song: cut(head.song), cut };
  };
  const lay = async ({ head, cut }) => { // the keys, as they were
    for (let k = 0; k < 4; k++) {
      const t = head.tapes[k];
      keys[k] = null; show(k);
      if (!t) continue;
      set(k, STATE, LOADS);
      const { lanes, plays, ...rest } = t;
      if (t.demo) { await (t.kind ? hello(k) : demo(k)); Object.assign(keys[k], rest); keys[k].lanes.forEach((l, i) => { l.off = lanes[i].off; }); }
      else {
        const made = [];
        for (const l of lanes) {
          if (l.raw) { made.push({ what: l.what, off: l.off, data: l.raw.map(n => { const b = cut(n); return Float32Array.from(new Int16Array(b.buffer), v => v / 32767); }) }); continue; }
          const from = l.files.map(([name, n]) => [name, cut(n)]);
          let sum = null;
          for (const [, b] of from) { const d = await decode(b); if (!sum) sum = d; else sum.forEach((c, i) => (d[i] ?? d[0]).forEach((v, j) => { if (j < c.length) c[j] += v; })); }
          made.push({ what: l.what, off: l.off, data: sum, from });
        }
        const long = Math.max(...made.map(l => l.data[0].length)), mix = new Float32Array(long);
        for (const l of made) { l.data = l.data.map(c => { const d = new Float32Array(long); d.set(c); return d; }); mixDown(l.data).forEach((v, i) => { mix[i] += v; }); }
        if (made[0].from) { const by = even([mix], t.kind ? 0.2 : 0.13); made.forEach(l => scale(l.data, by)); }
        fill(k, { ...rest, lanes: made });
      }
      if (keys[k].style) await styled(k);
      span(keys[k]); show(k); waves(k);
      if (k === on) teach();
    }
    last = head.tapes.flatMap((t, k) => t?.plays ? [k] : []);
  };
  const open = async data => {
    const all = unwrap(data), { head, song } = all;
    allStop();
    wear(-1);
    if (song.length) { h.takeSong(song); h.drain(); }
    head.values.forEach((v, i) => { if (Number.isFinite(v) && i in values) { values[i] = v; w.drip_panel_param(panel, i, v); } });
    deep.forEach((_, i) => { const v = Number.isFinite(head.deep[i]) ? head.deep[i] : h.rests[i]; if (deep[i] !== v) { deep[i] = v; w.drip_panel_deep(panel, i, v); } });
    h.tellAll();
    await lay(all);
    wear(head.on >= 0 && keys[head.on] ? head.on : -1);
    tell('All of it came in. Press play.');
  };

  // ---- what is on the keys stays for the next visit, where the browser has room
  const shelf = mode => new Promise((yes, no) => {
    const ask = indexedDB.open('drip.parrot', 1);
    ask.onupgradeneeded = () => ask.result.createObjectStore('all');
    ask.onerror = () => no(ask.error);
    ask.onsuccess = () => yes([ask.result, ask.result.transaction('all', mode).objectStore('all')]);
  });
  const done = (db, ask) => new Promise((yes, no) => { ask.onsuccess = () => { db.close(); yes(ask.result); }; ask.onerror = () => { db.close(); no(ask.error); }; });
  let keeps = false;
  const keep = async () => { try { const all = await wrapped(), [db, all_] = await shelf('readwrite'); await done(db, all_.put(all, 'keys')); keep.size = all.length; } catch {} };
  const changed = key => {
    if (key === on) teach();
    if (!keeps) return;
    clearTimeout(keep.wait);
    keep.wait = setTimeout(keep, 900);
  };

  // ---- what the panel asks for
  let last = [];
  const allStop = (seats = false) => { const was = live.flatMap((v, i) => v ? [i] : []); if (was.length) last = was; for (const k of was) stop(k, seats); if (!seats) set(0, SEATS, -1); };
  let down = { key: -1, t: 0 };
  const hear = (key, what, value) => {
    const t = keys[key];
    if (what === 92) return allStop(value === 1); // all stop
    if (what === 93) {
      const was = last;
      if (value === 1 && !was.length) { const k = keys.findIndex(Boolean); if (k >= 0) { if (keys[k].kind) wear(on === k ? -1 : k); else play(k); } return; }
      (async () => { for (const [i, k] of was.entries()) if (keys[k]) await play(k, { fresh: i === 0, keep: value !== 1 }); })();
      return;
    }
    if (what === 90) {
      down = { key, t: performance.now() };
      if (rec) { if (rec.key === key) finish(); return; }
      if (busy.has(key)) return;
      if (!t) return void record(key, true, value > 0.5, value > 1.5);
      if (t.kind) { ready(); wear(on === key ? -1 : key); } else if (live[key]) stop(key); else play(key);
      return;
    }
    if (what === 91) {
      if (!rec || rec.key !== key || !rec.hand) return;
      // held down while speaking, or only tapped
      if (rec.live && h.audio.currentTime - rec.live > 0.4) finish(true); else rec.hand = false;
      return;
    }
    if (what === 40 && value > 2.5) return void record(key, true, true, true);
    if (what === 40) return void record(key, false, value > 1.5);
    if (what === 44) return void finish();
    if (what === 45) { if (rec?.live) { rec.live = h.audio.currentTime; line(); set(0, REC, 0); set(0, REC_TIME, 0); set(0, REC, rec.key + 1); } return; }
    if (what === 41) { target = key; return h.wish(0); }
    if (what === 42) { busy.add(key); demo(key).then(() => { busy.delete(key); play(key); }, () => { busy.delete(key); show(key); }); return; }
    if (!t) return;
    if (what === 2) return h.wish(-2);
    if (what === 3) { stop(key); keys[key] = null; show(key); changed(key); return; }
    if (what === 4) { t.loud = value; if (live[key]) live[key].out.gain.setTargetAtTime(value ** 1.6 * 1.25, h.audio.currentTime, 0.02); return changed(key); }
    if (what === 5 && t.kind) { // a sound becomes a tape: once in as many bars as it needs
      const was = on === key;
      if (was) wear(-1);
      const bpm = now.runs ? now.bpm : Math.round(60 + values[35] * 120), bar = barOf(bpm), x = t.lanes[0].data[0], piece = x.subarray(Math.floor(t.from * x.length), Math.ceil(t.to * x.length)), n = Math.ceil(piece.length / RATE / bar - 0.05);
      const y = new Float32Array(Math.round(Math.max(1, n) * bar * RATE)); y.set(piece.subarray(0, y.length));
      fill(key, { ...t, kind: 0, lanes: [{ what: VOICE, data: [y] }], from: 0, to: 1, bpm, first: 0, sure: true, short: t });
      styled(key).then(() => play(key));
      return;
    }
    if (what === 6 && !t.kind) { // and a tape becomes a sound: its voice, from where it is loudest
      stop(key);
      if (t.short) { keys[key] = null; fill(key, { ...t.short, style: t.style }); styled(key).then(() => repeat(key)); return; }
      const l = t.lanes.find(l => l.what === VOICE) ?? t.lanes[0], x = mixDown(l.data);
      let top = 0, at = 0;
      for (let i = 0; i + 4800 < x.length; i += 4800) { let e = 0; for (let j = 0; j < 4800; j += 8) e += x[i + j] ** 2; if (e > top) { top = e; at = i; } }
      const from = Math.max(0, at - 9600), piece = x.slice(from, from + RATE * 2);
      asSound(key, piece, { name: t.name, said: true, style: t.style, loud: t.loud });
      styled(key).then(() => repeat(key));
      return;
    }
    if (what >= 10 && what < 14) { const l = t.lanes[what - 10]; l.off = value > 0.5; live[key]?.voices[what - 10].g.gain.setTargetAtTime(l.off ? 0 : 1, h.audio.currentTime, 0.015); return changed(key); }
    if (what === 20) return tap(key);
    if (what === 21 || what === 22) { if (!t.bpm) return; const b = t.bpm * (what === 21 ? 0.5 : 2); if (b < 60 || b > 180) return tell('The band plays from 60 to 180 beats a minute.'); t.bpm = b; return again(key); }
    if (what === 23 || what === 24) { const b = (t.bpm ? Math.round(t.bpm) : Math.round(now.bpm || 100)) + (what === 24 ? 1 : -1); if (b < 60 || b > 180) return; t.bpm = b; t.sure = true; return again(key); }
    if (what >= 30 && what < 34) {
      t.style = what - 30; set(key, STYLE, t.style);
      styled(key).then(() => { if (t.kind) ring(key, t.pitch || 60); else if (live[key]) roll(key, h.audio.currentTime + 0.02, where(live[key], h.audio.currentTime + 0.02), live[key].rate); });
      return ready();
    }
    if (what === 94) { t.from = clamp(value, 0, t.to - 0.03); set(key, FROM, t.from); return changed(key); }
    if (what === 95) { t.to = clamp(value, t.from + 0.03, 1); set(key, TO, t.to); return changed(key); }
    if (what === 96) {
      if (t.kind) { ready().then(() => ring(key, t.pitch || 60)); return; }
      const v = live[key];
      let to = value * t.seconds;
      const [zero, end] = span(t), bar = sync(t) ? barOf(t.bpm) : 0;
      if (bar) to = zero + clamp(Math.floor((to - zero) / bar), 0, t.bars - 1) * bar;
      if (!v) return void play(key, { from: clamp(to, zero, end - 0.05) });
      const at = h.audio.currentTime + 0.02;
      if (bar) to += phaseAt(at) * bar;
      roll(key, at, clamp(to, zero, end - 0.02), v.rate);
    }
  };

  // ---- every picture
  const samples = new Float32Array(512);
  let mouth = 0, talk = 0, count = 0;
  const tick = () => {
    const a = h.audio;
    if (!a) return;
    const t = a.currentTime;
    sing(t);
    for (let k = 0; k < 4; k++) {
      const v = live[k], tape = keys[k];
      if (!v) continue;
      if (v.waits && t >= v.at) { v.waits = false; set(k, STATE, PLAYS); }
      if (t >= v.at) set(k, AT, where(v, t) / tape.seconds);
      // stays with the band: at its speed, and a little more or less until the bars meet
      if (!sync(tape) || !now.runs || t < v.at + 0.1 || t < ahead + 0.05 || count % 4) continue;
      const bar = barOf(tape.bpm), mine = (where(v, t) - v.zero) / bar;
      let off = phaseAt(t) - (mine - Math.floor(mine));
      off -= Math.round(off);
      const late = off * bar, rate = now.bpm / tape.bpm * (1 + (Math.abs(late) > 0.002 ? clamp(late * 1.2, -0.03, 0.03) : 0));
      tape.late = late;
      if (Math.abs(rate - v.rate) > 1e-5) speed(v, rate);
    }
    count++;
    if (rec?.live) {
      if (rec.band) { set(0, REC_WAIT, t < rec.from ? Math.ceil((rec.from - t) * rec.bpm / 60) : 0); set(0, REC_BARS, Math.max(0.01, (t - rec.from) / barOf(rec.bpm))); }
      set(0, REC_TIME, Math.max(0, t - (rec.band ? rec.from : rec.live)));
      const since = t - (rec.band ? rec.from : rec.live);
      if (since > (rec.long ? rec.long * barOf(rec.bpm) - (rec.band ? 0.2 * barOf(rec.bpm) : 0) : LONGEST)) finish();
    }
    if (ears) {
      ears.getFloatTimeDomainData(samples);
      let e = 0;
      for (const v of samples) e += v * v;
      mouth = Math.max(clamp(Math.sqrt(e / 512) * 5.5, 0, 1), mouth * 0.82);
      set(0, MOUTH, mouth < 0.03 ? 0 : mouth);
      if (count % 6 === 0) tune();
    }
    const tele = new Float32Array(w.memory.buffer, h.tele, h.teleSize);
    if (on >= 0 && keys[on]?.kind) { // the beak goes with what the keys say
      let down = false;
      for (let n = 0; n < 128 && !down; n++) down = tele[8 + n] > 0.5;
      talk = Math.max(down ? clamp(tele[0] * 2.2, 0, 1) : 0, talk * 0.8);
      if (talk > mouth) set(0, MOUTH, talk);
    }
    if (playing()) tele[0] = Math.max(tele[0], mouth * 0.5);
  };
  let blank = null;
  const same = (a, b) => a?.length === b?.length && a.every((v, i) => v === b[i]);
  const begin = async () => {
    set(0, ABLE, 1);
    blank = h.song();
    on = Math.round(deep[SAYS] * 4) - 1;
    for (const k of [0, 1, 2, 3]) busy.add(k);
    try {
      const [db, all] = await shelf('readonly'), was = await done(db, all.get('keys'));
      if (was) { await lay(unwrap(was)); keeps = true; for (const k of [0, 1, 2, 3]) busy.delete(k); return; }
    } catch {}
    // the first time there is a song of ours, and a word
    for (const k of [0, 1, 2, 3]) { keys[k] = null; show(k); }
    busy.delete(2); busy.delete(3);
    set(0, STATE, LOADS);
    await Promise.all([demo(0), hello(1)].map((p, k) => p.catch(() => show(k)).finally(() => busy.delete(k))));
    keeps = true;
    changed(-1);
  };
  return { hear, teach, turned, said: () => on >= 0 && keys[on]?.kind ? said() : null, clock, tick, take, share, singing, along, blend, begin, open, get state() { return { keys, live, now, song, on, rec, share: share.last, top: demo.top }; } };
};
