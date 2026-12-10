"""Indice de amostras de um MP4 qualquer (trilha de video H.264), no formato do index.txt.

Le o moov: stsz, stco/co64, stsc, stss e o avcC (SPS/PPS). Confere, amostra a amostra,
quais NALs cada uma tem (o reparador.c assume 1 amostra = 1 NAL de slice).

uso (da raiz): python tools/lab/mp4idx.py <video.mp4> <index_saida.txt>

O indice do filme vem do tools/arquivo/ferramentas.py, que tem os offsets do moov dele
escritos a mao; este le o moov de verdade e serve para outro video (docs/LABORATORIO.md).
"""
import struct, sys, collections


def caixas(d, ini, fim):
    p = ini
    while p + 8 <= fim:
        tam, tipo = struct.unpack_from('>I4s', d, p)
        cab = 8
        if tam == 1:
            tam = struct.unpack_from('>Q', d, p + 8)[0]; cab = 16
        elif tam == 0:
            tam = fim - p
        yield tipo.decode('latin1'), p + cab, p + tam
        p += tam


def acha(d, ini, fim, caminho):
    for t, a, b in caixas(d, ini, fim):
        if t == caminho[0]:
            return (a, b) if len(caminho) == 1 else acha(d, a, b, caminho[1:])
    return None


def main():
    d = open(sys.argv[1], 'rb').read()
    moov = acha(d, 0, len(d), ['moov'])
    trak = None
    for t, a, b in caixas(d, *moov):
        if t != 'trak':
            continue
        hd = acha(d, a, b, ['mdia', 'hdlr'])
        if d[hd[0] + 8:hd[0] + 12] == b'vide':
            trak = (a, b)
    stbl = acha(d, *trak, ['mdia', 'minf', 'stbl'])
    stsd = acha(d, *stbl, ['stsd'])
    # stsd: versao/flags(4) n(4), depois a entrada avc1 (8 de cabecalho + 78 fixos) e as caixas dela
    e0 = stsd[0] + 8
    etam = struct.unpack_from('>I', d, e0)[0]
    avcc = acha(d, e0 + 8 + 78, e0 + etam, ['avcC'])
    a = avcc[0]
    nlen = (d[a + 4] & 3) + 1
    nsps = d[a + 5] & 31; p = a + 6; sps = []
    for _ in range(nsps):
        l = struct.unpack_from('>H', d, p)[0]; sps.append(d[p + 2:p + 2 + l].hex()); p += 2 + l
    npps = d[p]; p += 1; pps = []
    for _ in range(npps):
        l = struct.unpack_from('>H', d, p)[0]; pps.append(d[p + 2:p + 2 + l].hex()); p += 2 + l

    s = acha(d, *stbl, ['stsz'])
    tam_fixo, n = struct.unpack_from('>II', d, s[0] + 4)
    tams = [tam_fixo] * n if tam_fixo else list(struct.unpack_from('>%dI' % n, d, s[0] + 12))
    c = acha(d, *stbl, ['stco'])
    if c:
        nc = struct.unpack_from('>I', d, c[0] + 4)[0]; offs = list(struct.unpack_from('>%dI' % nc, d, c[0] + 8))
    else:
        c = acha(d, *stbl, ['co64'])
        nc = struct.unpack_from('>I', d, c[0] + 4)[0]; offs = list(struct.unpack_from('>%dQ' % nc, d, c[0] + 8))
    sc = acha(d, *stbl, ['stsc'])
    ne = struct.unpack_from('>I', d, sc[0] + 4)[0]
    ent = [struct.unpack_from('>III', d, sc[0] + 8 + 12 * i) for i in range(ne)]
    pos = []
    for k, (prim, spc, _) in enumerate(ent):
        ult = ent[k + 1][0] - 1 if k + 1 < ne else nc
        for ch in range(prim, ult + 1):
            o = offs[ch - 1]
            for _ in range(spc):
                pos.append(o); o += tams[len(pos) - 1]
    assert len(pos) == n, (len(pos), n)

    composicao = collections.Counter()
    um_nal = 0
    with open(sys.argv[2], 'w', newline='\n') as f:
        for i in range(n):
            q, fim, tipos = pos[i], pos[i] + tams[i], []
            while q + nlen <= fim:
                l = int.from_bytes(d[q:q + nlen], 'big')
                tipos.append(d[q + nlen] & 31); q += nlen + l
            composicao[tuple(tipos)] += 1
            um_nal += len(tipos) == 1
            f.write('%d %d %d %d\n' % (i, pos[i], tams[i], 1 if 5 in tipos else 0))
    print('amostras %d, prefixo %d bytes, %d com um NAL so' % (n, nlen, um_nal))
    print('NALs por amostra:', dict(composicao))
    print('SPS=' + ','.join(sps))
    print('PPS=' + ','.join(pps))


main()
