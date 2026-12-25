// The player of the direct sound on simulated networks: jitter, loss, second copies, a sound card that runs fast.
const fs = require("fs"), vm = require("vm"), path = require("path"), code = fs.readFileSync(path.join(__dirname, "..", "site", "invite", "player.js"), "utf8");
let seed = 1; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
let bad = 0;
const run = (name, { seconds = 60, src = 48000, dst = 48000, block = 512, jitter = 0, spike = 0, loss = 0, twice = false, drift = 0, stall = 0, freeze = 0, maxDelay, maxHoles }) => {
  let P; seed = 7; const box = vm.createContext({ sampleRate: dst, AudioWorkletProcessor: class { constructor() { this.port = { postMessage() {} }; } }, registerProcessor: (n, c) => P = c }); vm.runInContext(code, box); const p = new P();
  const inside = vm.runInContext("n => new ArrayBuffer(n)", box), mail = [], ms = 1000 / src; let last = null;
  const hear = i => 0.3 * Math.sin(2 * Math.PI * 440 * i / src) + 0.2 * Math.sin(2 * Math.PI * 3000 * i / src);
  for (let at = 0; at < seconds * src; at += block) {
    const sent = Math.max(at * ms, stall && at * ms > 20000 && at * ms < 20000 + stall ? 20000 + stall : 0), burst = rnd() < spike ? 25 : 0;
    for (let o = 0; o < block; o += 240) { const n = Math.min(240, block - o), b = inside(12 + n * 4), h = new DataView(b), x = new Int16Array(b, 12); h.setUint32(0, 5, true); h.setUint32(4, src, true); h.setUint32(8, at + o, true); for (let i = 0; i < n; i++) x[2 * i] = x[2 * i + 1] = Math.round(32767 * hear(at + o + i));
      for (const [c, late] of twice && last ? [[b, 0], [last, 0]] : [[b, 0]]) if (rnd() >= loss) mail.push([sent + 20 + burst + rnd() * jitter + late, c]); last = b; }
  }
  mail.sort((a, b) => a[0] - b[0]);
  const out = new Float32Array(Math.floor(seconds * dst / 128) * 128), delays = []; let m = 0;
  for (let i = 0; i < out.length; i += 128) { const now = i / dst * 1000 * (1 - drift) + (freeze && i > dst * 20 ? freeze : 0); while (m < mail.length && mail[m][0] <= now) p.take(mail[m++][1]); const L = new Float32Array(128), R = new Float32Array(128); p.process(null, [[L, R]]); out.set(L, i); if (p.playing && i > dst * (stall || freeze ? 22 : 25) && (!(stall || freeze) || i < dst * 30)) delays.push(now - p.pos * ms - 20); }
  // a hole or a click: the two tones are gone from a 5 ms window, or something else is there
  const w = Math.round(dst * .01), amp = (f, i) => { let a = 0, b = 0; for (let k = 0; k < w; k++) { const q = 2 * Math.PI * f * k / dst, h = .5 - .5 * Math.cos(2 * Math.PI * k / w); a += out[i + k] * Math.cos(q) * h; b += out[i + k] * Math.sin(q) * h; } return 4 * Math.hypot(a, b) / w; };
  let holes = 0, all = 0; for (let i = dst * 10; i + w < out.length; i += w) { all++; if (Math.abs(amp(440, i) - .3) > .09) holes++; }
  delays.sort((a, b) => a - b); const mid = delays[delays.length >> 1], ok = mid <= maxDelay && holes <= maxHoles; if (!ok) bad++;
  console.log(`${ok ? "ok   " : "FAIL "} ${name}: adds ${mid.toFixed(1)} ms, ${holes} of ${all} pieces damaged, mended ${p.lost}, ran dry ${p.gaps}`);
};
run("perfect network", { maxDelay: 22, maxHoles: 0 });
run("44.1 kHz project, 48 kHz sound card", { src: 44100, maxDelay: 24, maxHoles: 0 });
run("small FL buffer (128)", { block: 128, maxDelay: 16, maxHoles: 0 });
run("big FL buffer (2048)", { block: 2048, maxDelay: 58, maxHoles: 0 });
run("sound card 300 ppm fast", { drift: 3e-4, maxDelay: 22, maxHoles: 0 });
run("home Wi-Fi: 8 ms jitter", { jitter: 8, maxDelay: 30, maxHoles: 0 });
run("bad Wi-Fi: 15 ms jitter, bursts of 25 ms", { jitter: 15, spike: .01, maxDelay: 62, maxHoles: 25 });
run("1% loss", { loss: .01, jitter: 5, maxDelay: 30, maxHoles: 60 });
run("1% loss, every piece twice", { loss: .01, jitter: 5, twice: true, maxDelay: 36, maxHoles: 6 });
run("one hiccup of 150 ms: caught up two seconds later", { stall: 150, maxDelay: 22, maxHoles: 26 });
run("the sound card stands still for 80 ms", { freeze: 80, maxDelay: 22, maxHoles: 4 });
run("one hiccup of 60 ms, 44.1 kHz", { stall: 60, src: 44100, maxDelay: 26, maxHoles: 14 });
console.log(bad ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED"); process.exit(bad ? 1 : 0);
