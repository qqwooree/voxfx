// Plays the direct sound of Invite: small uncompressed pieces that may come late, twice, in the wrong order or not at all.
// It keeps only as much in reserve as the last twenty seconds really needed, and corrects the speed by a hair to hold it there.
const taps = 16, phases = 256, table = new Float32Array((phases + 1) * taps);
for (let p = 0; p <= phases; p++) {
  let sum = 0;
  for (let k = 0; k < taps; k++) { const x = k - 7 - p / phases, w = Math.abs(x) >= 8 ? 0 : .42 + .5 * Math.cos(Math.PI * x / 8) + .08 * Math.cos(2 * Math.PI * x / 8); sum += table[p * taps + k] = (Math.abs(x) < 1e-9 ? 1 : Math.sin(Math.PI * x) / (Math.PI * x)) * w; }
  for (let k = 0; k < taps; k++) table[p * taps + k] /= sum;
}
const size = 1 << 16, mask = size - 1;
class Direct extends AudioWorkletProcessor {
  constructor() {
    super();
    this.l = new Float32Array(size); this.r = new Float32Array(size); this.tag = new Float64Array(size).fill(-1);
    this.stream = -1; this.gaps = 0; this.lost = 0; this.margin = .008; this.volume = 1; this.gain = 0; this.report = 0; this.reset(48000);
    this.port.onmessage = ({ data }) => { if (data instanceof ArrayBuffer) this.take(data); else this.volume = data.volume; };
  }
  reset(rate) { this.rate = rate; this.end = 0; this.pos = 0; this.playing = false; this.shift = 0; this.lows = []; this.highs = []; this.low = Infinity; this.high = -Infinity; this.count = 0; this.trim = 0; this.started = 0; }
  take(data) {
    const head = new DataView(data), stream = head.getUint32(0, true), rate = head.getUint32(4, true), at = head.getUint32(8, true), pcm = new Int16Array(data, 12), n = pcm.length >> 1;
    if (stream !== this.stream) { if (stream < this.stream) return; this.stream = stream; this.reset(rate); this.end = this.pos = at; }
    if (at + n < this.pos - 16 || this.tag[at & mask] === at) return;            // too late, or the second copy
    if (at + n - this.pos > size - 4096) { this.pos = at; this.playing = false; }
    for (let i = 0; i < n; i++) { const j = (at + i) & mask; this.l[j] = pcm[2 * i] / 32768; this.r[j] = pcm[2 * i + 1] / 32768; this.tag[j] = at + i; }
    this.end = Math.max(this.end, at + n);
  }
  // A piece never came although later ones did: continue the wave from what was just heard
  mend(at) {
    let to = at; while (to < this.end && this.tag[to & mask] !== to) to++;
    let best = 480, score = -Infinity;
    for (let lag = 96; lag < 1200; lag += 2) { let c = 0, e = 1e-6; for (let i = 1; i <= 160; i += 2) { const a = this.l[(at - i) & mask] + this.r[(at - i) & mask], b = this.l[(at - i - lag) & mask] + this.r[(at - i - lag) & mask]; c += a * b; e += b * b; } const v = c / Math.sqrt(e); if (v > score) { score = v; best = lag; } }
    const blend = Math.min(64, this.end - to);
    for (let i = at; i < to + blend; i++) {
      const w = i < to ? 1 : 1 - (i - to + 1) / (blend + 1), from = i - best * (1 + Math.floor((i - at) / best));
      for (const x of [this.l, this.r]) x[i & mask] = w * x[from & mask] + (1 - w) * (i < to ? 0 : x[i & mask]);
      if (i < to) this.tag[i & mask] = i;
    }
    this.lost++;
  }
  // Too much in reserve after a hiccup: step forward to a place where the wave looks the same, and blend over
  skip(most) {
    const p = Math.floor(this.pos), first = Math.max(96, most - 2400); if (p + most + 400 >= this.end) return;
    let best = 0, score = -Infinity;
    for (let lag = first; lag <= most; lag += 2) { let c = 0, e = 1e-6; for (let i = 0; i < 240; i += 3) { const a = this.l[(p + i) & mask] + this.r[(p + i) & mask], b = this.l[(p + lag + i) & mask] + this.r[(p + lag + i) & mask]; c += a * b; e += b * b; } const v = c / Math.sqrt(e); if (v > score) { score = v; best = lag; } }
    for (let i = p + best; i < p + best + 264; i++) if (this.tag[i & mask] !== i) return;                 // a piece is still missing there
    for (let i = -8; i < 256; i++) { const w = i < 0 ? 0 : (i + 1) / 257, to = (p + best + i) & mask, from = (p + i) & mask; for (const x of [this.l, this.r]) x[to] = w * x[to] + (1 - w) * x[from]; }
    this.pos += best; this.shift += best;
  }
  process(_, [out]) {
    const L = out[0], R = out[1] || out[0], n = L.length, sr = this.rate, step = sr / sampleRate * (1 + this.trim);
    let fill = this.end - this.pos;
    if (!this.playing && fill > (this.margin + .022) * sr) this.playing = true;
    if (this.playing && fill > .3 * sr) { this.shift += fill - .03 * sr; this.pos = this.end - Math.round(.03 * sr); this.gain = 0; }     // the computer slept
    for (let i = 0; i < n; i++) {
      let a = 0, b = 0;
      if (this.playing) {
        const p = Math.floor(this.pos);
        if (p + 9 >= this.end) { this.playing = false; this.gaps++; this.margin = Math.min(.06, this.margin + .004); }
        else {
          if (this.tag[(p + 8) & mask] !== p + 8) this.mend(p + 8);
          const f = (this.pos - p) * phases, q = Math.floor(f), t = f - q, o = q * taps;
          for (let k = 0; k < taps; k++) { const w = table[o + k] + t * (table[o + taps + k] - table[o + k]), j = (p - 7 + k) & mask; a += w * this.l[j]; b += w * this.r[j]; }
          this.pos += step; this.shift += step - sr / sampleRate; this.gain = Math.min(1, this.gain + .01); this.la = a; this.lb = b;
        }
      }
      if (!this.playing) { this.shift -= sr / sampleRate; this.gain = Math.max(0, this.gain - .01); a = this.la || 0; b = this.lb || 0; }
      const g = this.gain * this.volume; L[i] = a * g; R[i] = b * g;
    }
    fill = this.end - this.pos;
    if (this.playing) { this.low = Math.min(this.low, fill + this.shift); this.high = Math.max(this.high, fill + this.shift); this.count += n; this.started += n; }
    if (this.count > sampleRate / 2) {
      this.lows.push(this.low); this.highs.push(this.high); if (this.lows.length > 40) { this.lows.shift(); this.highs.shift(); } this.low = Infinity; this.high = -Infinity;
      // Even the earliest pieces wait longer than before: not the network but this sound card stood still. What was before no longer counts.
      if (this.highs.length > 2 && Math.min(...this.highs.slice(-2)) > Math.max(...this.highs.slice(0, -2)) + .012 * sr) { this.lows = this.lows.slice(-1); this.highs = this.highs.slice(-1); } this.count = 0; this.margin = Math.max(.005, this.margin - (this.gaps ? .00002 : .0002));
      const spare = (Math.min(...this.lows) - this.shift) / sr - this.margin;
      this.trim = Math.max(-.002, Math.min(this.started < sampleRate * 15 ? .004 : .002, spare * .15));
      if (spare > .012) this.skip(Math.floor((spare - .002) * sr));
    }
    this.report += n;
    if (this.report > sampleRate / 4) { this.report = 0; this.port.postMessage({ fill: fill / sr, gaps: this.gaps, lost: this.lost, playing: this.playing, margin: this.margin }); }
    return true;
  }
}
registerProcessor("direct", Direct);
