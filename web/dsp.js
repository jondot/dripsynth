// What the parrot works out about sound. Plain functions on lists of samples, so that a worker, the
// page or a test can run them.
const fftPlan = n => {
  const cos = new Float32Array(n / 2), sin = new Float32Array(n / 2), turn = new Uint32Array(n), bits = Math.log2(n);
  for (let i = 0; i < n / 2; i++) { cos[i] = Math.cos(2 * Math.PI * i / n); sin[i] = Math.sin(2 * Math.PI * i / n); }
  for (let i = 0; i < n; i++) { let r = 0; for (let b = 0; b < bits; b++) r |= (i >> b & 1) << bits - 1 - b; turn[i] = r; }
  const hann = Float32Array.from({ length: n }, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / n));
  const re = new Float32Array(n), im = new Float32Array(n), mag = new Float32Array(n / 2);
  return (x, at) => {
    for (let i = 0; i < n; i++) { re[turn[i]] = (x[at + i] ?? 0) * hann[i]; im[i] = 0; }
    for (let size = 2; size <= n; size *= 2) {
      const half = size / 2, step = n / size;
      for (let i = 0; i < n; i += size) for (let j = 0; j < half; j++) {
        const a = i + j, b = a + half, c = cos[j * step], s = sin[j * step];
        const x = re[b] * c + im[b] * s, y = im[b] * c - re[b] * s;
        re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
      }
    }
    for (let i = 0; i < n / 2; i++) mag[i] = Math.hypot(re[i], im[i]);
    return mag;
  };
};
// Fewer samples a second, each the middle of some.
const thin = (x, by) => {
  const out = new Float32Array(Math.floor(x.length / by));
  for (let i = 0; i < out.length; i++) { let s = 0; for (let j = 0; j < by; j++) s += x[i * by + j]; out[i] = s / by; }
  return out;
};
const mixDown = channels => {
  const out = new Float32Array(channels[0].length);
  for (const c of channels) for (let i = 0; i < out.length; i++) out[i] += c[i] / channels.length;
  return out;
};

