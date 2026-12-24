// The whole way of Invite on one computer: plug-in -> page of the user -> message relay -> friend's page.
// Measures what the friend really gets: sound (both channels, gaps, delay) and picture (size, frames, delay).
//   npm i aedes ws   then, inside xvfb:   node tests/invite_check.js <InviteTest binary> <scratch folder>
const { chromium } = require("playwright"), { spawn } = require("child_process"), http = require("http"), fs = require("fs"), path = require("path");
const [bin, dir, rate = "48000"] = process.argv.slice(2), root = path.join(__dirname, "..", "site"), sleep = ms => new Promise(r => setTimeout(r, ms));
let bad = 0; const check = (ok, what) => { console.log((ok ? "ok    " : "FAIL  ") + what); if (!ok) bad++; };
const types = { ".html": "text/html", ".js": "text/javascript", ".woff2": "font/woff2", ".jpg": "image/jpeg", ".png": "image/png" };
(async () => {
  const { WebSocketServer, createWebSocketStream } = require(path.join(dir, "node_modules/ws")), broker = require(path.join(dir, "node_modules/aedes"))();
  const sniffed = []; broker.on("publish", (p, c) => c && sniffed.push(p));
  const relay = http.createServer(); new WebSocketServer({ server: relay, handleProtocols: () => "mqtt" }).on("connection", s => broker.handle(createWebSocketStream(s)));
  await new Promise(r => relay.listen(8791, "127.0.0.1", r));
  const clock = `<body style="margin:0;background:#888"><canvas id=c width=640 height=40></canvas><script>const g=c.getContext("2d");(function f(){const t=Date.now()%65536;for(let i=0;i<16;i++){g.fillStyle=t>>i&1?"#fff":"#000";g.fillRect(i*40,0,40,40)}requestAnimationFrame(f)})()</script>`;
  const site = http.createServer((q, s) => { const u = q.url.split("?")[0]; if (u === "/clock") return s.end(clock); const f = path.join(root, u.endsWith("/") ? u + "index.html" : u); fs.readFile(f, (e, d) => { s.writeHead(e ? 404 : 200, { "content-type": types[path.extname(f)] || "text/plain" }); s.end(d); }); });
  await new Promise(r => site.listen(8790, "127.0.0.1", r));
  const plug = spawn(bin, [path.join(dir, "ui"), "100", rate]); let said = ""; plug.stdout.on("data", d => said += d);
  while (!/PAGE (\S+)/.test(said)) { await sleep(100); if (plug.exitCode !== null) throw new Error(said); }
  const page = said.match(/PAGE (\S+)/)[1];
  const args = ["--auto-select-desktop-capture-source=Entire screen", "--disable-features=WebRtcHideLocalIpsWithMdns", "--autoplay-policy=no-user-gesture-required"];
  const mine = await chromium.launch({ headless: false, args: [...args, "--window-position=0,60", "--window-size=700,640"] }), other = await chromium.launch({ args });
  const face = await chromium.launch({ headless: false, args: ["--kiosk", "--window-position=0,0", "--window-size=1280,720", "--app=http://127.0.0.1:8790/clock"] });
  const wall = await (await face.newContext({ viewport: null })).newPage(); await wall.goto("http://127.0.0.1:8790/clock");
  const init = () => { window.AETH_RELAYS = ["ws://127.0.0.1:8791/mqtt", "ws://127.0.0.1:1/dead"]; window.AETH_ICE = []; };
  const ctx = await mine.newContext({ viewport: null, locale: "ru-RU" }); await ctx.addInitScript(init); let host = await ctx.newPage(); const errors = [];
  host.on("pageerror", e => errors.push("host " + e.message)); host.on("console", m => /error|warn/.test(m.type()) && !/:1\/dead/.test(m.text()) && console.log("      host console:", m.text())); await host.goto(page); await sleep(700); await host.screenshot({ path: path.join(dir, "host1.png") });
  const c2 = await other.newContext({ viewport: { width: 1280, height: 860 }, locale: "ru-RU" }); await c2.addInitScript(init); const friend = await c2.newPage(); friend.on("pageerror", e => errors.push("friend " + e.message));
  const link = await host.inputValue("#link"); check(/^https:\/\/qqwooree\.github\.io\/aeth\/invite\/#[\w-]{22}$/.test(link), "the page shows the link");
  await friend.goto("http://127.0.0.1:8790/invite/#" + link.split("#")[1]); await friend.screenshot({ path: path.join(dir, "friend1.png") });
  await friend.click("#go"); await sleep(10500); check(await friend.textContent("#title") === "Жду друга", "the friend came first and waits: " + await friend.textContent("#title"));
  await host.click("#pick"); const t0 = Date.now(); try { await friend.waitForSelector("#stage:not([hidden])", { timeout: 20000 }); } catch (e) {
    console.log("host:", await host.evaluate(() => ({ title: document.getElementById("title").textContent, warn: document.getElementById("warn").textContent, media: !!media, context: context && context.state, relays: channel && channel.ready, friends: [...friends.values()].map(f => [f.pc.signalingState, f.pc.iceGatheringState, f.pc.connectionState, !!f.offer, (f.offer || { sdp: "" }).sdp.match(/a=candidate.*/g)]) })));
    console.log("friend:", await friend.evaluate(() => ({ title: document.getElementById("title").textContent, relays: channel && channel.ready, offered, pc: pc && [pc.signalingState, pc.connectionState], cand: pc && pc.localDescription && pc.localDescription.sdp.match(/a=candidate.*/g) })));
    console.log("errors:", errors, "messages:", sniffed.length); await host.screenshot({ path: path.join(dir, "host_bad.png") }); throw e;
  } console.log("      connected after", Date.now() - t0, "ms");
  await sleep(6000); await wall.bringToFront(); await sleep(500);
  const size = await host.evaluate(() => { const v = document.getElementById("view"); return v.videoWidth + "x" + v.videoHeight; }); check(size === "1280x720", "the picture is taken as it is, not stretched or cut: " + size);
  const before = await host.evaluate(() => ({ ...player }));
  const got = await friend.evaluate(async top => {
    const lost = async () => { let c = 0; (await pc.getStats()).forEach(r => { if (r.type === "inbound-rtp" && r.kind === "audio") c = r.concealedSamples + r.insertedSamplesForDeceleration + r.removedSamplesForAcceleration; }); return c; }, conceal = [await lost()];
    const v = document.getElementById("view"), a = new AudioContext({ sampleRate: 48000 }); await a.resume();
    await a.audioWorklet.addModule(URL.createObjectURL(new Blob([`registerProcessor("rec",class extends AudioWorkletProcessor{process([i]){if(i[0])this.port.postMessage([i[0].slice(),(i[1]||i[0]).slice()]);return true}})`.replace("i[0].slice(),(i[1]||i[0])", "i[0].slice(),(i[1]||i[0])")], { type: "text/javascript" })));
    const n = new AudioWorkletNode(a, "rec"), l = [], r = []; let at = 0; n.port.onmessage = e => { if (!at) at = Date.now(); l.push(...e.data[0]); r.push(...e.data[1]); };
    a.createMediaStreamSource(v.srcObject).connect(n); const k = document.createElement("canvas"), g = k.getContext("2d", { willReadFrequently: true }), delays = [];
    const end = Date.now() + 9000; while (Date.now() < end) { k.width = v.videoWidth; k.height = v.videoHeight; g.drawImage(v, 0, 0); const now = Date.now() % 65536, s = v.videoWidth / screen.w0 || v.videoWidth / 1280; let t = 0; for (let i = 0; i < 16; i++) if (g.getImageData((i * 40 + 20) * s, (top + 20) * s, 1, 1).data[1] > 128) t |= 1 << i; delays.push((now - t + 65536) % 65536); await new Promise(r => setTimeout(r, 90)); }
    conceal.push(await lost()); return { conceal, l, r, at, delays, w: v.videoWidth, h: v.videoHeight, stats: document.getElementById("stats").textContent };
  }, await wall.evaluate(() => outerHeight - innerHeight));
  const after = await host.evaluate(() => ({ ...player })); console.log("      reserve", before.reserve, after.reserve);
  await friend.screenshot({ path: path.join(dir, "friend2.png") }); await host.screenshot({ path: path.join(dir, "host2.png") });
  const { l, r } = got, len = l.length, tone = (x, f, from, n) => { let a = 0, b = 0; for (let i = 0; i < n; i++) { const w = 2 * Math.PI * f * i / 48000, h = .5 - .5 * Math.cos(2 * Math.PI * i / n); a += x[from + i] * Math.cos(w) * h; b += x[from + i] * Math.sin(w) * h; } return 4 * Math.hypot(a, b) / n; };
  const s = 48000, db = x => 20 * Math.log10(x + 1e-9);
  const usual = (x, f) => { const a = []; for (let i = 1.5 * s; i + 2400 < len; i += 2400) a.push(tone(x, f, i, 2400)); return a.sort((p, q) => p - q)[a.length >> 1]; };
  const L = usual(l, 440), Lx = usual(l, 660), R = usual(r, 660), Rx = usual(r, 440);
  check(Math.abs(db(L / .2)) < 1 && Math.abs(db(R / .2)) < 1, `volume right: left ${db(L / .2).toFixed(2)} dB, right ${db(R / .2).toFixed(2)} dB`); check(db(Lx / L) < -40 && db(Rx / R) < -40, `real stereo: leakage ${db(Lx / L).toFixed(0)} / ${db(Rx / R).toFixed(0)} dB`);
  const loud = Array.from({ length: Math.floor(len / 480) }, (_, k) => { let m = 0; for (let i = k * 480; i < k * 480 + 480; i++) m = Math.max(m, Math.abs(l[i])); return m > .3; });   // the ticks are not holes
  const where = []; let holes = 0; for (let k = 150; k + 2 < loud.length; k++)   /* the recorder itself needs a moment to start */
     if (![-1, 0, 1, 2].some(d => loud[k + d]) && tone(l, 440, k * 480, 960) < .14) { holes++; where.push((k / 100).toFixed(2)); } check(holes <= 2, `no holes in ${(len / s).toFixed(1)} s of sound: ${holes} [${where.join(" ")}]; feed gaps ${after.gaps - before.gaps}, jumps ${after.jumps - before.jumps}; concealed ${got.conceal[1] - got.conceal[0]} samples`);
  const ticks = []; for (let i = 0; i < len; i++) if (Math.abs(l[i] + r[i]) > .95 && (!ticks.length || i - ticks[ticks.length - 1] > s / 2)) ticks.push(i);
  const ad = ticks.map(i => (got.at - 128 / 48 + i / 48) % 1000), am = ad.sort((a, b) => a - b)[ad.length >> 1]; check(ticks.length >= 7 && am < 400, `delay of the sound ${Math.round(am)} ms (${ticks.length} ticks, ${ad.map(Math.round).join(" ")})`);
  const vd = got.delays.filter(d => d < 3000).sort((a, b) => a - b), vm = vd[vd.length >> 1]; check(vd.length > got.delays.length * .8 && vm < 500, `delay of the picture ${vm} ms, 90% under ${vd[Math.floor(vd.length * .9)]} ms, ${got.w}x${got.h}`); console.log("      friend sees:", got.stats);
  check(await host.textContent("#watching") === "1", "the user sees one friend"); check(/WATCHING 1/.test(said), "the plug-in knows about the friend");
  const secret = link.split("#")[1], wire = sniffed.map(p => p.topic + p.payload.toString("latin1")).join("|"); check(sniffed.length > 2 && !wire.includes(secret) && !/sdp|candidate|join/.test(wire), `the relay sees only noise (${sniffed.length} messages, largest ${Math.max(...sniffed.map(p => p.payload.length))} bytes)`);
  const wrong = await c2.newPage(); await wrong.goto("http://127.0.0.1:8790/invite/#" + "A".repeat(22)); await wrong.click("#go"); await sleep(3500); check(await wrong.isHidden("#stage") && await host.textContent("#watching") === "1", "a wrong link shows nothing"); await wrong.close();
  await friend.reload(); await friend.click("#go"); await friend.waitForSelector("#stage:not([hidden])", { timeout: 15000 }); await sleep(1500); check(await host.textContent("#watching") === "1", "the friend reloads and is back, counted once");
  await host.close(); const t1 = Date.now(); await friend.waitForSelector("#stage", { state: "hidden", timeout: 12000 }).catch(() => {}); const noticed = Date.now() - t1; await sleep(300); const meanwhile = await friend.textContent("#title"); check(await friend.isHidden("#stage") && meanwhile !== "Показ закончен", `the user closes the page, the friend knows after ${noticed} ms: ${meanwhile}`);
  host = await ctx.newPage(); host.on("pageerror", e => errors.push("host " + e.message)); await host.goto(page); await sleep(1500); check(await host.inputValue("#link") === link, "opened again, the link is the same");
  await host.click("#pick"); await friend.waitForSelector("#stage:not([hidden])", { timeout: 15000 }); check(true, "and the friend is back without doing anything");
  fs.writeFileSync(path.join(dir, "ui", "stop"), ""); await sleep(5000); check(await friend.textContent("#title") === "Показ закончен", "end in the plug-in ends it for the friend: " + await friend.textContent("#title")); check(await host.textContent("#title") === "Показ закончен", "and on the user's page");
  check(errors.length === 0, "no script errors " + errors.join("; "));
  fs.writeFileSync(path.join(dir, "ui", "quit"), ""); await Promise.all([mine.close(), other.close(), face.close()]); relay.close(); site.close(); console.log(bad ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED"); process.exit(bad ? 1 : 0);
})().catch(e => { console.error("BROKE", e); process.exit(2); });
