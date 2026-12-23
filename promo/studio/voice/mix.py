import numpy as np, soundfile as sf, json
from scipy.signal import butter,sosfilt,sosfiltfilt,fftconvolve
SR=48000; B=60/141; BAR=4*B; rng=np.random.default_rng(5); T=lambda s:np.arange(int(s*SR))/SR
D=__import__('os').environ['WORK']+'/'
PLAN=[('q',0,2),('now',2,2),('aeth',4,3),('retake',7,4),('inhale',11,4),('intake',15,3),('install',18,3),('end',21,3)]; BARS=24
# where each part of the recorded narration starts and ends in the file, and where it goes in the film
CUT=dict(q=(.08,2.63),now=(3.01,5.24),aeth=(5.56,9.57),retake=(9.93,16.60),inhale=(16.92,22.46),intake=(22.76,27.56),install=(27.89,32.28),end=(32.60,34.96))
AT={'q':.25,'now':2*BAR+.1,'aeth':4*BAR+.1,'retake':7*BAR+.02,'inhale':11*BAR+.2,'intake':15*BAR+.05,'install':18*BAR+.12,'end':21*BAR+.12}
def bp(x,lo,hi):
    if lo:x=sosfilt(butter(2,lo,'hp',fs=SR,output='sos'),x,axis=0)
    if hi:x=sosfilt(butter(2,hi,'lp',fs=SR,output='sos'),x,axis=0)
    return x
def rd(p): x,_=sf.read(p); return x if x.ndim==2 else np.stack([x,x],1)
def lev(x,ref): e=np.abs(x).max(1); m=e>e.max()*.12; return x*ref/np.sqrt((x[m]**2).mean())
L=int((BARS*BAR+1.8)*SR); N=lambda m:440*2**((m-69)/12)
t=T(.35); kick=np.sin(2*np.pi*(46*t+(150/28)*(1-np.exp(-28*t))/2/np.pi*2.2))*np.exp(-t*9)*np.minimum(1,t/.003); kick=np.tanh(1.15*kick)
t=T(.3); n=rng.normal(0,1,len(t)); clap=bp(n,700,4200)*(np.exp(-t*22)+.8*np.exp(-np.maximum(0,t-.011)*150)*(t>.011)+.8*np.exp(-np.maximum(0,t-.022)*120)*(t>.022)); clap/=np.abs(clap).max(); clap+=.35*np.sin(2*np.pi*190*t)*np.exp(-t*30)
t=T(.07); hat=bp(rng.normal(0,1,len(t)),6000,10500)*np.exp(-t*90)*np.minimum(1,t/.003); hat/=np.abs(hat).max()
t=T(.3); ohat=np.minimum(1,t/.006)*bp(rng.normal(0,1,len(t)),5500,9500)*np.exp(-t*14); ohat/=np.abs(ohat).max()
def bass(f,d):
    t=T(d); g=f*(1+.5*np.exp(-t*45)); p=2*np.pi*np.cumsum(g)/SR; return (np.tanh(1.3*np.sin(p))*.95+.12*np.sin(2*p))*np.minimum(1,t/.012)*np.minimum(1,(d-t)/.12)*np.exp(-t)
CH=[[53,60,63,68,72],[49,56,60,65,72]]; ROOT=[N(29),N(37)]
def pad(ch,d):
    t=T(d); o=np.zeros((len(t),2))
    for m in ch:
        for c in(0,1):
            for det in(-.06,.05,0):
                f=N(m+det*(1 if c else -1)); ph=rng.uniform(0,6.28)
                for h in range(1,9): o[:,c]+=np.sin(2*np.pi*f*h*t+ph*h)/h**1.5
    e=np.sin(np.pi/2*np.minimum(1,t/.9))*np.sin(np.pi/2*np.minimum(1,(d-t)/.9)); return bp(o,140,1500)*e[:,None]/30
def pluck(m): t=T(.9); return bp(sum(np.sin(2*np.pi*N(m)*h*t)*np.exp(-t*(5+3*h))/h**1.2 for h in range(1,6))*.5,None,2600)
ir=np.stack([rng.normal(0,1,int(2.4*SR))*np.exp(-T(2.4)*2.9) for _ in(0,1)],1); ir=bp(ir,300,3800); ir/=np.sqrt((ir**2).sum(0))
voc,dr,bs,pd,send=[np.zeros((L,2)) for _ in range(5)]; duck=np.ones(L)
def put(b,x,at,g=1,pan=0):
    i=int(round(at*SR)); x=x if x.ndim==2 else np.stack([x*(1-max(0,pan)),x*(1+min(0,pan))],1)
    if i<0: x=x[-i:]; i=0
    m=min(len(x),L-i)
    if m>0: b[i:i+m]+=x[:m]*g
def K(at,f,d,g=.85):
    put(dr,kick,at,g); i=int(at*SR); n=int(.28*SR); e=1-.75*np.exp(-np.arange(n)/SR*11); m=min(n,L-i); duck[i:i+m]=np.minimum(duck[i:i+m],e[:m]); put(bs,bass(f,d),at,.62)
