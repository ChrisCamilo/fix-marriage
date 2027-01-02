"""busca_idr.py -- a busca bloco a bloco no comeco ruim de um IDR, so com as trocas que a memoria permite, com o juiz de simbolos e a rede de IDR.

uso (da raiz): python tools/lab/busca_idr.py 2304 <nome> <segundos> <vagas> <folga>        retoma de <nome>; se nao existe, comeca no 1o MB da cena
               python tools/lab/busca_idr.py controle <idr bom> <semente> <MB> <segundos> <vagas> <folga>
                     erros plantados num IDR de comeco limpo, com a chance de cada bit do 2304; parte do MB dado, e diz em que lugar fica a certa
               python tools/lab/busca_idr.py guarda 2304 <nome> <MB> <saida.txt>            as trocas da 1a leitura depois daquele MB

Uma leitura e (nota, bit, trocas, fins): a nota em nats contra o acaso (ganho da rede menos o preco das trocas), o bit do RBSP onde ela para, as
trocas e o bit onde acaba cada MB. Cada passo le o MB seguinte de todas, e ficam as <vagas> melhores, ate <folga> abaixo da 1a. Diferente do
busca_chave.py, o modelo aprende no caminho: cada lote anda junto enquanto as leituras dele concordam, e so depois disso deixa de aprender.

E HIPOTESE o que sai daqui. A prova seria a leitura passar do fim do trecho ruim e o resto limpo do quadro se ler inteiro.
Parar quando a nota deixa de subir: EMBARALHA=<semente> troca de lugar os bits suspeitos do bit atual em diante (dentro de cada mil
bits), e o que a busca acha assim e acaso. Comparar sempre com a mesma TAXA e as mesmas vagas: o preco das trocas muda a nota.

No ambiente: PROC processos (16; ~70 MB cada), TETO e TETO_J leituras e escolhidas por hipotese (1500 e 600), MUITAS=MB:vagas,... vagas so desses MBs,
TAXA=de:ate:x a fracao trocada das celulas no estado que falha, nesses bits, no lugar da media da pagina (medir antes, so com o que se le).
Um MB com desenho leva de 10 s a 5 min, e o tempo so se olha entre um MB e outro. Precisa dos pesos (treina_idr.py) e do gcc. Tudo em logs/lab/juiz_idr/.
"""
import os, pickle, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [AQUI, os.path.dirname(AQUI)]; import caminhos
sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]
import chave_flash as CF, feixe as F, juiz_idr as J

PASTA = J.PASTA; EXE = os.path.join(PASTA, 'busca_idr.exe'); REDE = os.path.join(PASTA, 'rede_idr.bin'); SAIDAS = os.path.join(PASTA, 'saidas')
MAXT, TARJA, CENA = 40, 622, J.CENA                # trocas por MB; o 1o bit do RBSP que pode mudar; o 1o MB da cena
PROC, TETO, TETO_J = (int(os.environ.get(k, v)) for k, v in (('PROC', 16), ('TETO', 1500), ('TETO_J', 600)))
LIDA = np.dtype([('t', '<i4', MAXT), ('bits', '<i4'), ('g', '<f4'), ('rede', '<f4'), ('custo', '<f4')])      # como o `busca` do simbolos.c grava


def compila(exe, *opcoes):
    """O simbolos.c com os campos de atividade, se o codigo mudou."""
    fontes = [os.path.join(AQUI, f) for f in ('simbolos.c', 'simbolos.h', 'campos_rede.h', 'rede_juiz.h', 'monta_p.h', 'leitor_pb.h', 'leitor_pb_ctx.h', 'guia_ctx.h')]
    if not os.path.exists(exe) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(exe): subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-w', '-DNATIV=12', *opcoes, '-o', exe, fontes[0], '-lm'], check=True)


def chances(q):
    """(chance de troca de cada bit do RBSP do IDR q, fim do trecho ruim), pela chave da memoria."""
    ab = J.bits_do_mp4(q); fim = int(np.argmin(CF.trecho(ab) > 0)); c = np.zeros(len(ab)); c[TARJA:fim] = CF.Chave().chance(ab[TARJA:fim]); return c, fim


def abre(q):
    """(RBSP, bit0, QP) do IDR q, do MP4 com o patches.txt."""
    p = subprocess.run([sys.executable, os.path.join(AQUI, 'guia_idr.py'), 'rbsp', str(q), PASTA], capture_output=True, text=True).stdout.split(); return open(os.path.join(PASTA, '%d.rbsp' % q), 'rb').read(), int(p[0]), int(p[1])


def fins(rb, bit0, qp, ate):
    """O bit onde acaba cada MB lido, como a busca conta (9 adiante do cabecalho)."""
    f = os.path.join(PASTA, 'fins%d.rbsp' % os.getpid()); open(f, 'wb').write(rb); p = subprocess.run([J.EXE, 'mede', J.REFS, f, str(bit0), str(qp), '3', J.PESOS, str(ate)], env=dict(os.environ, FATIA_I='1'), capture_output=True, text=True)
    os.remove(f); return bit0 + 9 + np.cumsum([int(l.split()[1]) for l in p.stdout.split('\n') if len(l.split()) == 3])


