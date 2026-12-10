"""Banda natural do juiz de ritmo nos P de um video de celular (H.264 CABAC, so I e P).

Mesma regra do C (ritmo_borda + juizes.c): irmaos = os 6 P mais perto no mesmo GOP; o que
acompanha = |log r_pre| minimo nas 960 MBs antes de m, com o irmao gastando >= 0,5 B/MB ali;
mede so com r_pre em [0,8; 1,25], trecho >= 240 MBs e irmao com >= 1 B/MB no trecho.
r = bytes do quadro no trecho / bytes do irmao no mesmo trecho.

uso (da raiz do repo): python tools/lab/banda_p.py <video.mp4> <index.txt> <SPS> <PPS> <saida_dir> [cada_n_gops] [passo]
  saida_dir fora do git (ex.: logs/lab/banda): curvas.json e banda.json. Resultado: docs/LABORATORIO.md.
"""
import json, math, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
R = caminhos.RAIZ
if len(sys.argv) < 6: sys.exit(__doc__)
MP4, IXF, SPS, PPS, OUT = sys.argv[1:6]
CADA = int(sys.argv[6]) if len(sys.argv) > 6 else 6
PASSO = int(sys.argv[7]) if len(sys.argv) > 7 else 1000
os.makedirs(OUT, exist_ok=True)
ENV = dict(os.environ, SPS=SPS, PPS=PPS)
ENV['PATH'] = r'C:\msys64\ucrt64\bin' + os.pathsep + ENV['PATH']
VAZIO = os.path.join(OUT, 'vazio.txt')
open(VAZIO, 'w').close()
IX = [tuple(map(int, l.split())) for l in open(IXF)]
TAM = {i: s for i, o, s, idr in IX}
IDRS = [i for i, o, s, idr in IX if idr]
PRE, LO, HI = 960, 0.8, 1.25


def corta(alvo):
    fim = TAM[alvo]
    r = subprocess.run([os.path.join(R, 'reparador.exe'), MP4, IXF, VAZIO, 'corta', str(alvo),
                        str(5 + PASSO), str(fim), str(PASSO)], capture_output=True, text=True, env=ENV, cwd=R).stdout
    pts = [(int(x[1]), int(x[4])) for x in (l.split() for l in r.splitlines()) if x and x[0] == 'corte']
    if pts and pts[-1][0] != fim:
        r = subprocess.run([os.path.join(R, 'reparador.exe'), MP4, IXF, VAZIO, 'corta', str(alvo),
                            str(fim), str(fim), '1'], capture_output=True, text=True, env=ENV, cwd=R).stdout
        pts += [(int(x[1]), int(x[4])) for x in (l.split() for l in r.splitlines()) if x and x[0] == 'corte']
    return alvo, pts


def inv(c, m):
    if not c or c[-1][1] < m:
        return None
    a = (0, 0)
    for b, mb in c:
        if mb >= m:
            return b if mb == a[1] else a[0] + (b - a[0]) * (m - a[1]) / (mb - a[1])
        a = (b, mb)


def gasto(c, m0, m1):
    a, b = inv(c, m0), inv(c, m1)
    return None if a is None or b is None else b - a


gops = []
for k, g in enumerate(IDRS):
    fim = IDRS[k + 1] if k + 1 < len(IDRS) else len(IX)
    gops.append((g, fim))
escolhidos = gops[::CADA]
cf = os.path.join(OUT, 'curvas.json')
CV = {int(k): v for k, v in json.load(open(cf)).items()} if os.path.exists(cf) else {}
falta = [q for g, h in escolhidos for q in range(g + 1, h) if q not in CV]
with ThreadPoolExecutor(12) as pool:
    for q, pts in pool.map(corta, falta):
        CV[q] = pts
json.dump(CV, open(cf, 'w'))
ruins = [q for q in CV if not CV[q] or CV[q][-1][1] < 8160]
print('GOPs %d, quadros P %d, curvas que nao chegam a 8160: %d' % (len(escolhidos), len(CV), len(ruins)))


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100 * len(v)))]


res = {}
for L in (240, 960):
    v, motivo, baixos = [], {'nao acompanha': 0, 'irmao liso': 0, 'sem irmao': 0}, []
    for g, h in escolhidos:
        ps = [q for q in range(g + 1, h) if q in CV and q not in ruins]
        for q in ps:
            irm = sorted((x for x in ps if x != q), key=lambda x: (abs(x - q), x))[:6]
            for m in range(PRE, 8160 - L + 1, 240):
                a = gasto(CV[q], m - PRE, m)
                melhor = None
                for k in irm:
                    s = gasto(CV[k], m - PRE, m)
                    if a is None or s is None or a <= 0 or s < 0.5 * PRE:
                        continue
                    rp = a / s
                    if melhor is None or abs(math.log(rp)) < abs(math.log(melhor[1])):
                        melhor = (k, rp)
                if melhor is None:
                    motivo['sem irmao'] += 1; continue
                if not (LO <= melhor[1] <= HI):
                    motivo['nao acompanha'] += 1; continue
                e, x = gasto(CV[melhor[0]], m, m + L), gasto(CV[q], m, m + L)
                if e is None or x is None or e < L:
                    motivo['irmao liso'] += 1; continue
                r = x / e
                v.append(r)
                if r < 0.6:
                    baixos.append((q, m, melhor[0], round(r, 3), round(e / L, 2)))
    n = len(v)
    print('\nL %d: %d trechos medidos, sem medida %s' % (L, n, motivo))
    if n:
        print('  min %.2f  p0,1 %.2f  p1 %.2f  p5 %.2f  p50 %.2f  p95 %.2f  p99 %.2f  max %.2f' % (
            min(v), pct(v, 0.1), pct(v, 1), pct(v, 5), pct(v, 50), pct(v, 95), pct(v, 99), max(v)))
        print('  < 0,4: %.2f%%   < 0,5: %.2f%%   < 0,6: %.2f%%' % tuple(100 * sum(x < t for x in v) / n for t in (0.4, 0.5, 0.6)))
        print('  quadros com trecho < 0,6: %d; os 10 mais baixos (quadro, m, irmao, r, B/MB do irmao):' % len({b[0] for b in baixos}))
        for b in sorted(baixos, key=lambda b: b[3])[:10]:
            print('   ', b)
    res[L] = {'n': n, 'motivo': motivo, 'v': v, 'baixos': baixos}
json.dump(res, open(os.path.join(OUT, 'banda.json'), 'w'))
