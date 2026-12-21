"""Busca de 2 bits nos casos do banco de pares: o 1o bit de uma lista, o 2o no estagio seguinte.

Para cada caso de um banco ja rodado com BASE=0 (banco_par.py ... 0):
  - escolhe os 1os bits: a verdade, os K_top falsos de maior corrida e K_rand falsos sorteados entre
    os que correm tanto quanto a verdade (os que a borda nao separa dela);
  - para cada um, aplica o bit numa copia do patches_plantado e roda o `avanco` de 1 bit em
    [pos+1, pos+1+W) do NAL: o 2o bit;
  - registra ate onde o melhor par chega e, se passar de PISO_MB, julga os de cima no `borda`.

A pergunta: o par verdadeiro (que conserta os dois erros plantados e fecha o quadro) se separa dos
pares que partem de um 1o bit falso?

uso (da raiz): python tools/lab/banco_2bits.py <video.mp4> <index.txt> <SPS> <PPS> <banco_dir> <saida_dir> <casos> [K_top K_rand W]
  casos: ex. 102_300,282_300 (pastas do banco_dir); padrao K_top 10, K_rand 10, W 500.
  saida_dir fora do git (ex.: logs/lab/banco_2bits).

Pode parar a qualquer hora e retomar com o MESMO comando: o <saida_dir>/<caso>/res2.json e regravado
depois de cada 1o bit, e o que ja esta nele nao roda de novo. So se perde o bit em andamento. W, o piso
e os bits plantados ficam no arquivo; se mudarem, o script para em vez de misturar (use outra saida_dir).
"""
import json, os, random, re, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
R = caminhos.RAIZ
if len(sys.argv) < 8: sys.exit(__doc__)
MP4, IXF, SPS, PPS, BANCO, OUT = sys.argv[1:7]
CASOS = sys.argv[7].split(',')
K_TOP = int(sys.argv[8]) if len(sys.argv) > 8 else 10
K_RAND = int(sys.argv[9]) if len(sys.argv) > 9 else 10
W = int(sys.argv[10]) if len(sys.argv) > 10 else 500
PISO_MB = 7000      # so julga no borda o estagio 2 que chega perto do fim do quadro
os.makedirs(OUT, exist_ok=True)
ENV = dict(os.environ, SPS=SPS, PPS=PPS)
ENV['PATH'] = r'C:\msys64\ucrt64\bin' + os.pathsep + ENV['PATH']
IX = {i: (o, s) for i, o, s, idr in (tuple(map(int, l.split())) for l in open(IXF))}
EXE = os.path.join(R, 'reparador.exe')


def le_borda(fn):
    cs = []
    for l in open(fn):
        if not l[:1].isdigit():
            continue
        x = l.split()
        m = re.search(r'limpo (-?\d+)/(\d+)', l)
        if not m:
            continue                # SEM EFEITO
        rt = re.search(r'ritmo (ok|duvida|reprova|curto|irmao liso|nao acompanha|sem irmao)', l)
        cs.append(dict(off=int(x[0]), bit=int(x[1]), mb=int(x[3]), cor=int(m.group(1)), tot=int(m.group(2)),
                       v=x[8], ritmo=rt.group(1) if rt else '-'))
    return cs


def roda(args):
    """Roda o reparador; se ele falhar ou for morto, sai sem salvar nada desse bit."""
    p = subprocess.run([EXE, MP4, IXF] + args, capture_output=True, text=True, errors='replace', env=ENV, cwd=R)
    if p.returncode != 0:
        sys.exit('reparador %s saiu com %d; este bit nao foi salvo\n%s' % (args[1], p.returncode, p.stderr[-500:]))
    return p.stdout + p.stderr


def grava(fn, d):
    """Troca atomica: parar no meio da escrita deixa o arquivo anterior inteiro."""
    with open(fn + '.tmp', 'w') as f:
        json.dump(d, f)
        f.flush()
        os.fsync(f.fileno())
    os.replace(fn + '.tmp', fn)


