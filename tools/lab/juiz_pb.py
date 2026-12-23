"""juiz_pb.py -- o juiz por evidencia, ajustado na copia do video auxiliar, contra "ate onde chegou".

uso (da raiz): python tools/lab/juiz_pb.py roda <exe> <pasta> filme|<copia> [casos=2] [gops=16]
               python tools/lab/juiz_pb.py roda_idr <exe> <pasta> filme|<copias, com virgula> [casos=40] [candidatos=150] [distancias]
               python tools/lab/juiz_pb.py nota <pasta do ajuste> P|B|I <banco> [...]
               python tools/lab/juiz_pb.py mede <banco> [...]
               python tools/lab/juiz_pb.py limiar <banco que calibra> <banco que valida>
               python tools/lab/juiz_pb.py borda <banco do filme> <saida> <distancias, com virgula> [segundos=480]
               python tools/lab/juiz_pb.py resumo <saida> <banco com as notas>

  roda   o banco: em P e B integros planta erros a 28, 100, 300, 1.000 e 3.000 bits de distancia media e
         testa ate 150 trocas de 1 bit, com a que desfaz o 1o erro entre elas (evidencia_pb.c, modo banco).
         <pasta>/<distancia>_<quadro>_<tipo>.bin. Na copia, 4 dos 12 GOPs sao tambem do evidencia_pb.py roda: o nota os tira do ajuste (COM_COMUM=1 nao).
  roda_idr  o mesmo em IDR, com o evidencia_idr.c; nas copias, as cenas que o evidencia_pb.py roda_idr pula.
  nota   ajusta a rede da evidencia (evidencia_pb.py) na pasta do ajuste e da nota a cada candidato:
         a soma da evidencia MB a MB, mais a de ter sobrevivido as regras, no ponto em que ela e maior.
         O caminho certo sobe ate o 2o erro e depois cai; o errado cai desde o comeco. O banco guarda 200
         MBs por candidato: dali em diante so conta a sobrevivencia as regras, por bit.
  mede   o posto do certo pela nota e por "ate onde chegou" (sem a tendencia da posicao).
  limiar o juiz so elege acima do maior falso do banco que calibra; conta certos e falsos nos dois,
         tambem nas listas de onde o certo foi tirado.
  borda  o modo `borda` do reparador.c nos mesmos casos, com e sem o certo na lista; so no filme, em bancos
         de 1 caso por quadro. Le o patches.txt e escreve em <saida> uma copia com os erros plantados.
         Para em ~8 minutos; chamar de novo retoma. resumo: o placar ao lado do da evidencia.

Referencias integras: o caso favoravel. O exe e o do evidencia_pb.c.
"""
import collections, glob, json, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import evidencia_pb as E

DIST = (28, 100, 300, 1000, 3000)


def roda(exe, pasta, fonte, casos, gops, idr=False, cand=150, dists=DIST):
    pula = int(fonte != 'filme'); T, regras = E.alvos_idr(pasta, fonte, pula) if idr else E.alvos(pasta, fonte, gops, pula); t0 = time.time()
    def um(x):
        (i, st, g, cmd), d = x; a = '%s/%d_%d_%s' % (pasta, d, i, 'PBI'[st])
        r = subprocess.run([exe, *cmd, '0', '1', str(d), str(casos), str(cand)], stdout=open(a + '.bin', 'wb'), stderr=subprocess.PIPE, text=True, env=dict(os.environ, OMP_NUM_THREADS='3', HABITO='1', REGRAS=regras))
        return '%s: codigo %d %s' % (a, r.returncode, r.stderr.strip()) if r.returncode or r.stderr.strip() else ''
    with ThreadPoolExecutor(4) as ex: ruim = [x for x in ex.map(um, [(t, d) for t in T for d in dists]) if x]
    E.limpa(T)
    print('%d quadros, %.0f s' % (len(T), time.time() - t0)); print('\n'.join(ruim))


def casos(a, e, hb, d, q):
    """Os casos de um banco a (quadro q, distancia d), com a evidencia e de cada linha de MB, ja com a de ter sobrevivido; hb: a sobrevivencia por bit, para alem dos 200 MBs."""
    c = np.flatnonzero(a[:, 0] == -1); C = []
    def soma(i):
        n = int(a[i, 4]); v = np.cumsum(e[i + 1:i + 1 + n]) if n else np.zeros(1)
        return max(0., float(v.max()), float(v[-1] + hb * max(0., a[i, 5] - a[i + 1:i + 1 + n, 3].sum())) if n == 200 else 0.)
    s = np.array([soma(i) for i in c])
    for k in np.unique(a[c, 1]):
        j = np.flatnonzero(a[c, 1] == k); j = j[np.argsort(a[c[j], 2])]
        if a[c[j], 3].any(): C.append(dict(q=q, d=d, caso=int(k), pos=a[c[j], 2].tolist(), certo=int(np.argmax(a[c[j], 3])), morre=a[c[j], 5].tolist(), nota=np.round(s[j], 3).tolist()))
    return C


