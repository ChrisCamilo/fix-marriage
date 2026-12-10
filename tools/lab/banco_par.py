"""Banco de pares de erros num video de laboratorio: a verdade e o 2o erro a uma distancia controlada.

Para cada caso (quadro P integro, distancia em bytes ou 'longe' = 25% do NAL):
  - planta o bit 1 (a verdade, a 40% do NAL) e o bit 2 (que fica) num patches de copia;
  - roda o `avanco` 1 bit em [b1-600, b1+300), sem pisos;
  - roda o `borda` (com o juiz de ritmo) sobre a lista;
  - registra se a verdade passou da base, a posicao dela, o veredito, a corrida, o ritmo e a folga.

uso (da raiz do repo): python tools/lab/banco_par.py <video.mp4> <index.txt> <SPS> <PPS> <saida_dir> <quadros> <distancias> [base]
  quadros: lista separada por virgula; distancias: ex. 300,1000,3000,longe
  saida_dir fora do git (ex.: logs/lab/banco); o resumo e o tools/lab/analisa_banco.py.
  base: passa BASE=<base> ao avanco; 0 grava todo candidato, inclusive quem para antes da base
  (armadilha 70). A base medida sai do log do mesmo jeito.
"""
import json, os, random, re, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
R = caminhos.RAIZ
if len(sys.argv) < 6: sys.exit(__doc__)
MP4, IXF, SPS, PPS, OUT = sys.argv[1:6]
QS = [int(x) for x in sys.argv[6].split(',')]
DS = sys.argv[7].split(',')
BASE = sys.argv[8] if len(sys.argv) > 8 else None
os.makedirs(OUT, exist_ok=True)
ENV = dict(os.environ, SPS=SPS, PPS=PPS)
ENV['PATH'] = r'C:\msys64\ucrt64\bin' + os.pathsep + ENV['PATH']
IX = {i: (o, s) for i, o, s, idr in (tuple(map(int, l.split())) for l in open(IXF))}
EXE = os.path.join(R, 'reparador.exe')


def roda(q, dist):
    off, sz = IX[q]
    rnd = random.Random(q * 1000 + (0 if dist == 'longe' else int(dist)))
    rel1 = int(sz * 0.4)
    rel2 = rel1 + (int(sz * 0.25) if dist == 'longe' else int(dist))
    b1, b2 = rnd.randrange(8), rnd.randrange(8)
    W = os.path.join(OUT, '%d_%s' % (q, dist)); os.makedirs(W, exist_ok=True)
    pt = os.path.join(W, 'patches_plantado.txt')
    open(pt, 'w', newline='\n').write('%d %d\n%d %d\n' % (off + rel2, b2, off + rel1, b1))
    t0 = time.time()
    av = os.path.join(W, 'av.txt')
    lg = subprocess.run([EXE, MP4, IXF, pt, 'avanco', str(q), '1', str(rel1 - 600), str(rel1 + 300), av],
                        capture_output=True, text=True, errors='replace', cwd=R,
                        env=dict(ENV, BASE=BASE) if BASE is not None else ENV)
    open(os.path.join(W, 'av.log'), 'w').write(lg.stdout + lg.stderr)
    base = (re.search(r'base medida: macrobloco (\d+)', lg.stdout + lg.stderr)
            or re.search(r'base sem flip: macrobloco (\d+)', lg.stdout + lg.stderr))
    base = int(base.group(1)) if base else None
    lista = [l.split() for l in open(av)] if os.path.exists(av) else []
    verdade_av = next((int(x[-1]) for x in lista if int(x[0]) == off + rel1 and int(x[1]) == b1), None)
    res = dict(q=q, dist=dist, rel1=rel1, rel2=rel2, bit1=b1, bit2=b2, base_mb=base, n_av=len(lista),
               verdade_mb=verdade_av, t_av=round(time.time() - t0))
    if lista:
        t1 = time.time()
        bt = os.path.join(W, 'borda.txt')
        lb = subprocess.run([EXE, MP4, IXF, pt, 'borda', str(q), av, bt], capture_output=True, text=True,
                            errors='replace', env=ENV, cwd=R)
        open(os.path.join(W, 'borda.log'), 'w').write(lb.stdout + lb.stderr)
        res['t_borda'] = round(time.time() - t1)
        linhas = [l for l in open(bt) if l[:1].isdigit()] if os.path.exists(bt) else []
        cab = [l for l in open(bt) if l.startswith('# ritmo')] if os.path.exists(bt) else []
        res['ritmo_resumo'] = cab[0].strip() if cab else None

        def campos(l):
            x = l.split()
            m = re.search(r'limpo (-?\d+)/(\d+)', l)
            rt = re.search(r'ritmo (ok|duvida|reprova|curto|irmao liso|nao acompanha|sem irmao)(?: r ([\d.]+))?', l)
            return dict(off=int(x[0]), bit=int(x[1]), mb=int(x[3]), corrida=int(m.group(1)) if m else None,
                        veredito=x[8] if len(x) > 8 else None,
                        ritmo=rt.group(1) if rt else None,
                        r=float(rt.group(2)) if rt and rt.group(2) else None)
        cs = [campos(l) for l in linhas]
        pos = next((k for k, c in enumerate(cs) if c['off'] == off + rel1 and c['bit'] == b1), None)
        res['verdade_pos'] = None if pos is None else pos + 1
        res['verdade'] = None if pos is None else cs[pos]
        res['primeiro'] = cs[0] if cs else None
        outros = [c['corrida'] for k, c in enumerate(cs) if k != pos and c['corrida'] is not None]
        res['melhor_outro_corrida'] = max(outros) if outros else None
        res['n_melhor'] = sum(c['veredito'] in ('MELHOR', 'EMPATE', 'DUVIDA') for c in cs)
    json.dump(res, open(os.path.join(W, 'res.json'), 'w'))
    return res


for q in QS:
    for d in DS:
        r = roda(q, d)
        v = r.get('verdade') or {}
        print('%5d %-6s base %s  av %4d  verdade: mb %s pos %s %s corrida %s ritmo %s r %s | outro max %s | melhor(es) %s [%ss+%ss]' % (
            q, d, r['base_mb'], r['n_av'], r['verdade_mb'], r.get('verdade_pos'), v.get('veredito'), v.get('corrida'),
            v.get('ritmo'), v.get('r'), r.get('melhor_outro_corrida'), r.get('n_melhor'), r['t_av'], r.get('t_borda')),
            flush=True)
