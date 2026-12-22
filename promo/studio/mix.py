import numpy as np, soundfile as sf, json, sys
from scipy.signal import butter,sosfilt,fftconvolve
SR=48000; B=60/141; BAR=4*B; rng=np.random.default_rng(5)
V=json.load(open('videos.json')); T=lambda s:np.arange(int(s*SR))/SR
def bp(x,lo,hi,ax=0):
    if lo: x=sosfilt(butter(2,lo,'hp',fs=SR,output='sos'),x,axis=ax)
    if hi: x=sosfilt(butter(2,hi,'lp',fs=SR,output='sos'),x,axis=ax)
    return x
def rd(p): x,_=sf.read(p); return x if x.ndim==2 else np.stack([x,x],1)
dry=rd('voc_dry.wav'); fx={n:rd(f'sh/r_{n}.wav') for n in('init','gun','phone','dreamy')}; swell=rd('sh/i_swell.wav')
W0=int(.04*SR)                                   # the selected word starts here in the dry take
wend=int(.66*SR); rest=dry[W0:].copy(); word=dry[W0:wend].copy(); word[-2000:]*=np.linspace(1,0,2000)[:,None]
tail=dry[W0:].copy(); tail[:wend-W0]=0           # the phrase without its first word
# --- drums
t=T(.35); kick=np.sin(2*np.pi*(46*t+ (150/28)*(1-np.exp(-28*t))/2/np.pi*2.2))*np.exp(-t*9)+.35*bp(rng.normal(0,1,len(t)),2000,9000)*np.exp(-t*260); kick=np.tanh(1.6*kick)
t=T(.3); n=rng.normal(0,1,len(t)); clap=bp(n,900,7500)*(np.exp(-t*22)+.8*np.exp(-np.maximum(0,t-.011)*150)*(t>.011)+.8*np.exp(-np.maximum(0,t-.022)*120)*(t>.022)); clap/=np.abs(clap).max()
clap+=.35*np.sin(2*np.pi*190*t)*np.exp(-t*30)
t=T(.07); hat=bp(rng.normal(0,1,len(t)),7500,None)*np.exp(-t*75); hat/=np.abs(hat).max()
t=T(.3); ohat=bp(rng.normal(0,1,len(t)),7000,None)*np.exp(-t*14); ohat/=np.abs(ohat).max()
def bass(f,d):
    t=T(d); g=f*(1+.5*np.exp(-t*45)); x=np.sin(2*np.pi*np.cumsum(g)/SR); x=np.tanh(2.3*x)*.8+.12*np.sin(4*np.pi*np.cumsum(g)/SR)
    return x*np.minimum(1,t/.004)*np.minimum(1,(d-t)/.05)*np.exp(-t*1.0)
N=lambda m:440*2**((m-69)/12)
CH=[[53,60,63,68,72],[49,56,60,65,72]]; ROOT=[N(29),N(37)]
def pad(ch,d):
    t=T(d); o=np.zeros((len(t),2))
    for m in ch:
        for c in(0,1):
            for det in(-.06,.05,.0):
                f=N(m+det*(1 if c else -1)); ph=rng.uniform(0,6.28)
                for h in range(1,9): o[:,c]+=np.sin(2*np.pi*f*h*t+ph*h)/h**1.5
    e=np.minimum(1,t/.25)*np.minimum(1,(d-t)/.25); return bp(o,150,1900)*e[:,None]/30
def pluck(m):
    t=T(.9); return sum(np.sin(2*np.pi*N(m)*h*t)*np.exp(-t*(5+3*h))/h**1.2 for h in range(1,6))*.5
