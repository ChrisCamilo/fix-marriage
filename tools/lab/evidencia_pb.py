"""evidencia_pb.py -- roda o evidencia_pb.c e mede quantos bits de evidencia por bit lido P e B dao contra o lixo.

uso (da raiz): python tools/lab/evidencia_pb.py roda <exe> <pasta> filme|<copia> [trocas=600] [gops]
               python tools/lab/evidencia_pb.py roda_idr <exe> <pasta> filme|<copias, com virgula> [trocas=600]
               python tools/lab/evidencia_pb.py mede <pasta> [P|B|I]
               python tools/lab/evidencia_pb.py cruza <pasta do ajuste> <pasta medida> [P|B|I]

  roda   em cada GOP, 4 P e 4 B dos primeiros quadros (as referencias deles sao poucas e a corrida e
         rapida): <pasta>/<quadro>.txt. filme: os 6 GOPs integros, com o patches.txt; <copia>: a pasta do
         imita.py, com REGRAS=15 e um GOP a cada tantos, ate [gops] (padrao 16). 12 threads ao todo.
  roda_idr  o mesmo em IDR, com o evidencia_idr.c: os 6 IDRs integros de cena do filme, ou uma cena sim, uma
         nao das copias (as do imita.py gera_idr, uma por QP; o quadro vira QP*1000 + quadro). A cena da
         copia que sai da faixa de brilho do filme fica de fora, com aviso.
  mede   verdade contra lixo, P, B e IDR separados, sempre com quadros de GOP fora do ajuste. A verdade de
         cada MB pesa quantas vezes o lixo passou por ele: a troca cai onde ha bits, e sem o peso o
         modelo reconhece o lugar do quadro (cheio ou parado) em vez do lixo;
         - por bit lido da verdade: a evidencia media (E) dividida pelos bits do MB, somada a morte
           pelas regras; "piso" e a versao que nao se engana para cima
           (Donsker-Varadhan, com a nota limitada a 5 bits);
         - so sintaxe, so imagem e tudo; ajuste linear e rede pequena (32 unidades);
         - controle: rotulos embaralhados tem de dar ~0.
         A regua: 0,219 bits por bit lido conserta os 3,5% dos blocos ruins (INVESTIGACOES.md).

  OCULTA=1, no ambiente: em roda, e no roda e no banco do pixels_pb.py, as referencias vem quebradas como no
         filme (16 KB ruins a cada 48 KB, 3,5% dos bits, fase sorteada por quadro). O quadro medido fica integro.
         OCULTA=2, 3...: outros sorteios do dano.

  cruza  ajusta a rede numa pasta (a copia) e mede na outra (o filme), com tres sorteios.

Limites: as referencias sao integras, o que quase nenhum quadro quebrado do filme tem; e somar a
evidencia de MBs seguidos supoe que cada um traga coisa nova. Os dois inflam o numero.
"""
import collections, glob, os, struct, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos

SINT = 'skip dir intra i16 tam lis cbpL cbpC cipr blk nz abs big um last niv mvd dv dl dcbf vskip vintra'.split()
IMG = 'borda croma tex dmed clip dif ddif dref'.split()
NOMES = SINT + IMG
SINT_I = 'i4 i16 cipr cbpL cbpC npred blk nz abs big um max last dcbf vi4'.split()
IMG_I = 'borda razao croma tex dmed dcor clip'.split()
COLS = {0: (SINT, IMG), 1: (SINT, IMG), 2: (SINT_I, IMG_I)}          # por tipo: 0 = P, 1 = B, 2 = IDR


def quebra(nal, o, rng, taxa=.035):
    """O NAL, que comeca no byte o do arquivo, com o dano do filme: 16 KB ruins a cada 48 KB, fase o em 0. Os 16 primeiros bytes ficam: os cabecalhos do filme ja foram consertados."""
    v = np.frombuffer(nal, np.uint8).copy(); k = (np.arange(len(v)) + o) % 49152 < 16384; k[:16] = False; b = np.unpackbits(v).reshape(-1, 8); b ^= ((rng.random(b.shape) < taxa) & k[:, None]).astype(np.uint8); return np.packbits(b).tobytes()


