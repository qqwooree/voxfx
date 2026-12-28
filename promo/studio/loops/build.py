import re
R='/home/user/voxfx/'
L=open(R+'aeth/LogoData.h').read()
def block(n): return re.findall(r'"([^"]+)"', L.split(n+'[] =')[1].split('};')[0])
M={'retake':block('retakeWhole'),'inhale':block('inhale'),'intake':re.findall(r'"(M[^"]+)"',open(R+'intake/IntakeLogo.h').read())}
def mark(n,s,c='#18221e'): return f'<svg width={s} height={s} viewBox="-104 -104 208 208" fill="{c}">'+''.join(f'<path d="{d}"/>' for d in M[n])+'</svg>'
css='''@font-face{font-family:T;src:url(InterTight-800.woff2);font-weight:800}
@font-face{font-family:I;src:url(Inter-500.woff2);font-weight:500}
@font-face{font-family:I;src:url(Inter-600.woff2);font-weight:600}
*{margin:0;box-sizing:border-box}
body{width:1080px;height:1350px;position:relative;overflow:hidden;background:#dfe1e0;color:#151716;font:500 40px/1.3 I}
.mist{position:absolute;inset:-90px;background:url(mist_a.jpg) center/cover}
.veil{position:absolute;inset:0;background:linear-gradient(#e3e5e4a0,#e3e5e430 55%,#e3e5e480)}
.abs{position:absolute}
.h{position:absolute;left:0;right:0;text-align:center;font:800 116px/1.02 T;letter-spacing:-.04em;top:112px}
.h .w{display:inline-block;will-change:transform}
#card{position:absolute;background:#f2f4f3;box-shadow:0 50px 90px -30px #1a201d55,0 6px 20px #1a201d14;overflow:hidden}
.s{position:absolute;left:50%;top:50%;width:900px;height:700px;margin:-350px 0 0 -450px}
b,.n{font-family:T;font-weight:800;letter-spacing:-.03em}
.btn{background:#2b2d2c;color:#f6f7f6;border-radius:24px;display:flex;align-items:center;justify-content:center;font:600 46px I}
#cur{position:absolute;width:74px;height:74px;filter:drop-shadow(0 6px 8px #0005)}'''
eng='''
const $=s=>document.querySelector(s),C=(x,a=0,b=1)=>Math.min(b,Math.max(a,x)),mix=(a,b,k)=>a+(b-a)*k;
const E=x=>{x=C(x);return x<.5?16*x**5:1-Math.pow(-2*x+2,5)/2}, O=x=>1-Math.pow(1-C(x),4);
const at=(t,a,d)=>C((t-a)/d);
// a soft spring that settles without a jerk
const S=x=>x<=0?0:1-Math.exp(-7*x)*(Math.cos(6*x)+7/6*Math.sin(6*x));
const css=(e,o)=>{for(const k in o)e.style[k]=o[k]};
function words(e,t,a,z){ // the words of a headline rise one after another, and leave together
  e.querySelectorAll('.w').forEach((w,i)=>{const p=O(at(t,a+i*.07,.6)),q=E(at(t,z,.42));css(w,{opacity:p*(1-q),transform:`translateY(${(1-p)*64-q*46}px)`,filter:p<1||q>0?`blur(${(1-p)*10+q*8}px)`:'none'})})}
'''
head=lambda i,t:f'<div class=h id=h{i}>'+'<br>'.join(' '.join(f'<span class=w>{w}</span>' for w in l.split(' ')) for l in t.split('|'))+'</div>'
def page(name,extra,body,js): open(name+'.html','w').write(f'<!doctype html><meta charset=utf-8><style>{css}{extra}</style><div class=mist></div><div class=veil></div>{body}<script>{eng}{js}</script>')
cur='<svg id=cur viewBox="0 0 24 24"><path d="M5 2.5v16.2l4.3-4 2.7 6.2 3-1.3-2.7-6.1h5.9z" fill="#141514" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/></svg>'

