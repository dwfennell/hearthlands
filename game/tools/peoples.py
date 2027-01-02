import sys, glob, numpy as np
P="Ashfolk Tidewardens Oakholders Stonekin Sunfielders Frostmere Reedfolk Duskmarch Lampwrights Farsteppe Brasshaven Highterrace".split()
G="Chief Monar Repub Counc Democ Commu Fasci".split()
def load(d):
    rows=[];h=None
    for f in sorted(glob.glob(d+"/*.csv")):
        L=open(f).read().split("\n"); h=L[0].rstrip(",").split(",")
        rows+=[[float(v) for v in l.rstrip(",").split(",")] for l in L[1:] if l]
    return h,np.array(rows)
def features(h,A):
    # what someone across the border would notice by turn 100 or so; rates, not totals, for what depends on how long the game went
    c=lambda n:A[:,h.index(n)]
    F={}
    for n in "cities30 cities60 cities100 folk30 folk60 folk100 men30 men60 men100 land100 house100 boats100 workers100 wars100 riders guns hold out posts improved roads forts castles space inland_ring coast walls dens feeling allied gold100 farm mine techs60 techs100 host".split(): F[n]=c(n)
    F["first_war"]=np.minimum(c("first_war"),150)
    for n in "trades helps offices wonders caps burnt fights shots boats war_turns".split(): F[n]=np.log1p(c(n)*100/c("end"))
    for i,g in enumerate(G): F["gov60_"+g]=(c("gov60")==i)*1.; F["gov100_"+g]=(c("gov100")==i)*1.
    for n in h:
        if n.startswith("t_") and n[2:] in TECH: F[n]=np.minimum(c(n),20)
    return list(F),np.stack(list(F.values()),1)
TECH="Pottery,Bronze,Archery,Riding,Masonry,Writing,Currency,Iron,Sailing,Feudalism,Chivalry".split(",")
def lda(h,A,drop_tech=True,gov=True):
    names,X=features(h,A); y=A[:,0].astype(int)
    if not gov: k=[i for i,n in enumerate(names) if not n.startswith("gov")]; X=X[:,k]; names=[names[i] for i in k]
    if drop_tech: k=[i for i,n in enumerate(names) if not n.startswith("t_")]; X=X[:,k]; names=[names[i] for i in k]
    X=(X-X.mean(0))/(X.std(0)+1e-9)
    game=np.arange(len(X))//4; tr=game%2==0; acc=[];C=np.zeros((12,12))
    for a,b in((tr,~tr),(~tr,tr)):
        M=np.stack([X[a&(y==p)].mean(0) for p in range(12)]); W=sum(np.cov(X[a&(y==p)].T)*((a&(y==p)).sum()-1) for p in range(12))/(a.sum()-12)+np.eye(X.shape[1])*.02
        I=np.linalg.inv(W); s=X[b]@I@M.T-.5*np.einsum("ij,jk,ik->i",M,I,M); g=s.argmax(1); acc.append((g==y[b]).mean()); np.add.at(C,(y[b],g),1)
    # distance between each two, in standard deviations
    Mh=np.array([[np.sqrt(max(0,(M[i]-M[j])@I@(M[i]-M[j]))) for j in range(12)] for i in range(12)])
    return np.mean(acc),C/C.sum(1,keepdims=True),Mh
if __name__=="__main__":
    import os; brief=os.environ.get("ONLY"); 
    for d in sys.argv[1:]:
        h,A=load(d); y=A[:,0]; c=lambda n:A[:,h.index(n)]
        print("=====",d,len(A)//4,"games")
        cols="won cities30 cities60 cities100 folk30 folk60 folk100 men30 men60 men100 wars100 wars first_war peaces war_turns weak near pile host sieges fights shots burnt caps lost trades helps offices wonders boats forts castles walls gold30 gold60 gold100 gold riders guns hold out posts farm mine improved techs60 techs100 workers100 roads space inland_ring coast dens feeling allied settlers alive end".split()
        print(f"{'':12}"+"".join(f"{p[:6]:>8}" for p in P)+"   eta%")
        if brief: cols=["won"]+brief.split()
        for n in cols:
            v=c(n); m=[v[y==p].mean() for p in range(12)]
            if n in("weak","near","pile"): w=c("wars"); m=[v[y==p].sum()/max(1,w[y==p].sum()) for p in range(12)]
            eta=100*sum((y==p).sum()*(v[y==p].mean()-v.mean())**2 for p in range(12))/((v-v.mean())**2).sum()
            k=100 if max(m)<=1 else 1
            print(f"{n:12}"+"".join(f"{x*k:8.1f}" for x in m)+f"{eta:7.1f}"+("  (%)" if k>1 else ""))
        for t in (() if brief else ("gov60","gov100","how")):
            lab=G if t!="how" else ["","land","conq","exh","score","space","league"]
            for i,g in enumerate(lab):
                s=(c("won")==1) if t=="how" else (c("alive")>-1)
                m=[100*((c(t)==i)&(y==p)&s).sum()/max(1,((y==p)&s).sum()) for p in range(12)]
                if g and max(m)>1: print(f"{t+' '+g:12}"+"".join(f"{x:8.0f}" for x in m))
        T=[i for i,n in enumerate(h) if n.startswith("t_")]
        for p in range(0 if brief else 12):
            m=[(np.median(A[y==p][:,i]),A[y==p][:,i].mean(),h[i][2:]) for i in T]; m.sort(key=lambda z:z[1]); print(f"{P[p]:12}",", ".join(z[2] for z in m[:8]))
        ag,_,_=lda(h,A); a,C,M=lda(h,A,True,False); at,_,_=lda(h,A,False)
        print(f"guessed right from its play: {100*a:.1f}% (chance 8.3); with governments {100*ag:.1f}%; and technologies {100*at:.1f}%")
        for p in range(12):
            o=np.argsort(-C[p]); near=np.argsort(M[p])[1:4]
            print(f"  {P[p]:12} right {100*C[p,p]:3.0f}%  most like "+", ".join(f"{P[q]} {M[p,q]:.1f}" for q in near))
        R=c("won")==1
        print("won by "+"  ".join(f"{g} {100*((c('how')==i)&R).sum()/R.sum():.0f}%" for i,g in enumerate(["","land","conq","exh","score","space","league"]) if g))
