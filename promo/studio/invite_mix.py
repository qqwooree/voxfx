# Music for the Invite video: one soft beat from start to end. While the friend is not there yet it sounds as if from the next room;
# the moment he joins, it opens. Writes a/invite.wav and invite.json (loudness 60 times a second and the clicks in the drawn project).
import json, os, sys, numpy as np, soundfile as sf
src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'mix.py')).read()
a=src.index("dry=rd('voc_dry.wav')"); b=src.index('# --- drums'); c=src.index('def build(name):')
exec(src[:a]+src[b:c].replace('dry=lev','pass;#'))                     # the instruments of the other videos
def shelf(x,f,db): lo=sosfilt(butter(1,f,'lp',fs=SR,output='sos'),x,axis=0); return lo+(x-lo)*10**(db/20)
V=json.load(open('videos.json'))['invite']; at={}; n=0
for s in V: at[s[0]]=n*BAR; n+=s[1]
L=int((n*BAR+1.6)*SR); OPEN=at['n_friend']+1.62                         # the click on "Watch a friend"
WK=at['n_work']; FADER=[WK+3.75,WK+4.55]                            # the friend turns the keys up
STEPS=[[.95,4],[2.05,12],[at['n_friend']+3.6,7],[WK+1.1,15],[WK+2.0,10],[WK+2.8,2]]   # steps switched on by hand while playing: time, column
voc,dr,bs,pd,mel,send=[np.zeros((L,2)) for _ in range(6)]; duck=np.ones(L)
def put(b,x,t,g=1,pan=0):
    i=int(round(t*SR)); x=x if x.ndim==2 else np.stack([x*(1-max(0,pan)),x*(1+min(0,pan))],1); m=min(len(x),L-i)
    if i>=0 and m>0: b[i:i+m]+=x[:m]*g
t=T(.12); rim=(np.sin(2*np.pi*620*t)+.5*np.sin(2*np.pi*930*t))*np.exp(-t*55)*np.minimum(1,t/.002)
def keys(m,d):                                                         # soft electric piano
    t=T(d); x=sum(np.sin(2*np.pi*N(m)*h*t+.35*np.sin(2*np.pi*N(m)*t)*np.exp(-t*5))*np.exp(-t*(1.7+1.5*h))/h**1.7 for h in range(1,5)); return x*np.minimum(1,t/.006)*np.minimum(1,(d-t)/.08)*(1+.05*np.sin(2*np.pi*4.6*t))
TUNE=[(0,72),(.75,75),(1.5,79),(2.5,77),(3.25,75),(4,72),(4.75,75),(5.5,80),(6.5,79),(7.25,75)]
end=n-2
for b in range(end):
    root=ROOT[(b//2)%2]; s=b*BAR; pat=[(0,1.4),(1.5,.9),(2.75,1.1)] if b%2==0 else [(0,1.4),(2.5,1.3)]
    for k,d in pat:
        q=s+k*B; put(dr,kick,q,.8); i=int(q*SR); m=min(int(.28*SR),L-i); duck[i:i+m]=np.minimum(duck[i:i+m],1-.7*np.exp(-np.arange(m)/SR*11)); put(bs,bass(root,d*B),q,.6)
    put(dr,clap,s+2*B,.22); put(send,clap,s+2*B,.09)
    for i in range(8): put(dr,hat,s+i*B/2,.09 if i%2==0 else .06,.25*(-1)**i)
    put(dr,ohat,s+3.5*B,.032,.3)
    for tt,c in STEPS:
        q=s+c*B/4
        if q>tt: put(dr,rim,q,.10,-.35); put(send,rim,q,.05)
    if b%2==0:
        for q,m in TUNE:
            x=keys(m,1.5); put(mel,x,s+q*B,.15,.18*(-1)**int(q)); put(send,x,s+q*B,.05)
            for e in(1,2): put(mel,bp(x,300,2400),s+(q+.75*e)*B,.15*.34**e,.5*(-1)**e)
for b in range(0,n,2): last=b>=end; put(pd,pad(CH[(b//2)%2] if not last else CH[0],2*BAR+(1.5 if last else .9)),max(0,b*BAR-.45),1.35)
q=end*BAR; put(dr,kick,q,.8); put(bs,bass(ROOT[0],1.6),q,.6); put(send,clap,q,.1)
for i,m in enumerate([60,68,72,75,79]): put(mel,keys(m,3.2),q+i*.045,.15,(-.2+.1*i)); put(send,keys(m,3.2),q,.05)
rev=np.stack([fftconvolve(send[:,c],ir[:,c])[:L] for c in(0,1)],1)*1.1
x=np.interp(np.arange(L)/SR,FADER,[0,1]); mel=mel*(1+.38*x*x*(3-2*x))[:,None]
mix=dr*.62+bs*.36+(pd*.85+mel*1.75)*(1-.4*(1-duck))[:,None]+rev
far=bp(mix,None,1000); far=bp(far,None,2000)
def ramp(points):
    x=np.arange(L)/SR; o=np.interp(x,[p[0] for p in points],[p[1] for p in points]); return (o*o*(3-2*o))[:,None]
w=ramp([(0,1),(at['n_you']-.25,1),(at['n_you']+.75,0),(OPEN,0),(OPEN+.75,1),(L/SR,1)])
mix=mix*w+far*(1-w)*.95
t=T(.05); tick=(np.sin(2*np.pi*1150*t)*.6+bp(rng.normal(0,1,len(t)),1200,4200)*.12)*np.exp(-t*170)*np.minimum(1,t/.0015)
for q in(at['n_you']+2.45,at['n_you']+4.75,OPEN): put(mix,tick,q,.10)
e=int((L/SR-1.3)*SR); mix[e:]*=np.linspace(1,0,L-e)[:,None]**1.5; mix[:480]*=np.linspace(0,1,480)[:,None]
mix=mix/np.sqrt((mix**2).mean())*.15; mix=np.where(np.abs(mix)>.55,np.sign(mix)*(.55+.25*np.tanh((np.abs(mix)-.55)/.25)),mix)
os.makedirs('a',exist_ok=True); sf.write('a/invite.wav',mix.astype('float32'),SR,subtype='PCM_24')
F=SR//60; en=[float(np.sqrt((mix[i*F:(i+1)*F]**2).mean())) for i in range(L//F)]; mx=np.percentile(en,98); en=[round(min(1.,(v/mx)**.8),3) for v in en]
json.dump({'env':en,'steps':STEPS,'open':OPEN,'fader':FADER},open('invite.json','w')); r=lambda x:round(20*np.log10(np.sqrt((x**2).mean())+1e-9),1)
print('length',round(L/SR,2),'peak',round(float(np.abs(mix).max()),3),{k:r(v) for k,v in dict(dr=dr*.62,bs=bs*.36,pad=pd*.85,mel=mel*1.75,rev=rev).items()},'open at',round(OPEN,2),at)
