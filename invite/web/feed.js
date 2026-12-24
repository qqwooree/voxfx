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
const sound = async () => {
  while (!over) {
    try {
      const r = await fetch("/audio", { headers: { "X-Aeth": token } }); if (!r.ok) throw new Error(r.status);
      out.postMessage({ rate: +r.headers.get("X-Rate") || 48000 });
      const reader = r.body.getReader(); let rest = new Uint8Array(0);
      for (;;) {
        const { done, value } = await reader.read(); if (done) break;
        const all = new Uint8Array(rest.length + value.length); all.set(rest); all.set(value, rest.length);
        const whole = all.length - all.length % 8; rest = all.slice(whole);
        if (whole) { const f = new Float32Array(all.buffer.slice(0, whole)); out.postMessage(f, [f.buffer]); }
      }
    } catch (e) {}
    await new Promise(r => setTimeout(r, 250));
  }
};
onmessage = ({ data }) => {
  if (data.start) { ({ token, page } = data.start); beat(); }
  if (data.port) { out = data.port; sound(); }
  if (data.state) state = data.state;
};