def nota(ajuste, tipo, bancos, sementes=(1, 2, 3)):
    """Ajusta a rede e grava <banco>/notas_<tipo>.json: por caso, quadro, distancia, caso e, por candidato, posicao, certo, onde a leitura morre e a nota."""
    st = 'PBI'.index(tipo); nc = 4 + sum(map(len, E.COLS[st])); g, y, bits, X, w, M = E.carrega(ajuste)[st]
    if st < 2 and not os.getenv('COM_COMUM'):                                                   # GOP da copia que esta no banco sai do ajuste
        Q = {int(os.path.basename(f).split('_')[1]) for b in bancos for f in glob.glob('%s/*_%s.bin' % (b, tipo))}; comum = [k for k in np.unique(g).tolist() if any(k <= q < k + 29 for q in Q)]
        k = ~np.isin(g, comum); y, bits, X, w = y[k], bits[k], X[k], w[k]; M = {a: v for a, v in M.items() if a[0] not in comum}; print('fora do ajuste, por estarem no banco:', comum)
    F = E.onehot(X, X)
    with ThreadPoolExecutor(3) as ex: rede = list(ex.map(lambda k: E.ajusta(F, y, w, 32, 6, np.random.default_rng(k)), sementes))
    viv = sum(v for (_, k), v in M.items() if k == 0); mor = sum(v for (_, k), v in M.items() if k == 1); h = -np.log2(1 - mor / (viv + mor)); hb = h / ((bits[y] * w[y]).sum() / w[y].sum())
    def um(f):
        a = np.fromfile(f, np.float32).reshape(-1, nc); d, q = map(int, os.path.basename(f).split('_')[:2])
        return casos(a, np.mean([r(E.onehot(a[:, 4:], X)) for r in rede], 0) + h, hb, d, q) if (a[:, 0] == -1).any() else []
    for b in bancos:
        with ThreadPoolExecutor(3) as ex: C = sum(ex.map(um, sorted(glob.glob('%s/*_%s.bin' % (b, tipo)))), [])
        json.dump(C, open('%s/notas_%s.json' % (b, tipo), 'w')); print('%s %s: %d casos' % (b, tipo, len(C)))


def posto(v, i): return ((v > v[i]).sum() + .5 * ((v == v[i]).sum() - 1)) / (len(v) - 1)


def tipos(b): return [t for t in 'PBI' if os.path.exists('%s/notas_%s.json' % (b, t))]


def mede(bancos):
    for b in bancos:
        for t in tipos(b):
            C = json.load(open('%s/notas_%s.json' % (b, t))); print('\n== %s, %s: %d casos | posto do certo (0 = primeiro, 0,5 = acaso)' % (b, t, len(C)))
            for d in sorted({c['d'] for c in C}):
                P = np.array([[posto(E.tira(np.array(c['morre'])), c['certo']), posto(np.array(c['nota']), c['certo'])] for c in C if c['d'] == d])
                print('  erros a cada %4d bits, %3d casos | ate onde chegou %.2f, evidencia %.2f; diferenca %+.2f +-%.2f | em 1o: %2.0f%%, %2.0f%% | nos 10%% melhores: %2.0f%%, %2.0f%%' % (d, len(P), *P.mean(0), (P[:, 1] - P[:, 0]).mean(), (P[:, 1] - P[:, 0]).std() / len(P) ** .5, *(100 * (P == 0).mean(0)), *(100 * (P <= .1).mean(0))))


ESC = {'a nota do 1o': lambda v: v[0], 'a folga para o 2o': lambda v: v[0] - v[1]}


def elege(c, com, f):
    """(escore da eleicao, se o eleito e o certo) com o certo na lista ou sem ele."""
    n = np.array(c['nota']); i = np.arange(len(n))
    if not com: n = np.delete(n, c['certo']); i = np.delete(i, c['certo'])
    o = np.argsort(-n, kind='stable'); return f(n[o]), i[o[0]] == c['certo']