// How fast a song is, where its bars begin, and its key. `sure` says whether to believe it.
const dripListen = (x, rate) => {
  const by = Math.max(1, Math.round(rate / 22050)), sr = rate / by;
  // two minutes say it all
  const y = thin(x.length > rate * 120 ? x.subarray(0, rate * 120) : x, by);
  const N = 1024, hop = 256, fft = fftPlan(N), frames = Math.max(0, Math.floor((y.length - N) / hop));
  const nothing = { bpm: 0, first: 0, sure: 0, root: -1, minor: 1 };
  if (frames < 200) return nothing;
  const all = new Float32Array(frames), low = new Float32Array(frames), was = new Float32Array(N / 2);
  const deep = Math.round(140 * N / sr);
  for (let i = 0; i < frames; i++) {
    const m = fft(y, i * hop);
    for (let k = 1; k < N / 2; k++) {
      const v = Math.log1p(m[k] * 4), d = v - was[k];
      if (d > 0 && i) { all[i] += d; if (k <= deep) low[i] += d; }
      was[k] = v;
    }
  }
  const heavy = all.reduce((s, v) => s + v, 0) / (low.reduce((s, v) => s + v, 0) || 1);
  const calm = f => { // only what stands out of its surroundings
    const r = 40, out = new Float32Array(f.length); let s = 0;
    for (let i = -r; i < f.length; i++) { s += f[i + r] ?? 0; s -= f[i - r - 1] ?? 0; if (i >= 0) out[i] = Math.max(0, f[i] - s / (2 * r + 1) * 1.1); }
    return out;
  };
  const a = calm(all), b = calm(low), fps = sr / hop;
  const ac = new Float32Array(Math.ceil(fps * 60 / 50 * 4) + 2);
  for (let l = 1; l < ac.length; l++) { let s = 0; for (let i = l; i < frames; i++) s += a[i] * a[i - l]; ac[l] = s / (frames - l); }
  const zero = a.reduce((s, v) => s + v * v, 0) / frames || 1, mean = (a.reduce((s, v) => s + v, 0) / frames) ** 2;
  const near = l => { const i = Math.floor(l); return Math.max(ac[i] ?? 0, ac[i + 1] ?? 0, ac[i - 1] ?? 0); };
  let best = 0, bpm = 0;
  for (let t = 60; t < 180; t += 0.5) {
    const l = fps * 60 / t, s = (near(l) + near(l * 2) * 0.6 + near(l * 4) * 0.8 + near(l / 2) * 0.35) * Math.exp(-0.5 * (Math.log2(t / 108) / 0.62) ** 2);
    if (s > best) { best = s; bpm = t; }
  }
  // the turning of the whole song at one speed tells it to a hundredth
  const pull = t => {
    let sum = 0;
    for (const k of [1, 2, 4]) {
      const u = 2 * Math.PI * k * t / 60 / fps; let c = 0, s = 0;
      for (let i = 0; i < frames; i++) if (a[i]) { c += a[i] * Math.cos(u * i); s += a[i] * Math.sin(u * i); }
      sum += Math.hypot(c, s);
    }
    return sum;
  };
  let top = 0, at = bpm;
  for (const [span, step] of [[2, 0.1], [0.12, 0.01]]) {
    const mid = at; top = 0;
    for (let t = mid - span; t <= mid + span; t += step) { const s = pull(t); if (s > top) { top = s; at = t; } }
  }
  bpm = Math.abs(at - Math.round(at)) < 0.06 ? Math.round(at) : at;
  const total = a.reduce((s, v) => s + v, 0) || 1;
  const sure = top / total, pulse = (near(fps * 60 / bpm * 4) - mean) / (zero - mean || 1);
  // where the beat falls
  const beat = fps * 60 / bpm, slots = 64, fold = new Float32Array(slots);
  for (let i = 0; i < frames; i++) fold[Math.floor(i / beat % 1 * slots)] += a[i] + b[i] * heavy * 0.1;
  let peak = 0, slot = 0;
  for (let i = 0; i < slots; i++) { const s = fold[i] + 0.6 * (fold[(i + 1) % slots] + fold[(i + 63) % slots]); if (s > peak) { peak = s; slot = i; } }
  let c = 0, s = 0;
  for (let d = -3; d <= 3; d++) { const v = fold[(slot + d + slots) % slots]; c += v * d; s += v; }
  const late = 0.021; // a hit shows this much before the middle of its window
  let first = ((slot + 0.5 + c / (s || 1)) / slots) * beat / fps + late;
  const spb = 60 / bpm;
  first = (first % spb + spb) % spb;
  // and where the bar: the low hits, and the harmony changing
  const z = thin(y, 2), zr = sr / 2, M = 4096, big = fftPlan(M), beats = Math.floor((y.length / sr - first) / spb);
  const chroma = new Float32Array(12), four = [0, 0, 0, 0], turnings = [0, 0, 0, 0];
  const pcs = Int8Array.from({ length: M / 2 }, (_, k) => { const f = k * zr / M; return f < 60 || f > 2000 ? -1 : ((Math.round(69 + 12 * Math.log2(f / 440)) % 12) + 12) % 12; });
  let before = null;
  for (let n = 0; n < beats; n++) {
    const m = big(z, Math.round((first + n * spb) * zr)), h = new Float32Array(12);
    for (let k = 1; k < M / 2; k++) if (pcs[k] >= 0) h[pcs[k]] += Math.log1p(m[k] * 6) * (m[k] > m[k - 1] && m[k] > m[k + 1] ? 1 : 0.15);
    const size = Math.hypot(...h) || 1;
    for (let k = 0; k < 12; k++) { h[k] /= size; chroma[k] += h[k]; }
    if (before) { let d = 0; for (let k = 0; k < 12; k++) d += (h[k] - before[k]) ** 2; turnings[n % 4] += d; }
    before = h;
    const i = Math.round((first + n * spb - late) * fps);
    let hit = 0;
    for (let j = i - 2; j <= i + 2; j++) hit = Math.max(hit, b[j] ?? 0);
    four[n % 4] += hit;
  }
  const even = f => { const m = f.reduce((a, b) => a + b) / 4 || 1; return f.map(v => v / m); };
  const p = even(four), q = even(turnings);
  let bar = 0;
  for (let i = 1; i < 4; i++) if (p[i] + q[i] * 0.7 > p[bar] + q[bar] * 0.7 + 0.02) bar = i;
  first += bar * spb;
  // the key
  const major = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88], sad = [6.33, 2.68, 3.52, 5.38, 2.6, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17];
  const alike = (w, r) => {
    const mw = w.reduce((a, b) => a + b) / 12, mc = chroma.reduce((a, b) => a + b) / 12; let n = 0, d = 0, e = 0;
    for (let k = 0; k < 12; k++) { const u = w[k] - mw, v = chroma[(k + r) % 12] - mc; n += u * v; d += u * u; e += v * v; }
    return n / Math.sqrt(d * e || 1);
  };
  let root = -1, minor = 1, match = -2;
  for (let r = 0; r < 12; r++) for (const m of [0, 1]) { const s = alike(m ? sad : major, r); if (s > match) { match = s; root = r; minor = m; } }
  return { bpm, first, sure, pulse, root, minor, match };
};

