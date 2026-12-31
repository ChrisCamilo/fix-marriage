"""juiz_forte.py -- uma rede sobre o juiz de simbolos, no quadro 13: o quanto ela separa a mais, e se a busca caberia com ela.

uso (da raiz): python tools/lab/juiz_forte.py mede       treina nas fileiras 8 a 48 e mede nas 49 a 53, que a rede nao ve antes (~30 s)
               python tools/lab/juiz_forte.py rede 54    os pesos para a busca, treinados so nas fileiras 8 a 53 (rede_54.bin, ~15 s)
               python tools/lab/juiz_forte.py largura    quantas hipoteses vivas a busca pediria, com o que o `mede` guardou (~3 s)

A rede recebe os campos do campos_rede.h (a borda do bloco descontado o que ja se leu, luma e cor) e corrige o logito do simbolos.h. Sao 3 por
classe de simbolo, 96 e 48 unidades, em numpy. Nas fileiras 49 a 53 ela preve o bloco inteiro e so depois aprende com ele, como faria numa busca.
O busca_chave.py --rede usa os pesos do `rede`, pelo rede_juiz.h. Tudo em logs/lab/juiz_forte/ (fora do git); usa ~1,2 GB, em 5 processos.
"""
import os, subprocess, sys
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [AQUI, os.path.dirname(AQUI)]; import caminhos
import busca_chave as BC, feixe as F

PASTA = os.path.join(caminhos.RAIZ, 'logs', 'lab', 'juiz_forte'); NF = 72; W = 120
TREINO, TESTE, FIM = 8*W, 49*W, 54*W              # MBs: treino de TREINO a TESTE, medida de TESTE a FIM
GRUPOS = {'sinal, luma': lambda c, t: (c == 8) & (t < 3), 'sinal, cor': lambda c, t: (c == 8) & (t >= 3), 'mapa': lambda c, t: c == 4, 'ultimo': lambda c, t: c == 5, 'nivel > 1': lambda c, t: c == 6,
          'nivel': lambda c, t: c == 7, 'tem residuo': lambda c, t: c == 3, 'tipo': lambda c, t: c == 0, 'vetor': lambda c, t: c == 1, 'cbp': lambda c, t: c == 2}      # classe e tipo de bloco
PARTES = [(0, 1, 7), (2, 9), (4, 5), (6,), (8, 3)]                   # grupos por processo, de tamanhos parecidos


def bits(y, z): return np.logaddexp(0, -(2*y - 1)*z)/np.log(2)


def le_campos():
    """Os campos de cada simbolo das fileiras 0 a 53, mais 4: o ganho por bit do juiz nos blocos da esquerda, de cima e da direita de cima (diz se ele
    anda errando ali) e o tamanho do da esquerda."""
    a = np.fromfile(os.path.join(PASTA, 'campos.f'), np.float32).reshape(-1, NF); y, m = a[:, 0], a[:, 4].astype(int); c = custo_cabac(a); g, n = np.bincount(m, c - bits(y, a[:, 6]), minlength=FIM), np.bincount(m, c, minlength=FIM); q = np.zeros((FIM, 3), np.float32)
    for k, d in enumerate((1, W, W - 1)): i = np.arange(d, FIM); q[i, k] = np.clip(g[i - d]/(n[i - d] + 8), -1, 1)
    return np.c_[a, q[m], np.log1p(n)[np.maximum(m - 1, 0)]].astype(np.float32)


def custo_cabac(a): p = np.clip(a[:, 8], 1e-4, 1 - 1e-4); return bits(a[:, 0], np.log(p/(1 - p)))


def entradas(a):
    um = lambda v, n: np.eye(n, dtype=np.float32)[np.clip(v, 0, n - 1).astype(int)]; return np.hstack([a[:, 5:7], a[:, 10:NF + 4], um(a[:, 7], 16), um(a[:, 2], 5)]).astype(np.float32)


def camadas(X, P):
    """As saidas de cada camada; P = pesos e depois os termos fixos."""
    n = len(P)//2; A = [X]
    for j in range(n - 1): A.append(np.maximum(A[-1] @ P[j] + P[n + j], 0))
    return A, (A[-1] @ P[n - 1] + P[-1])[:, 0]


def gradiente(A, g, P):
    n = len(P)//2; G = [None]*len(P); g = g[:, None]
    for j in range(n - 1, -1, -1):
        G[j], G[n + j] = A[j].T @ g, g.sum(0)
        if j: g = (g @ P[j].T)*(A[j] > 0)
    return G


