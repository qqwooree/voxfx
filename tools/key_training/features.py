import os
import json,numpy as np
S=os.environ['KEY_WORK']
def load(p): return np.fromfile(p+'.fr',np.float32).reshape(-1,24)
MA=[0,4,7];MI=[0,3,7]
TR=np.zeros((24,12)); 
for r in range(12):
    for k in MA: TR[r,(r+k)%12]=1
    for k in MI: TR[12+r,(r+k)%12]=1
TRn=(TR-TR.mean(1,keepdims=True)); TRn/=np.linalg.norm(TRn,axis=1,keepdims=True)
def feats(X):
    C,B=X[:,:12],X[:,12:]
    nz=lambda M:M/np.maximum(M.max(1,keepdims=True),1e-9)*(M.max(1,keepdims=True)>0)
    c=nz(C); b=nz(B); n=len(X)
    # chords over about a second
    w=11; k=len(X)//w; A=c[:k*w].reshape(k,w,12).mean(1); D=b[:k*w].reshape(k,w,12).mean(1)
    Z=A+.5*D; Z=Z-Z.mean(1,keepdims=True); Z/=np.linalg.norm(Z,axis=1,keepdims=True)+1e-9
    sc=Z@TRn.T; P=np.exp(12*sc); P/=P.sum(1,keepdims=True); P*=(sc.max(1,keepdims=True)>0)
    ch=P.mean(0)
    mu=lambda v:v/(v.max()+1e-9)
    f=dict(chroma=mu(c.mean(0)),bass=mu(b.mean(0)),pres=(c>.15).mean(0),cmaj=ch[:12]*4,cmin=ch[12:]*4,root=np.sqrt(mu(c.mean(0))))
    return f
def rot(f,names): # (24,F): candidates 0-11 major, 12-23 minor, the vector relative to the root
    V=np.stack([np.concatenate([np.roll(f[n],-r) for n in names]) for r in range(12)])
    return V
