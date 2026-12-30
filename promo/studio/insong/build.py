# Page of the Insong video.  python build.py <midi folder> <height 1350|1920> <out.html>
import sys, re, glob, json
R='/home/user/voxfx/'; midi,H,out=sys.argv[1],int(sys.argv[2]),sys.argv[3]
def notes(path):                                  # our own files: one track, notes only
    d=open(path,'rb').read(); i=d.index(b'MTrk',14)+8; t=0; on={}; r=[]; run=0
    def var():
        nonlocal i; v=0
        while True:
            b=d[i]; i+=1; v=v<<7|b&127
            if b<128: return v
    while i<len(d):
        t+=var(); s=d[i]
        if s>=128: i+=1; run=s if s<240 else run
        else: s=run
        if s==255:
            k=d[i]; i+=1; n=var(); i+=n
            if k==47: break
        else:
            p,v=d[i],d[i+1]; i+=2
            if s>>4==9 and v: on[p]=t
            elif p in on: r.append((on.pop(p)/960,t/960,p))
    return r
N=[notes(glob.glob(f'{midi}/{n} *.mid')[0]) for n in ('Chords','Bass','Second melody')]
logo=''.join(f'<path d="{d}"/>' for d in re.findall(r'"(M[^"]+)"',open(R+'insong/InsongLogo.h').read()))
def roll(ns,c):
    lo=min(n[2] for n in ns)-1; hi=max(n[2] for n in ns)+1; h=74/(hi-lo)
    return ''.join(f'<rect x="{a/16*540:.1f}" y="{74-(p-lo)*h-3:.1f}" width="{(b-a)/16*540-2:.1f}" height="6" rx="3" fill="{c}"/>' for a,b,p in ns)