class Mesa:
    """O IDR, a chance de cada bit, os professores e os arquivos de uma busca."""
    def __init__(s, q, rb, bit0, qp, chance, nome):
        R = J.professores(); l = sorted((a for a in R if a != q), key=lambda a: -abs(a - q))[-20:]
        s.q, s.rb, s.bit0, s.qp, s.d = q, rb, bit0, qp, os.path.join(PASTA, 'tmp_%s_%d_' % (nome, os.getpid()))
        antes = ';'.join('%s,%d,%d,%d' % (os.path.join(PASTA, '%d.rbsp' % a), R[a]['bit0'], R[a]['qp'], R[a]['ate']) for a in l); n = 8*len(rb); c = np.zeros(n); k = min(n, len(chance)); c[:k] = np.minimum(chance[:k], .95)
        np.where(c > 1e-9, -np.log(np.maximum(c, 1e-12)/(1 - c)), 60.).astype(np.float32).tofile(s.d + 'custo'); (c > .01).astype(np.uint8).tofile(s.d + 'sus')
        s.env = dict(os.environ, FATIA_I='1', ANTES=antes, REDE=REDE, ATIV=os.path.join(PASTA, 'ativ', '%d.f' % q), CUSTOS=s.d + 'custo', GUIA_REDE='1', PESO='1', OMP_NUM_THREADS='1')

    def fim(s):
        for x in ('custo', 'sus'): os.remove(s.d + x)

    def lote(s, V, n, teto, teto_j, pisos, quem):
        """As leituras do MB CENA + n das hipoteses V. O modelo aprende ate onde elas andaram juntas; por isso V vem em ordem de trocas."""
        k, t0, f = 0, V[0][2], V[0][3]
        while k < n and all(v[3][k] == f[k] for v in V):
            a = [t for t in t0 if t < f[k]]
            if any([t for t in v[2] if t < f[k]] != a for v in V): break
            k += 1
        com = [t for t in t0 if k and t < f[k - 1]]; nc = len(com); d = s.d + '%d' % quem; open(d + 'r', 'wb').write(F.troca(s.rb, com))
        np.concatenate([[CENA + k]] + [[len(v[2]) - nc, n - k, int(1000*p/np.log(2)) or 1, *v[2][nc:]] for v, p in zip(V, pisos)]).astype(np.int32).tofile(d + 'e')
        subprocess.run([EXE, 'busca', J.REFS, d + 'r', str(s.bit0), str(s.qp), '3', J.PESOS, d + 'e', d + 'n', s.d + 'sus', '1.3', '8.8', str(teto), str(teto_j)], check=True, env=s.env, stderr=subprocess.DEVNULL)
        x, o, r = open(d + 'n', 'rb').read(), 0, []
        for _ in V: m = int.from_bytes(x[o:o+4], 'little'); r.append(np.frombuffer(x, LIDA, m, o + 4)); o += 4 + m*LIDA.itemsize
        for z in 'ern': os.remove(d + z)
        return r


def anda(m, V, n, vagas, folga):
    """O passo: as melhores leituras do MB CENA + n, e quantas se leram. Guarda so numeros ate escolher: sao milhoes."""
    teto, teto_j = TETO, TETO_J
    if len(V) < 150: teto_j = max(teto_j, vagas); teto = max(teto, 2*vagas)
    o = sorted(range(len(V)), key=lambda i: V[i][2]); Q = [list(x) for x in np.array_split(o, min(len(V), PROC if len(V) < 400 else 3*PROC))]; piso = V[0][0] - folga - 8

    def um(j):
        r = m.lote([V[i] for i in Q[j]], n, teto, teto_j, [V[0][0] - folga - V[i][0] for i in Q[j]], j); k = []
        for i, y in zip(Q[j], r):
            v = V[i][0] + np.log(2)*y['rede'].astype(float) - y['custo']; b = np.nonzero(v > piso)[0]; k += [(float(v[z]), i, y[z].copy()) for z in b[np.argsort(-v[b])[:vagas]]]
        k.sort(key=lambda h: -h[0]); return k[:vagas], sum(map(len, r))
    with ThreadPoolExecutor(PROC) as ex: R = list(ex.map(um, range(len(Q))))
    H = sorted((h for r, _ in R for h in r), key=lambda h: -h[0])[:vagas]; W = []
    for v, i, y in H:
        if v <= H[0][0] - folga: break
        b = V[i][1] + int(y['bits']); W.append((v, b, V[i][2] + tuple(V[i][1] + int(t) for t in y['t'] if t >= 0), V[i][3] + (b,)))
    return W, sum(l for _, l in R)


