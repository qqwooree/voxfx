import os
# minor beats with few notes: the 6th (the only note that tells a key from its neighbour a fifth away) is rare or missing
import sys,json,subprocess,collections
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../tests'))
import beat_check as B, numpy as np, soundfile as sf
from concurrent.futures import ProcessPoolExecutor
SR=B.SR
def make(a):
    i,path,six=a; rng=np.random.default_rng(5000+i); tonic=int(rng.integers(12)); bpm=float(rng.integers(120,160)); beat=60/bpm
    sc=[0,2,3,5,7,8,10]; hz=lambda m:440*2**((m-69)/12)
    bars=16; y=np.zeros(int((bars*4+2)*beat*SR)+SR)
    def put(x,t,g):
        k=int(t*SR); x=x[:max(0,len(y)-k)]; y[k:k+len(x)]+=g*x
    prog=[[0,0,3,3],[0,0,6,6],[0,6,3,0],[0,2,6,0],[0,3,0,6]][i%5] if not six else [[0,5,3,0],[0,5,2,6],[0,0,5,6]][i%3]
    ck,mk=rng.choice(["bell","pad","piano","saw"],2)
    pool=[0,2,3,4,6,7] if not six else [0,1,2,3,4,5,6,7]
    deg=lambda d:tonic+sc[d%7]+12*(d//7)
    hook=[(b,int(rng.choice(pool))) for b in np.arange(0,8,.5) if rng.random()<.6]
    if hook: hook[0]=(hook[0][0],0)
    for bar in range(bars):
        r=prog[bar%4]; t0=bar*4*beat; n=int(4*beat*SR)
        for k in ((0,4) if not six else (0,2,4)):
            put(B.tone(hz(48+deg(r+k)),n,rng,ck)*B.env(n,.02,2.,.3),t0,.07)
        for b,d in hook:
            if int(b//4)==bar%2: m=int(beat*.9*SR); put(B.tone(hz(60+deg(d)),m,rng,mk)*B.env(m,.004,.5),t0+(b%4)*beat,.11)
        for k in (0,2.5):
            m=int(beat*1.4*SR); t=np.arange(m)/SR; f=hz(24+deg(r)); f=f*2 if f<40 else f
            put(np.tanh(1.8*np.sin(2*np.pi*np.cumsum(f*(1+2.5*np.exp(-t/.02)))/SR))*B.env(m,.002,.5),t0+k*beat,.38)
        m=int(.18*SR); put(rng.standard_normal(m)*B.env(m,.001,.06),t0+2*beat,.22)
    y=np.tanh(y/np.abs(y).max()*1.6)*.8; sf.write(path,np.stack([y,y],1),SR,subtype='PCM_16'); return tonic
if __name__=='__main__':
    out=sys.argv[1]; exe=sys.argv[2]; N=60
    for six in (0,1):
        fs=[f"{out}/{six}_{i}.wav" for i in range(N)]
        with ProcessPoolExecutor(4) as ex: T=list(ex.map(make,[(i,f,six) for i,f in enumerate(fs)]))
        o=[json.loads(l) for l in subprocess.run([exe]+fs,capture_output=True,text=True).stdout.splitlines()]
        c=collections.Counter(); conf=[]
        for t,x in zip(T,o):
            d=(x['tonic']-t)%12; k=('right' if d==0 and x['minor'] else f"+{d}{'m' if x['minor'] else 'M'}"); c[k]+=1
            alt=(x['alt']==t and x['altMinor']); conf.append((k=='right',x['kc'],alt))
        w=[z for z in conf if not z[0]]
        print("6th present" if six else "6th missing",dict(c.most_common()),"| wrong with true key as second guess:",sum(z[2] for z in w),"of",len(w),"| confidence right/wrong %.2f / %.2f"%(np.mean([z[1] for z in conf if z[0]]),np.mean([z[1] for z in w]) if w else 0))