# ------------------------------------------------------------------ the update
dots=''.join(f'<i style="left:{60+(k%10)*80}px;top:{0+(k//10)*80}px"></i>' for k in range(80))
page('update','''
.moon{left:50%;top:50%}
.nw{left:0;top:40px;width:900px;height:290px;border-radius:30px;background:#fff;box-shadow:0 26px 50px -20px #1a201d40;overflow:hidden;display:flex}
.nw .a{width:250px;background:url(mist_a.jpg) 30% 70%/cover;display:flex;align-items:center;justify-content:center}
.nw .x{padding:44px 40px}.nw small{font:500 30px I;color:#7b807e}.nw b{display:block;font-size:58px;line-height:1.05;margin-top:10px}
.pl{top:370px;width:435px;height:330px;border-radius:30px;background-size:cover;background-position:50% 40%;box-shadow:0 14px 34px -14px #1a201d33}
.pc{left:0;right:0;top:215px;text-align:center;font-size:230px;line-height:1}
.tr{left:40px;right:40px;top:510px;height:34px;border-radius:17px;background:#d8dcda;overflow:hidden}.tr i{position:absolute;inset:0;background:#2b2d2c;border-radius:17px;transform-origin:0 50%}
.st{left:0;right:0;top:590px;text-align:center;font-size:44px;color:#474b49}
.rw{left:20px;right:20px;height:220px;border-radius:34px;background:#fff;box-shadow:0 20px 44px -20px #1a201d44;display:flex;align-items:center;gap:38px;padding:0 44px}
.rw b{display:block;font-size:56px;line-height:1.1}.rw p{font-size:38px;color:#5a5f5d;margin-top:6px}
.d i{position:absolute;width:56px;height:56px;border-radius:50%;border:6px solid #18221e;overflow:hidden}.d i:before{content:"";position:absolute;inset:-6px 50% -6px -6px;background:#18221e}
''',
'''<div id=card></div><div id=box class=abs style="inset:0">
<svg class="abs moon" id=moon width=520 height=520 viewBox="-22 -22 44 44" style="margin:-260px 0 0 -260px"><defs><clipPath id=cl><rect id=cr x=-20 y=-20 width=20 height=40 /></clipPath></defs><circle r=19.6 fill=none stroke=#18221e stroke-width=2.6 /><path clip-path=url(#cl) fill=#18221e d="M.1-19.6A19.6 19.6 0 0 0 .1 19.6Z"/></svg>
<div class=s id=s1><div class="abs nw" id=nw><div class=a><svg width=150 height=150 viewBox="-22 -22 44 44"><circle r=19.6 fill=none stroke=#18221e stroke-width=2.8 /><path fill=#18221e d="M0-19.6A19.6 19.6 0 0 0 0 19.6Z"/></svg></div><div class=x><small>Новости</small><b>Вышел<br>Aeth 1.5</b></div></div>
<div class="abs pl" id=p1 style="left:0;background-image:url(intake.png)"></div><div class="abs pl" id=p2 style="left:465px;background-image:url(retake.png)"></div></div>
<div class=s id=s2><div class=abs style="left:375px;top:20px" id=lg>'''+mark('retake',150)+'''</div><div class="abs pc n" id=pc></div><div class="abs tr"><i id=bar></i></div><div class="abs st" id=st></div></div>
<div class=s id=s3><div class="abs rw" id=r1 style="top:90px"><svg width=100 height=100 viewBox="0 0 24 24" fill=none stroke=#b3382c stroke-width=1.9 stroke-linecap=round><circle cx=12 cy=12 r=9.4 /><path d="M12 7v6M12 16.6v.1"/></svg><div><b>Закрой FL Studio</b><p>и попробуй ещё раз</p></div></div>
<div class="abs rw" id=r2 style="top:350px">'''+mark('retake',100)+'''<div><b>Retake</b><p id=ok>плагин на месте, всё работает</p></div></div></div>
<div class="s d" id=s4>'''+dots+'''</div>
<div class=s id=s5><div class="abs btn" id=go style="left:170px;top:270px;width:560px;height:160px;border-radius:40px;font-size:68px">Обновить</div></div>
</div>'''+head(0,'Вышел|Aeth 1.5')+head(1,'Новости прямо|в лаунчере')+head(2,'Пропала связь?|Докачает сам')+head(3,'FL Studio открыт?|Не страшно')+head(4,'Качайте|хоть все сразу')+head(5,'Открой Aeth|и нажми')+cur,
'''
const T=16.4, B=[0,2.4,5.1,8.1,10.8,13.1,T];              // where every scene starts
const box=[[540,820,560,560,280],[540,830,1000,850,64],[540,820,960,800,64],[540,820,980,700,64],[540,820,960,760,64],[540,820,900,480,64],[540,820,560,560,280]];
window.LEN=T;
window.draw=t=>{
  const a=2*Math.PI*t/T; $('.mist').style.transform=`translate(${Math.sin(a)*46}px,${Math.cos(a)*26}px) scale(1.04)`;
  let r=box[0].slice(); for(let i=1;i<=6;i++){const k=i==6?E(at(t,B[6]-.95,.8)):S((t-B[i]+.28)*1.05);if(t>B[i]-.7)r=box[i-1].map((v,j)=>mix(i>1||1?r[j]:v,box[i][j],k))}
  css($('#card'),{left:r[0]-r[2]/2+'px',top:r[1]-r[3]/2+'px',width:r[2]+'px',height:r[3]+'px',borderRadius:r[4]+'px'});
  for(let i=0;i<6;i++)words($('#h'+i),t,i?B[i]-.12:-9,i==5?T-1.2:B[i+1]-.42);
  if(t>T-.8){words($('#h0'),t,T-.76,99)}
  // scenes come and go inside the card
  const vis=(i,e)=>{const p=O(at(t,B[i]+(i==1?.06:-.17),.5)),q=E(at(t,i==5?T-1.15:B[i+1]-.4,.36));css(e,{opacity:p*(1-q),transform:`translateY(${280+145}px) scale(${mix(.94,1,p)*mix(1,.96,q)})`.replace('425px','145px'),visibility:p*(1-q)>0?'visible':'hidden'})};
  for(let i=1;i<6;i++)vis(i,$('#s'+i));
  // the mark: fills up, leaves; comes back for the loop
  {const q=E(at(t,B[1]-.5,.45)),p=E(at(t,T-.8,.75)),k=t<B[1]+1?1-q:p;const f=t<B[1]+1?1:1;css($('#moon'),{opacity:k,transform:`translateY(145px) scale(${mix(.55,1,k)}) rotate(${t<B[1]+1?E(at(t,.35,1.3))*360:0}deg)`});}
  // news drops in and pushes the cards down
  {const k=S((t-B[1]-.75)*1.1);css($('#nw'),{transform:`translateY(${(1-k)*-150}px) scale(${mix(.94,1,C(k))})`,opacity:C(k*1.6)});for(const [e,d] of [['#p1',0],['#p2',.05]])$(e).style.transform=`translateY(${(1-S((t-B[1]-.68-d)*1.1))*-185}px)`;}
  // a download that stops and goes on from the same place
  {const u=t-B[2],k=u<1.75?.64*E(at(u,.3,.85)):mix(.64,1,E(at(u,1.75,.7)));$('#pc').textContent=Math.round(k*100)+'%';$('#bar').style.transform=`scaleX(${k})`;
   const lost=u>1.12&&u<1.75;$('#st').textContent=u<1.12?'Скачиваю Retake':lost?'Связь пропала':u<2.28?'Качаю дальше':'Готово';const d=C((u-1.12)/.12)*C((1.85-u)/.12);css($('#pc'),{opacity:mix(1,.35,d)});css($('#bar'),{opacity:mix(1,.45,d)});$('#lg').style.transform=`rotate(${k*360}deg)`;}
  {const u=t-B[3];const k=S((u+.1)*1.1),m=S((u-.3)*1.1);css($('#r1'),{transform:`translateY(${(1-k)*70}px)`,opacity:C(k*1.5)});css($('#r2'),{transform:`translateY(${(1-m)*70}px)`,opacity:C(m*1.5)});}
  document.querySelectorAll('.d i').forEach((e,k)=>{const x=k%10-4.5,y=(k/10|0)-3.5,d=Math.hypot(x,y),u=t-B[4]+.12-d*.09;const p=S(u*1.3);e.style.transform=`translateY(33px) scale(${C(p,0,1.2)}) rotate(${E(at(u,.35,.9))*360}deg)`});
  // the cursor comes only for the last button
  {const u=t-B[5],k=E(at(u,.35,.75)),q=E(at(u,1.85,.35)),press=C((u-1.2)/.1)*C((1.55-u)/.18);css($('#cur'),{left:mix(1040,640,k)+'px',top:mix(1330,835,k)+q*60+'px',opacity:C(k*3)*(1-q),transform:`scale(${1-.1*press})`});$('#go').style.transform=`scale(${1-.05*press})`;}
}''')