def alvos(pasta, fonte, gops, pula=0):
    """Os quadros a medir de cada GOP: grava os .rbsp e .refs em pasta e devolve ([(quadro, tipo, GOP, argumentos do .c ate o id)], REGRAS)."""
    import cabecalho_slice as CS, estraga as E
    os.makedirs(pasta, exist_ok=True); S = b'\0\0\0\1'
    if fonte == 'filme':
        import f11, reconstroi_faixa as RF
        b, ix = f11.buffer(); sps, pps = RF.SPS, RF.PPS; G = [(2333, 2359), (3319, 3348), (3348, 3368), (3368, 3397), (3397, 3426), (3426, 3445)]; regras = '63'
    else:
        import imita
        imita.parametros(fonte); b = open(fonte + '/imita.mp4', 'rb').read(); ix = E.indice(fonte); sps, pps = (bytes.fromhex(l.split('=')[1]) for l in open(fonte + '/sps_pps.txt').read().split()); regras = '15'
        g = [x[0] for x in ix if x[3]] + [len(ix)]; G = [(u, v) for u, v in zip(g, g[1:]) if v - u == 29]; G = G[pula::max(1, len(G) // gops)][:gops]
    T = []
    for g, z in G:
        refs = []; n = [0, 0]; onde = []
        for i in range(g, z):
            nal = bytes(b[ix[i][1] + 4:ix[i][1] + ix[i][2]]); h = CS.le_cabecalho(nal); st = h['slice_type'] % 5
            if st < 2 and n[st] < 4 and (st == 0 or (i - g) % 4 != n[1] % 2):
                n[st] += 1; a = '%s/%d' % (pasta, i); rb = E.rbsp(nal)[0]; open(a + '.rbsp', 'wb').write(rb)
                D = refs
                if os.getenv('OCULTA'): q = np.random.default_rng(i + 100000 * (int(os.environ['OCULTA']) - 1)); f = int(q.integers(49152)); D = [quebra(x, o + f, q) for x, o in zip(refs, onde)]
                R = [(S + sps + S + pps if k == 0 else b'') + S + x for k, x in enumerate(D)]; open(a + '.refs', 'wb').write(b''.join(struct.pack('<I', len(x)) + x for x in R))
                T.append((i, st, g, [a + '.refs', a + '.rbsp', str(-(-h['bits'] // 8) * 8), str(CS.PIC_INIT_QP + h['qp_delta']), str(st), str(h['cabac_init']), str(h['n0']), str(h['n1']), str(i)]))
            if h['nal_ref_idc']: refs.append(nal); onde.append(ix[i][1] + 4)
            if n == [4, 4] or len(refs) > 7: break
    return T, regras


def alvos_idr(pasta, fontes, pula=0):
    """O mesmo para IDR: os do filme, ou uma cena sim, uma nao de cada copia, a partir de pula. O GOP e a cena, a mesma nos varios QPs."""
    import cabecalho_slice as CS, estraga as E
    os.makedirs(pasta, exist_ok=True); T = []
    for fonte in fontes.split(','):
        if fonte == 'filme': import f11; b, ix = f11.buffer(); Q = [2333, 3319, 3348, 3368, 3397, 3426]
        else: import imita; imita.parametros(fonte); b = open(fonte + '/imita.mp4', 'rb').read(); ix = E.indice(fonte); Q = [x[0] for x in ix if x[3]][pula::2]
        for i in Q:
            nal = bytes(b[ix[i][1] + 4:ix[i][1] + ix[i][2]]); h = CS.le_cabecalho(nal); qp = CS.PIC_INIT_QP + h['qp_delta']; n = i if fonte == 'filme' else qp * 1000 + i; a = '%s/%d.rbsp' % (pasta, n); open(a, 'wb').write(E.rbsp(nal)[0])
            T.append((n, 2, i, [a, str(-(-h['bits'] // 8) * 8), str(qp), str(n)]))
    return T, '0'


def limpa(T):
    for t in T:
        for a in t[3]:
            if a.endswith(('.rbsp', '.refs')): os.remove(a)


def roda(exe, pasta, fonte, trocas, gops, idr=False):
    T, regras = alvos_idr(pasta, fonte) if idr else alvos(pasta, fonte, gops)
    def um(t):
        i, st, g, cmd = t; cmd = [exe, *cmd, str(trocas), '1']; r = subprocess.run(cmd, capture_output=True, text=True, env=dict(os.environ, OMP_NUM_THREADS='3', HABITO='1', REGRAS=regras))
        open('%s/%d.txt' % (pasta, i), 'w', newline='\n').write('Q %d %d %d\n' % (i, st, g) + r.stdout)
        return '%d: codigo %d %s' % (i, r.returncode, r.stderr.strip()) if r.returncode or r.stderr.strip() else ''
    t0 = time.time()
    with ThreadPoolExecutor(4) as ex: ruim = [x for x in ex.map(um, T) if x]
    limpa(T)
    print('%d quadros em %d GOPs, %.0f s' % (len(T), len({x[2] for x in T}), time.time() - t0)); print('\n'.join(ruim))


def carrega(pasta):
    """Por tipo (0 = P, 1 = B, 2 = IDR): GOP, rotulo (1 = verdade), bits do MB, caracteristicas, peso e a morte por GOP."""
    D = {0: [], 1: [], 2: []}; M = {t: collections.Counter() for t in D}
    for f in glob.glob(pasta + '/*.txt'):
        L = open(f).read().split('\n')[:-1]; _, _, st, g = L[0].split(); st, g = int(st), int(g)
        if not L[-1].startswith('M'): continue
        _, _, viv, mor = L[-1].split(); M[st][g, 0] += int(viv); M[st][g, 1] += int(mor)
        x = np.array([l.split()[1:] for l in L[1:-1]], float); y = np.array([l[0] == 'V' for l in L[1:-1]]); n = np.bincount(x[~y, 1].astype(int), minlength=8160)
        w = np.where(y, n[x[:, 1].astype(int)], 1.); k = w > 0; D[st].append((np.full(k.sum(), g), y[k], x[k, 3], x[k, 4:], w[k]))
    return {st: [np.concatenate([d[k] for d in D[st]]) for k in range(5)] + [M[st]] for st in D if D[st]}


def tira(v, k=10):
    """Menos a media dos k vizinhos de cada lado: tira a tendencia da posicao de uma lista ordenada por ela."""
    return np.array([v[i] - np.mean(np.r_[v[max(0, i - k):i], v[i + 1:i + k + 1]]) for i in range(len(v))])


def faixas(ref): return [np.unique(np.quantile(ref[:, j], np.linspace(0, 1, 13)[1:-1])) for j in range(ref.shape[1])]


def onehot(X, ref):
    """Cada caracteristica em ate 13 faixas pelos quantis do ajuste (ref: os dados dele ou as faixas())."""
    O = []; Q = ref if isinstance(ref, list) else faixas(ref)
    for j, q in enumerate(Q):
        k = np.searchsorted(q, X[:, j], side='right'); O.append(np.eye(len(q) + 1, dtype=np.float32)[k])
    return np.hstack(O)


def ajusta(X, y, w, oculta, epocas, rng):
    """Verdade contra lixo com o mesmo peso total: linear (oculta = 0) ou uma camada oculta; Adam. Devolve a funcao nota, em bits."""
    peso = (w * np.where(y, .5 / w[y].sum(), .5 / w[~y].sum()) * len(y)).astype(np.float32); n, m = X.shape; h = oculta
    P = [rng.normal(0, .05, (m, h)).astype(np.float32), np.zeros(h, np.float32), rng.normal(0, .05, h).astype(np.float32)] if h else []; P += [np.zeros(m, np.float32), np.zeros(1, np.float32)]
    A = [np.zeros_like(p) for p in P]; B = [np.zeros_like(p) for p in P]; t = 0
    def nota(X):
        z = X @ P[-2] + P[-1][0]
        return z + np.tanh(X @ P[0] + P[1]) @ P[2] if h else z
    for e in range(epocas):
        o = rng.permutation(n)
        for a in range(0, n, 2048):
            i = o[a:a + 2048]; x = X[i]; H = np.tanh(x @ P[0] + P[1]) if h else None; z = x @ P[-2] + P[-1][0] + (H @ P[2] if h else 0)
            g = (1 / (1 + np.exp(-z)) - y[i]) * peso[i] / len(i); G = []
            if h: u = g[:, None] * P[2] * (1 - H * H); G = [x.T @ u, u.sum(0), H.T @ g]
            G += [x.T @ g, g.sum(keepdims=True)]; t += 1; lr = .004 * (1 - e / epocas)
            for k, d in enumerate(G):
                d = d + 1e-5 * P[k]; A[k] = .9 * A[k] + .1 * d; B[k] = .999 * B[k] + .001 * d * d; P[k] -= (lr * A[k] / (1 - .9 ** t) / (np.sqrt(B[k] / (1 - .999 ** t)) + 1e-8)).astype(np.float32)
    return lambda X: nota(X) / np.log(2)


def mede(pasta, tipos):
    D = carrega(pasta); rng = np.random.default_rng(1)
    for st, (g, y, bits, X, w, M) in sorted(D.items()):
        if 'PBI'[st] not in tipos: continue
        V = lambda v, k: (v[k] * w[k]).sum() / w[k].sum()          # media com o peso
        gs = np.unique(g); dobra = np.searchsorted(gs, g) % min(len(gs), 6)
        viv = sum(v for (_, k), v in M.items() if k == 0); mor = sum(v for (_, k), v in M.items() if k == 1); bv = V(bits, y); hz = -np.log2(1 - mor / (viv + mor)) / bv
        print('\n== %s: %d GOPs, %d MBs da verdade (%.0f bits cada, com o peso), %d de lixo; morte pelas regras: %.4f por bit lido' % ('PBI'[st], len(gs), y.sum(), bv, (~y).sum(), hz))
        def corre(nome, cols, h, emb=False):
            s = np.zeros(len(y), np.float32)
            for k in np.unique(dobra):
                tr = np.flatnonzero(dobra != k); te = np.flatnonzero(dobra == k); yy, ww = y[tr], w[tr]
                if emb: o = rng.permutation(len(tr)); yy, ww = yy[o], ww[o]
                A = X[np.ix_(tr, cols)]; s[te] = ajusta(onehot(A, A), yy, ww, h, 6, rng)(onehot(X[np.ix_(te, cols)], A))
            c = np.clip(s, -5, 5).astype(float); e = V(s, y) / bv; piso = (V(c, y) - np.log2(V(2. ** c, ~y))) / bv
            print('  %-26s evidencia %.2f bits por MB = %.4f por bit (piso %.4f) | com a morte: %.4f' % (nome, V(s, y), e, piso, e + hz), flush=True); return s
        n0 = len(COLS[st][0]); a, b = list(range(n0)), list(range(n0, X.shape[1]))
        corre('sintaxe, linear', a, 0); corre('imagem, linear', b, 0); corre('tudo, linear', a + b, 0); s = corre('tudo, rede', a + b, 32); corre('controle embaralhado, rede', a + b, 32, True)
        print('  por GOP (tudo, rede), por bit com a morte:', {int(k): round(float(V(s, y & (g == k)) / V(bits, y & (g == k)) + hz), 3) for k in gs})


def cruza(ajuste, pasta, tipos):
    A, B = carrega(ajuste), carrega(pasta)
    for st in sorted(B):
        if 'PBI'[st] not in tipos: continue
        _, y0, _, X0, w0, _ = A[st]; g, y, bits, X, w, M = B[st]; V = lambda v, k: (v[k] * w[k]).sum() / w[k].sum(); bv = V(bits, y); r = []
        for semente in (1, 2, 3):
            s = ajusta(onehot(X0, X0), y0, w0, 32, 6, np.random.default_rng(semente))(onehot(X, X0)); c = np.clip(s, -5, 5).astype(float); r.append((V(s, y) / bv, (V(c, y) - np.log2(V(2. ** c, ~y))) / bv))
        viv = sum(v for (_, k), v in M.items() if k == 0); mor = sum(v for (_, k), v in M.items() if k == 1); hz = -np.log2(1 - mor / (viv + mor)) / bv; r = np.array(r)
        print('%s, ajuste em %s, medido em %s: %.4f por bit (piso %.4f; os tres sorteios %s) | com a morte: %.4f' % ('PBI'[st], ajuste, pasta, r[:, 0].mean(), r[:, 1].mean(), np.round(r[:, 0], 4).tolist(), r[:, 0].mean() + hz))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['roda'] and len(a) >= 4: roda(os.path.abspath(a[1]), a[2], a[3], int(a[4]) if len(a) > 4 else 600, int(a[5]) if len(a) > 5 else 16)
    elif a[:1] == ['roda_idr'] and len(a) in (4, 5): roda(os.path.abspath(a[1]), a[2], a[3], int(a[4]) if len(a) > 4 else 600, 0, True)
    elif a[:1] == ['mede'] and len(a) in (2, 3): mede(a[1], a[2] if len(a) == 3 else 'PBI')
    elif a[:1] == ['cruza'] and len(a) in (3, 4): cruza(a[1], a[2], a[3] if len(a) == 4 else 'PBI')
    else: sys.exit(__doc__)