def busca(q, rb, bit0, qp, c, fim, E, nome, segundos, vagas, folga, err=None, certo=None):
    """Anda do fim de E ate o tempo acabar, gravando a cada MB. err e certo: as trocas plantadas e o fim de cada MB, no controle."""
    os.makedirs(SAIDAS, exist_ok=True); arq = os.path.join(SAIDAS, nome + '.pkl')
    if os.path.exists(arq): E = pickle.load(open(arq, 'rb'))
    if os.environ.get('TAXA'): a, b, t = os.environ['TAXA'].split(':'); c = c.copy(); w = c[int(a):int(b)]; z = w > .05; w[z] *= float(t)/(1 + float(t))/w[z].mean()
    if os.environ.get('EMBARALHA'): k = E[-1][0][1]; c = c.copy(); g = np.random.default_rng(int(os.environ['EMBARALHA']))
    if os.environ.get('EMBARALHA'):
        for i in range(k, fim, 1000): c[i:min(i + 1000, fim)] = g.permutation(c[i:min(i + 1000, fim)])
    muitas = dict(tuple(map(int, z.split(':'))) for z in os.environ.get('MUITAS', '').split(',') if z); m = Mesa(q, rb, bit0, qp, c, nome); t0, fora = time.time(), 0
    try:
        while time.time() - t0 < segundos and E[-1][0][1] < fim:
            n, t1 = len(E[-1][0][3]), time.time(); W, l = anda(m, E[-1], n, muitas.get(CENA + n, vagas), folga)
            if not W: print('nenhuma le o MB', CENA + n); break
            if len(E) > 2: E[-2] = E[-2][:200]
            E.append(W); s = 'MB %d: %5d vivas de %7d, %3.0f s | 1a %.1f, %d trocas, bit %d' % (CENA + n, len(W), l, time.time() - t1, W[0][0], len(W[0][2]), W[0][1])
            if err is not None:
                z = int(certo[CENA + n]); e = tuple(t for t in err if t < z); lugar = next((i + 1 for i, h in enumerate(W) if h[2] == e and h[1] == z), None); fora = 0 if lugar else fora + 1
                s += ' | certa em %s (%d erros), 1a: %d certas, %d inventadas' % (lugar, len(e), len(set(e) & set(W[0][2])), len(set(W[0][2]) - set(e)))
            print(s, flush=True); pickle.dump(E, open(arq + '.n', 'wb')); os.replace(arq + '.n', arq)
            if fora > 5: print('a certa sumiu'); break
    finally: m.fim()


def controle(q, semente, mb, *resto):
    """Planta no IDR bom q, do 1o MB da cena em diante, erros sorteados pelas chances do 2304, e busca a partir do MB mb."""
    c, fim = chances(2304); R = J.professores(); bit0, qp = R[q]['bit0'], R[q]['qp']; rb = open(os.path.join(PASTA, '%d.rbsp' % q), 'rb').read(); f = fins(rb, bit0, qp, min(R[q]['ate'], 1300)); i = int(f[CENA - 1]); c = np.r_[np.zeros(i), c[TARJA:fim]]
    err = [int(x) for x in np.nonzero(np.random.default_rng(semente).random(len(c)) < c)[0]]; z = int(f[mb - 1]); E = [[(0., z, tuple(t for t in err if t < z), tuple(int(x) for x in f[CENA:mb]))]]
    busca(q, F.troca(rb, err), bit0, qp, c, len(c), E, 'controle_%d_%d_%d' % (q, semente, mb), *resto, err, f)


def guarda(q, nome, mb, saida):
    """Grava as trocas da 1a leitura que acaba no MB mb: offset no MP4, bit, bit do RBSP, MB e chance."""
    c, _ = chances(q); cru = J.bits_do_mp4(q); h = next(V for V in pickle.load(open(os.path.join(SAIDAS, nome + '.pkl'), 'rb')) if len(V[0][3]) == mb - CENA + 1)[0]
    open(saida, 'w', newline='\n').write(''.join('%d %d %d %d %.3f\n' % (cru[t]//8, 7 - cru[t] % 8, t, CENA + np.searchsorted(h[3], t, side='right'), c[t]) for t in h[2])); print('%d trocas, nota %.1f, ate o bit %d' % (len(h[2]), h[0], h[1]))


if __name__ == '__main__':
    os.chdir(caminhos.RAIZ); a = sys.argv[1:]; J.prepara(); compila(EXE, '-DMAXT=%d' % MAXT, '-DLONGO=2000', '-DCARO=80')
    if a[:1] == ['controle'] and len(a) == 7: controle(int(a[1]), int(a[2]), int(a[3]), float(a[4]), int(a[5]), float(a[6]))
    elif a[:1] == ['guarda'] and len(a) == 5: guarda(int(a[1]), a[2], int(a[3]), a[4])
    elif len(a) == 5 and a[0].isdigit():
        q = int(a[0]); c, fim = chances(q); rb, bit0, qp = abre(q); i = int(fins(rb, bit0, qp, CENA)[CENA - 1]); busca(q, rb, bit0, qp, c, fim, [[(0., i, (), ())]], a[1], float(a[2]), int(a[3]), float(a[4]))
    else: sys.exit(__doc__)