# ------------------------------------------------------------------ the numbers
D=[('retake',68),('intake',60),('inhale',57)]
rows=''.join(f'<div class="abs r" id=r{i} style="top:{i*172}px">{mark(k,112)}<b>{k.capitalize()}</b><i></i><span class=n></span></div>' for i,(k,v) in enumerate(D))
page('stats','''.big{left:0;right:0;text-align:center;font-size:420px;line-height:1;letter-spacing:-.06em;top:505px}
.lab{left:0;right:0;text-align:center;font-size:58px;color:#3b3f3d;top:955px;font-weight:600}
.r{left:0;width:900px;height:150px;display:flex;align-items:center}.r b{font-size:66px;margin-left:30px;width:245px}.r i{height:44px;border-radius:0 8px 8px 0;background:#2b2d2c}.r span{font-size:80px;margin-left:24px}
''','<div id=card></div><div class="abs big n" id=b0></div><div class="abs lab" id=l0>раз скачали Aeth</div><div class="abs big n" id=b1></div><div class="abs lab" id=l1>раз скачали плагины</div><div class=s id=s3 style="height:500px;margin-top:-250px">'+rows+'</div>'
+head(0,'Первые|5 дней')+head(1,'Что качают|чаще')+head(2,'Спасибо!'),
'''
const T=10, V=[68,60,57];window.LEN=T;
window.draw=t=>{
  const a=2*Math.PI*t/T; $('.mist').style.transform=`translate(${Math.sin(a)*46}px,${Math.cos(a)*26}px) scale(1.04)`;
  // the box: numbers, then rows, then back
  const k=S((t-4.75)*1.05)*(1-E(at(t,T-1.35,.8))), w=mix(900,1000,k),h=mix(640,740,k);
  css($('#card'),{left:540-w/2+'px',top:790-h/2+'px',width:w+'px',height:h+'px',borderRadius:'64px'});
  words($('#h0'),t,-9,4.5); if(t>T-1.2)words($('#h0'),t,T-1.05,99); words($('#h1'),t,5,8.45); 
  $('#h2').style.display='none';
  // one number counts on from the launcher to the plug-ins; for the loop it counts up from nothing
  {const back=t>T-1.15, v=back?86*O(at(t,T-1.1,1.05)):mix(86,185,E(at(t,2.0,1.15))), p=back?O(at(t,T-1.1,.6)):1, q=back?0:E(at(t,4.5,.4));
   $('#b0').textContent=Math.round(v);css($('#b0'),{opacity:p*(1-q),transform:`translateY(${(1-p)*70-q*50}px)`});
   const l=(e,p,q)=>css(e,{opacity:p*(1-q),transform:`translateY(${(1-p)*36-q*36}px)`});
   l($('#l0'),back?O(at(t,T-.95,.6)):1,back?0:E(at(t,2.0,.4)));l($('#l1'),O(at(t,2.4,.55)),E(at(t,4.5,.4)));$('#b1').style.display='none';}
  V.forEach((v,i)=>{const e=$('#r'+i),p=O(at(t,5.1+i*.14,.55)),q=E(at(t,8.45+i*.04,.36)),g=O(at(t,5.35+i*.14,1.1));css(e,{opacity:p*(1-q),transform:`translateY(${225*0+185*0+(1-p)*60-q*40}px)`});css(e.querySelector('i'),{width:(370*v/68*g)+'px'});e.querySelector('span').textContent=Math.round(v*g)});
  $('#s3').style.transform='translateY(115px)';
}''')
