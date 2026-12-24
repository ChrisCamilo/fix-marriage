"""pixels_pb.py -- uma rede que le os pixels crus do MB separa a verdade do lixo melhor que os resumos feitos a mao?

uso (da raiz): python tools/lab/pixels_pb.py roda <exe> <pasta> filme|<copia> [trocas=400] [gops=18] [um_em=1]
               python tools/lab/pixels_pb.py prova
               python tools/lab/pixels_pb.py mede <pasta do ajuste> <pasta medida> <entrada> [semente=1] [parte=1]
               python tools/lab/pixels_pb.py treina <pasta do ajuste> <evid da copia> <r|y|yr> <semente> <rede.pkl>
               python tools/lab/pixels_pb.py banco <exe> <saida> filme|<copia> <gops> <rede.pkl> [...] [segundos=480]

  roda   os quadros B do evidencia_pb.py roda, com os pixels (PIXELS e UM_EM, evidencia_pb.c): <pasta>/<quadro>.px,
         pares de lixo e verdade no mesmo MB. ~4,5 KB por par.
  prova  o gradiente da rede contra diferencas finitas, e um degrau plantado na borda, que ela tem de achar.
  mede   ajusta em 5 de cada 6 GOPs da pasta do ajuste e mede no 6o e na outra pasta: bits de evidencia por
         bit lido (evidencia_pb.py), sem a morte pelas regras. Entrada, com letras que se somam:
           r  os 30 resumos feitos a mao      y  o brilho do MB e dos vizinhos ja lidos
           c  a cor                           t  o brilho menos o de cada referencia
           b  so o degrau de brilho da borda  x  rotulos sorteados (o controle: tem de dar ~0)
         O piso (Donsker-Varadhan) e o que a nota garante; a media so vale se a escala dela estiver certa.
         parte: a fracao dos GOPs do ajuste, para ver se mais dados ajudariam.

  treina guarda a rede ajustada em todos os GOPs que o banco do juiz_pb.py na copia (12 GOPs) nao usa.
  banco  os casos em B do juiz_pb.py roda (2 por quadro e distancia), com a nota de cada rede no lugar da dele: a
         media das redes de mesmo nome fora o numero final (yr1 e yr2), em <saida>/<nome>/notas_B.json, para o mede e o limiar de la. Os
         pixels nao vao para o disco. Nao comeca caso novo depois de [segundos]; chamar de novo retoma.

A rede: duas camadas de convolucao no brilho (4x4 e 3x3, 16 e 32 canais) e as mesmas na cor, uma camada densa de
64; ReLU, Adam. So numpy. A escala dos pixels e fixa: menos a media dos vizinhos ja lidos, dividida por 16.
"""
import glob, json, os, pickle, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import evidencia_pb as E

NF, NP = 4 + len(E.NOMES), 3 * 576 + 288
REG = np.dtype([('f', np.float32, NF), ('p', np.uint8, NP)])


