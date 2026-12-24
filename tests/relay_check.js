// Do the public message relays of Invite work right now? Sends one encrypted test message through each of them (node 22+).
const fs = require("fs"), vm = require("vm"), path = require("path");
const code = fs.readFileSync(path.join(__dirname, "..", "site", "invite", "link.js"), "utf8"), all = [...code.matchAll(/"(wss:[^"]+)"/g)].map(m => m[1]);
const one = async url => {
  const box = vm.createContext({ window: { AETH_RELAYS: [url] }, location: { hostname: "localhost" }, crypto, TextEncoder, TextDecoder, WebSocket, performance, setTimeout, clearTimeout, setInterval, clearInterval, console });
  vm.runInContext(code + ";globalThis.A = Aeth", box); const A = box.A, secret = A.random(11), t = Date.now(); let got = 0, up = 0;
  const host = await A.Channel.open(secret, "host", m => { if (m.t === "test" && m.big.length === 6000) got = Date.now() - t; }), guest = await A.Channel.open(secret, "guest", () => {}, () => up = up || Date.now() - t);
  for (let i = 0; i < 24 && !got; i++) { await new Promise(r => setTimeout(r, 500)); if (host.ready && guest.ready) guest.send("host", { t: "test", big: "x".repeat(6000) }); }
  host.close(); guest.close(); console.log(got ? "ok   " : "FAIL ", url, got ? `connected ${up} ms, message after ${got} ms` : up ? "connected, no message" : "no connection"); return !!got;
};
Promise.all(all.map(one)).then(r => { console.log(`${r.filter(Boolean).length} of ${r.length} relays work`); process.exit(r.filter(Boolean).length > 1 ? 0 : 1); });
