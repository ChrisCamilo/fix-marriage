"""confere_feixe.py -- a busca bloco a bloco (tools/lab/feixe.py) continua dando as mesmas leituras e as mesmas notas?

uso (da raiz): python tools/testes/confere_feixe.py            confere contra data/regression/feixe.txt
               python tools/testes/confere_feixe.py --grava    regrava a referencia: so quando a saida DEVE mudar

Quatro provas:
  notas    em cada caso, todas as leituras com ate 2 trocas: trocas, bits lidos e nota, byte a byte (SHA-256)
  partes   o mesmo caso repartido em 3 processos: cada leitura tem de ter a mesma nota, seja qual for a que veio antes.
           Nao depende da referencia. E o que faltava em 2026-12-30, quando uma leitura estragava as seguintes e 15% das
           notas do bloco 118 sairam erradas
  peneira  com 3 trocas: o que passa na peneira tem a mesma nota de quem nao passou por ela, e as 60 melhores passam todas
  passo    um bloco inteiro da busca: as hipoteses que ficam, com somas e indicio

Precisa das redes e das buscas de logs/lab/feixe13/, que so existem na maquina (vem de imagem da familia): sem elas, avisa e
sai com 0. Na referencia so ha codigos SHA-256. As notas dependem do processador (-march=native): noutra maquina, regravar com
a versao anterior do programa antes de comparar. Leva uns 5 s.
"""
import contextlib, hashlib, io, os, sys, types
from concurrent.futures import ThreadPoolExecutor
import numpy as np
RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, os.path.join(RAIZ, 'tools', 'lab')); os.chdir(RAIZ)
REF = os.path.join('data', 'regression', 'feixe.txt'); BUSCA = 'olho111b'
FILEIRA54 = [(57, 0), (72, 30), (79, 5), (86, 0), (93, 40), (100, 12), (109, 3), (118, 0), (118, 4), (118, 8), (118, 12), (118, 16), (119, 20)]    # (bloco, hipotese)
BOAS = [(50, 48, 1), (51, 70, 2), (52, 47, 0), (53, 49, 2)]              # (fileira, 1o bloco da janela, qual dos 3)
PARTES = [3, 7, 8, 9, 10, 11]                                            # quais casos da fileira 54 se repartem
PENEIRA = (0, 9)                                                         # e quais a prova da peneira usa: tem de sobrar leitura fora
PASSOS = (79, 101)


def ordem(y):
    """As leituras em ordem de trocas, para comparar saidas feitas em ordens diferentes."""
    return y[np.lexsort([y['t'][:, i] for i in range(4, -1, -1)])]


def codigo(y): return hashlib.sha256(ordem(y).tobytes()).hexdigest()[:24]


