// Plays the sound that arrives from the plug-in in pieces as one steady stream.
// The sound card and the browser count time slightly differently, so the speed is corrected by a fraction of a percent
// to keep a small, constant reserve: no clicks and no growing delay.
class Feed extends AudioWorkletProcessor {
  constructor() {
    super();
    this.size = 1 << 17; this.l = new Float32Array(this.size); this.r = new Float32Array(this.size);
    this.write = 0; this.pos = 0; this.source = sampleRate; this.goal = .012; this.trim = 0; this.low = Infinity; this.since = 0;
    this.playing = false; this.gain = 0; this.gaps = 0; this.jumps = 0; this.peak = 0; this.left = 0; this.right = 0; this.report = 0;
    this.port.onmessage = e => { if (e.data.port) e.data.port.onmessage = m => this.take(m.data); };
  }
  take(d) {
    if (d.rate) { this.source = d.rate; this.playing = false; this.pos = this.write; return; }
    const n = d.length >> 1, mask = this.size - 1;
    if (this.write - this.pos + n > this.size - 8) { this.pos = this.write; this.jumps++; }
    for (let i = 0; i < n; i++) { this.l[(this.write + i) & mask] = d[2 * i]; this.r[(this.write + i) & mask] = d[2 * i + 1]; }
    this.write += n;
  }
  process(_, [out]) {
    const l = out[0], r = out[1] || out[0], n = l.length, mask = this.size - 1, sr = this.source, step = sr / sampleRate * (1 + this.trim);
    let have = (this.write - this.pos) / sr;
    if (!this.playing && have > this.goal + .028) this.playing = true;
    if (this.playing && have > .35) { this.pos = this.write - Math.round((this.goal + .03) * sr); this.jumps++; have = (this.write - this.pos) / sr; }   // the computer slept: catch up
    for (let i = 0; i < n; i++) {
      let a = this.left, b = this.right;
      if (this.playing && this.write - this.pos >= 4) {
        const p = Math.floor(this.pos), t = this.pos - p;
        const at = (buf) => { const y0 = buf[(p - 1) & mask], y1 = buf[p & mask], y2 = buf[(p + 1) & mask], y3 = buf[(p + 2) & mask]; return y1 + .5 * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))); };
        a = at(this.l); b = at(this.r); this.pos += step; this.gain = Math.min(1, this.gain + .004); this.left = a; this.right = b;
      } else {
        if (this.playing) { this.playing = false; this.gaps++; this.goal = Math.min(.08, this.goal + .008); }
        this.gain = Math.max(0, this.gain - .004);          // fade the last value instead of a click
      }
      l[i] = a * this.gain; r[i] = b * this.gain; this.peak = Math.max(this.peak, Math.abs(l[i]), Math.abs(r[i]));
    }
    this.low = Math.min(this.low, (this.write - this.pos) / sr); this.since += n;
    if (this.since > sampleRate * .5) {                      // the smallest reserve of the last half second decides
      if (this.playing) this.trim = Math.max(-.002, Math.min(.002, (this.low - this.goal) * .12));
      this.low = Infinity; this.since = 0;
    }
    this.report += n;
    if (this.report > sampleRate * .1) { this.port.postMessage({ peak: this.peak, reserve: have, gaps: this.gaps, jumps: this.jumps, playing: this.playing }); this.peak = 0; this.report = 0; }
    return true;
  }
}
registerProcessor("feed", Feed);