def treina(X, y, o, Xv, yv, ov, semente, epocas=30, passo=2e-3, lote=1024):
    """Adam com o logito o de partida; fica com a melhor epoca em (Xv, yv, ov). Devolve os pesos."""
    r = np.random.default_rng(semente); d = [X.shape[1], 96, 48, 1]; P = [r.normal(0, (2/a)**.5, (a, b)).astype(np.float32) for a, b in zip(d, d[1:])] + [np.zeros(b, np.float32) for b in d[1:]]; P[2] *= .05
    M, V = [np.zeros_like(p) for p in P], [np.zeros_like(p) for p in P]; k = parado = 0; melhor = (1e9, P)
    for e in range(epocas):
        ordem = r.permutation(len(X)); q = passo*.5*(1 + np.cos(np.pi*e/epocas))
        for s in range(0, len(X), lote):
            i = ordem[s:s + lote]; A, z = camadas(X[i]*(r.random((len(i), d[0]), dtype=np.float32) > .1)/.9, P); G = gradiente(A, ((1/(1 + np.exp(-(z + o[i])))) - y[i])/len(i), P); k += 1
            for j in range(len(P)):
                if j < 3: G[j] = G[j] + 1e-4*P[j]
                M[j] = .9*M[j] + .1*G[j]; V[j] = .999*V[j] + .001*G[j]**2; P[j] = P[j] - q*(M[j]/(1 - .9**k))/(np.sqrt(V[j]/(1 - .999**k)) + 1e-8)
        L = float(bits(yv, camadas(Xv, P)[1] + ov).mean())
        if L < melhor[0]: melhor = (L, [p.copy() for p in P]); parado = 0
        else:
            parado += 1
            if parado == 6: break
    return melhor[1]


def segue(P, X, o, y, mb, passo=1e-3, ritmo=.1):
    """Preve cada bloco e so depois aprende com ele: os pesos, e quanto confiar na correcao (w). Devolve os logitos."""
    P = [p.copy() for p in P]; z = np.zeros(len(X)); w = 1.; c = np.r_[0, np.flatnonzero(np.diff(mb)) + 1, len(mb)]; s = lambda v: 1/(1 + np.exp(-np.clip(v, -12, 12)))
    for a, b in zip(c, c[1:]):
        A, d = camadas(X[a:b], P); z[a:b] = o[a:b] + w*d; w = float(np.clip(w - ritmo*((s(z[a:b]) - y[a:b])*d).sum()/30, .2, 1.6)); G = gradiente(A, s(o[a:b] + d) - y[a:b], P)
        for j in range(len(P)): P[j] -= passo*G[j]
    return z


def parte(k, ate=0):
    """Treina e mede os grupos da parte k. Guarda o ganho por MB; imprime uma linha por grupo. Com `ate`, so treina, ate a fileira anterior a ela, e guarda os pesos."""
    a = le_campos(); mb = a[:, 4].astype(int); sorte = np.random.default_rng(9).random(FIM + 1); nomes = list(GRUPOS); soma = np.zeros((FIM, 3))
    for nome in (nomes[i] for i in PARTES[k]):
        if ate: guarda(nome, a, mb, sorte, ate*W); continue
        s = GRUPOS[nome](a[:, 1], a[:, 2]); g, m = a[s], mb[s]; t = m >= TESTE; v = (m >= 30*W) & ~t & (sorte[m] < .12); e = (m >= TREINO) & ~t & ~v; y, o, X = g[:, 0], g[:, 6], entradas(g)
        X = np.clip((X - X[e].mean(0))/(X[e].std(0) + 1e-3), -6, 6); z = sum(segue(treina(X[e], y[e], o[e], X[v], y[v], o[v], i), X[t], o[t], y[t], m[t]) for i in range(3))/3
        c = custo_cabac(g[t]); r = (c, c - bits(y[t], o[t]), c - bits(y[t], z)); print('%-12s %6d simbolos, %6.0f bits | juiz %5.1f%% | com a rede %5.1f%%' % (nome, t.sum(), c.sum(), 100*r[1].sum()/c.sum(), 100*r[2].sum()/c.sum()), flush=True)
        for i in range(3): soma[:, i] += np.bincount(m[t], r[i], minlength=FIM)
    np.save(os.path.join(PASTA, 'parte%d.npy' % k), soma)


