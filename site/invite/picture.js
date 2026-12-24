// Shows every picture of the friend's window the moment it is complete. The browser's own way holds a moving picture back to make
// it look smooth, up to a tenth of a second. Transport, retransmission and speed control stay with WebRTC, and every picture is
// also passed on to the normal <video>, which takes over whenever this way does not work out.
let canvas = null, g = null, codecs = {}, now = 0; const tell = m => postMessage(m);
onmessage = ({ data }) => { if (data.canvas) { canvas = data.canvas; g = canvas.getContext("2d", { alpha: false }); } if (data.codecs) codecs = data.codecs; if (data.stop) now++; };
const nameOf = (mime, d) => {
  if (/vp8/i.test(mime)) return "vp8"; if (/vp9/i.test(mime)) return "vp09.00.51.08"; if (!/h264/i.test(mime)) return "";
  for (let i = 0; i + 6 < d.length; i++) if (!d[i] && !d[i + 1] && d[i + 2] === 1 && (d[i + 3] & 31) === 7) return "avc1." + [d[i + 4], d[i + 5], d[i + 6]].map(x => x.toString(16).padStart(2, "0")).join("");
  return "";
};
onrtctransform = async ({ transformer }) => {
  const me = ++now, reader = transformer.readable.getReader(), writer = transformer.writable.getWriter(), early = new Map();
  let decoder = null, next = -1, sent = 0, shown = 0, slow = 0, asked = -9999, broken = 0, on = false, missing = 0;
  const ask = () => { const t = performance.now(); if (t - asked > 1000) { asked = t; try { const p = transformer.sendKeyFrameRequest(); if (p) p.catch(() => {}); } catch (e) {} } };
  const off = why => { if (decoder && decoder.state !== "closed") decoder.close(); decoder = null; next = -1; missing = 0; early.clear(); if (on && me === now) tell({ on: false, why }); on = false; };
  const fail = e => { broken++; off(String(e && e.message || e)); if (broken < 4) ask(); };
  const show = f => { shown++; if (me === now && g) { if (canvas.width !== f.displayWidth || canvas.height !== f.displayHeight) { canvas.width = f.displayWidth; canvas.height = f.displayHeight; } g.drawImage(f, 0, 0); if (!on) { on = true; tell({ on: true }); } } f.close(); };
  const decode = p => {
    if (p.key && (!decoder || decoder.name !== p.name)) { if (decoder) decoder.close(); decoder = null; if (!p.name) return; const d = decoder = new VideoDecoder({ output: show, error: e => { if (decoder === d) fail(e); } }); d.name = p.name; d.configure({ codec: p.name, optimizeForLatency: true }); sent = shown = slow = 0; }
    if (!decoder) return ask();
    decoder.decode(new EncodedVideoChunk({ type: p.key ? "key" : "delta", timestamp: p.at, data: p.data })); sent++;
    slow = sent - shown > 3 ? slow + 1 : 0; if (slow > 60) { broken = 9; off("slow"); }               // this decoder holds pictures back itself: no gain
  };
  const take = p => {                                         // strictly in order; a lost picture is on its way again
    if (next < 0) { if (!p.key) return ask(); next = p.n; }
    if (p.n < next) return; early.set(p.n, p);
    for (;;) {
      const q = early.get(next); if (q) { early.delete(next); next++; missing = 0; decode(q); if (next < 0) return; continue; }
      if (!early.size) return; const key = [...early.values()].filter(x => x.key).sort((a, b) => b.n - a.n)[0];
      if (key) { for (const k of [...early.keys()]) if (k < key.n) early.delete(k); next = key.n; continue; }
      if (!missing) missing = performance.now(); if (performance.now() - missing > 400) ask(); if (early.size > 120) fail("gap"); return;
    }
  };
  for (;;) {
    let r; try { r = await reader.read(); } catch (e) { break; } if (r.done) break; const frame = r.value;
    try {
      const d = new Uint8Array(frame.data), e = d.length - 8;
      if (e > 0 && d[e] === 0xA7 && d[e + 1] === 0xE1 && d[e + 2] === 0xC9) {
        let n = 0; for (let i = 7; i > 2; i--) n = n * 128 + (d[e + i] & 127);
        const data = d.slice(0, e), m = frame.getMetadata(), key = frame.type === "key"; frame.data = data.buffer.slice(0);
        if (broken < 4 && me === now) take({ n, key, data, at: m.rtpTimestamp ?? frame.timestamp ?? n, name: key ? nameOf(m.mimeType || codecs[m.payloadType] || "", data) : "" });
      }
    } catch (e) { fail(e); }
    writer.write(frame).catch(() => {});
  }
  off("end");
};
