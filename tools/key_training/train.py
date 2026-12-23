"""Fits the key weights of intake/BeatAnalysis.cpp and checks them on beats held out of the fit. See README.md"""
import json,os,sys,numpy as np
from scipy.optimize import minimize
from features import *

D=[]
for t in json.load(open(S+'/pop/truth.json')): D.append((feats(load(S+f"/pop/wav/{t['song']}.wav")),t['tonic']+12*t['minor'],0))
for i,t in enumerate(json.load(open(S+'/beats/truth.json'))): D.append((feats(load(S+f'/beats/beat{i:02}.wav')),t['tonic']+12*t['minor'],1))
for s in(0,1):
    for i,t in enumerate(json.load(open(S+'/hard/truth.json'))): D.append((feats(load(S+f'/hard/{s}_{i}.wav')),t+12,2+s))
y=np.array([d[1] for d in D]); g=np.array([d[2] for d in D]); rng=np.random.default_rng(1); fold=rng.permutation(len(D))%8
def kind(p,t): 
    a,b=p%12,t%12
    if p==t: return 0
    if (a+(3 if p>11 else 0))%12==(b+(3 if t>11 else 0))%12: return 1
    return 2
def fit(V,y,l2,w):
    F=V.shape[2]
    def fg(p):
        A=p[:F],p[F:2*F]; s=np.concatenate([V@A[0],V@A[1]+p[-1]],1); s-=s.max(1,keepdims=True); P=np.exp(s); P/=P.sum(1,keepdims=True)
        n=len(y); L=-(w*np.log(P[np.arange(n),y]+1e-12)).sum(); G=P.copy(); G[np.arange(n),y]-=1; G*=w[:,None]
        return L+l2*(p@p), np.concatenate([np.einsum('nr,nrf->f',G[:,:12],V),np.einsum('nr,nrf->f',G[:,12:],V),[G[:,12:].sum()]])+2*l2*p
    return minimize(fg,np.zeros(2*F+1),jac=True,method='L-BFGS-B',options=dict(maxiter=400)).x
def pred(V,p):
    F=V.shape[2]; return np.concatenate([V@p[:F],V@p[F:2*F]+p[-1]],1)
def rep(tag,P,m0=slice(None)):
    q=P.argmax(1); k=np.array([kind(a,b) for a,b in zip(q,y)]); mi=y>11; r=lambda m:'%d+%d/%d'%((k[m]==0).sum(),(k[m]==1).sum(),m.sum()); print(tag,'| pop min',r((g==0)&mi),'maj',r((g==0)&~mi),'| beats',r(g==1),'| hard',r(g==2),r(g==3),'| NOTES WRONG',(k==2).sum(),flush=True); return k
Mj=np.array([1,0,.42,0,.53,.37,0,.77,0,.38,.21,.30]);Mi=np.array([1,0,.36,.39,0,.38,0,.74,.27,0,.42,.23])
sd=lambda v:(v-v.mean())/(np.linalg.norm(v-v.mean())+1e-9)
def F(f,kind):
    c,b=sd(f['chroma']),f['bass']/(f['bass'].max()+1e-9)
    if kind=='a': return [c,b]
    if kind=='b': return [c,b,f['cmaj'],f['cmin']]
    if kind=='c': return [c,b,sd(f['root'])]
    if kind=='d': return [c,sd(f['pres']),b,f['cmaj'],f['cmin']]
def fitp(V,y,l2,w,p0):
    F_=V.shape[2]
    def fg(p):
        s=np.concatenate([V@p[:F_],V@p[F_:2*F_]+p[-1]],1); s-=s.max(1,keepdims=True); P=np.exp(s); P/=P.sum(1,keepdims=True); n=len(y)
        L=-(w*np.log(P[np.arange(n),y]+1e-12)).sum(); G=P; G[np.arange(n),y]-=1; G=G*w[:,None]; d=p-p0
        return L+l2*(d@d), np.concatenate([np.einsum('nr,nrf->f',G[:,:12],V),np.einsum('nr,nrf->f',G[:,12:],V),[G[:,12:].sum()]])+2*l2*d
    return minimize(fg,p0.copy(),jac=True,method='L-BFGS-B',options=dict(maxiter=300)).x
def prior(n,T):
    a=np.zeros(n);b=np.zeros(n); a[:12]=T*sd(Mj); b[:12]=T*sd(Mi); return a,b
def FF(f,e,be):
    c=f['chroma']; b=f['bass']/(f['bass'].max()+1e-9); return [sd(c)]+[sd(c**x) for x in e]+[b**x for x in be]
def build(e,be): return np.stack([np.stack([np.concatenate([np.roll(x,-r) for x in FF(d[0],e,be)]) for r in range(12)]) for d in D])
def P0(e,be,T,n):
    a,b=prior(n,T); k=12*(1+len(e)); a[k]=b[k]=.12*T; return np.concatenate([a,b,[.08*T]])
V=build([.5],[1]); n=V.shape[2]; p0=P0([.5],[1],40,n); w=np.ones(len(D)); W=lambda a,l2=.03:fitp(V[a],y[a],l2,np.ones(a.sum()),p0)
# held-out scores: folds and the other kind of music, to set how sure the result may sound
P=np.zeros((len(D),24))
for f in range(8): P[fold==f]=pred(V[fold==f],W(fold!=f))
A=g==0; Q=np.zeros((len(D),24)); Q[~A]=pred(V[~A],W(A)); Q[A]=pred(V[A],W(~A))
rel=np.array([(r+9)%12+12 for r in range(12)])   # relative minor of a major root
def sets(P,T): s=P/T; s=np.exp(s-s.max(1,keepdims=True)); s/=s.sum(1,keepdims=True); return s, s[:,:12]+s[:,rel]
ys=np.array([t if t<12 else (t-12+3)%12 for t in y])
for tag,X in(('cv',P),('cross',Q)):
    for T in(1,1.5,2,3,4):
        s,m=sets(X,T); print(tag,T,'nll key %.3f notes %.3f'%(-np.log(s[np.arange(len(y)),y]+1e-9).mean(),-np.log(m[np.arange(len(y)),ys]+1e-9).mean()))
for tag,X in(('cv',P),('cross',Q)):
    s,m=sets(X,2.); c=m.max(1); ok=m.argmax(1)==ys
    for a,b in((0,.5),(.5,.7),(.7,.85),(.85,.95),(.95,1.01)): z=(c>=a)&(c<b); print(tag,'notes sure %.2f-%.2f: %d beats, right %.2f'%(a,b,z.sum(),ok[z].mean() if z.any() else 0))
p=W(np.ones(len(D),bool)); print('train',end=' '); rep('all',pred(V,p))
def arr(v): return ', '.join('%.2ff'%x for x in v)
o=[]
for m,nm in((0,'major'),(1,'minor')):
    q=p[m*n:(m+1)*n]; o.append(f'{nm}:'); 
    for i,k in enumerate(('chroma','root','bass')): o.append('        { '+arr(q[12*i:12*i+12])+' },')
print('\n'.join(o),'bias %.3f'%p[-1])