// Numbers the encoded pictures for a friend whose page shows them by itself (see picture.js). The number travels behind the
// picture, in bytes that cannot be mistaken for H.264 markers. Browsers take this in only at the start, so it waits here idle.
let on = false; onmessage = () => on = true;
onrtctransform = ({ transformer: { readable, writable } }) => {
  let n = 0;
  readable.pipeThrough(new TransformStream({ transform(frame, out) {
    if (!on) return out.enqueue(frame);
    const old = new Uint8Array(frame.data), b = new Uint8Array(old.length + 8); b.set(old); b.set([0xA7, 0xE1, 0xC9], old.length);
    for (let i = 0, v = n; i < 5; i++, v = Math.floor(v / 128)) b[old.length + 3 + i] = 0x80 | v % 128;
    n++; frame.data = b.buffer; out.enqueue(frame);
  } })).pipeTo(writable).catch(() => {});
};