tall=H>1500; TOP=270 if tall else 74; BOX=590 if tall else 352; S=1
head=lambda i,t:f'<div class=h id=h{i}>'+'<br>'.join(' '.join(f'<span class=w>{w}</span>' for w in l.split(' ')) for l in t.split('|'))+'</div>'
rows=''.join(f'<div class=row id=r{i}><i></i><b>{n}</b><svg width=540 height=74>{roll(N[i],c)}</svg></div>' for i,(n,c) in enumerate((('Аккорды','#8f9493'),('Бас','#5d6865'),('Вторая мелодия','#c49a5c'))))
open(out,'w').write(f'''<!doctype html><meta charset=utf-8><style>
@font-face{{font-family:T;src:url(InterTight-800.woff2);font-weight:800}}
@font-face{{font-family:I;src:url(Inter-500.woff2);font-weight:500}}
@font-face{{font-family:I;src:url(Inter-600.woff2);font-weight:600}}
*{{margin:0;box-sizing:border-box}}
body{{width:1080px;height:{H}px;position:relative;overflow:hidden;background:#dfe1e0;color:#151716;font:500 40px/1.3 I}}
.mist{{position:absolute;inset:-90px;background:url(mist_a.jpg) center/cover}}
.veil{{position:absolute;inset:0;background:linear-gradient(#e3e5e4a0,#e3e5e430 55%,#e3e5e480)}}
.h{{position:absolute;left:0;right:0;text-align:center;font:800 112px/1.03 T;letter-spacing:-.035em;word-spacing:.07em;top:{TOP}px}}
.h .w{{display:inline-block}}
#box{{position:absolute;overflow:hidden;background:#dfe1e0;box-shadow:0 50px 90px -30px #1a201d66,0 6px 20px #1a201d1c}}
#win{{position:absolute;transform-origin:0 0;left:0;top:0}} #win img{{position:absolute;left:0;top:0;width:820px;height:750px}}
#cur{{position:absolute;width:78px;height:78px;filter:drop-shadow(0 6px 8px #0005)}}
.row{{position:absolute;left:40px;width:1000px;height:122px;border-radius:30px;background:#f3f5f4;box-shadow:0 16px 36px -18px #1a201d55;display:flex;align-items:center;padding:0 30px}}
.row i{{width:16px;height:16px;border-radius:50%;background:#7fae8d;margin-right:22px}} .row b{{font:600 38px I;width:330px}} .row svg{{overflow:visible}}
#chip{{position:absolute;height:92px;padding:0 34px;border-radius:26px;background:#202221;color:#f4f5f5;font:600 38px/92px I;box-shadow:0 26px 50px -14px #0007;white-space:nowrap}}
#end{{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;text-align:center}}
#end b{{font:800 190px/1 T;letter-spacing:-.04em;margin-top:36px}} #end p{{font:500 50px/1.3 I;color:#3f4442;margin-top:26px}} #end u{{text-decoration:none;font:600 46px I;background:#202221;color:#f4f5f5;border-radius:34px;padding:24px 50px;margin-top:56px}}
</style><div class=mist></div><div class=veil></div>
<div id=box><div id=win><img id=a><img id=b></div></div>
{rows}<div id=chip>Insong F#m 140.mid</div>
{head(0,'Есть только|мелодия?')}{head(1,'Запиши её|в Insong')}{head(2,'Он подберёт|аккорды')}{head(3,'Добавит|бас')}{head(4,'И вторую|мелодию')}{head(5,'Выбери|свой жанр')}{head(6,'И тащи ноты|в FL Studio')}
<div id=end><svg id=mk style="overflow:visible" width=300 height=300 viewBox="-108 -108 216 216" fill=#151716>{logo}</svg><b>Insong</b><p>Подберёт аккорды, бас<br>и вторую мелодию к твоей</p><u>Скоро в Aeth</u></div>
<svg id=cur viewBox="0 0 24 24"><path d="M5 2.5v16.2l4.3-4 2.7 6.2 3-1.3-2.7-6.1h5.9z" fill="#141514" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/></svg>
<script>
const H={H},BOX={BOX},BAR=4*60/140,LEN=18*BAR; window.LEN=LEN;'''+r'''
const $=s=>document.querySelector(s),C=(x,a=0,b=1)=>Math.min(b,Math.max(a,x)),mix=(a,b,k)=>a+(b-a)*k;
const E=x=>{x=C(x);return x*x*x*(x*(x*6-15)+10)},O=x=>1-Math.pow(1-C(x),4),at=(t,a,d)=>C((t-a)/d),css=(e,o)=>{for(const k in o)e.style[k]=o[k]};
const S=x=>x<=0?0:1-Math.exp(-7*x)*(Math.cos(6*x)+7/6*Math.sin(6*x));
function words(e,t,a,z){e.querySelectorAll('.w').forEach((w,i)=>{const p=O(at(t,a+i*.07,.55)),q=E(at(t,z,.36));css(w,{opacity:p*(1-q),transform:`translateY(${(1-p)*64-q*46}px)`,filter:p<1||q>0?`blur(${(1-p)*10+q*8}px)`:'none'})})}
// camera over the window: bar, centre x, centre y (window points), zoom (1 = the window fills the box in width)
const full=[410,375,1];
const K=[[0,253,285,1.62],[.4,253,285,1.62],[3.4,560,285,1.62],[3.95,560,290,1.5],[4.35,253,290,1.62],[5.6,360,290,1.62],[6.3,560,300,1.62],[7.7,560,300,1.62],[8.5,...full],[9.45,...full],[9.95,253,365,1.62],[11.6,340,365,1.62],[12.0,350,365,1.62],[13.3,410,360,1.3],[14.0,410,590,1.02],[18,410,590,1.02]];
function cam(b){let i=0;while(i<K.length-2&&b>K[i+1][0])i++;const k=E(at(b,K[i][0],K[i+1][0]-K[i][0]));return [1,2,3].map(j=>mix(K[i][j],K[i+1][j],k))}
const src=f=>`w/${String(Math.min(1645,Math.max(0,f))).padStart(5,'0')}.jpg`;
let last={};const set=async(e,f)=>{const s=src(f);if(last[e.id]!==s){last[e.id]=s;e.src=s;await e.decode()}};
const B=[0,2,4,6,8,10,14,16];
window.draw=async t=>{
  const b=t/BAR,f=Math.round(t*60),a=2*Math.PI*t/LEN;$('.mist').style.transform=`translate(${Math.sin(a)*46}px,${Math.cos(a)*26}px) scale(1.04)`;
  // the picture of this moment; at a change the old one fades out on top
  await set($('#a'),f);let fade=0;
  for(const c of [411,617,823,1029,1234])if(f>=c&&f<c+16){fade=1-E((f-c+1)/17);await set($('#b'),c-1)}       // the frames where the film changes
  $('#b').style.opacity=fade;
  // the box: a tall view, lower for the last scene, then away
  const d=E(at(t,13.75*BAR,.75)),out=E(at(t,15.72*BAR,.55)),come=1;
  const w=1000,h=mix(900,470,d),y=mix(BOX,BOX-10,d)-out*90+(1-come)*80;
  css($('#box'),{left:'40px',width:w+'px',height:h+'px',top:y+'px',borderRadius:'44px',opacity:come*(1-out),transform:`scale(${mix(1,.96,out)})`});
  const [cx,cy,z0]=cam(b),z=Math.max(z0*w/820,h/750),W=820*z,HH=750*z;
  const x0=C(w/2-cx*z,w-W,0),y0=C(h/2-cy*z,h-HH,0);$('#win').style.transform=`translate(${x0}px,${y0}px) scale(${z})`;
  const P=(x,yy)=>[40+x0+x*z,y+y0+yy*z];
  for(let i=0;i<7;i++)words($('#h'+i),t,i?B[i]*BAR-.1:-9,B[i+1]*BAR-.42);
  // the cursor picks genres, then takes the notes
  const drum=[[9.3,760,700],[9.86,126,431],[10.5,126,431],[11.3,200,520],[11.86,330,431],[12.5,330,431],[13.6,520,560],[14.25,620,677]];
  let cp=drum[0];for(let i=0;i<drum.length-1;i++)if(b>=drum[i][0]){const k=E(at(b,drum[i][0],drum[i+1][0]-drum[i][0]));cp=[0,mix(drum[i][1],drum[i+1][1],k),mix(drum[i][2],drum[i+1][2],k)]}
  let [px,py]=P(cp[1],cp[2]);const rowsTop=BOX+(H>1500?570:534),grab=14.42,drop=15.12;
  const m=E(at(b,grab,drop-grab));if(b>grab){px=mix(px,560,m);py=mix(py,rowsTop+150,m)-Math.sin(m*Math.PI)*30}
  const press=Math.max(...[9.98,11.98].map(c=>C((b-c+.06)/.05)*C((c+.12-b)/.08)),b>14.3?C((b-14.3)/.06)*C((drop+.08-b)/.06):0);
  const cq=E(at(t,(drop+.25)*BAR,.35));css($('#cur'),{left:px-14+'px',top:py-8+cq*50+'px',opacity:at(b,9.35,.2)*(1-cq),transform:`scale(${1-.12*press})`});
  const q=S((b-grab)*BAR*1.6),g=E(at(b,drop,.12));css($('#chip'),{left:Math.min(px+34,1040-$('#chip').offsetWidth)+'px',top:py+30+'px',opacity:C(q*1.4)*(1-g),transform:`scale(${mix(.7,1,q)*mix(1,.8,g)})`,transformOrigin:'0 0',visibility:b>grab&&g<1?'visible':'hidden'});
  for(let i=0;i<3;i++){const p=S((t-(13.95*BAR+i*.07))*1.2),n=(b-drop)*BAR-i*.09;css($('#r'+i),{top:rowsTop+i*140+'px',opacity:C(p*1.5)*(1-out),transform:`translateY(${(1-p)*90-out*60}px) scale(${1+.02*Math.exp(-n*9)*(n>0)})`});
    $('#r'+i+' svg').style.clipPath=`inset(-9px ${100-100*O(C(n/.75))}% -9px -4px)`;$('#r'+i+' svg').style.opacity=n>0?1:0;$('#r'+i+' b').style.color=n>0?'#151716':'#8b908e';$('#r'+i+' i').style.background=n>0?'#7fae8d':'#c5cac8'}
  // the end
  const u=t-16*BAR+.12;css($('#end'),{visibility:u>0?'visible':'hidden'});
  [...$('#end').children].forEach((e,i)=>{const p=S((u-i*.1)*1.05);css(e,{opacity:C(p*1.5),transform:`translateY(${(1-p)*70}px)`})});
  [...$('#mk').children].forEach((e,i)=>{const p=S((u-i*.09)*1.0);e.style.transform=`translate(${(1-p)*-60}px,${(1-p)*50}px)`});
};</script>''')
