"""Le os casos do banco de pares (res.json + borda.txt) e resume o que cada juiz fez.

uso (da raiz): python tools/lab/analisa_banco.py <banco_dir>
"""
import json, os, re, sys

if len(sys.argv) < 2: sys.exit(__doc__)
B = sys.argv[1]
NIV = r'(ok|duvida|reprova|curto|irmao liso|nao acompanha|sem irmao)'


def campos(l):
    x = l.split()
    m = re.search(r'limpo (-?\d+)/(\d+)', l)
    rt = re.search(r'ritmo ' + NIV + r'(?: r ([\d.]+))?', l)
    return dict(off=int(x[0]), bit=int(x[1]), mb=int(x[3]), mc=int(x[5]),
                cor=int(m.group(1)) if m else None, tot=int(m.group(2)) if m else None,
                v=x[8], ritmo=rt.group(1) if rt else '-', r=float(rt.group(2)) if rt and rt.group(2) else None)


def fmt(c):
    if not c:
        return '-'
    return '%s %d/%d %s%s' % (c['v'][:4], c['cor'], c['tot'], c['ritmo'], '' if c['r'] is None else ' %.2f' % c['r'])


casos = []
for d in sorted(os.listdir(B), key=lambda s: (int(s.split('_')[0]), s.split('_')[1].zfill(6))):
    rf = os.path.join(B, d, 'res.json')
    if not os.path.exists(rf):
        continue
    r = json.load(open(rf))
    bt = os.path.join(B, d, 'borda.txt')
    cs = [campos(l) for l in open(bt) if l[:1].isdigit()] if os.path.exists(bt) else []
    cab = next((l for l in open(bt) if l.startswith('# borda')), '') if os.path.exists(bt) else ''
    lim = re.search(r'limiar ([\d.]+)', cab)
    v = next((c for c in cs if r['verdade'] and c['off'] == r['verdade']['off'] and c['bit'] == r['verdade']['bit']), None)
    pos = cs.index(v) + 1 if v else None
    top = cs[0] if cs else None
    # o melhor falso que NAO foi vetado pelo ritmo, e o melhor falso de todos
    # SEM EFEITO (limpo -, o bit nao muda a nota) so aparece com BASE=0 e nao corre
    falsos = [c for c in cs if c is not v and c['cor'] is not None]
    f_todos = max(falsos, key=lambda c: c['cor'], default=None)
    f_vivos = max((c for c in falsos if c['ritmo'] != 'reprova'), key=lambda c: c['cor'], default=None)
    vetados_acima = sum(1 for c in falsos if c['ritmo'] == 'reprova' and v and c['cor'] > v['cor'])
    casos.append(dict(caso=d, dist=r['dist'], base=r['base_mb'], n=r['n_av'], v=v, pos=pos, top=top,
                      f_todos=f_todos, f_vivos=f_vivos, vetados_acima=vetados_acima,
                      limiar=float(lim.group(1)) if lim else None))

print('%-11s %5s %5s | %-26s %5s | %-26s | %-26s | vetados acima' % (
    'caso', 'base', 'cands', 'verdade', 'pos', 'falso de maior corrida', 'falso vivo de maior corrida'))
for c in casos:
    print('%-11s %5s %5d | %-26s %5s | %-26s | %-26s | %d' % (
        c['caso'], c['base'], c['n'], fmt(c['v']) if c['v'] else 'fora da lista do avanco',
        c['pos'] or '-', fmt(c['f_todos']), fmt(c['f_vivos']), c['vetados_acima']))

print()
for dist in ('300', '1000', '3000', 'longe'):
    g = [c for c in casos if c['dist'] == dist]
    if not g:
        continue
    fora = sum(1 for c in g if not c['v'])
    sozinha = sum(1 for c in g if c['v'] and c['v']['v'] == 'MELHOR')
    olho = sum(1 for c in g if c['v'] and c['v']['v'] in ('EMPATE', 'DUVIDA'))
    rep = sum(1 for c in g if c['v'] and c['v']['v'] == 'REPROVADO')
    so_borda = sum(1 for c in g if c['v'] and c['f_todos'] and c['v']['cor'] > c['f_todos']['cor'])
    print('distancia %-6s %d casos: verdade MELHOR sozinha %d, no olho %d, REPROVADA %d, fora do avanco %d '
          '| a corrida da verdade passa a de todos os falsos em %d' % (dist, len(g), sozinha, olho, rep, fora, so_borda))
