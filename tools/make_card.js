// Card picture of a plug-in that the launcher has no built-in artwork for, in the light mist style:
//   node tools/make_card.js            writes catalog/art/intake.jpg and catalog/thumbs/intake.jpg (needs playwright)
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const root = path.join(__dirname, '..'), b64 = f => fs.readFileSync(path.join(root, f)).toString('base64');
const logo = [...fs.readFileSync(path.join(root, 'intake/IntakeLogo.h'), 'utf8').matchAll(/"(M[^"]+)"/g)].map(m => `<path d="${m[1]}"/>`).join('');
let seed = 7; const rnd = () => (seed = seed * 16807 % 2147483647) / 2147483647;
const bars = Array.from({ length: 118 }, (_, i) => { const hit = Math.exp(-(i % 14.75) / 5), h = 8 + 88 * (0.25 + 0.75 * hit) * (0.55 + 0.45 * rnd()) * (i < 12 ? 0.35 : 1); return `<i style="height:${h}%;opacity:${i < 47 ? 1 : .42}"></i>`; }).join('');
const scale = [1, 2, 4, 6, 8, 9, 11], blacks = { 0: 1, 1: 3, 3: 6, 4: 8, 5: 10 }, whites = [0, 2, 4, 5, 7, 9, 11];
const keys = Array.from({ length: 14 }, (_, w) => { const o = w % 7, b = blacks[o]; return `<u class="${scale.includes(whites[o]) ? 'on' : ''}">${b !== undefined ? `<s class="${b === 6 ? 'root' : scale.includes(b) ? 'on' : ''}"></s>` : ''}</u>`; }).join('');
const html = `<style>
@font-face{font-family:D;src:url(data:font/ttf;base64,${b64('aeth/assets/fonts/InterTight-800.ttf')})}@font-face{font-family:B;src:url(data:font/ttf;base64,${b64('aeth/assets/fonts/Inter-600.ttf')})}
*{box-sizing:border-box;margin:0}body{width:1200px;height:735px;overflow:hidden;position:relative;background:#d3d5d5 url(data:image/jpeg;base64,${b64('aeth/assets/mist_a.jpg')}) 0 100%/cover;font-family:B;color:#141514}
.logo{position:absolute;left:70px;top:200px;width:180px;fill:#17221c}
.p{position:absolute;left:290px;top:88px;width:840px;height:560px;border-radius:15px;background:linear-gradient(#f1f2f2,#e3e4e4);box-shadow:0 20px 52px rgba(0,0,0,.24),0 0 0 1px rgba(255,255,255,.6) inset;padding:26px 30px}
.t{font-size:38px;letter-spacing:.075em;height:52px;display:flex;align-items:center;justify-content:space-between}
.t em{font:800 43px/1 D;letter-spacing:-.02em}.t span{font-size:20px;letter-spacing:0;background:#2f302f;color:#f4f5f5;border-radius:9px;padding:12px 20px}
.w{height:172px;margin-top:20px;border-radius:12px;background:linear-gradient(#353735,#3f413f);display:flex;align-items:center;gap:3.2px;padding:16px 20px;position:relative}
.w i{flex:1;background:#d3d6d5;border-radius:2px}
.n{display:grid;grid-template-columns:1.25fr 1fr 1fr;gap:14px;margin-top:18px}.n div{background:rgba(255,255,255,.72);border:1.5px solid #ced1d0;border-radius:12px;height:104px;padding:13px 18px;font-size:16px;color:#555857}
.n b{display:block;font:800 45px/1 D;color:#141514;letter-spacing:-.02em;margin-top:8px;white-space:nowrap}
.k{display:flex;gap:3px;margin-top:18px;height:122px}.k u{flex:1;background:#d9dbdb;border:1.5px solid #c3c6c5;border-top:0;border-radius:0 0 7px 7px;position:relative}.k u.on{background:#fff}
.k s{position:absolute;z-index:1;right:-20px;top:0;width:34px;height:70px;background:#9b9f9d;border-radius:0 0 6px 6px}.k s.on,.k s.root{background:#1c1d1c}.k s.root::after{content:"";position:absolute;left:10px;bottom:8px;width:14px;height:14px;border-radius:50%;background:#f4f5f5}
</style><svg class="logo" viewBox="-100 -100 200 200">${logo}</svg>
<div class="p"><div class="t"><em>Intake</em><span>Вставить ссылку</span></div><div class="w">${bars}</div>
<div class="n"><div>Тональность<b>F# minor</b></div><div>Детюн<b>+12</b></div><div>Темп<b>140</b></div></div><div class="k">${keys}</div></div>`;
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1200, height: 735 } });
  await p.setContent('<!DOCTYPE html><meta charset="utf-8">' + html); await p.evaluate(() => document.fonts.ready); await p.waitForTimeout(200);
  await p.screenshot({ path: path.join(root, 'catalog/art/intake.jpg'), type: 'jpeg', quality: 88 });
  await p.setViewportSize({ width: 816, height: 500 }); await p.evaluate(() => document.documentElement.style.zoom = 0.68);
  await p.screenshot({ path: path.join(root, 'catalog/thumbs/intake.jpg'), type: 'jpeg', quality: 88 });
  await b.close();
})();
