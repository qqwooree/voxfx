// Runs beside the page, so a hidden tab does not slow it down: carries the sound from the plug-in to the player
// and tells the plug-in once a second how things are.
let token = "", out = null, state = {}, page = "", first = true, failed = 0, over = false;
const post = async extra => {
  const r = await fetch("/state", { method: "POST", headers: { "X-Aeth": token }, body: JSON.stringify({ page, first, ...state, ...extra }) });
  if (!r.ok) throw new Error(r.status); first = false; return r.json();
};
const beat = async () => {
  if (over) return;
  try { const r = await post(); failed = 0; if (!r.go) { over = true; postMessage({ end: "replaced" }); return; } postMessage({ state: r }); }
  catch (e) { if (++failed > 2) { over = true; postMessage({ end: "gone" }); return; } }
  setTimeout(beat, failed ? 400 : 1000);
};
// The direct way to the friend: plain 16-bit pieces of at most 5 ms, small enough for one network packet each.
// Projects above 48 kHz are brought down to 44.1 or 48 first.
let direct = false, stream = Date.now() >>> 8 & 0xffffff, rate = 48000, down = 1, at = 0, before = new Float32Array(0), kernel = null;
const begin = r => {
  stream++; at = 0; down = r > 100000 ? 4 : r > 50000 ? 2 : 1; rate = r / down; before = new Float32Array(0); kernel = null;
  if (down > 1) { const n = 32 * down + 1, m = n >> 1; kernel = new Float32Array(n); let s = 0; for (let i = 0; i < n; i++) { const x = (i - m) / down * .92; s += kernel[i] = (x ? Math.sin(Math.PI * x) / (Math.PI * x) : 1) * (.42 - .5 * Math.cos(2 * Math.PI * i / (n - 1)) + .08 * Math.cos(4 * Math.PI * i / (n - 1))); } for (let i = 0; i < n; i++) kernel[i] /= s; }
};
const slower = f => {
  const all = new Float32Array(before.length + f.length); all.set(before); all.set(f, before.length);
  const n = kernel.length, count = Math.max(0, Math.floor((all.length / 2 - n) / down) + 1), o = new Float32Array(count * 2);
  for (let i = 0; i < count; i++) for (let c = 0; c < 2; c++) { let v = 0; for (let k = 0; k < n; k++) v += kernel[k] * all[2 * (i * down + k) + c]; o[2 * i + c] = v; }
  before = all.slice(count * down * 2); return o;
};
const pieces = f => {
  if (kernel) f = slower(f);
  const total = f.length >> 1, most = 240;
  for (let from = 0; from < total; from += most) {
    const n = Math.min(most, total - from), b = new ArrayBuffer(12 + n * 4), h = new DataView(b), pcm = new Int16Array(b, 12);
    h.setUint32(0, stream, true); h.setUint32(4, rate, true); h.setUint32(8, at, true); at = (at + n) >>> 0;
    for (let i = 0; i < n * 2; i++) { const v = f[from * 2 + i] * 32768 + Math.random() - .5; pcm[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : Math.round(v); }
    if (direct) postMessage(b, [b]);
  }
};
const sound = async () => {
  while (!over) {
    try {
      const r = await fetch("/audio", { headers: { "X-Aeth": token } }); if (!r.ok) throw new Error(r.status);
      const now = +r.headers.get("X-Rate") || 48000; out.postMessage({ rate: now }); begin(now);
      const reader = r.body.getReader(); let rest = new Uint8Array(0);
      for (;;) {
        const { done, value } = await reader.read(); if (done) break;
        const all = new Uint8Array(rest.length + value.length); all.set(rest); all.set(value, rest.length);
        const whole = all.length - all.length % 8; rest = all.slice(whole);
        if (whole) { const f = new Float32Array(all.buffer.slice(0, whole)); if (direct) pieces(f); out.postMessage(f, [f.buffer]); }
      }
    } catch (e) {}
    await new Promise(r => setTimeout(r, 250));
  }
};
onmessage = ({ data }) => {
  if (data.start) { ({ token, page } = data.start); beat(); }
  if (data.port) { out = data.port; sound(); }
  if (data.state) state = data.state;
  if ("direct" in data) direct = data.direct;
};