// The pitch of a voice: a note as a number with its fraction, or 0 where there is none.
const dripPitch = (x, rate) => {
  const by = Math.max(1, Math.round(rate / 16000)), y = thin(x, by), sr = rate / by, n = 800, lo = Math.floor(sr / 700), hi = Math.ceil(sr / 70), found = [];
  let loud = 0;
  for (const v of y) loud = Math.max(loud, Math.abs(v));
  for (let at = 0; at + n + hi < y.length; at += 200) {
    let e = 0;
    for (let i = 0; i < n; i++) e += y[at + i] ** 2;
    if (Math.sqrt(e / n) < loud * 0.08) continue;
    const d = new Float32Array(hi + 1); let sum = 0, lag = 0;
    for (let l = 1; l <= hi; l++) { let s = 0; for (let i = 0; i < n; i += 2) { const v = y[at + i] - y[at + i + l]; s += v * v; } sum += s; d[l] = s * l / (sum || 1); }
    for (let l = lo; l < hi; l++) if (d[l] < 0.18 && d[l] <= d[l + 1]) { lag = l; break; }
    if (!lag) continue;
    const a = d[lag - 1], b = d[lag], c = d[lag + 1], off = (a - c) / (2 * (a - 2 * b + c) || 1);
    found.push(69 + 12 * Math.log2(sr / (lag + Math.max(-1, Math.min(1, off))) / 440));
  }
  if (found.length < 4) return 0;
  found.sort((a, b) => a - b);
  return found[found.length >> 1];
};

// The same sound longer or shorter at the same pitch: pieces laid over each other where they fit.
const dripStretch = (x, by) => {
  const size = 1536, half = size / 2, reach = 400, out = new Float32Array(Math.ceil(x.length * by) + size);
  let last = 0;
  for (let to = 0; to < out.length - size; to += half) {
    const want = Math.round(to / by);
    let best = want, top = -Infinity;
    if (to) for (let d = -reach; d <= reach; d += 4) {
      const at = want + d; if (at < 0) continue;
      let s = 0;
      for (let i = 0; i < half; i += 6) s += (x[at + i] ?? 0) * (x[last + half + i] ?? 0);
      if (s > top) { top = s; best = at; }
    }
    for (let i = 0; i < size; i++) out[to + i] += (x[best + i] ?? 0) * (to || i >= half ? 0.5 - 0.5 * Math.cos(2 * Math.PI * (i + 0.5) / size) : 1);
    last = best;
  }
  return out.subarray(0, Math.ceil(x.length * by));
};
const resample = (x, by) => {
  const out = new Float32Array(Math.floor(x.length / by));
  for (let i = 0; i < out.length; i++) { const p = i * by, k = Math.floor(p), f = p - k; out[i] = x[k] * (1 - f) + (x[k + 1] ?? 0) * f; }
  return out;
};
// 1 tiny and 2 giant are an octave away, so they stay in tune; 3 says it all on one note, `note`.
const dripStyle = (x, rate, style, note) => {
  if (style === 1) return resample(dripStretch(x, 2), 2);
  if (style === 2) return resample(dripStretch(x, 0.5), 0.5);
  if (style !== 3) return x;
  const step = rate / (440 * 2 ** ((note - 69) / 12)), size = Math.round(Math.min(step * 2, rate / 55)), out = new Float32Array(x.length + size);
  const wide = Math.round(rate / 70);
  for (let to = 0; to < x.length; to += step) {
    // each pulse from where the voice itself has one
    let at = Math.round(to), top = 0;
    for (let i = Math.round(to) - (wide >> 1); i < to + (wide >> 1); i++) if ((x[i] ?? 0) > top) { top = x[i]; at = i; }
    const from = Math.round(to);
    for (let i = 0; i < size; i++) out[from + i] += (x[at - (size >> 1) + i] ?? 0) * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / size));
  }
  return out.subarray(0, x.length);
};