def roda(exe, pasta, fonte, trocas, gops, um):
    T, regras = E.alvos(pasta, fonte, gops); B = [t for t in T if t[1] == 1]; t0 = time.time()
    def corre(t):
        i, st, g, cmd = t; r = subprocess.run([exe, *cmd, str(trocas), '1'], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, env=dict(os.environ, OMP_NUM_THREADS='3', HABITO='1', REGRAS=regras, UM_EM=str(um), PIXELS='%s/%d_%d.px' % (pasta, g, i)))
        return '%d: codigo %d %s' % (i, r.returncode, r.stderr.strip()) if r.returncode or r.stderr.strip() else ''
    with ThreadPoolExecutor(4) as ex: ruim = [x for x in ex.map(corre, B) if x]
    E.limpa(T); print('%d quadros B, %d pares, %.0f s' % (len(B), sum(os.path.getsize(f) for f in glob.glob(pasta + '/*.px')) // REG.itemsize // 2, time.time() - t0)); print('\n'.join(ruim))


def carrega(pasta):
    """(GOP de cada registro, registros): lixo nos pares, verdade nos impares."""
    F = sorted(glob.glob(pasta + '/*.px')); R = [np.fromfile(f, REG) for f in F]
    return np.concatenate([np.full(len(r), int(os.path.basename(f).split('_')[0])) for f, r in zip(F, R)]), np.concatenate(R)


class Conv:
    """Convolucao n x n com passo 2, seguida de ReLU; x em (amostras, lado, lado, canais)."""
    def __init__(s, n, a, b, r): s.n = n; s.P = [r.normal(0, (2 / (n * n * a)) ** .5, (n * n * a, b)).astype(np.float32), np.zeros(b, np.float32)]
    def vai(s, x):
        n = s.n; L = (x.shape[1] - n) // 2 + 1; s.f = x.shape; s.L = L; s.c = np.stack([x[:, i:i + 2 * L - 1:2, j:j + 2 * L - 1:2] for i in range(n) for j in range(n)], 3).reshape(-1, n * n * x.shape[3])
        z = s.c @ s.P[0] + s.P[1]; s.m = z > 0; return (z * s.m).reshape(len(x), L, L, -1)
    def volta(s, g, quer):
        n, L = s.n, s.L; g = g.reshape(s.m.shape) * s.m; s.G = [s.c.T @ g, g.sum(0)]
        if not quer: return
        d = (g @ s.P[0].T).reshape(s.f[0], L, L, n * n, s.f[3]); o = np.zeros(s.f, np.float32)
        for k in range(n * n): i, j = divmod(k, n); o[:, i:i + 2 * L - 1:2, j:j + 2 * L - 1:2] += d[:, :, :, k]
        return o


class Rede:
    """Ramos de imagem (lista de (lado, canais)) e m resumos em 0 ou 1; vai() devolve a nota em nats."""
    def __init__(s, ramos, m, r):
        s.R = [[Conv(4, c, 16, r), Conv(3, 16, 32, r)] for _, c in ramos]; k = m
        for l, _ in ramos: a = (l - 4) // 2 + 1; k += 32 * ((a - 3) // 2 + 1) ** 2
        s.D = [r.normal(0, (2 / k) ** .5, (k, 64)).astype(np.float32), np.zeros(64, np.float32), r.normal(0, .1, 64).astype(np.float32), np.zeros(k, np.float32), np.zeros(1, np.float32)]
    def pesos(s): return [p for r in s.R for c in r for p in c.P] + s.D
    def vai(s, I, F):
        V = [r[1].vai(r[0].vai(x)) for r, x in zip(s.R, I)]; s.fs = [v.shape for v in V]; s.x = np.hstack([v.reshape(len(v), -1) for v in V] + ([F] if F is not None else []))
        z = s.x @ s.D[0] + s.D[1]; s.m = z > 0; s.h = z * s.m; return s.h @ s.D[2] + s.x @ s.D[3] + s.D[4][0]
    def volta(s, g):
        u = g[:, None] * s.D[2] * s.m; d = u @ s.D[0].T + g[:, None] * s.D[3]; GD = [s.x.T @ u, u.sum(0), s.h.T @ g, s.x.T @ g, g.sum(keepdims=True)]; G = []; k = 0
        for r, f in zip(s.R, s.fs): n = f[1] * f[2] * f[3]; r[0].volta(r[1].volta(d[:, k:k + n].reshape(f), True), False); k += n; G += r[0].G + r[1].G
        return G + GD


def entrada(R, tipo, ref):
    """As imagens e os resumos que a rede recebe, dos registros R; ref: as faixas dos resumos no ajuste."""
    p = R['p']; I = []; e = lambda x: np.clip(x / 16, -4, 4).astype(np.float32); Y = p[:, :1728 if 't' in tipo else 576].reshape(len(p), -1, 24, 24).astype(np.float32); c = []
    if 'y' in tipo: v = np.ones((24, 24), bool); v[8:, 8:] = False; c.append(e(Y[:, 0] - Y[:, 0][:, v].mean(1)[:, None, None]))
    if 't' in tipo: c += [e(Y[:, 0] - Y[:, 1]), e(Y[:, 0] - Y[:, 2])]
    if c: I.append(np.stack(c, 3))
    if 'c' in tipo: C = p[:, 1728:].reshape(-1, 2, 12, 12).astype(np.float32); v = np.ones((12, 12), bool); v[4:, 4:] = False; I.append(e(C - C[:, :, v].mean(2)[:, :, None, None]).transpose(0, 2, 3, 1) * 2)
    q = list(range(len(E.NOMES))) if 'r' in tipo else [E.NOMES.index('borda')] if 'b' in tipo else []
    return I, E.onehot(R['f'][:, 4:][:, q], [ref[j] for j in q]) if q else None


def ajusta(R, tipo, y, epocas, rng, lote=512):
    ref = E.faixas(R['f'][:, 4:]); I0, F0 = entrada(R[:2], tipo, ref); N = Rede([(x.shape[1], x.shape[3]) for x in I0], 0 if F0 is None else F0.shape[1], rng); P = N.pesos(); A = [np.zeros_like(p) for p in P]; B = [np.zeros_like(p) for p in P]; t = 0; n = len(y); T = epocas * (n // lote)
    for _ in range(epocas):
        o = rng.permutation(n)
        for a in range(0, n - lote + 1, lote * 32):                                       # monta 32 lotes por vez, para nao guardar tudo em float
            i = o[a:a + lote * 32]; I, F = entrada(R[i], tipo, ref)
            for k in range(0, len(i) - lote + 1, lote):
                s = slice(k, k + lote); g = (1 / (1 + np.exp(-np.clip(N.vai([x[s] for x in I], None if F is None else F[s]), -30, 30))) - y[i[s]]).astype(np.float32) / lote; t += 1; lr = .001 * min(1, t / 100) * (1 - t / (T + 1))
                for j, d in enumerate(N.volta(g)):
                    d = d + 1e-5 * P[j]; A[j] = .9 * A[j] + .1 * d; B[j] = .999 * B[j] + .001 * d * d; P[j] -= (lr * A[j] / (1 - .9 ** t) / (np.sqrt(B[j] / (1 - .999 ** t)) + 1e-8)).astype(np.float32)
    return N, tipo, ref


def nota(rede, Q):
    N, tipo, ref = rede; return np.concatenate([N.vai(*entrada(Q[a:a + 8192], tipo, ref)) for a in range(0, len(Q), 8192)]) / np.log(2)


def piso(z):
    """O piso de Donsker-Varadhan por MB da verdade, com a nota encolhida pelo fator que mais rende: a nota aprendida na copia erra a escala no filme. Devolve (piso, fator)."""
    return max((float(v[1::2].mean() - np.log2((2. ** v[::2].astype(float)).mean())), a) for a in np.arange(.1, 1.31, .1) for v in [a * np.clip(z, -8, 8)])


def mede(ajuste, medida, tipo, semente, parte):
    t0 = time.time(); g, R = carrega(ajuste); G = np.unique(g); fora = G[::6]; usa = [x for x in G if x not in fora]; rng = np.random.default_rng(semente); usa = usa[:max(1, round(len(usa) * parte))]; R0 = R[np.isin(g, usa)]
    y = np.arange(len(R0)) % 2 == 1
    if 'x' in tipo: y = rng.permutation(y)
    f = ajusta(R0, tipo, y, 4, rng); s = '%-5s semente %d, %2d GOPs, %6d pares' % (tipo, semente, len(usa), len(R0) // 2)
    for nome, h, Q in (('copia de fora', g[np.isin(g, fora)], R[np.isin(g, fora)]), ('filme' if 'filme' in medida else medida, *carrega(medida))):
        z = nota(f, Q); b = Q['f'][1::2, 3].mean(); p, a = piso(z); v = (z[1::2] > z[::2]) + .5 * (z[1::2] == z[::2]); s += ' | %s: %.4f por bit, piso %.4f (nota x %.1f), verdade acima do lixo %.1f%%' % (nome, z[1::2].mean() / b, p / b, a, 100 * v.mean())
    s += ' | acima do lixo por GOP: %s' % {int(k): round(float(100 * v[h[::2] == k].mean()), 1) for k in np.unique(h)}
    print(s + ' | %.0f s' % (time.time() - t0), flush=True)


def do_banco(g): return g // 29 % 5 == 1 and g < 29 * 60                    # os 12 GOPs do juiz_pb.py roda na copia


def treina(pasta, evid, tipo, semente, saida):
    t0 = time.time(); g, R = carrega(pasta); R = R[~np.array([do_banco(int(x)) for x in np.unique(g)])[np.searchsorted(np.unique(g), g)]]; viv = mor = 0
    for f in glob.glob(evid + '/*.txt'):
        L = open(f).read().rstrip().split('\n'); q = L[0].split()
        if q[2] == '1' and not do_banco(int(q[3])): viv += int(L[-1].split()[2]); mor += int(L[-1].split()[3])
    h = -np.log2(1 - mor / (viv + mor)); N, t, ref = ajusta(R, tipo, np.arange(len(R)) % 2 == 1, 4, np.random.default_rng(semente))
    for c in [c for r in N.R for c in r]: c.__dict__ = {k: c.__dict__[k] for k in ('n', 'P')}
    N.__dict__ = {k: N.__dict__[k] for k in ('R', 'D')}; pickle.dump(((N, t, ref), h, h / float(R['f'][1::2, 3].mean())), open(saida, 'wb'))
    print('%s: %d pares, sobreviver a um MB vale %.4f bits, %.0f s' % (saida, len(R) // 2, h, time.time() - t0))


def banco(exe, saida, fonte, gops, redes, limite):
    import copy, juiz_pb as J
    t0 = time.time(); Z = [(os.path.basename(f)[:-4].rstrip('0123456789'), *pickle.load(open(f, 'rb'))) for f in redes]; T, regras = E.alvos(saida, fonte, gops, int(fonte != 'filme')); T = [t for t in T if t[1] == 1]; os.makedirs(saida + '/partes', exist_ok=True)
    reg = np.dtype([('f', np.float32, NF), ('p', np.uint8, 576)])
    def um(x):
        (i, st, g, cmd), d = x; a = '%s/partes/%d_%d.json' % (saida, d, i)
        if os.path.exists(a): return 'ja'
        if time.time() - t0 > limite: return 'falta'
        assert fonte == 'filme' or do_banco(g)
        r = subprocess.run([exe, *cmd, '0', '1', str(d), '2', '150'], capture_output=True, env=dict(os.environ, OMP_NUM_THREADS='3', HABITO='1', REGRAS=regras, PIXELS='1'))
        if r.returncode or r.stderr: raise RuntimeError('%s: %d %s' % (a, r.returncode, r.stderr[-200:]))
        R = np.frombuffer(r.stdout, reg); mb = np.flatnonzero(R['f'][:, 0] >= 0); C = {}
        if len(R):
            por = {}
            for grupo, (N, t, ref), h, hb in Z: e = np.zeros(len(R)); e[mb] = nota((copy.deepcopy(N), t, ref), R[mb]) + h; por.setdefault(grupo, []).append((e, hb))
            C = {t: J.casos(R['f'], np.mean([e for e, _ in v], 0), v[0][1], d, i) for t, v in por.items()}
        json.dump(C, open(a + '.tmp', 'w')); os.replace(a + '.tmp', a); return 'feito'
    with ThreadPoolExecutor(4) as ex: v = list(ex.map(um, [(t, d) for t in T for d in J.DIST]))
    E.limpa(T); print({k: v.count(k) for k in set(v)}, 'em %.0f s' % (time.time() - t0))
    if 'falta' in v: return
    P = [json.load(open(f)) for f in sorted(glob.glob(saida + '/partes/*.json'))]
    for t in sorted({k for p in P for k in p}): os.makedirs(saida + '/' + t, exist_ok=True); json.dump(sum((p.get(t, []) for p in P), []), open('%s/%s/notas_B.json' % (saida, t), 'w'))


def prova():
    r = np.random.default_rng(0); N = Rede([(24, 3), (12, 2)], 5, r); I = [r.normal(0, 1, (8, 24, 24, 3)), r.normal(0, 1, (8, 12, 12, 2))]; F = r.normal(0, 1, (8, 5)); y = r.random(8) > .5
    for c in [c for x in N.R for c in x]: c.P = [p.astype(float) for p in c.P]
    N.D = [p.astype(float) for p in N.D]; N.D[3] += .01; perda = lambda: np.logaddexp(0, -np.where(y, 1, -1) * N.vai(I, F)).sum(); G = N.volta(1 / (1 + np.exp(-N.vai(I, F))) - y); pior = 0
    for p, d in zip(N.pesos(), G):
        for k in r.integers(0, p.size, 12):
            v = p.flat[k]; p.flat[k] = v + 1e-6; a = perda(); p.flat[k] = v - 1e-6; b = perda(); p.flat[k] = v; pior = max(pior, abs((a - b) / 2e-6 - d.flat[k]) / (abs(d.flat[k]) + 1e-3))
    print('gradiente: pior erro relativo %.1e' % pior)
    R = np.zeros(20000, REG); x = np.cumsum(r.normal(0, 3, (20000, 24, 24)), 2) + 120; x[::2, 8:, 8:] += 10 * r.choice([-1, 1], 10000)[:, None, None]; R['p'][:, :576] = np.clip(x, 0, 255).reshape(-1, 576); R['f'] = 1
    y = np.arange(20000) % 2 == 1; z = nota(ajusta(R[:16000], 'y', y[:16000], 4, r), R[16000:]); print('degrau de 10 niveis plantado em ruido de 3: acerta %.1f%% dos pares' % (100 * (z[1::2] > z[::2]).mean()))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['roda'] and len(a) >= 4: roda(os.path.abspath(a[1]), a[2], a[3], *[int(x) for x in a[4:7]] + [400, 18, 1][len(a[4:7]):])
    elif a == ['prova']: prova()
    elif a[:1] == ['mede'] and len(a) >= 4: mede(a[1], a[2], a[3], int(a[4]) if len(a) > 4 else 1, float(a[5]) if len(a) > 5 else 1)
    elif a[:1] == ['treina'] and len(a) == 6: treina(a[1], a[2], a[3], int(a[4]), a[5])
    elif a[:1] == ['banco'] and len(a) >= 6: r = [x for x in a[5:] if x.endswith('.pkl')]; banco(os.path.abspath(a[1]), a[2], a[3], int(a[4]), r, int(a[-1]) if a[-1] not in r else 480)
    else: sys.exit(__doc__)
