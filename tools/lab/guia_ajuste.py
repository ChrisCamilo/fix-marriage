"""guia_ajuste.py -- ajusta os 18 parametros PG do guia_idr.c: o que o guia diz da sintaxe.

uso: guia_idr ajuste <rbsp> <bit0> <qp> <guia.yuv> | python tools/lab/guia_ajuste.py <mb_ini> <mb_fim> <saida.txt>
  So usa os MBs [mb_ini, mb_fim): o ajuste tem que sair de um trecho que nao vai ser testado.
"""
import sys
import numpy as np


def minimiza(f, x0, passo=1.0):
    """Nelder-Mead simples (sem scipy na maquina): devolve (x, f(x))."""
    n = len(x0); P = [np.array(x0, float)] + [np.array(x0, float) + passo * np.eye(n)[i] for i in range(n)]; V = [f(p) for p in P]
    for _ in range(400):
        o = np.argsort(V); P = [P[i] for i in o]; V = [V[i] for i in o]
        if V[-1] - V[0] < 1e-7: break
        c = np.mean(P[:-1], 0); r = 2 * c - P[-1]; fr = f(r)
        if fr < V[0]:
            e = 3 * c - 2 * P[-1]; fe = f(e); P[-1], V[-1] = (e, fe) if fe < fr else (r, fr)
        elif fr < V[-2]: P[-1], V[-1] = r, fr
        else:
            k = (c + P[-1]) / 2; fk = f(k)
            if fk < V[-1]: P[-1], V[-1] = k, fk
            else: P = [P[0]] + [(P[0] + p) / 2 for p in P[1:]]; V = [V[0]] + [f(p) for p in P[1:]]
    i = int(np.argmin(V)); return P[i], V[i]


a, b, saida = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
M, B = [], []
for l in sys.stdin:
    x = l.split()
    if x and x[0] in 'MB' and a <= int(x[1]) < b: (M if x[0] == 'M' else B).append(list(map(float, x[1:])))
M, B = np.array(M), np.array(B); i4 = M[:, 1] == 1


def soft(K, m, pr):
    """Parametros (t0, t1, mu) do softmax, por maxima verossimilhanca; e a media em bits."""
    if len(K) < 30: return [100, .3, 0], float('nan')
    mn = K.min(1); ok = K < 1e8; idx = np.arange(len(K)); naop = np.ones_like(K); val = pr >= 0
    naop[idx[val], pr[val].astype(int)] = 0
    def f(p):
        t = 1 / (np.exp(p[0]) + np.exp(p[1]) * mn); e = np.where(ok, -(K + naop * p[2] - mn[:, None]) * t[:, None], -1e9)
        z = np.log(np.exp(e - e.max(1, keepdims=True)).sum(1)) + e.max(1); return -(e[idx, m.astype(int)] - z).mean()
    x, v = minimiza(f, [3, -2, 5]); return [np.exp(x[0]), np.exp(x[1]), x[2]], v / np.log(2)


def sig(X, y):
    X = np.c_[np.ones(len(y)), X]
    f = lambda p: np.logaddexp(0, np.where(y, -1, 1) * (X @ p)).mean() + 1e-4 * (p ** 2).sum()
    x, v = minimiza(f, np.zeros(X.shape[1])); return list(x), v / np.log(2)


p4, e4 = soft(B[:, 4:13], B[:, 2], B[:, 3]); m16 = M[~i4]
p16, e16 = soft(m16[:, 7:11], m16[:, 2], -np.ones(len(m16))); pc, ec = soft(M[:, 11:15], M[:, 3], np.zeros(len(M)))
pt, et = sig(np.log(1 + M[:, 5:7]), i4)
bb = B.reshape(-1, 16, B.shape[1]); custo = np.take_along_axis(bb[:, :, 4:], bb[:, :, 2:3].astype(int), 2)[:, :, 0]
cb = M[i4][:, 4].astype(int); X = np.concatenate([custo[:, 4 * k:4 * k + 4].sum(1) for k in range(4)]); y = np.concatenate([(cb >> k) & 1 for k in range(4)]) == 1
pb, eb = sig(np.log(1 + X)[:, None], y)
kc = np.log(1 + np.take_along_axis(M[i4][:, 11:15], M[i4][:, 3:4].astype(int), 1)); c = cb >> 4
p1, e1 = sig(kc, c > 0); p2, e2 = sig(kc[c > 0], c[c > 0] == 2)
print('MBs %d (I4x4 %d); bits por simbolo com o guia: modo4 %.2f modo16 %.2f croma %.2f tipo %.2f cbp %.2f croma>0 %.2f croma2 %.2f' % (len(M), i4.sum(), e4, e16, ec, et, eb, e1, e2))
open(saida, 'w').write('\n'.join('%.6g' % v for v in [*p4, *p16, *pc, *pt, *pb, *p1, *p2]) + '\n')
