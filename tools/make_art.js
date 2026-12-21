// Renders the Retake / Inhale card artwork: node tools/make_art.js <out-dir>  (needs playwright)
const { chromium } = require('playwright');
const fs = require('fs');
const F = require('path').join(__dirname, '..', 'aeth', 'assets', 'fonts', 'Unbounded-700.ttf');
const font = 'data:font/ttf;base64,' + fs.readFileSync(F).toString('base64');
const W = 1200, H = 800, BG = '#111216';
const chrome = (id, x1, y1, x2, y2) => `
<linearGradient id="${id}" x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}">
  <stop offset="0" stop-color="#ffffff"/><stop offset=".18" stop-color="#c9ced6"/>
  <stop offset=".38" stop-color="#3a3e46"/><stop offset=".52" stop-color="#1c1e23"/>
  <stop offset=".62" stop-color="#8a909a"/><stop offset=".78" stop-color="#f4f6f8"/>
  <stop offset="1" stop-color="#7d838d"/></linearGradient>`;
const sparkle = (x, y, s, o = 1) => `<path transform="translate(${x} ${y}) scale(${s})" opacity="${o}"
  d="M0 -40 Q4 -4 26 0 Q4 4 0 40 Q-4 4 -26 0 Q-4 -4 0 -40Z" fill="#fff" filter="url(#glow)"/>`;
const common = `
<radialGradient id="bgglow" cx="62%" cy="50%" r="55%"><stop offset="0" stop-color="#2a2c33"/><stop offset=".55" stop-color="#16171b"/><stop offset="1" stop-color="${BG}"/></radialGradient>
<filter id="glow" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="6" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
<filter id="soft" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="22"/></filter>
<filter id="blurx"><feGaussianBlur stdDeviation="10 0"/></filter>`;

const retake = `
<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">
<defs>${common}${chrome('c1', 0, 0, 1, 1)}${chrome('c2', 0, 0, 0.3, 1)}
<style>@font-face{font-family:U;src:url(${font})}</style></defs>
<rect width="${W}" height="${H}" fill="${BG}"/><rect width="${W}" height="${H}" fill="url(#bgglow)"/>
<ellipse cx="760" cy="420" rx="300" ry="230" fill="#ffffff" opacity=".05" filter="url(#soft)"/>
${[0,1,2].map(i => `<text x="${470 + i*120}" y="560" font-family="U" font-size="400" text-anchor="middle"
   fill="url(#c1)" opacity="${[0.07,0.15,0.3][i]}">R</text>`).join('')}
<text x="830" y="560" font-family="U" font-size="400" text-anchor="middle" fill="url(#c1)">R</text>
<line x1="420" y1="612" x2="1040" y2="612" stroke="url(#c2)" stroke-width="2" opacity=".6"/>
${[0,1,2,3,4,5,6,7].map(i => `<rect x="${646 + i*46}" y="640" width="30" height="8" rx="4" fill="#fff" opacity="${i<4?0.9:0.18}"/>`).join('')}
${sparkle(1035, 245, 0.9)}${sparkle(520, 290, 0.32, .55)}
</svg>`;

const inhale = `
<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">
<defs>${common}${chrome('c1', 0, 0, 1, 0.8)}
<linearGradient id="fade" x1="0" x2="1"><stop offset="0" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#fff" stop-opacity=".9"/></linearGradient>
<radialGradient id="spec" cx="40%" cy="30%" r="40%"><stop offset="0" stop-color="#fff" stop-opacity=".95"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></radialGradient></defs>
<rect width="${W}" height="${H}" fill="${BG}"/><rect width="${W}" height="${H}" fill="url(#bgglow)"/>
${[0,1,2,3,4,5].map(i => `<circle cx="830" cy="400" r="${120 + i*58}" fill="none" stroke="#fff" stroke-width="1.4" opacity="${0.22 - i*0.035}"/>`).join('')}
<path d="M300 400 C 520 396, 640 318, 760 290 C 880 262, 960 330, 960 400 C 960 470, 880 538, 760 510 C 640 482, 520 404, 300 400 Z" fill="url(#c1)"/>
<path d="M300 400 C 520 396, 640 318, 760 290 C 880 262, 960 330, 960 400 C 960 470, 880 538, 760 510 C 640 482, 520 404, 300 400 Z" fill="url(#spec)"/>
<path d="M330 399 C 520 394, 650 330, 760 306" fill="none" stroke="#fff" stroke-width="2.5" opacity=".8"/>
<path d="M120 400 L300 400" stroke="url(#fade)" stroke-width="2"/>
<rect x="985" y="388" width="6" height="24" rx="3" fill="#fff" filter="url(#glow)"/>
${sparkle(835, 400, 0.75)}${sparkle(1060, 220, 0.35, .6)}
</svg>`;

(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: W, height: H } });
  for (const [n, svg] of [['retake', retake], ['inhale', inhale]]) {
    await p.setContent(`<html><body style="margin:0;background:${BG}">${svg}</body></html>`);
    await p.waitForTimeout(300);
    await p.screenshot({ path: `${process.argv[2]}/${n}-art.jpg`, type: 'jpeg', quality: 90 });
  }
  await b.close();
})();