def beat(b,lv):
    s=b*BAR; root=ROOT[(b//2)%2]
    for k,d in ([(0,1.4),(1.5,.9),(2.75,1.1)] if b%2==0 else [(0,1.4),(2.5,1.3)]): K(s+k*B,root,d*B)
    put(dr,clap,s+2*B,.24*lv); put(send,clap,s+2*B,.09*lv)
    for i in range(8): put(dr,hat,s+i*B/2,(.10 if i%2==0 else .065)*lv,.25*(-1)**i)
    put(dr,ohat,s+3.5*B,.035*lv,.3)
def mel(b,g=.12):
    for j,m in enumerate([72,68,75,72,67,68]): at=b*BAR+[0,.75,1.5,2.5,3,3.5][j]*B; put(pd,pluck(m),at,g,(-1)**j*.3); put(send,pluck(m),at,g*.45)
for gb in range(0,BARS+1,2): put(pd,pad(CH[(gb//2)%2] if gb<BARS-1 else CH[0],2*BAR+(1.8 if gb>=BARS-1 else .9)),gb*BAR-(.45 if gb else 0),1.35)
for b in range(2,4):                               # it wakes up: a pulse and a rising breath before the beat starts
    for i in range(8): put(dr,hat,b*BAR+i*B/2,.05+.02*(b-2),.25*(-1)**i)
    put(bs,bass(ROOT[1],2.6*B),b*BAR,.35)
n=int(1.6*BAR*SR); rs=bp(rng.normal(0,1,(n,2)),500,3500)*(np.linspace(0,1,n)**2.6)[:,None]*.055; rs[-600:]*=np.linspace(1,0,600)[:,None]; put(dr,rs,4*BAR-n/SR)
for b in range(4,21): beat(b,1.)
for b in(4,5,6,9,10,13,14,15,16,17,18,19,20): mel(b,.10)
K(21*BAR,ROOT[0],2.); put(send,clap,21*BAR,.12)
for b in(21,22): mel(b,.09)
for i in range(8): put(dr,hat,22*BAR+i*B/2,.04,.25*(-1)**i)
put(bs,bass(ROOT[1],2.6*B),22*BAR,.35); put(bs,bass(ROOT[0],3*B),23*BAR,.35)
inst=lambda:dr*.7+bs*.5+pd*(1-.45*(1-duck))[:,None]*.75+np.stack([fftconvolve(send[:,c],ir[:,c])[:L] for c in(0,1)],1)*1.1
beatonly=inst(); a,b_=int(4*BAR*SR),int(20*BAR*SR); x=beatonly[a:b_]; 0 and sf.write(D+'a/Night light.wav',x/np.abs(x).max()*.85,SR,subtype='PCM_16')
# ---- the voice
talk=np.zeros(L); send2=np.zeros((L,2)); dur={}
raw,_=sf.read(D+'user.wav')
raw=bp(raw,75,None); raw=raw+.10*bp(raw,5000,None)                    # only rumble out and a little air, no effects
e=np.sqrt(np.maximum(sosfilt(butter(1,6,'lp',fs=SR,output='sos'),(raw**2).mean(1)),1e-9)); g=np.clip((.13/np.maximum(e,.03))**.35,.6,1.5); g=np.concatenate([g[int(.02*SR):],np.full(int(.02*SR),g[-1])]); raw=raw*g[:,None]
ref=lev(raw,.17); 
for k,(a0,b0) in CUT.items():
    i0,i1=max(0,int((a0-.07)*SR)),int((b0+.16)*SR); x=ref[i0:i1].copy(); n=int(.03*SR); x[:n]*=np.linspace(0,1,n)[:,None]; x[-3*n:]*=np.linspace(1,0,3*n)[:,None]
    at=AT[k]-(a0-i0/SR); put(voc,x,at); put(send2,x,at,.045); j=int(AT[k]*SR); talk[j:j+int((b0-a0)*SR)]=1; dur[k]=[AT[k],b0-a0]
sm=np.convolve(talk,np.hanning(int(.16*SR))/np.hanning(int(.16*SR)).sum(),'same') if 0 else sosfilt(butter(1,5,'lp',fs=SR,output='sos'),talk)
rev=np.stack([fftconvolve(send2[:,c],ir[:,c])[:L] for c in(0,1)],1)*1.1
mus=inst(); q_=np.clip(sm,0,1)[:,None]; mus=(mus-sosfiltfilt(butter(1,[700,5000],'bp',fs=SR,output='sos'),mus,axis=0)*.42*q_)*(1-.36*q_)   # steps back while she speaks, most of all where words live
mix=voc*1.55+rev+mus
f=int(1.3*SR); mix[-f:]*=(np.linspace(1,0,f)**1.5)[:,None]; mix[:800]*=np.linspace(0,1,800)[:,None]
mix*=.165/np.sqrt((mix[int(4*BAR*SR):int(20*BAR*SR)]**2).mean()); mix=np.where(np.abs(mix)>.6,np.sign(mix)*(.6+.28*np.tanh((np.abs(mix)-.6)/.28)),mix)
sf.write(D+'a/voice.wav',mix,SR,subtype='PCM_24')
r=lambda x:round(20*np.log10(np.sqrt((x**2).mean())+1e-9),1); on=talk>0; z=lambda x:bp(x,700,5000)
print('speech band dB',r(z(voc)[on]*1.55),r(z(mus)[on])); print('peak',np.abs(mix).max().round(3),'voice/music while talking dB',r(voc[on]*1.55),r(mus[on]),'len',round(L/SR,2))
nxt=sorted(dur.items(),key=lambda x:x[1][0]); print({k:[round(a/BAR,2),round((a+d)/BAR,2)] for k,(a,d) in nxt})
W=[]                                                                  # every word with its time in the film
for a0,b0,w in json.load(open(D+'user.json')):
    k=[k for k,(c,d_) in CUT.items() if c-.02<=a0<=d_][0]
    W+=[[q,round(max(t,a0)-CUT[k][0]+AT[k],2)] for q,t in w]
print(W)
env=np.sqrt(np.maximum(sosfilt(butter(2,14,'lp',fs=SR,output='sos'),(voc**2).mean(1)),0)); step=SR//60; json.dump(dict(env=[round(float(x),4) for x in env[::step]/env.max()],plan=PLAN,words=W,dur=dur),open(D+'voice.json','w'))