def estagio2(q, pt_base, c, Wd, tag):
    off, sz = IX[q]
    rel = c['off'] - off
    pt = os.path.join(Wd, 'pt_%d_%d.txt' % (c['off'], c['bit']))
    open(pt, 'w', newline='\n').write(open(pt_base).read() + '%d %d\n' % (c['off'], c['bit']))
    av = os.path.join(Wd, 'av_%d_%d.txt' % (c['off'], c['bit']))
    if os.path.exists(av):
        os.remove(av)               # resto de corrida interrompida
    t0 = time.time()
    out = roda([pt, 'avanco', str(q), '1', str(rel + 1), str(min(rel + 1 + W, sz)), av])
    base = re.search(r'base sem flip: macrobloco (-?\d+)', out)
    lista = [l.split() for l in open(av)] if os.path.exists(av) else []
    lista = [(int(x[0]), int(x[1]), int(x[-1])) for x in lista]
    best = max((m for _, _, m in lista), default=None)
    r = dict(tag=tag, off=c['off'], bit=c['bit'], cor1=c['cor'], mb1=c['mb'],
             base2=int(base.group(1)) if base else None, n2=len(lista), best2=best,
             par=None, t=round(time.time() - t0))
    if best is not None:
        topo = sorted(lista, key=lambda t: -t[2])[0]
        r['par'] = [topo[0], topo[1]]
    if best is not None and best >= PISO_MB:
        sel = sorted([t for t in lista if t[2] >= best - 50], key=lambda t: -t[2])[:300]
        sl = os.path.join(Wd, 'sel_%d_%d.txt' % (c['off'], c['bit']))
        open(sl, 'w', newline='\n').write(''.join('%d %d   mb %d\n' % t for t in sel))
        bt = os.path.join(Wd, 'borda_%d_%d.txt' % (c['off'], c['bit']))
        roda([pt, 'borda', str(q), sl, bt])
        b = le_borda(bt) if os.path.exists(bt) else []
        if b:
            r['borda'] = dict(off=b[0]['off'], bit=b[0]['bit'], mb=b[0]['mb'], cor=b[0]['cor'], tot=b[0]['tot'],
                              v=b[0]['v'], ritmo=b[0]['ritmo'])
    r['t'] = round(time.time() - t0)
    return r


for caso in CASOS:
    q = int(caso.split('_')[0])
    res = json.load(open(os.path.join(BANCO, caso, 'res.json')))
    off, sz = IX[q]
    vo, vb = off + res['rel1'], res['bit1']
    v2 = (off + res['rel2'], res['bit2'])
    cs = le_borda(os.path.join(BANCO, caso, 'borda.txt'))
    v = next((c for c in cs if c['off'] == vo and c['bit'] == vb), None)
    if not v:
        print('%s: a verdade nao esta na lista do banco' % caso, flush=True)
        continue
    falsos = [c for c in cs if c is not v]
    top = sorted(falsos, key=lambda c: (-c['cor'], c['off'], c['bit']))[:K_TOP]
    resto = [c for c in falsos if c['cor'] >= v['cor'] and c not in top]
    rnd = random.Random(q)
    sorteio = rnd.sample(resto, min(K_RAND, len(resto)))
    Wd = os.path.join(OUT, caso); os.makedirs(Wd, exist_ok=True)
    pt_base = os.path.join(BANCO, caso, 'patches_plantado.txt')
    par = dict(W=W, piso_mb=PISO_MB, plantado=open(pt_base).read().split())
    fr = os.path.join(Wd, 'res2.json')
    feitos = {}
    if os.path.exists(fr):
        d = json.load(open(fr))
        if d.get('par') != par:
            sys.exit('%s: o res2.json e de outra corrida (%s, agora %s); use outra saida_dir' % (caso, d.get('par'), par))
        feitos = {(r['off'], r['bit']): r for r in d['estagio2']}
    fila = [('VERDADE', v)] + [('top', c) for c in top] + [('sorteio', c) for c in sorteio]
    ja = sum((c['off'], c['bit']) in feitos for _, c in fila)
    if ja:
        print('%-10s retomado: %d de %d ja salvos' % (caso, ja, len(fila)), flush=True)
    for n, (tag, c) in enumerate(fila, 1):
        k = (c['off'], c['bit'])
        if k in feitos:
            continue
        r = feitos[k] = estagio2(q, pt_base, c, Wd, tag)
        grava(fr, dict(caso=caso, par=par, bit2_verdade=v2, competidores=len(resto) + len(top),
                       estagio2=list(feitos.values())))
        print('%-10s %2d/%d %-7s %d %d -> mb %s [%ds] salvo' % (
            caso, n, len(fila), tag, c['off'], c['bit'], r['best2'], r['t']), flush=True)
    rs = [feitos[(c['off'], c['bit'])] for _, c in fila]
    rv = rs[0]
    achou2 = rv['par'] == list(v2)
    fal = [r for r in rs[1:] if r['best2'] is not None]
    bate = sum(1 for r in fal if r['best2'] >= (rv['best2'] or 0))
    print('%-10s verdade: 1o bit corrida %d -> par chega ao mb %s (2o bit %s, o plantado: %s) %s | '
          'falsos: %d testados de %d competidores, melhor mb %s, %d chegam ao mesmo ou mais [%ds]' % (
              caso, v['cor'], rv['best2'], rv['par'], 'sim' if achou2 else 'nao',
              ('borda %s %d/%d %s' % (rv['borda']['v'], rv['borda']['cor'], rv['borda']['tot'], rv['borda']['ritmo'])
               if rv.get('borda') else ''),
              len(rs) - 1, len(resto) + len(top), max((r['best2'] for r in fal), default=None), bate,
              sum(r['t'] for r in rs)), flush=True)
