"""inicio_ctts.py -- os 31 primeiros bits do cabecalho de todo P e B, pelo que o ctts obriga.

O ctts (ordem de exibicao, em bytes limpos do moov) diz de cada quadro o tipo, o frame_num e o POC; o tipo diz o
nal_ref_idc (2 no P, 0 no B, sem excecao nos quadros que se leem inteiros). Com first_mb 0 e pps 0, isso fixa os 31
primeiros bits do NAL: 8 do byte NAL, 1 + 5 + 1 e os 16 do frame_num e do POC. Nao usa nenhum campo do proprio
cabecalho, entao nao cai na armadilha 63 (dois campos que discordam). Testemunha independente: o sdtp do moov (byte
1.228 + quadro), que diz se outro quadro depende dele: 8 no B, 0 no P e no IDR.
O resto do cabecalho (n0, n1, QP) NAO sai daqui: os irmaos erram demais para provar (docs/RASTREIO.md, 2026-12-30).

Uso (da raiz): python tools/cabecalho/inicio_ctts.py              controles e desvios, com o patches.txt aplicado;
                                                                 sai com 0 se nenhum quadro desvia
               python tools/cabecalho/inicio_ctts.py <saida.txt>  grava tambem os desvios: `offset bit # quadro`
So le. Desvio que ja e linha do patches.txt sai marcado LINHA: ali o conserto e tirar a linha, nao por outra."""
import collections, os, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, cabecalho_slice as CS
from varre_irmaos import ue
SDTP, SDTP_LIMPO = 1228, 2868                         # 1o byte da tabela; do quadro 2.868 em diante ela esta em bytes limpos


def previsto(e):
    """Os 31 bits, de (slice_type, frame_num, poc) do esperado_por_ctts."""
    return ('01000001' if e[0] == 5 else '00000001') + ue(0) + ue(e[0]) + ue(0) + format(e[1] % 256, '08b') + format(e[2] % 256, '08b')


def bits31(b, o): return ''.join(format(x, '08b') for x in b[o:o + 4])[:31]


def main():
    os.chdir(caminhos.RAIZ); d, ix = f11.buffer(); cru = open('original.mp4', 'rb').read()
    esp = CS.esperado_por_ctts(d, [o for _, o, _, _ in ix]); PB = [t for t in range(len(ix)) if esp[t][0] != 7]
    ok = lambda t: (cru[SDTP + t] >> 3 & 1) == (esp[t][0] == 6)
    print('sdtp e ctts concordam: %d de %d na parte limpa, %d de %d na danificada' % (
        sum(ok(t) for t in range(SDTP_LIMPO, len(ix))), len(ix) - SDTP_LIMPO, sum(ok(t) for t in range(SDTP_LIMPO)), SDTP_LIMPO))
    print('arquivo cru igual ao previsto: %d de %d quadros P e B' % (sum(bits31(cru, ix[t][1] + 4) == previsto(esp[t]) for t in PB), len(PB)))
    n = collections.Counter(tuple(map(int, l.split()[:2])) for l in open('patches.txt')); D = []
    for t in PB:
        o = ix[t][1] + 4
        D += [(o + i // 8, 7 - i % 8, t) for i, (a, b) in enumerate(zip(bits31(d, o), previsto(esp[t]))) if a != b]
    print('com o patches.txt: %d desvios em %d quadros' % (len(D), len({t for _, _, t in D})))
    if len(sys.argv) > 1:
        with open(sys.argv[1], 'w', newline='\n') as f: f.writelines('%d %d # quadro %d%s\n' % (o, b, t, ' LINHA' if n[o, b] % 2 else '') for o, b, t in D)
    return len(D) > 0


if __name__ == '__main__': sys.exit(main())
