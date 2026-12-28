# Sound of the Intone video: the parts exactly as the plug-in plays them, plus a drum beat that joins later.
#   python mix.py <folder with genre<G>_<part>.wav> <out.wav>
import numpy as np, soundfile as sf, sys
from scipy.signal import butter, sosfilt, resample_poly
SR=48000; B=60/140; BAR=4*B; rng=np.random.default_rng(7); src,out=sys.argv[1:3]
n=lambda t:int(round(t*SR)); L=n(18*BAR); mix=np.zeros((L,2)); dr=np.zeros((L,2)); duck=np.ones(L)
def stem(g,p):                                    # the second round: tails already come round
    x,_=sf.read(f'{src}/genre{g}_{p}.wav'); return x[n(4*BAR):n(8*BAR)]
def lay(g,p,b0,b1,gain=1.0):
    x=stem(g,p); i0,i1=n(b0*BAR),min(L,n(b1*BAR)); at=(np.arange(i0,i1))%len(x); y=x[at]*gain; f=n(.006); r=min(n(.09),len(y))
    y[:f]*=np.linspace(0,1,f)[:,None]; y[-r:]*=np.linspace(1,0,r)[:,None]**2; mix[i0:i1]+=y
C,BS,S2,M=0,1,2,3
lay(0,M,0,10); lay(0,C,4,10); lay(0,BS,6,10); lay(0,S2,8,10,1.15)
for g,a,b in ((1,10,12),(4,12,16)):
    for p,v in ((M,1),(C,1),(BS,1),(S2,1.15)): lay(g,p,a,b,v)
end=np.zeros((L,2)); keep=mix.copy(); mix[:]=0
for p in (M,C,BS,S2): lay(0,p,16,18)
end=mix.copy(); mix[:]=keep
i=n(16*BAR); e=np.ones(L); t=np.arange(L-i)/SR; e[i:]=np.clip(1-(t-.6)/2.5,0,1)**1.6; end*=e[:,None]; mix+=end
flt=lambda x,lo,hi:sosfilt(butter(2,hi,'lp',fs=SR,output='sos'),sosfilt(butter(2,lo,'hp',fs=SR,output='sos'),x))
T=lambda d:np.arange(n(d))/SR
t=T(.32); kick=np.tanh(1.2*np.sin(2*np.pi*(48*t+4.2*(1-np.exp(-30*t))))*np.exp(-t*11)*np.minimum(1,t/.002))
t=T(.3); clap=flt(rng.normal(0,1,len(t)),800,5200)*(np.exp(-t*24)+.7*np.exp(-np.maximum(0,t-.012)*140)*(t>.012)); clap/=np.abs(clap).max()
t=T(.06); hat=flt(rng.normal(0,1,len(t)),6500,12000)*np.exp(-t*85); hat/=np.abs(hat).max()
def put(x,beat,g,pan=0.):
    i=n(beat*B); m=min(len(x),L-i)
    if m>0: dr[i:i+m,0]+=x[:m]*g*(1-pan); dr[i:i+m,1]+=x[:m]*g*(1+pan)
def K(beat,g=.5):
    put(kick,beat,g); i=n(beat*B); m=min(n(.22),L-i); duck[i:i+m]=np.minimum(duck[i:i+m],1-.45*np.exp(-np.arange(m)/SR*14))
for b in range(6,16):
    o=b*4; full=b>=8; drill=10<=b<12; soft=b>=12
    for k in ([0,1.5,2.75] if b%2==0 else [0,2.5]): K(o+k,.5 if full else .34)
    if full:
        for k in ([1.5,3.25] if drill else [2]): put(clap,o+k,.26 if not soft else .2,.05)
    steps=np.arange(0,4,.5) if not drill else np.array([0,.75,1.5,2,2.75,3.5])
    for k in steps: put(hat,o+k,(.085 if full else .05)*(1 if k%1==0 else .72),.18)
    if full and b%2==1:
        for k in np.arange(3.5,4,.125 if soft else 1/6): put(hat,o+k,.055,-.2)
K(64,.5)
y=mix*duck[:,None]+dr
import subprocess,re
def lufs(x):
    sf.write(out,x,SR,subtype='PCM_24'); r=subprocess.run(['ffmpeg','-hide_banner','-i',out,'-af','ebur128=peak=true','-f','null','-'],capture_output=True,text=True).stderr.split('Summary')[1]
    return float(re.search(r'I:\s*(-?[\d.]+)',r)[1]),float(re.search(r'Peak:\s*(-?[\d.]+)',r)[1])
def limit(x,c=.80):
    p=np.abs(resample_poly(x,4,1,axis=0)).max(1)[:4*len(x)].reshape(-1,4).max(1); g=np.minimum(1,c/np.maximum(p,1e-9)); w=n(.004)
    from scipy.ndimage import minimum_filter1d,uniform_filter1d
    return x*uniform_filter1d(minimum_filter1d(g,2*w+1),2*w+1)[:,None]
g=1.0
for _ in range(4):
    z=limit(y*g); l,p=lufs(z); g*=10**((-14-l)/20)
z=limit(y*g); print('LUFS, true peak',lufs(z)); print('by 2 bars',[round(20*np.log10(np.sqrt((z[n(b*BAR):n((b+2)*BAR)]**2).mean())),1) for b in range(0,18,2)])
