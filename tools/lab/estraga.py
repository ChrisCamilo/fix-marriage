"""estraga.py -- estraga a copia do imita.py como o filme se estragou, e guarda a resposta.

uso (da raiz): python tools/lab/estraga.py estraga <copia> <saida> [taxa=0.035] [semente=1]
               python tools/lab/estraga.py compara <copia> <saida>

  estraga  um bloco ruim de 16 KB a cada 48 KB (RASTREIO.md, "O dano tem periodo de 48 KB"), com a fase
           sorteada, e nele cada bit trocado com a chance da taxa, sem depender dos outros. Grava em
           <saida>: trocas.txt (offset e bit no imita.mp4, o formato do patches.txt: aplicar de novo
           conserta), blocos.txt (inicio e fim de cada bloco ruim), rbsp/ dos quadros ja estragados e
           lista.txt e lista_idr.txt. bit0, QP e o resto do cabecalho nas listas sao os verdadeiros.
           O imita.mp4 nao muda.
  compara  o estrago imita o do filme? Nos P e B em que o bloco ruim comeca no meio do quadro: quantos se
           leem inteiros e quantos bits depois da entrada a leitura morre, na copia e no filme (com o
           patches.txt), com as regras que os dois codificadores seguem (REGRAS=15).

A saida fica fora do git (logs/lab/...). Plano: docs/planos/fechados/PLANO_DANO_DENSO_LAB.md.
"""
import bisect, os, shutil, subprocess, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, blocos_ruins as BR

FAIXA, RUIM = 49152, 16384


def indice(d): return [tuple(map(int, l.split())) for l in open(d + '/index.txt')]


def rbsp(nal):
    """O RBSP e onde, nele, faltam os 03 de escape: o byte r do RBSP e o byte r + bisect_right(faltam, r) do NAL."""
    p = []; faltam = []; i = 0
    while (k := nal.find(b'\0\0\3', i)) >= 0: p.append(nal[i:k + 2]); i = k + 3; faltam.append(i - len(faltam) - 1)
    return b''.join(p) + nal[i:], faltam


def estraga(copia, saida, taxa, semente):
    os.makedirs(saida + '/rbsp', exist_ok=True); rng = np.random.default_rng(semente); ix = indice(copia)
    d = np.fromfile(copia + '/imita.mp4', np.uint8); a, z = ix[0][1], max(o + s for _, o, s, _ in ix); fase = int(rng.integers(FAIXA)); blocos = []; trocas = []
    for k in range(a - FAIXA + (fase - a) % FAIXA, z, FAIXA):
        u, v = max(a, k), min(z, k + RUIM)
        if u >= v: continue
        m = rng.random((v - u, 8)) < taxa; d[u:v] ^= (m << np.arange(8)).sum(1).astype(np.uint8); blocos.append((u, v))
        q, b = np.nonzero(m); trocas += zip((q + u).tolist(), b.tolist())
    b = d.tobytes()
    for nome, t in (('trocas.txt', trocas), ('blocos.txt', blocos)): open(saida + '/' + nome, 'w', newline='\n').write(''.join('%d %d\n' % x for x in t))
    for nome in ('lista.txt', 'lista_idr.txt'):
        L = []
        for l in open(copia + '/' + nome):
            x = l.split(); _, o, s, _ = ix[int(x[0])]; x[1] = '%s/rbsp/%s.rbsp' % (saida, x[0]); open(x[1], 'wb').write(rbsp(b[o + 4:o + s])[0]); L.append(' '.join(x))
        open(saida + '/' + nome, 'w', newline='\n').write('\n'.join(L) + '\n')
    print('fase %d, %d blocos ruins, %d trocas: %.2f%% dos bits deles, %.2f%% do arquivo' % (fase, len(blocos), len(trocas), 100 * len(trocas) / 8 / sum(v - u for u, v in blocos), 100 * len(trocas) / 8 / (z - a)))


def leitura(lista):
    o = subprocess.run([os.path.abspath('leitor_pb.exe'), 'confere', lista], capture_output=True, text=True, env=dict(os.environ, HABITO='1', REGRAS='15')).stdout
    return {int(l.split()[0]): list(map(int, l.split())) for l in o.splitlines()}


def compara(copia, saida):
    b = bytearray(open(copia + '/imita.mp4', 'rb').read())
    for l in open(saida + '/trocas.txt'): o, k = map(int, l.split()); b[o] ^= 1 << k
    B = [tuple(map(int, l.split())) for l in open(saida + '/blocos.txt')]; ini = [u for u, _ in B]
    def trechos(x, y):
        i = max(0, bisect.bisect_right(ini, x) - 1); return [(max(x, u), min(y, v)) for u, v in B[i:i + (y - x) // FAIXA + 3] if max(x, u) < min(y, v)]
    fb, fx = f11.buffer(); d = saida + '/filme'; subprocess.run([sys.executable, os.path.join(caminhos.TOOLS, 'lab', 'guia_pb.py'), 'lista', d], check=True, capture_output=True)
    for nome, buf, ix, tr, lista in (('copia', b, indice(copia), trechos, saida + '/lista.txt'), ('filme', fb, fx, BR.trechos, d + '/lista.txt')):
        R = leitura(lista); dist = {0: [], 1: []}; inteiros = fora = fora_ok = n = 0
        for i, o, s, _ in ix:
            if i not in R: continue
            t = tr(o, o + s); r = R[i]
            if not t: fora += 1; fora_ok += r[2] == 8160; continue
            if t[0][0] < o + 300 or t[0][1] - t[0][0] < 300: continue
            n += 1; inteiros += r[2] == 8160
            if r[2] < 8160: m, e = rbsp(bytes(buf[o + 4:o + s])); k = min(r[3] >> 3, len(m) - 1); dist[r[1]].append(8 * (o + 4 + k + bisect.bisect_right(e, k) - t[0][0]))
        print('%s: sem bloco ruim %d quadros, %d leem tudo; com o bloco a partir do meio %d, %d leem tudo' % (nome, fora, fora_ok, n, inteiros))
        for t in (0, 1): v = np.array(dist[t]); print('   %s: a leitura morre a %s bits da entrada (p10, p25, p50, p75, p90 de %d); antes dela em %d' % ('PB'[t], np.percentile(v, [10, 25, 50, 75, 90]).astype(int).tolist(), len(v), (v < 0).sum()))
    shutil.rmtree(d)


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['estraga'] and len(a) >= 3: estraga(a[1], a[2], float(a[3]) if len(a) > 3 else .035, int(a[4]) if len(a) > 4 else 1)
    elif a[:1] == ['compara'] and len(a) == 3: compara(a[1], a[2])
    else: sys.exit(__doc__)
