"""juiz_evidencia.py -- mede a saida do juiz_evidencia.c: regras rigidas e evidencia por bit lido.

Uso: python tools/lab/juiz_evidencia.py <pasta com f_2333.txt ... f_3426.txt>  (12.000 trocas por IDR)
1. Regras candidatas: valores (sozinhos e em pares) que a verdade nunca tem e o lixo tem, conferidas
   com um IDR de fora: regra que a verdade quebra no IDR de fora nao e regra.
2. Evidencia por caracteristica e todas juntas (regressao logistica), com um IDR de fora, em bits
   por MB e por bit lido, somada a morte pelas regras de hoje. Comparar com 0,219.
O IDR 0 fica de fora: o fade nao tem bits de cena.
"""
import numpy as np, collections
import sys
PASTA=sys.argv[1] if len(sys.argv)>1 else '.'
IDS=[2333,3319,3348,3368,3397,3426]
NOMES='i4 i16 cipr cbpL cbpC npred blk nz abs big max last one bordaY bordaC tex dmed med x clip'.split()
D={}
for i in IDS:
    a=np.loadtxt(PASTA+'/f_%d.txt'%i,dtype=str); r=a[:,0]=='V'; x=a[:,1:].astype(float); ok=x[:,1]>=1080; D[i]=(r[ok],x[ok])
def info(i):
    r,x=D[i]; return r, x[:,3], x[:,4:]
# 1. regras rigidas: valor (ou par de valores) que a verdade nunca tem e o lixo tem
V=np.vstack([D[i][1][D[i][0]] for i in IDS]); Lx=np.vstack([D[i][1][~D[i][0]] for i in IDS]); nv,nl=len(V),len(Lx)
print('verdade %d MBs, lixo %d MBs (que sobreviveram as regras de hoje)'%(nv,nl))
disc=[4,5,6,7,8,9,10,11,13,14,23]
achou=[]
for j in disc:
    cv=collections.Counter(V[:,j]); cl=collections.Counter(Lx[:,j])
    z=sum(c for v,c in cl.items() if cv[v]==0)
    if z: achou.append((z/nl,NOMES[j-4],sorted(v for v in cl if cv[v]==0)[:8]))
for a in range(len(disc)):
    for b in range(a+1,len(disc)):
        j,k=disc[a],disc[b]; cv=collections.Counter(zip(V[:,j],V[:,k])); cl=collections.Counter(zip(Lx[:,j],Lx[:,k]))
        z=sum(c for v,c in cl.items() if cv[v]==0)
        if z/nl>0.01: achou.append((z/nl,NOMES[j-4]+'+'+NOMES[k-4],''))
for z,n,v in sorted(achou,reverse=True)[:6]:
    js=[NOMES.index(t)+4 for t in n.split('+')]; viol=0; cob=0
    for out in IDS:
        tr=[i for i in IDS if i!=out]; Vt=np.vstack([D[i][1][D[i][0]] for i in tr]); r,x=D[out]
        visto=set(map(tuple,Vt[:,js])); viol+=sum(tuple(u) not in visto for u in x[r][:,js]); cob+=sum(tuple(u) not in visto for u in x[~r][:,js])
    print('  regra candidata %-10s: pega %.1f%% do lixo; com um IDR de fora, a verdade quebra a regra %d vezes em %d MBs (%.2f%%), o lixo %.1f%%'%(n,100*z,viol,nv,100*viol/nv,100*cob/nl))
# 2. evidencia por feature, deixando um IDR de fora
def bins(col,tr):
    q=np.unique(np.quantile(tr,np.linspace(0,1,13)[1:-1])); return lambda v: np.searchsorted(q,v)
res=collections.defaultdict(list); tot=[]
for out in IDS:
    tr=[i for i in IDS if i!=out]; Vt=np.vstack([D[i][1][D[i][0]] for i in tr]); Lt=np.vstack([D[i][1][~D[i][0]] for i in tr]); r,x=D[out]; Vh,Lh=x[r],x[~r]
    # one-hot por feature, regressao logistica conjunta (sem dupla contagem)
    def oh(M,bs): return np.hstack([np.eye(14)[b(M[:,j+4])] for j,b in bs])
    bs=[(j,bins(j,np.concatenate([Vt[:,j+4],Lt[:,j+4]]))) for j in range(len(NOMES)) if NOMES[j]!='x']
    for j,b in bs:
        hv=np.bincount(b(Vt[:,j+4]),minlength=14)+1; hl=np.bincount(b(Lt[:,j+4]),minlength=14)+1; llr=np.log2(hv/hv.sum())-np.log2(hl/hl.sum())
        res[NOMES[j]].append((llr[b(Vh[:,j+4])].mean(),-llr[b(Lh[:,j+4])].mean(),Vh[:,3].mean()))
    Xt=oh(np.vstack([Vt,Lt]),bs); yt=np.r_[np.ones(len(Vt)),np.zeros(len(Lt))]; wt=np.where(yt==1,.5/len(Vt),.5/len(Lt))
    w=np.zeros(Xt.shape[1]); b0=0.
    for it in range(300):
        z=Xt@w+b0; p=1/(1+np.exp(-z)); g=p-yt; w-=2.0*(Xt.T@(wt*g))*Xt.shape[0]**0+0*w; b0-=2.0*(wt*g).sum(); w*=1-1e-4
    zv=(oh(Vh,bs)@w+b0)/np.log(2); zl=(oh(Lh,bs)@w+b0)/np.log(2)
    tot.append((out,zv.mean(),-zl.mean(),Vh[:,3].mean(),len(Lh)/12000,0))
print('\nevidencia por MB (bits), IDR de fora; verdade | lixo | por bit lido da verdade')
for n,v in sorted(res.items(),key=lambda t:-np.mean([a for a,_,_ in t[1]])):
    v=np.array(v); print('  %-7s %5.2f | %5.2f | %.4f'%(n,v[:,0].mean(),v[:,1].mean(),(v[:,0]/v[:,2]).mean()))
print('\njuntas (regressao logistica, IDR de fora):')
for o,a,b,bv,tl,_ in tot:
    mo=-np.log2(1-1/(tl+1)); print('  %d: %.0f bits/MB; caracteristicas %.2f + morte pelas regras de hoje %.2f = %.2f bits/MB -> %.4f por bit lido'%(o,bv,a,mo,a+mo,(a+mo)/bv))
print('preciso no 2304 (3,5%% de trocas): %.3f bits por bit lido'%(-(0.035*np.log2(.035)+.965*np.log2(.965))))
