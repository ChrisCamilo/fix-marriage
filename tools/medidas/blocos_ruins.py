"""blocos_ruins.py -- quais bytes do MP4 estao em bloco danificado, e quais estao limpos.

O dano nao e uma mancha imprevisivel: o arquivo se divide em faixas de 49.152 bytes (48 KB) e, em
cada faixa, o mesmo bloco de 16 KB esta danificado (2-5% dos bits) e o resto esta limpo. A posicao
do bloco na faixa muda uma vez, e ha dois trechos do arquivo sem dano nenhum. Medido em 2026-12-23
(docs/RASTREIO.md, "O dano tem periodo de 48 KB").

Uso (da raiz):
    python tools/medidas/blocos_ruins.py confere <mapa>   refaz as provas; mapa = saida do modo mapa
                                                          do reparador, medida com o patches.txt de hoje
    python tools/medidas/blocos_ruins.py quadro 2304 13   os trechos ruins de cada quadro, em byte do
                                                          NAL (0 = byte do cabecalho; o mesmo do
                                                          reparador)
    python tools/medidas/blocos_ruins.py lista [n]        os n quadros (padrao 40) com menos bytes
                                                          ruins, fora os que nao tem nenhum

Limites: ha excecoes. Uns 30 blocos fora do padrao tem troca provada, e uns 30 quadros se leem
inteiros por cima de um bloco que devia ser ruim. Fora de bloco ruim quer dizer "quase certamente
limpo", nao "provado". So le arquivos; nunca escreve.
"""
import bisect, math, os, random, sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos

FAIXA = 49152
# (inicio, fim, fase do bloco ruim na faixa, tamanho), em bytes do MP4. De 75.501.568 a 77.463.552 e
# de 111.230.976 ao fim nao ha dano. No 2o trecho sao dois blocos seguidos de 16 KB em cada faixa.
REGIOES = [(0, 75501568, 36864, 16384), (77463552, 81641472, 4096, 32768), (81641472, 111230976, 4096, 16384)]


def trechos(a, b):
    """Os trechos de [a, b) do MP4 que caem em bloco ruim: lista de (inicio, fim), fim exclusivo."""
    r = []
    for ini, fim, fase, tam in REGIOES:
        x, y = max(a, ini), min(b, fim)
        if x >= y: continue
        k = fase + (x - fase) // FAIXA * FAIXA
        while k < y:
            u, v = max(x, k), min(y, k + tam)
            if u < v: r.append((u, v))
            k += FAIXA
    return r


def ruins(a, b):
    """Quantos bytes de [a, b) do MP4 caem em bloco ruim."""
    return sum(v - u for u, v in trechos(a, b))


def indice():
    """O index.txt: lista de (quadro, offset, tamanho, idr)."""
    return [tuple(map(int, l.split()[:4])) for l in open(os.path.join(caminhos.RAIZ, 'index.txt')) if l.strip()]


def trocados():
    """Os bytes do MP4 com troca de pe no patches.txt (par repetido se cancela), em ordem."""
    p = Counter(tuple(map(int, l.split()[:2])) for l in open(os.path.join(caminhos.RAIZ, 'patches.txt')) if l[:1].isdigit())
    return sorted({o for (o, _), n in p.items() if n % 2})


def confere(mapa):
    """Refaz as tres provas: o periodo, as bordas dos blocos e a previsao de quem se le inteiro."""
    ix, tr = indice(), trocados()
    # 1. periodo: o comeco (9 bytes, conteudo conhecido) de cada quadro tem troca ou nao
    x = [bisect.bisect_left(tr, o + 9) > bisect.bisect_left(tr, o) for _, o, _, _ in ix]; m = sum(x) / len(x)

    def forca(t, x):
        c = sum((v - m) * math.cos(2 * math.pi * (q[1] % t) / t) for q, v in zip(ix, x))
        s = sum((v - m) * math.sin(2 * math.pi * (q[1] % t) / t) for q, v in zip(ix, x))
        return (c * c + s * s) / (len(x) * m * (1 - m) / 2)
    e = x[:]; random.seed(1); random.shuffle(e)
    print('periodo de %d bytes: forca %.0f; com os mesmos dados embaralhados %.1f; 16.384: %.1f; 65.536: %.1f' % (FAIXA, forca(FAIXA, x), forca(FAIXA, e), forca(16384, x), forca(65536, x)))
    # 2. bordas: as trocas em volta da entrada e da saida de todos os blocos, em passos de 64 bytes
    d = sum(ruins(o, o + 1) for o in tr); print('bytes trocados: %d dentro de bloco ruim, %d fora' % (d, len(tr) - d))
    for ini, fim, fase, tam in REGIOES:
        f = Counter((o - fase) % FAIXA for o in tr if ini <= o < fim); h = lambda a: sum(f[k % FAIXA] for k in range(a, a + 64))
        print('  %.1f-%.1f MB: 256 bytes antes da entrada %s, depois %s | antes da saida %s, depois %s' % (ini / 1e6, fim / 1e6, *[[h(a + k) for k in range(z, z + 256, 64)] for a, z in ((0, -256), (0, 0), (tam, -256), (tam, 0))]))
    # 3. previsao: quem nao encosta em bloco ruim se le inteiro
    mb = {int(p[0]): int(p[2]) for p in (l.split() for l in open(mapa)) if len(p) > 2 and p[0].isdigit()}; c = Counter()
    for q, o, s, idr in ix:
        if q in mb: c['IDR' if idr and q != 1595 else 'P/B', ruins(o, o + s) > 0, mb[q] == 8160] += 1
    for t in ('IDR', 'P/B'):
        print('%s fora de bloco ruim: %d inteiros, %d quebrados | dentro: %d inteiros, %d quebrados' % (t, c[t, False, True], c[t, False, False], c[t, True, True], c[t, True, False]))
    print('bytes de quadro em bloco ruim: %.1f%%' % (100 * sum(ruins(o, o + s) for _, o, s, _ in ix) / sum(s for _, _, s, _ in ix)))


def linha(q, o, s, idr):
    """Uma linha com os trechos ruins do quadro, em byte do NAL (os 4 bytes do prefixo ficam negativos)."""
    t = trechos(o, o + s); print('%5d %s %7d bytes, ruins %6d (%3.0f%%): %s' % (q, 'I' if idr else ' ', s, ruins(o, o + s), 100 * ruins(o, o + s) / s, ' '.join('%d-%d' % (u - o - 4, v - o - 5) for u, v in t) or 'nenhum'))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['confere'] and len(a) == 2: confere(a[1])
    elif a[:1] == ['quadro'] and len(a) > 1:
        ix = indice()
        for q in a[1:]: linha(*ix[int(q)])
    elif a[:1] == ['lista']:
        for r in sorted((r for r in indice() if ruins(r[1], r[1] + r[2])), key=lambda r: ruins(r[1], r[1] + r[2]))[:int(a[1]) if len(a) > 1 else 40]: linha(*r)
    else: sys.exit(__doc__)
