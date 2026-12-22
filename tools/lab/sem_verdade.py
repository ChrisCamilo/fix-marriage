"""O teste da lista sem a resposta: tira a verdade de cada caso do banco e ve quem o `borda` elegeria.

Ai todo MELHOR e falso por definicao, como num quadro cuja solucao nao esta na lista. Conta quantos o juiz do
acaso (CRITERIOS.md) rebaixa a DUVIDA. Refaz em Python a conta do acaso_esperados do juizes.c, com os mesmos limites.
Saem tambem os gemeos da verdade: param no mesmo MB e comecam a ate 16 MBs dela.

uso (da raiz): python tools/lab/sem_verdade.py <banco_dir> [<banco_dir> ...]
"""
import glob, json, math, os, re, sys

if len(sys.argv) < 2: sys.exit(__doc__)

def pot(x,j):
    m=len(x)-1
    if m<100: return None
    k=max(20,m//10); o=x[:j]+x[j+1:]; u=o[k]; b=sum(o[:k])/k-u
    return (0 if x[j]>u else len(x)) if b<=0 else min(len(x),k*math.exp(-(x[j]-u)/b))
for B in sys.argv[1:]:
    res=[];n=0;bias=0
    for f in sorted(glob.glob(B+'/*/res.json')):
        r=json.load(open(f)); vk=(r['verdade']['off'],r['verdade']['bit']); vmb=r['verdade']['mb']; cs=[]
        for l in open(os.path.dirname(f)+'/borda.txt'):
            m=re.match(r'(\d+) (\d) mb (\d+)\s+m_c (\d+)\s+limpo (\d+)/(\d+)',l)
            if not m: continue
            q=re.search(r'ritmo (ok|duvida|reprova|curto|irmao liso|nao acompanha|sem irmao)',l); g=list(map(int,m.groups())); cs.append(dict(k=(g[0],g[1]),mb=g[2],mc=g[3],cor=g[4],rit=q and q[1]))
        v=next(c for c in cs if c['k']==vk)
        # sai a verdade e os gemeos dela (mesma parada, mesma corrida e mesmo inicio +-2 MBs)
        gem=[c for c in cs if c['mb']==v['mb'] and abs(c['mc']-v['mc'])<=16 and c['cor']>=min(v['cor'],20) and c['mb']-c['mc']>240]
        cs=[c for c in cs if c is not v and c not in gem]; n+=1
        lo=min(c['mc'] for c in cs)
        for c in cs: c['C']=max(0,min(c['mb'],lo+16*c['cor'])-c['mc']); c['L']=max(0,c['mb']-c['mc'])
        ok=[c for c in cs if c['rit']!='reprova']; t=max(c['cor'] for c in ok); top=[c for c in ok if c['cor']==t]
        if t<8: res.append((os.path.basename(os.path.dirname(f)),'ninguem')); continue
        if len(top)>1 or top[0]['rit']=='duvida': res.append((os.path.basename(os.path.dirname(f)),'DUVIDA',len(top))); continue
        c=top[0]; e=[]
        for s in 'CL': x=sorted((z[s] for z in cs),reverse=True); e.append(pot(x,x.index(c[s])))
        res.append((os.path.basename(os.path.dirname(f)),'MELHOR','fica' if e[0]<1e-3 or e[1]<1e-2 else 'vira DUVIDA',c['cor'],c['C'],'%.0e'%e[0],c['L'],'%.0e'%e[1],c['rit']))
    M=[r for r in res if r[1]=='MELHOR']; print(B,'casos',n,'| sem a verdade: MELHOR falso',len(M),'-> ficam',sum(r[2]=='fica' for r in M),'| DUVIDA',sum(r[1]=='DUVIDA' for r in res),'ninguem',sum(r[1]=='ninguem' for r in res))
    for r in M: print('  ',*r)