ir=np.stack([rng.normal(0,1,int(2.4*SR))*np.exp(-T(2.4)*2.9) for _ in(0,1)],1); ir=bp(ir,350,6500); ir/=np.sqrt((ir**2).sum(0))
def build(name):
    secs=V[name]; bars=sum(s[1] for s in secs); L=int((bars*BAR+1.6)*SR)
    voc,dr,bs,pd,send=[np.zeros((L,2)) for _ in range(5)]; duck=np.ones(L)
    def put(b,x,at,g=1,pan=0):
        i=int(round(at*SR)); x=x if x.ndim==2 else np.stack([x*(1-max(0,pan)),x*(1+min(0,pan))],1)
        if i<0: x=x[-i:]; i=0
        m=min(len(x),L-i); 
        if m>0: b[i:i+m]+=x[:m]*g
    def K(at,f=None,d=.5):
        put(dr,kick,at,.85); i=int(at*SR); n=int(.28*SR); e=1-.75*np.exp(-np.arange(n)/SR*11); m=min(n,L-i); duck[i:i+m]=np.minimum(duck[i:i+m],e[:m])
        if f: put(bs,bass(f,d),at,.62)
    def beat(b,root,fill=False,light=False):
        s=b*BAR
        if not light:
            pat=[(0,1.4),(1.5,.9),(2.75,1.1)] if b%2==0 else [(0,1.2),(1.25,.6),(2.5,.7),(3.25,.6)]
            for k,d in pat: K(s+k*B,root*(1.5 if k==3.25 else 1),d*B)
            put(dr,clap,s+2*B,.5); put(send,clap,s+2*B,.10)
            put(dr,ohat,s+3.5*B,.13,.3)
        for i in range(8): put(dr,hat,s+i*B/2,.26 if i%2==0 else .17,.25*(-1)**i)
        for i in range(6 if fill else 3): put(dr,hat,s+(2.5 if fill else 3)*B+i*B/ (4 if fill else 6)+0,.12+.02*i,-.3)
    def V_(x,at,g=.9,s=.16): put(voc,x,at,g); put(send,x,at,s)
    def stut(k,at,tail_=False,s=.16):
        pre={'dreamy':40851}.get(k,0); V_(fx[k],at,.95,s)
    b=0; ev=[]
    for s in secs:
        k,n=s[0],s[1]; t0=b*BAR
        for i in range(0,n):
            gb=b+i; root=ROOT[(gb//2)%2]; full=False; light=False
            if k in('rt_out','rt_presets','launcher'): full=True
            if k=='in_out' and i>0: full=True
            if k=='hookR' or(k in('hook','hookI') and i==1): full=True
            if k=='rt_rec' and i==1: light=True
            if full: beat(gb,root,fill=(i==n-1))
            elif light: beat(gb,root,light=True)
        if k=='hook': V_(swell,0,1,.1); stut('init',BAR)
        if k=='hookR': stut('init',0); stut('gun',BAR)
        if k=='hookI': V_(swell,0,1.05,.1); V_(rest[:int(3.6*B*SR)]*np.minimum(1,np.linspace(12,0,int(3.6*B*SR)))[:,None],BAR,.95,.3)
        if k=='rt_rec': V_(rest,t0,.9,.12)
        if k=='rt_out': stut('init',t0); V_(tail,t0+B,.9,.2)
        if k=='rt_presets':
            for i,p in enumerate(s[2]): stut(p,t0+i*BAR)
        if k=='in_sel': V_(word,t0,.9,.12)
        if k=='in_out': V_(swell,t0,1.1,.1); V_(rest,t0+BAR,.95,.3)
        if k=='launcher':
            V_(swell,t0+(n-1)*BAR,1,.1)
            for i in range(n-1):
                for j,m in enumerate([72,68,75,72,67,68]): put(pd,pluck(m),t0+i*BAR+[0,.75,1.5,2.5,3,3.5][j]*B,.12,(-1)**j*.3); put(send,pluck(m),t0+i*BAR+[0,.75,1.5,2.5,3,3.5][j]*B,.05)
        if k=='end':
            root=ROOT[0]; 
            if s[2]=='inhale': V_(word,t0,1,.5)
            else: stut('init',t0,s=.45)
            K(t0,root,1.6); put(dr,clap,t0,.35); put(send,clap,t0,.3)
        b+=n
    ends=[0]; 
    for gb in range(0,bars,2): put(pd,pad(CH[(gb//2)%2] if gb<bars-2 else CH[0],2*BAR+(1.4 if gb>=bars-2 else .2)),gb*BAR,1.0)
    rev=np.stack([fftconvolve(send[:,c],ir[:,c])[:L] for c in(0,1)],1)*1.1
    voc=bp(voc,130,None); mix=voc*1.0+dr*.75+bs*.6+pd*duck[:,None]*.9+rev
    mix[int((L/SR-1.2)*SR):]*=np.linspace(1,0,L-int((L/SR-1.2)*SR))[:,None]**1.5
    g=float(sys.argv[1]) if len(sys.argv)>1 else 1.
    mix=mix/np.sqrt((mix**2).mean())*.16*g; mix=np.where(np.abs(mix)>.6,np.sign(mix)*(.6+.32*np.tanh((np.abs(mix)-.6)/.32)),mix)
    sf.write(f'a/{name}.wav',mix.astype('float32'),SR,subtype='PCM_24'); r=lambda x:20*np.log10(np.sqrt((x**2).mean())+1e-9)
    print(name,'len',round(L/SR,2),'peak',round(np.abs(mix).max(),3),'voc/dr/bs/pd/rev rms',[round(r(x),1) for x in(voc,dr*.75,bs*.6,pd*.9,rev)])
for n in V: build(n)