def limiar(calibra, valida):
    """O limiar sai do banco calibra (o maior escore de um falso eleito, com e sem o certo na lista) e vale no valida."""
    for t in tipos(valida):
        A, B = (json.load(open('%s/notas_%s.json' % (b, t))) for b in (calibra, valida))
        for nome, f in ESC.items():
            L = max(x for c in A for com in (0, 1) for x, ok in [elege(c, com, f)] if not ok)
            print('\n%s, %s: limiar %.1f bits (o maior falso em %d casos de %s)' % (t, nome, L, len(A), calibra))
            for b, K in ((calibra, A), (valida, B)):
                print('  %-22s' % os.path.basename(b), ' | '.join('%d bits: certo %d, falso %d, falso sem o certo %d de %d' % (d, sum(x > L and ok for x, ok in S), sum(x > L and not ok for x, ok in S), sum(x > L for x, _ in Z), len(S)) for d in DIST for S, Z in [([elege(c, 1, f) for c in K if c['d'] == d], [elege(c, 0, f) for c in K if c['d'] == d])]))
        f = ESC['a nota do 1o']; L = max(x for c in B for com in (0, 1) for x, ok in [elege(c, com, f)] if not ok); print('  (o maior falso do %s seria %.1f)' % (valida, L))


def borda(banco, saida, dists, limite=480):
    """O `borda` do reparador.c no 1o caso de cada banco do filme, em metade dos quadros. Nao comeca caso novo depois de `limite` segundos; chamar de novo retoma.

    Com o certo na lista e, so se ele ficou entre os melhores, de novo sem ele: tirar quem ja perdeu nao muda quem ganha."""
    import f11, estraga
    from bisect import bisect_right
    os.makedirs(saida, exist_ok=True); b, ix = f11.buffer(); base = open('patches.txt').read(); t0 = time.time()
    pad = lambda x: [m.start() for m in re.finditer(rb'(?=\0\0[\0-\3])', bytes(x))]
    fs = [os.path.basename(f)[:-4].split('_') for f in glob.glob(banco + '/*.bin')]; qs = {t: sorted({int(q) for _, q, z in fs if z == t})[::2] for t in 'PB'}
    fs = sorted(((d, int(q), t) for d, q, t in fs if int(d) in dists and int(q) in qs[t]), key=lambda x: (x[1] * 7919 % 101, x)); fim_gop = sorted(i for i, *_, idr in ix if idr)
    for z in {min((i for i in fim_gop if i > q), default=len(ix)) - 1 for _, q, _ in fs}:       # mesma nota, cortes do ritmo mais rapidos
        if not os.path.exists('%s/prefixo_%d.txt' % (saida, z)): subprocess.run([sys.executable, 'tools/buscas/prefixo.py', str(z), '%s/prefixo_%d.txt' % (saida, z)], check=True, capture_output=True)
    def um(x):
        d, q, t = x; a0 = '%s/%s_%d_%s' % (saida, d, q, t)
        if os.path.exists(a0 + '.json'): return 'ja'
        if time.time() - t0 > limite: return 'falta'
        a = np.fromfile('%s/%s_%d_%s.bin' % (banco, d, q, t), np.float32).reshape(-1, 4 + len(E.NOMES)); off, tam = ix[q][1:3]; nal = bytes(b[off + 4:off + tam]); falta = estraga.rbsp(nal)[1]
        def lugar(x): r = int(x) >> 3; return r + bisect_right(falta, r), 7 - (int(x) & 7)
        def muda(x):                                                                             # a troca cria ou desfaz um 03 de escape
            o, k = lugar(x); v = bytearray(nal[max(0, o - 3):o + 4]); p = pad(v); v[min(o, 3)] ^= 1 << k; return pad(v) != p
        w = lambda x: '%d %d' % (off + 4 + lugar(x)[0], lugar(x)[1])
        c = a[(a[:, 0] == -1) & (a[:, 1] == 1)]; e = np.concatenate([r[4:4 + int(r[2])] for r in a[(a[:, 0] == -2) & (a[:, 1] == 1)]]); s0 = c[0, 10]; fim = s0 + c[:, 5].max()
        c = c[[not muda(s0 + x) for x in c[:, 2]]]; c = c[np.argsort(c[:, 2])]
        if not c[:, 3].any() or any(muda(x) for x in e if x <= fim): json.dump(None, open(a0 + '.json', 'w')); return 'fora'
        certo = w(s0 + c[c[:, 3] == 1][0, 2]); open(a0 + '.patches', 'w', newline='\n').write(base + ''.join(w(x) + '\n' for x in e if not muda(x)))
        def corre(com):
            open(a0 + '.lista', 'w', newline='\n').write(''.join('%s mb %d\n' % (w(s0 + r[2]), r[9]) for r in c if com or not r[3]))
            r = subprocess.run([os.path.abspath('reparador.exe'), f11.MP4, 'index.txt', a0 + '.patches', 'borda', str(q), a0 + '.lista', a0 + '.txt'], capture_output=True, text=True, errors='replace', env=dict(os.environ, THREADS='4', PREFIXO='%s/prefixo_%d.txt' % (saida, min((i for i in fim_gop if i > q), default=len(ix)) - 1)))
            if r.returncode: raise RuntimeError('%s: codigo %d %s' % (a0, r.returncode, r.stderr[-300:]))
            L = [l for l in open(a0 + '.txt') if l[:1].isdigit()]; return {' '.join(l.split()[:2]): re.search(r'limpo (-|\d+)\S*\s+(MELHOR|EMPATE|DUVIDA|REPROVADO|SEM \w+)', l).groups() for l in L}
        com = corre(1); sem = corre(0) if com[certo][1] in ('MELHOR', 'EMPATE', 'DUVIDA') else {k: v for k, v in com.items() if k != certo}
        json.dump(dict(d=int(d), q=q, t=t, certo=certo, com=com, sem=sem), open(a0 + '.json', 'w'))
        for z in ('.patches', '.lista', '.txt'): os.remove(a0 + z)
        return 'feito'
    with ThreadPoolExecutor(3) as ex: print(dict(collections.Counter(ex.map(um, fs))), 'em %.0f s' % (time.time() - t0))