def mede(F):
    """Roda tudo. Devolve ({caso: codigo}, [falhas da prova das partes])."""
    fita, exe = F.Fita(), F.compila(); m = np.load(os.path.join(F.PASTA, 'moldes.npz')); M = {(int(r), int(c)): g for (r, c), g in zip(m['rc'], m['G'])}
    d = F.abre(BUSCA); base = F.troca(fita.rbsp, [F.INI + x for x in d['partida']]); pos = F.comecos(exe, fita, fita.rbsp, 54*120); casos = []
    for c, i in FILEIRA54:
        B = d['etapas'][c - F.COLUNA]; i = min(i, len(B) - 1); x = B[i]; j = (c - F.COLUNA) % 3
        casos.append(('54/%d hipotese %d' % (c, i), (F.troca(base, x[2]), 54, c - j, j, x[1], M[54, c - j], 2)))
    casos += [('%d/%d sem dano' % (r, c + j), (fita.rbsp, r, c, j, pos[r*120 + c + j], M[r, c], 2)) for r, c, j in BOAS]
    faz = lambda k, p=(0, 1): F.le_bloco(exe, fita, *casos[k][1], 't%d' % k, None, p)[0]
    with ThreadPoolExecutor(6) as ex:
        inteiros = list(ex.map(faz, range(len(casos)))); partes = {k: [ex.submit(faz, k, (p, 3)) for p in range(3)] for k in PARTES}
        tres = {(k, q): F.le_com_tres(ex, 't3%d' % k, q, exe, fita, *casos[k][1][:-1])[0] for k in PENEIRA for q in (0, 10)}
    r = {n: '%d %s' % (len(y), codigo(y)) for (n, _), y in zip(casos, inteiros)}; ruins = []
    for k in PENEIRA:
        a, b = tres[k, 0], tres[k, 10]; v = a['z'] + (a['t'] >= 0).sum(1)*F.PRECO; n = {x.tobytes() for x in b}; todas = {x.tobytes() for x in a}
        r[casos[k][0] + ', 3 trocas'] = '%d %s' % (len(b), codigo(b)); perde = sum(a[i].tobytes() not in n for i in np.argsort(-v)[:60])
        if perde or n - todas or len(b) >= len(a): ruins.append('%s: a peneira perde %d das 60 melhores, muda %d notas e deixa passar %d de %d' % (casos[k][0], perde, len(n - todas), len(b), len(a)))
    for k, f in partes.items():
        a, b = ordem(inteiros[k]), ordem(np.concatenate([x.result() for x in f]))
        dif = int((a['z'] != b['z']).sum()) if len(a) == len(b) and (a['t'] == b['t']).all() else -1
        if dif: ruins.append('%s: %s' % (casos[k][0], '%d de %d notas mudam com a ordem' % (dif, len(a)) if dif > 0 else 'as partes nao somam o todo'))
    op = types.SimpleNamespace(fita=fita, exe=exe, vagas=60, processos=8, tres=0, indicio='brilho', peso=1., peneira=0); nome = 'teste%d' % os.getpid()
    try:
        for c in PASSOS:
            e = F.abre(BUSCA); e['etapas'] = e['etapas'][:c - F.COLUNA + 1]
            with contextlib.redirect_stdout(io.StringIO()): F.avanca(nome, e, 1, op)
            n = e['etapas'][-1]; s = repr([(round(x[0], 4), x[1], x[2], [round(z, 1) for z in x[3]], x[4], round(e['indicio'][x[2]], 4)) for x in n])
            r['passo %d' % c] = '%d %s' % (len(n), hashlib.sha256(s.encode()).hexdigest()[:24])
    finally:
        if os.path.exists(F.caminho(nome)): os.remove(F.caminho(nome))
    return r, ruins


def main():
    try: import feixe as F
    except ImportError as e: print('[-] nao da para testar aqui: %s' % e); return 0
    if not all(os.path.exists(os.path.join(F.PASTA, x)) for x in ('redes.bin', 'moldes.npz', BUSCA + '.pkl')): print('[-] sem logs/lab/feixe13/: a busca bloco a bloco nao se testa nesta maquina'); return 0
    os.makedirs(os.path.join(F.PASTA, 'tmp'), exist_ok=True); r, ruins = mede(F)
    if '--grava' in sys.argv:
        if ruins: print('\n'.join(ruins)); print('[!] nao gravo: a nota depende da ordem das leituras'); return 1
        open(REF, 'w', encoding='utf-8', newline='\n').write(''.join('%s: %s\n' % x for x in r.items())); print('[+] gravados %d casos em %s' % (len(r), REF)); return 0
    ref = dict(l.rstrip('\n').split(': ', 1) for l in open(REF, encoding='utf-8')); mal = [n for n in {**ref, **r} if ref.get(n) != r.get(n)]
    for n in mal: print('  %-22s MUDOU: era %s, saiu %s' % (n, ref.get(n), r.get(n)))
    for x in ruins: print('  %s' % x)
    print('[!] a busca mudou' if mal or ruins else '[+] os %d casos iguais a referencia, e as notas nao dependem da ordem' % len(r)); return 1 if mal or ruins else 0


if __name__ == '__main__': sys.exit(main())
