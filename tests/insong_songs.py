# Real melodies for Insong: cuts pieces out of the songs of POP909 (github.com/music-x-lab/POP909-Dataset, MIT).
#   python -I insong_songs.py <POP909 folder> <out.txt> [bars]      one piece per line: id|key|start length pitch;...
# and compares what Insong said:  python -I insong_songs.py compare <pieces.txt> <answers.txt>
import sys, os, mido, random
from collections import Counter
PC={'C':0,'C#':1,'Db':1,'D':2,'D#':3,'Eb':3,'E':4,'Fb':4,'F':5,'E#':5,'F#':6,'Gb':6,'G':7,'G#':8,'Ab':8,'A':9,'A#':10,'Bb':10,'B':11,'Cb':11}
if sys.argv[1]=='compare':
    want=[l.split('|')[:2] for l in open(sys.argv[2])]; got=[l.split() for l in open(sys.argv[3])]; c=Counter(); second=0; miss=Counter()
    for (i,k),g in zip(want,got):
        assert i==g[0]; t,m=map(int,k.split()); a,b=(int(g[1]),int(g[2])),(int(g[3]),int(g[4])); r=lambda x:(x[0]+3)%12 if x[1] else x[0]
        kind='exact' if a==(t,m) else 'same notes' if r(a)==r((t,m)) else 'fifth' if (r(a)-r((t,m)))%12 in (5,7) else 'other'; c[kind]+=1
        if kind in ('fifth','other'): second+=r(b)==r((t,m)); miss[(r(a)-r((t,m)))%12]+=1
    n=sum(c.values()); print({k:f'{100*v/n:.1f} %' for k,v in c.most_common()},'of',n,'; right notes in the second guess: %.1f %%'%(100*second/n),dict(miss)); sys.exit()
src,out=sys.argv[1:3]; bars=int(sys.argv[3]) if len(sys.argv)>3 else 8; rng=random.Random(1); f=open(out,'w')
for s in sorted(os.listdir(src)):
    d=f'{src}/{s}'; keys=[l.split('\t') for l in open(f'{d}/key_audio.txt').read().split('\n') if l.strip()] if os.path.exists(f'{d}/key_audio.txt') else []
    if len(keys)!=1: continue
    t,m=keys[0][2].strip().split(':'); mid=mido.MidiFile(f'{d}/{s}.mid'); tr=next((x for x in mid.tracks if x.name=='MELODY'),None)
    if tr is None: continue
    q=mid.ticks_per_beat; now=0; on={}; ns=[]
    for e in tr:
        now+=e.time
        if e.type=='note_on' and e.velocity: on[e.note]=now
        elif e.type in('note_on','note_off') and e.note in on: a=on.pop(e.note); ns.append((a/q,(now-a)/q,e.note))
    # beat times are in seconds of a constant tempo; the bar grid from the first downbeat
    tempo=next((e.tempo for x in mid.tracks for e in x if e.type=='set_tempo'),500000)/1e6
    beats=[l.split() for l in open(f'{d}/beat_midi.txt')]; down=next((float(b[0]) for b in beats if float(b[2])==1),0)/tempo
    if not ns: continue
    span=bars*4; first=max(0,int((ns[0][0]-down)//4)); last=int((ns[-1][0]-down)//4)-bars
    for _ in range(2):
        if last<=first: break
        a=down+4*rng.randint(first,last); w=[(x-a,l,p) for x,l,p in ns if a-.05<=x<a+span-.1]
        if len(w)<6*bars/4: continue
        f.write(f"{s}|{PC[t]} {int(m.startswith('min'))}|"+';'.join(f'{max(0,x):.4f} {l:.4f} {p}' for x,l,p in w)+'\n')
