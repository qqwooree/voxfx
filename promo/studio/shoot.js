// node shoot.js name WxH outdir mode(frames a b | times t...)
const {chromium}=require('playwright'),fs=require('fs');(async()=>{const[n,wh,dir,mode,...a]=process.argv.slice(2),[w,h]=wh.split('x').map(Number);const b=await chromium.launch();const p=await b.newPage();p.on('pageerror',e=>console.log('ERR',e.message));p.on('console',m=>m.type()=='error'&&console.log(m.text()));
await p.goto('http://127.0.0.1:8790/index.html');const d=await p.evaluate(([n,w,h])=>setup(n,w,h),[n,w,h]);fs.mkdirSync(dir,{recursive:true});const total=Math.round(d*60);
if(mode=='times'){let i=0;for(const t of a)fs.writeFileSync(`${dir}/${String(i++).padStart(3,'0')}.jpg`,Buffer.from(await p.evaluate(t=>grab(t),+t),'base64'))}
else{const k=+a[0],K=+a[1];const lo=Math.floor(total*k/K),hi=Math.floor(total*(k+1)/K);for(let f=lo;f<hi;f++)fs.writeFileSync(`${dir}/${String(f).padStart(5,'0')}.jpg`,Buffer.from(await p.evaluate(t=>grab(t),(f+.01)/60),'base64'))}
await b.close()})()
