// On real Windows or macOS: one plug-in shows, another one watches in its own window with the web view of the system.
// Both meet through the real public relays. The user's page runs in Chrome, a drawing stands in for the window of FL.
//   node tests/invite_view.js <InviteTest binary> <folder with node_modules/playwright-core>
const { spawn } = require("child_process"), fs = require("fs"), path = require("path"), sleep = ms => new Promise(r => setTimeout(r, ms));
const bin = path.resolve(process.argv[2]), dir = path.resolve(process.argv[3]), { chromium } = require(path.join(dir, "node_modules/playwright-core"));
let bad = 0; const check = (ok, what) => { console.log((ok ? "ok    " : "FAIL  ") + what); if (!ok) bad++; };
const until = async (what, test, seconds) => { for (let i = 0; i < seconds * 5; i++) { const r = test(); if (r) return r; await sleep(200); } throw new Error("no " + what); };
(async () => {
  let a = "", b = ""; const one = spawn(bin, [path.join(dir, "one"), "150"]); one.stdout.on("data", d => a += d); one.stderr.on("data", d => a += d);
  const page = (await until("page", () => a.match(/PAGE (\S+)/), 60))[1];
  const browser = await chromium.launch({ channel: "chrome", args: ["--disable-features=WebRtcHideLocalIpsWithMdns"] }), host = await browser.newPage();
  await host.addInitScript(() => { navigator.mediaDevices.getDisplayMedia = async () => { const c = document.createElement("canvas"), g = c.getContext("2d"); c.width = 1280; c.height = 720; const n = () => Date.now(); setInterval(() => { const v = Math.floor(n() / 800) % 4; g.fillStyle = `hsl(${v * 90} 15% 25%)`; g.fillRect(0, 0, 1280, 720); g.font = "11px sans-serif"; for (let i = 0; i < 400; i++) { const x = (i * 197 + v * 31) % 1280, y = (i * 83 + v * 57) % 710; g.fillStyle = `hsl(${i * 47 % 360} 45% ${35 + i % 30}%)`; g.fillRect(x, y, 70, 14); g.fillStyle = "#eee"; g.fillText("Kick " + i, x + 3, y + 11); } g.fillStyle = "#9f6"; g.fillRect(n() / 4 % 1280, 0, 2, 720); }, 16); return c.captureStream(60); }; });
  await host.goto(page); await sleep(1500); const link = await host.inputValue("#link"); await host.click("#pick"); await sleep(3000);
  fs.mkdirSync(path.join(dir, "two"), { recursive: true });
  const two = spawn(bin, ["view", path.join(dir, "two"), link, "70"]); two.stdout.on("data", d => b += d); two.stderr.on("data", d => b += d); const gone = new Promise(r => two.on("exit", r));
  try {
    await until("answer from the view", () => /VIEW secure/.test(b), 50); await until("picture", () => /VIEW live [1-9]\d+x/.test(b), 50); await sleep(9000);
    check(await host.textContent("#watching") === "1", "the user sees the friend");
  } catch (e) { check(false, e.message); }
  fs.writeFileSync(path.join(dir, "two", "quit_watch"), ""); const code = await gone;
  console.log(b.replace(/[#?]\S+/g, "?…").split("\n").filter((x, i, l) => !/VIEW live/.test(x) || i > l.length - 7).join("\n"));
  check(code === 0, "the web view has all it needs"); check(/VIEW live 1280x720/.test(b), "the picture arrives in the plug-in");
  if (process.platform === "win32") { const held = [...b.matchAll(/held (\d+) ms/g)].slice(-4).map(m => +m[1]).sort((x, y) => x - y); check(held.length === 4 && held[2] < 30, "and is shown at once, held back for " + held.join(" ") + " ms"); }
  const raw = fs.readFileSync(path.join(dir, "two", "watch.f32")), f = new Float32Array(raw.buffer, raw.byteOffset, raw.length >> 2), sr = 44100, n = 4410;
  const amp = (ch, fr, i) => { let p = 0, q = 0; for (let k = 0; k < n; k++) { const w = 2 * Math.PI * fr * k / sr, h = .5 - .5 * Math.cos(2 * Math.PI * k / n), v = f[2 * (i + k) + ch] || 0; p += v * Math.cos(w) * h; q += v * Math.sin(w) * h; } return 4 * Math.hypot(p, q) / n; };
  const L = [], R = []; for (let i = f.length / 2 - 6 * sr; i + n < f.length / 2; i += n) { L.push(amp(0, 440, i)); R.push(amp(1, 660, i)); } L.sort((x, y) => x - y); R.sort((x, y) => x - y); const m = L.length >> 1;
  check(Math.abs(L[m] - .2) < .02 && Math.abs(R[m] - .2) < .02, `the sound comes out of the plug-in: ${L[m].toFixed(3)} / ${R[m].toFixed(3)}, weakest ${L[0].toFixed(3)} / ${R[0].toFixed(3)} (should be 0.200)`);
  await browser.close(); one.kill(); console.log(bad ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED"); process.exit(bad ? 1 : 0);
})().catch(e => { console.error("BROKE", e); process.exit(2); });