def guarda(nome, a, mb, sorte, fim):
    """Treina 3 redes do grupo nas fileiras 8 ate o MB fim e grava media, desvio e pesos na ordem do rede_juiz.h."""
    s = GRUPOS[nome](a[:, 1], a[:, 2]) & (mb >= TREINO) & (mb < fim); g, m = a[s], mb[s]; v = (m >= 30*W) & (sorte[m] < .12); e = ~v; y, o, X = g[:, 0], g[:, 6], entradas(g); me, de = X[e].mean(0), X[e].std(0) + 1e-3; X = np.clip((X - me)/de, -6, 6)
    r = [me, de]
    for i in range(3): r += treina(X[e], y[e], o[e], X[v], y[v], o[v], i)
    np.concatenate([np.ravel(x) for x in r]).astype(np.float32).tofile(os.path.join(PASTA, 'grupo%d.f' % list(GRUPOS).index(nome)))


def rede(ate):
    """Os pesos dos 10 grupos num arquivo so. Precisa do campos.f, que o `mede` faz."""
    reparte(str(ate)); f = os.path.join(PASTA, 'rede_%d.bin' % ate); open(f, 'wb').write(b''.join(open(os.path.join(PASTA, 'grupo%d.f' % k), 'rb').read() for k in range(len(GRUPOS)))); print(f)


def reparte(*x):
    p = [subprocess.Popen([sys.executable, os.path.abspath(__file__), 'parte', str(k), *x], env=dict(os.environ, OMP_NUM_THREADS='2', OPENBLAS_NUM_THREADS='2')) for k in range(len(PARTES))]
    if any([x.wait() for x in p]): raise SystemExit('uma parte falhou')


def mede():
    os.makedirs(PASTA, exist_ok=True); fita = F.Fita(); sim = BC.compila(); f = os.path.join(PASTA, '13.rbsp'); open(f, 'wb').write(fita.rbsp)
    subprocess.run([sim, 'mede', fita.refs, f, *fita.slice, fita.pesos, str(FIM)], env=dict(os.environ, TIRA=os.path.join(PASTA, 'campos.f')), check=True, capture_output=True)
    reparte(); s = junta(); c, j, r = s.sum(0); canto = np.arange(FIM) % W < 15; print('fileiras 49 a 53, por bit: juiz %.3f, com a rede %.3f | so nas colunas 0 a 14: %.3f, %.3f' % (j/c, r/c, *(s[canto].sum(0)[1:]/s[canto].sum(0)[0])))


def junta(): return sum(np.load(os.path.join(PASTA, 'parte%d.npy' % k)) for k in range(len(PARTES)))


def largura(sorteios=400):
    """A conta do busca_chave.py largura, com o ganho da rede. Trechos que comecam na coluna 44, como o dano; os de 196 e 560 blocos, em qualquer lugar."""
    sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]; import chave_flash as CF, juiz_idr as J
    s = junta()[TESTE:]; fita = F.Fita(); t = np.arange(F.INI, 8*len(fita.rbsp)); sus = CF.Chave().olha((fita.off + np.array(fita.no_nal)[t >> 3])*8 + (t & 7))[1]; p = np.where(sus, J.TROCA, J.FORA); g = np.random.default_rng(1)
    print('log2 das hipoteses vivas, mediana / 10% melhores (parte que cabe em 2^10):')
    for nome, c, k in (('juiz', 1, 1), ('com a rede', 2, 1), ('a rede, 1,5 vez', 2, 1.5), ('a rede, 2 vezes', 2, 2)):
        r = []
        for n in (6, 12, 24, 76, 196, 560):
            X = []
            for _ in range(sorteios):
                i = g.integers(0, 5)*W + 44 if n <= 76 else g.integers(0, len(s) - n); b = s[i:i + n]; lim = np.r_[0, np.cumsum(b[:, 0])].round().astype(int); q = np.resize(p, lim[-1]); z = g.random(len(q)) < q
                X.append(J.subida(np.diff(np.r_[0, np.cumsum(-np.log2(np.where(z, q, 1 - q)))][lim]) - k*b[:, c]))
            r.append('%d blocos %.0f / %.0f (%.0f%%)' % (n, np.median(X), np.quantile(X, .1), 100*np.mean(np.array(X) <= 10)))
        print('  %-16s' % nome, ' | '.join(r))


if __name__ == '__main__':
    os.chdir(caminhos.RAIZ); a = sys.argv[1:]
    if a[:1] == ['mede']: mede()
    elif a[:1] == ['parte']: parte(*map(int, a[1:]))
    elif a[:1] == ['rede'] and a[1:]: rede(int(a[1]))
    elif a[:1] == ['largura']: largura()
    else: sys.exit(__doc__)
