"""pares_falhos.py -- as trocas que falham ensinam onde esta o erro? Roda o pares_falhos.c e mede.

uso (da raiz): python tools/lab/pares_falhos.py roda <exe> <pasta> <distancia> [triplas]
               python tools/lab/pares_falhos.py mede <pasta> <distancia> [...]

  roda   12 quadros P e 12 B das ilhas integras, 5 casos cada, 12 threads: grava <pasta>/r_<distancia>.txt.
         Precisa do logs/guia/pb/lista.txt (guia_pb.py lista). Com 1.500.000 triplas, ~4 min a 28 bits.
  mede   o posto do 1o erro entre os bits da janela (0 = primeiro, 0,5 = acaso) por pista, sem a
         tendencia da posicao (menos a media dos 20 vizinhos de cada lado), e o controle: o posto de um
         bit sem erro na mesma posicao da janela dos outros casos. Depois, todas as pistas juntas (qual bit
         da janela e o 1o erro, ajustado em 3/4 dos quadros e medido no resto), em bits de informacao,
         contra os log2(janela) que faltam para apontar o bit.

A pasta fica fora do git. O resultado esta no docs/INVESTIGACOES.md, "aprender com os pares que falham".
"""
import os, random, subprocess, sys, time
import numpy as np

PISTAS = {'1 troca': 3, 'pares: media': 5, 'pares: p90': 6, 'pares: maximo': 7, 'triplas: media': 11, 'triplas: maximo': 12}


def roda(exe, pasta, g, triplas):
    os.makedirs(pasta, exist_ok=True)
    L = [l.split() for l in open('logs/guia/pb/lista.txt')]
    ok = [l for l in L if (2333 <= int(l[0]) <= 2358 or 3320 <= int(l[0]) <= 3440) and os.path.getsize(l[1]) > 9000]
    random.seed(5); P = [l for l in ok if l[4] == '0']; B = [l for l in ok if l[4] == '1']; random.shuffle(P); random.shuffle(B)
    t = time.time()
    with open('%s/r_%d.txt' % (pasta, g), 'w', newline='\n') as f:
        for i, l in enumerate(P[:12] + B[:12]):
            r = subprocess.run([exe, *l[1:], str(g), '5', str(i + 1), str(triplas)], capture_output=True, text=True, env=dict(os.environ, OMP_NUM_THREADS='12'))
            if r.returncode: sys.exit('quadro %s: codigo %d %s' % (l[0], r.returncode, r.stderr[:200]))
            f.write('Q %s %s\n' % (l[0], l[4]) + r.stdout)
    print('%d bits: %.0f s' % (g, time.time() - t))


def le(pasta, g):
    """Lista de (cabecalho C, quadro, uma linha por bit da janela); fora as janelas de menos de 20 bits."""
    casos = []; q = None
    for l in open('%s/r_%d.txt' % (pasta, g)):
        x = l.split()
        if x[0] == 'Q': q = x[1]
        elif x[0] == 'C': casos.append((list(map(int, x[1:])), q, []))
        else: casos[-1][2].append(list(map(float, x[2:])))
    return [(c, q, np.array(b)) for c, q, b in casos if len(b) >= 20]


def tira(v, k=20):
    return np.array([v[i] - np.mean(np.r_[v[max(0, i - k):i], v[i + 1:i + k + 1]]) for i in range(len(v))])


def posto(v, i): return ((v > v[i]).sum() + .5 * ((v == v[i]).sum() - 1)) / (len(v) - 1)


def juntas(K, C):
    """Bits de informacao de todas as pistas sobre qual bit e o 1o erro, em quadros fora do ajuste."""
    def z(v): v = tira(v); return np.clip(v / (v.std() + 1e-9), -4, 4)
    F = [np.column_stack([z(b[:, c]) for c in C]) for *_, b in K]; Y = [int(b[:, 2].argmax()) for *_, b in K]
    qs = sorted({q for _, q, _ in K}); grupo = [qs.index(q) % 4 for _, q, _ in K]; bits = []
    for f in range(4):
        tr = [k for k in range(len(K)) if grupo[k] != f]; w = np.zeros(len(C))
        def L(w): return sum(F[k][Y[k]] @ w - (F[k] @ w).max() - np.log(np.exp(F[k] @ w - (F[k] @ w).max()).sum()) for k in tr) - .5 * w @ w
        for _ in range(60):                          # Newton; o passo encolhe ate a verossimilhanca subir
            gr = -w; h = np.eye(len(C))
            for k in tr: s = F[k] @ w; p = np.exp(s - s.max()); p /= p.sum(); m = p @ F[k]; gr = gr + F[k][Y[k]] - m; h += (F[k] * p[:, None]).T @ F[k] - np.outer(m, m)
            d = np.linalg.solve(h, gr); t = 1.; l0 = L(w)
            while t > 1e-6 and L(w + t * d) < l0: t /= 2
            w = w + t * d
            if abs(t * d).max() < 1e-6: break
        for k in range(len(K)):
            if grupo[k] == f: s = F[k] @ w; p = np.exp(s - s.max()); p /= p.sum(); bits.append(np.log2(p[Y[k]] * len(p)))
    return np.array(bits)


def mede(pasta, g):
    K = le(pasta, g); n = len(K); viv = sum(c[4] for c, *_ in K); dis = sum(c[5] for c, *_ in K)
    print('\n== erros a cada %d bits: %d casos, janela mediana %d bits, %d pares; estados repetidos %.1f%%' % (g, n, np.median([c[2] for c, *_ in K]), sum(c[3] for c, *_ in K), 100 * (1 - dis / max(viv, 1))))
    P = {a: c for a, c in PISTAS.items() if c < 11 or any(b[:, 10].any() for *_, b in K)}
    for nome, c in P.items():
        S = [tira(b[:, c]) for *_, b in K]; I = [int(b[:, 2].argmax()) for *_, b in K]; r = np.array([posto(s, i) for s, i in zip(S, I)])
        ctl = np.array([np.mean([posto(S[j], i) for j in range(n) if j != k and i < len(S[j]) and not K[j][2][i, 1]] or [.5]) for k, i in enumerate(I)]); d = r - ctl
        print('  %-16s 1o erro %.2f, controle %.2f, diferenca %+.3f +- %.3f | em 1o: %d | sobra a verdade ao descartar metade %.0f%%, ao descartar 90%% %.0f%%' % (nome, r.mean(), ctl.mean(), d.mean(), d.std() / n ** .5, (r == 0).sum(), 100 * (r <= .5).mean(), 100 * (r <= .1).mean()))
    b = juntas(K, list(P.values()))
    print('  todas juntas: %.2f +- %.2f bits de informacao, de %.1f necessarios' % (b.mean(), b.std() / n ** .5, np.mean([np.log2(len(x)) for *_, x in K])))


if __name__ == '__main__':
    if len(sys.argv) < 4 or sys.argv[1] not in ('roda', 'mede'): sys.exit(__doc__)
    if sys.argv[1] == 'roda': roda(os.path.abspath(sys.argv[2]), sys.argv[3], int(sys.argv[4]), int(sys.argv[5]) if len(sys.argv) > 5 else 0)
    else:
        for g in sys.argv[3:]: mede(sys.argv[2], int(g))
