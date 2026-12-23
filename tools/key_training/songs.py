import os,sys,json,glob,subprocess
import numpy as np, mido, soundfile as sf
from concurrent.futures import ProcessPoolExecutor
from scipy.signal import lfilter,butter
S=os.environ['KEY_WORK']; R=S+'/pop/src/POP909/'; O=S+'/pop/wav/'; SR=44100
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../tests')); from beat_check import env
PC={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
def pc(n): return (PC[n[0]]+n.count('#')-n[1:].count('b'))%12
def make(a):
    i,song,key=a; w=O+f'{song}.wav'; 
    rng=np.random.default_rng(int(song)); tonic=pc(key.split(':')[0]); minor=key.endswith('min')
    tr=int(rng.integers(-6,6)); cents=float(rng.choice([0,0,rng.uniform(-45,45)])); info=dict(song=song,tonic=(tonic+tr)%12,minor=minor,cents=cents)
    if os.path.exists(w): return info
    m=mido.MidiFile(R+f'{song}/{song}.mid'); L=48.0
    chords=[l.split() for l in open(R+f'{song}/chord_midi.txt')]; t0=float(chords[int(len(chords)*rng.uniform(.03,.35))][0])
    keep={'PIANO':1,'BRIDGE':rng.random()<.6,'MELODY':rng.random()<.6}
    # absolute seconds of every message, cut to the window
    tempo=[];ab=0
    ev=[]
    tm=[(0,500000)]; 
    for t in m.tracks:
        ab=0
        for x in t:
            ab+=x.time
            if x.type=='set_tempo': tm.append((ab,x.tempo))
    tm.sort(); 
    def sec(tk):
        s=0;last=0;tp=500000
        for a,b in tm:
            if a>=tk: break
            s+=(a-last)*tp/1e6/m.ticks_per_beat; last=a; tp=b
        return s+(tk-last)*tp/1e6/m.ticks_per_beat
    out=mido.MidiFile(ticks_per_beat=1000); tr0=mido.MidiTrack(); out.tracks.append(tr0); tr0.append(mido.MetaMessage('set_tempo',tempo=1000000))
    progs=[0,4,5,6,10,11,12,14,24,25,46,48,52,73,75,80,81,88,89,90]; ch=0
    for t in m.tracks:
        if not keep.get(t.name): continue
        ab=0; p=int(rng.choice(progs)); ev.append((0,mido.Message('program_change',channel=ch,program=p))); ev.append((0,mido.Message('control_change',channel=ch,control=7,value=int(rng.integers(60,115)))))
        for x in t:
            ab+=x.time
            if x.type in('note_on','note_off') and 0<=x.note+tr<128:
                s=sec(ab)-t0
                on=x.type=='note_on' and x.velocity>0
                if s>L or (s<0): continue
                ev.append((s,x.copy(channel=ch,note=x.note+tr)))
        ch+=1
    ev.sort(key=lambda e:e[0]); last=0
    for s,x in ev: k=int(s*1000); x.time=k-last; last=k; tr0.append(x)
    mid=w+'.mid'; out.save(mid)
    subprocess.run(['fluidsynth','-ni','-q','-g','0.5','-r',str(SR),'-F',w+'.tmp.wav','/usr/share/sounds/sf2/FluidR3_GM.sf2',mid],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    y,_=sf.read(w+'.tmp.wav'); y=y.mean(1)[:int(L*SR)]; os.remove(w+'.tmp.wav'); os.remove(mid)
    if len(y)<L*SR: y=np.pad(y,(0,int(L*SR)-len(y)))
    y/=np.abs(y).max()+1e-9; y*=.5
    def put(x,t,g):
        k=int(t*SR); 
        if k<0 or k>=len(y): return
        x=x[:len(y)-k]; y[k:k+len(x)]+=g*x
    if rng.random()<.8:
        g=rng.uniform(.25,.6)
        for a,b,c in chords:
            a=float(a)-t0;b=float(b)-t0
            if c=='N' or a<0 or a>L: continue
            r=(pc(c.split(':')[0].split('/')[0])+tr)%12; f=440*2**((24+r-69)/12); f=f*2 if f<40 else f
            n=int(min(b-a,1.2)*SR); 
            if n<2000: continue
            t=np.arange(n)/SR; put(np.tanh(1.8*np.sin(2*np.pi*np.cumsum(f*(1+2.5*np.exp(-t/.02)))/SR))*env(n,.002,.5),a,g)
    beats=[float(l.split()[0])-t0 for l in open(R+f'{song}/beat_midi.txt')]
    if rng.random()<.85:
        for j,b in enumerate(beats):
            if b<0 or b>L: continue
            if j%4==2: n=int(.18*SR); put(rng.standard_normal(n)*env(n,.001,.06),b,.2)
            n=int(.05*SR); B,A=butter(2,7000/(SR/2),'high'); 
            for h in(0,.25): put(lfilter(B,A,rng.standard_normal(n))*env(n,.001,.015),b+h,.1)
    if cents: x=np.arange(0,len(y)-1,2**(cents/1200)); y=np.interp(x,np.arange(len(y)),y)
    y=np.tanh(y/np.abs(y).max()*1.4)*.8; sf.write(w,y,SR,subtype='PCM_16'); return info
if __name__=='__main__':
    os.makedirs(O,exist_ok=True); L=[]
    for d in sorted(glob.glob(R+'*/key_audio.txt')):
        k=[l.split() for l in open(d) if l.strip()]
        if len(k)==1: L.append((0,d.split('/')[-2],k[0][2]))
    mi=[x for x in L if x[2].endswith('min')]; ma=[x for x in L if not x[2].endswith('min')][:180]
    n=int(sys.argv[1]); L=mi[:n]+ma[:n//2]
    with ProcessPoolExecutor(4) as ex: T=list(ex.map(make,L))
    json.dump(T,open(S+'/pop/truth.json','w')); print(len(T),sum(t['minor'] for t in T))
