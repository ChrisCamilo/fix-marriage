"""tabelas_audio.py -- os bits trocados nas tabelas do audio (stsc e stsz) no moov, com a prova de cada um.

As duas tabelas caem no bloco ruim de 36.864 a 53.248 do MP4. O stsc diz quantos pacotes ha em cada
chunk; o stsz, o tamanho de cada pacote. O conteudo certo vem de fora delas:
  T  contagem: o stsc remontado inteiro pela contagem de pacotes por chunk (espaco do chunk, stco intacto);
  C  cabecalho do stsz: tamanho da caixa, nome, versao, tamanho fixo 0 e 5.390 entradas;
  A  tamanho: o AAC acaba ali, em bytes limpos (prova 2 do aac_tamanhos.c), em pacotes A seguidos desde o
     comeco ou o fim do chunk -- assim o indice da entrada nao depende de estimativa;
  S  tamanho: unico pacote do chunk sem prova A, e o que falta para a soma exata do chunk;
  N  nas demais entradas, so os bits 11 a 31: zero pela norma (pacote AAC estereo tem no maximo 1.536 bytes).

Uso (da raiz): python tools/arquivo/tabelas_audio.py <saida.txt>     grava a lista, `offset bit` por linha
               python tools/arquivo/tabelas_audio.py --confere       aplica o patches.txt em memoria e compara;
                                                                     sai com 0 se as tabelas estao certas
Le o MP4 cru e a data/medidas/audio_tamanhos.txt. So le: quem mexe no patches.txt e o lote (fm-lote).
"""
import collections, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
os.chdir(caminhos.RAIZ)
STSC, STSZ, N, CHUNKS, STCO_A, STCO_V = 35156, 38148, 5390, 345, 59744, 18529
ruim = lambda o: 36864 <= o < 53248


def certo(d):
    """{byte: (valor certo, mascara dos bits provados, prova)} para as duas tabelas, e as provas por entrada do stsz."""
    u = lambda o: struct.unpack_from('>I', d, o)[0]
    L = [tuple(map(int, l.split())) for l in open('data/medidas/audio_tamanhos.txt') if l[0] != '#']; assert len(L) == N
    ch = collections.defaultdict(list)
    for i, (c, _, _) in enumerate(L): ch[c].append(i)
    prova = ['N'] * N
    for c, v in ch.items():
        T = (u(STCO_V + 4 * (c + 1)) if c < CHUNKS - 1 else len(d)) - u(STCO_A + 4 * c); assert sum(L[i][1] for i in v) == T
        for seq in (v, v[::-1]):
            for i in seq:
                if L[i][2] != 2: break
                prova[i] = 'A'
        f = [i for i in v if prova[i] != 'A']
        if len(f) == 1: prova[f[0]] = 'S'
    e = []
    for c in range(CHUNKS):
        if not e or e[-1][1] != len(ch[c]): e.append((c + 1, len(ch[c]), 1))
    tab = struct.pack('>I4sII', 16 + 12 * len(e), b'stsc', 0, len(e)) + b''.join(struct.pack('>III', *x) for x in e)
    assert STSC + len(tab) == STSZ
    r = {STSC + i: (v, 255, 'T') for i, v in enumerate(tab)}
    r.update({STSZ + i: (v, 255, 'C') for i, v in enumerate(struct.pack('>I4sIII', 20 + 4 * N, b'stsz', 0, 0, N))})
    for i in range(N):
        m = 0xffffffff if prova[i] in 'AS' else 0xfffff800
        for k, (v, w) in enumerate(zip(struct.pack('>I', L[i][1] & m), struct.pack('>I', m))): r[STSZ + 20 + 4 * i + k] = (v, w, prova[i])
    return r, prova


def main():
    d = bytearray(open('original.mp4', 'rb').read()); r, prova = certo(d); confere = sys.argv[1] == '--confere'
    if confere:
        for l in open('patches.txt'):
            o, b = map(int, l.split()[:2]); d[o] ^= 1 << b
    B = [(o, b, p) for o, (v, m, p) in sorted(r.items()) for b in range(8) if (d[o] ^ v) & m & 1 << b]
    print('bits que diferem do certo:', len(B), dict(collections.Counter(p for _, _, p in B)), '| fora do bloco ruim:', sum(not ruim(o) for o, _, _ in B))
    print('entradas do stsz por prova:', dict(collections.Counter(prova)))
    if confere: return len(B) > 0
    with open(sys.argv[1], 'w', newline='\n') as f: f.writelines('%d %d\n' % x[:2] for x in B)


if __name__ == '__main__': sys.exit(main())
