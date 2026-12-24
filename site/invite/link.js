// Aeth Invite: how two browsers find each other. Used by the page of the plug-in and by the friend's page.
// The two only swap a few short messages through public message relays. Everything in them is encrypted with a key that
// exists in the link alone, behind the '#', which browsers never send anywhere. Picture and sound do not go through the
// relays: they travel straight from computer to computer, encrypted by WebRTC.
"use strict";
const Aeth = (() => {
  const local = ["127.0.0.1", "localhost"].includes(location.hostname);
  const relays = local && window.AETH_RELAYS || ["wss://broker.emqx.io:8084/mqtt", "wss://broker.hivemq.com:8884/mqtt", "wss://test.mosquitto.org:8081/mqtt"];
  const ice = local && window.AETH_ICE || [{ urls: ["stun:stun.l.google.com:19302", "stun:stun.cloudflare.com:3478"] }];
  const enc = new TextEncoder(), dec = new TextDecoder();
  const random = n => [...crypto.getRandomValues(new Uint8Array(n))].map(b => b.toString(16).padStart(2, "0")).join("");

  // Browsers slow down the timers of a hidden tab, down to once a minute. The user's page is hidden most of the time and is
  // woken once a second by its worker instead, which calls tick().
  const later = new Set();
  const wait = (ms, run) => { const w = { at: performance.now() + ms, run }; later.add(w); return () => later.delete(w); };
  const tick = () => { const now = performance.now(); for (const w of [...later]) if (now >= w.at && later.delete(w)) w.run(); };
  setInterval(tick, 200);

  // ---- just enough MQTT 3.1.1 to subscribe to one topic and publish ----
  const text = s => { const b = enc.encode(s); return [b.length >> 8, b.length & 255, ...b]; };
  const packet = (type, body) => { const len = []; let n = body.length; do { len.push(n % 128 | (n > 127 ? 128 : 0)); n = Math.floor(n / 128); } while (n); return new Uint8Array([type, ...len, ...body]); };
  class Relay {
    constructor(url, topic, onData, onState) { Object.assign(this, { url, topic, onData, onState, pause: 1500, ready: false, closed: false, calm: () => {}, unping: () => {} }); this.open(); }
    open() {
      let buf = new Uint8Array(0), ws;
      try { ws = this.ws = new WebSocket(this.url, "mqtt"); } catch (e) { return; }
      ws.binaryType = "arraybuffer";
      const calm = this.calm = wait(9000, () => ws.close());
      ws.onopen = () => ws.send(packet(0x10, [...text("MQTT"), 4, 2, 0, 50, ...text("aeth" + random(8))]));
      ws.onmessage = ev => {
        const add = new Uint8Array(ev.data), all = new Uint8Array(buf.length + add.length); all.set(buf); all.set(add, buf.length); buf = all;
        for (;;) {
          let len = 0, mul = 1, i = 1, b; if (buf.length < 2) return;
          do { if (i >= buf.length) return; b = buf[i++]; len += (b & 127) * mul; mul *= 128; } while (b & 128 && i < 5);
          if (len > 100000) return ws.close();
          if (buf.length < i + len) return;
          const type = buf[0] >> 4, body = buf.slice(i, i + len); buf = buf.slice(i + len);
          if (type === 2) { if (body[1]) return ws.close(); ws.send(packet(0x82, [0, 1, ...text(this.topic), 0])); }
          else if (type === 9) { calm(); this.ready = true; this.pause = 1500; const ping = () => { if (ws.readyState === 1) ws.send(packet(0xc0, [])); this.unping = wait(20000, ping); }; ping(); this.onState(); }
          else if (type === 3) { this.onData(body.slice(2 + (body[0] << 8 | body[1]))); }   // QoS 0: no packet number in between
        }
      };
      ws.onclose = () => { calm(); this.unping(); const was = this.ready; this.ready = false; if (was) this.onState(); if (!this.closed) { wait(this.pause, () => this.closed || this.open()); this.pause = Math.min(this.pause * 1.7, 15000); } };
    }
    send(topic, data) { if (this.ready && this.ws.readyState === 1) this.ws.send(packet(0x30, [...text(topic), ...data])); }
    close() { this.closed = true; this.calm(); this.unping(); try { this.ws.close(); } catch (e) {} }
  }

  // ---- a private channel made from the secret of the link ----
  class Channel {
    // me: "host", or the id of a friend. on(message), state(): the number of relays changed
    static async open(secret, me, on, state) {
      const c = new Channel(), raw = await crypto.subtle.importKey("raw", enc.encode(secret), "HKDF", false, ["deriveBits", "deriveKey"]);
      const how = info => ({ name: "HKDF", hash: "SHA-256", salt: enc.encode("Aeth Invite 1"), info: enc.encode(info) });
      c.key = await crypto.subtle.deriveKey(how("messages"), raw, { name: "AES-GCM", length: 256 }, false, ["encrypt", "decrypt"]);
      c.room = "aeth-invite/" + [...new Uint8Array(await crypto.subtle.deriveBits(how("room"), raw, 128))].map(b => b.toString(16).padStart(2, "0")).join("") + "/";
      c.seen = new Set(); c.me = me;
      const got = async data => {
        try {
          const m = JSON.parse(dec.decode(await crypto.subtle.decrypt({ name: "AES-GCM", iv: data.slice(0, 12), additionalData: enc.encode(me) }, c.key, data.slice(12))));
          if (c.closed || c.seen.has(m.n)) return; c.seen.add(m.n); if (c.seen.size > 500) c.seen.delete(c.seen.values().next().value); on(m);
        } catch (e) {}      // not from somebody with the link
      };
      c.relays = relays.map(u => new Relay(u, c.room + me, got, () => state && state()));
      return c;
    }
    get ready() { return this.relays.filter(r => r.ready).length; }
    async send(to, m) {
      const iv = crypto.getRandomValues(new Uint8Array(12)), body = enc.encode(JSON.stringify({ n: random(8), ...m }));
      const ct = new Uint8Array(await crypto.subtle.encrypt({ name: "AES-GCM", iv, additionalData: enc.encode(to) }, this.key, body)), all = new Uint8Array(12 + ct.length);
      all.set(iv); all.set(ct, 12); for (const r of this.relays) r.send(this.room + to, all);
    }
    close() { this.closed = true; for (const r of this.relays) r.close(); }
  }

  // ---- WebRTC details both sides share ----
  // Browsers treat sound as speech unless told otherwise: ask for stereo and a high bitrate
  const music = sdp => {
    const pt = (sdp.match(/a=rtpmap:(\d+) opus\/48000\/2/i) || [])[1]; if (!pt) return sdp;
    const want = "minptime=10;useinbandfec=1;stereo=1;sprop-stereo=1;maxplaybackrate=48000;sprop-maxcapturerate=48000;maxaveragebitrate=320000;usedtx=0", re = new RegExp("a=fmtp:" + pt + " .*");
    return re.test(sdp) ? sdp.replace(re, "a=fmtp:" + pt + " " + want) : sdp.replace(new RegExp("(a=rtpmap:" + pt + " .*\\r\\n)"), "$1a=fmtp:" + pt + " " + want + "\r\n");
  };
  const gathered = pc => new Promise(done => { if (pc.iceGatheringState === "complete") return done(); const stop = wait(2500, done); pc.addEventListener("icegatheringstatechange", () => { if (pc.iceGatheringState === "complete") { stop(); done(); } }); });
  return { Channel, music, gathered, ice, random, wait, tick };
})();