def resumo_borda(saida, notas):
    R = [r for f in glob.glob(saida + '/*_[PB].json') if (r := json.load(open(f)))]; mel = lambda v: [o for o, z in v.items() if z[1] == 'MELHOR']; olho = lambda v: [o for o, z in v.items() if z[1] in ('MELHOR', 'EMPATE', 'DUVIDA')]
    for t in 'PB':
        N = {(c['d'], c['q']): c for c in json.load(open('%s/notas_%s.json' % (notas, t))) if c['caso'] == 1}; print('\n== %s: o borda e a evidencia nos mesmos casos' % t)
        for d in DIST:
            S = [r for r in R if r['t'] == t and r['d'] == d and (d, r['q']) in N]
            if not S: continue
            P = [(posto(np.array([int(z[0]) if z[0] != '-' else -1 for z in r['com'].values()]), list(r['com']).index(r['certo'])), posto(np.array(N[d, r['q']]['nota']), N[d, r['q']]['certo'])) for r in S]
            print('  erros a cada %4d bits, %2d casos | posto do certo: corrida %.2f, evidencia %.2f | borda MELHOR: certo %d, falso %d; para o olho com o certo %d | sem o certo na lista: MELHOR falso %d | o certo sai %s' % (d, len(S), *np.mean(P, 0), sum(r['certo'] in mel(r['com']) for r in S), sum(any(o != r['certo'] for o in mel(r['com'])) for r in S), sum(r['certo'] in olho(r['com']) for r in S), sum(bool(mel(r['sem'])) for r in S), dict(collections.Counter(r['com'][r['certo']][1] for r in S))))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['roda'] and len(a) >= 4: roda(os.path.abspath(a[1]), a[2], a[3], int(a[4]) if len(a) > 4 else 2, int(a[5]) if len(a) > 5 else 16)
    elif a[:1] == ['roda_idr'] and len(a) >= 4: roda(os.path.abspath(a[1]), a[2], a[3], int(a[4]) if len(a) > 4 else 40, 0, True, int(a[5]) if len(a) > 5 else 150, [int(x) for x in a[6].split(',')] if len(a) > 6 else DIST)
    elif a[:1] == ['nota'] and len(a) >= 4 and a[2] in 'PBI': nota(a[1], a[2], a[3:])
    elif a[:1] == ['mede'] and len(a) >= 2: mede(a[1:])
    elif a[:1] == ['limiar'] and len(a) == 3: limiar(a[1], a[2])
    elif a[:1] == ['borda'] and len(a) in (4, 5): borda(a[1], a[2], [int(x) for x in a[3].split(',')], *map(int, a[4:]))
    elif a[:1] == ['resumo'] and len(a) == 3: resumo_borda(a[1], a[2])
    else: sys.exit(__doc__)
