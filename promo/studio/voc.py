import numpy as np, soundfile as sf
from scipy.signal import fftconvolve
SR=48000; BPM=141.; BEAT=60/BPM; rng=np.random.default_rng(3); PH=np.random.default_rng(9).uniform(0,1.6,200)
# formants (Hz), bandwidths, gains dB : adult high voice
F={'a':([900,1350,2850,3900,4950],[90,110,150,220,280],[0,-3,-16,-20,-28]),
   'i':([400,2500,3150,3900,4950],[70,110,160,220,280],[0,-13,-15,-22,-30]),
   'e':([620,2150,2950,3900,4950],[80,110,150,220,280],[0,-10,-15,-22,-30]),
   'o':([560,950,2750,3800,4900],[80,90,150,220,280],[0,-7,-26,-28,-36]),
   'u':([400,850,2650,3700,4900],[70,90,150,220,280],[0,-12,-32,-34,-40]),
   'm':([300,1150,2300,3500,4700],[90,200,250,300,350],[-7,-26,-34,-40,-46]),
   'n':([320,1500,2500,3500,4700],[90,200,250,300,350],[-7,-24,-32,-38,-44])}
def interp(keys,n):
    # keys: (time 0..1, phoneme)
    t=np.linspace(0,1,n); T=[k[0] for k in keys]
    return [np.stack([np.interp(t,T,[F[k[1]][p][i] for k in keys]) for i in range(5)]) for p in range(3)]
def note(keys,f_from,f_to,dur,breath=.05,vib=5.4,vd=.009,att=.045,rel=.09,gl=.06):
    n=int(dur*SR); t=np.arange(n)/SR
    f=f_to+(f_from-f_to)*np.exp(-t/gl); v=vd*np.clip((t-.18)/.25,0,1)*np.sin(2*np.pi*vib*t)
    dr=np.cumsum(rng.normal(0,1,n)); dr-=np.linspace(0,dr[-1],n); dr=dr/(np.abs(dr).max()+1e-9)*.004
    f=f*(1+v+dr); ph=2*np.pi*np.cumsum(f)/SR
    ff,bb,gg=interp(keys,n); step=64; idx=np.arange(0,n,step)
    amp=10**(gg/20); out=np.zeros(n)
    for k in range(1,int(9500/f.min())+1):
        fk=k*f[idx]; a=np.zeros(len(idx))
        for i in range(5): a+=amp[i,idx]/np.sqrt(1+((fk-ff[i,idx])/(bb[i,idx]*.75))**2)
        a*= (fk/300)**-.9/(1+(fk/5200)**4)
        sh=1+.05*np.interp(np.arange(len(idx)),np.arange(0,len(idx)+40,40),rng.normal(0,1,len(idx)//40+2)[:len(np.arange(0,len(idx)+40,40))])
        out+=np.interp(np.arange(n),idx,a*sh)*np.sin(k*ph+PH[k])
    # breath: noise shaped by the same formants, block-wise
    nz=np.zeros(n+2048); w=np.hanning(2048)
    for s in range(0,n,1024):
        X=np.fft.rfft(rng.normal(0,1,2048)*w); fr=np.fft.rfftfreq(2048,1/SR); j=min(s,n-1); a=np.zeros_like(fr)
        for i in range(1,5): a+=amp[i,j]*2/np.sqrt(1+((fr-ff[i,j])/(bb[i,j]*2.5))**2)
        nz[s:s+2048]+=np.fft.irfft(X*a)*w
    out/=np.abs(out).max(); nz=nz[:n]/np.abs(nz).max()
    env=np.minimum(1,t/att)*np.minimum(1,(dur-t)/rel); env=np.sin(env*np.pi/2)**2
    benv=breath*.55*(1+1.5*np.exp(-t/.05))
    return (out+nz*benv)*env
N=lambda m:440*2**((m-69)/12)
L=int(8*BEAT*SR)+SR//4
y=np.zeros(L)
def put(x,beat,g): s=int(beat*BEAT*SR)+2400; y[s:s+len(x)]+=x[:max(0,L-s)]*g
b=BEAT
put(note([(0,'a'),(.35,'a'),(.68,'i'),(.8,'m'),(1,'m')],N(65),N(68),1.35*b,.07),0,1)       # "I'm"
put(note([(0,'n'),(.12,'n'),(.24,'o'),(1,'u')],N(68),N(67),.75*b),1.75,.8)
put(note([(0,'e'),(.6,'e'),(1,'i')],N(67),N(65),.75*b),2.75,.85)
put(note([(0,'n'),(.12,'n'),(.25,'a'),(1,'a')],N(63),N(65),.8*b),3.75,.8)
put(note([(0,'m'),(.1,'m'),(.2,'o'),(.6,'o'),(1,'u')],N(65),N(72),2.4*b,.06),5,.95)
y/=np.abs(y).max()/.8
sf.write('voc_dry.wav',np.stack([y,y],1).astype('float32'),SR,subtype='PCM_16')