// A groove of drip, rendered: one list of samples for each of `parts`, which are 0 to 2.
const dripGroove = (bytes, rate, values, deeps, seconds, part) => {
  const s = new DripSound(bytes, rate), m = [];
  values.forEach((v, i) => m.push(T_PARAM, i, i === 34 ? 0 : v, 0));
  deeps.forEach((v, i) => { if (part >= 0 && i >= 2212 && i < 2215 && i - 2212 !== part) v = 0; if (v !== -1e9) m.push(T_DEEP, i, v, 0); });
  s.take(m);
  const n = 480, l = new Float32Array(n), r = new Float32Array(n), total = Math.round(seconds * rate), left = new Float32Array(total), right = new Float32Array(total);
  for (let i = 0; i < 20; i++) s.render(l, r);
  s.take([T_PARAM, 34, 1, 0]);
  for (let at = 0; at < total; at += n) { s.render(l, r); const k = Math.min(n, total - at); left.set(l.subarray(0, k), at); right.set(r.subarray(0, k), at); }
  return [left, right];
};

// A small voice made of nothing: a buzz through the shape of a mouth. `notes` are [when, how long,
// note, vowel it starts on, vowel it ends on, consonant], in seconds.
const VOWELS = { a: [800, 1250, 2700], o: [480, 880, 2500], u: [340, 760, 2300], e: [560, 1900, 2650], i: [310, 2250, 3000], l: [330, 1100, 2700], n: [280, 1300, 2500] };
const dripSing = (notes, seconds, rate, size = 1.12) => {
  const out = new Float32Array(Math.round(seconds * rate));
  let phase = 0, was = notes[0]?.[2] ?? 60;
  for (const [at, long, note, from, to, start] of notes) {
    const n = Math.round(long * rate), o = Math.round(at * rate), soft = 0.05 * rate, rest = 0.09 * rate;
    const f = [[0, 0], [0, 0], [0, 0], [0, 0]], lead = start === 'l' || start === 'n' ? 0.055 : start === 'h' ? 0.07 : 0;
    let low = 0;
    for (let i = 0; i < n + rest && o + i < out.length; i++) {
      const t = i / rate, slide = Math.min(1, t / 0.07), vib = Math.sin(2 * Math.PI * 5.4 * t) * 0.28 * Math.min(1, Math.max(0, t - 0.18) * 4);
      const hz = 440 * 2 ** ((was + (note - was) * (0.5 - 0.5 * Math.cos(Math.PI * slide)) + vib - 69) / 12);
      phase = (phase + hz / rate) % 1;
      const buzz = phase < 0.6 ? Math.sin(Math.PI * phase / 0.6) ** 2 * (phase < 0.4 ? 1 : 1.4) : 0;
      low += (buzz - low) * 0.9;
      const noise = Math.random() * 2 - 1, breath = start === 'h' && t < lead ? 0.5 : 0.012;
      const src = (low - 0.32) * (start === 'h' && t < lead ? t / lead * 0.5 : 1) + noise * breath;
      const k = Math.min(1, Math.max(0, (t - long * 0.35) / (long * 0.5))), j = lead ? Math.min(1, t / lead) ** 3 : 1;
      let v = 0;
      for (let b = 0; b < 3; b++) {
        let hz = VOWELS[from][b] * (1 - k) + VOWELS[to][b] * k;
        if (start === 'l' || start === 'n') hz = VOWELS[start][b] * (1 - j) + hz * j;
        const w = 2 * Math.PI * hz * size / rate, r = Math.exp(-Math.PI * [70, 95, 160][b] / rate), y = src * (1 - r) * 2 + 2 * r * Math.cos(w) * f[b][0] - r * r * f[b][1];
        f[b][1] = f[b][0]; f[b][0] = y;
        v += y * [1, 0.75, 0.4][b];
      }
      const env = Math.min(1, i / soft) * (i > n ? Math.max(0, 1 - (i - n) / rest) : 1) * (lead && start !== 'h' ? 0.35 + 0.65 * j : 1);
      out[o + i] += v * env;
    }
    was = note;
  }
  let top = 0;
  for (const v of out) top = Math.max(top, Math.abs(v));
  for (let i = 0; i < out.length; i++) out[i] *= 0.7 / (top || 1);
  return out;
};
