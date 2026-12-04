"""idr_pcm.py - o IDR reconstruido recodificado em I_PCM, e o GOP decodificado sobre ele.

ISTO NAO E REPARO (docs/planos/fechados/PLANO_SUBSTITUICAO_REFERENCIA.md): produz um FLUXO
DERIVADO para assistir. Nao toca no MP4 nem no patches.txt; se for para o
video, entra no data/reconstrucao/remontados.txt como reconstrucao.

Por que: o reconstroi_faixa.py completa a imagem do IDR, mas os P/B do GOP
continuam decodificando sobre o IDR quebrado do arquivo. Para que eles usem o
quadro completo como referencia, o quadro vira um IDR novo:

  1. a imagem: o IDR decodificado COM o filtro de blocos (e o que os P/B
     referenciam), completado ate a tarja pelo metodo do reconstroi_faixa;
  2. um PPS novo, id 1, igual ao do filme mas com CAVLC
     (entropy_coding_mode_flag = 0): I_PCM em CABAC exigiria reiniciar o
     motor aritmetico a cada MB, em CAVLC e so o mb_type e os bytes;
  3. o IDR novo: o cabecalho do original apontando para o PPS 1, sem filtro
     de blocos (os pixels ja sao os filtrados), e os 8.160 MBs como I_PCM
     (mb_type 25, alinhamento, 384 bytes crus). Pixel 0 nao existe em PCM:
     tudo vai com piso 1;
  4. o GOP: SPS + PPS 0 + PPS 1 + IDR novo + os P/B originais (que usam o
     PPS 0), decodificado pelo ffmpeg.

Amostra (IDR 1773, 2026-10-02): o IDR novo tem ~3,1 MB e decodifica
EXATAMENTE na imagem alvo; os quadros de exibicao 0-10 do GOP melhoram (tarja
presente, fundo limpo); do 11 em diante seguem quebrados porque a cadeia de P
do arquivo esta quebrada (o 1774 para no MB 1.087, o 1778 no 772) -- o que
faltaria e reconstruir cada P em cadeia.

  python tools/reconstrucao/idr_pcm.py <idr> <fileira> <coluna> <prox_idr> <dir_saida> [tarja=962]

Saida em <dir_saida>: gop_orig.h264/.yuv e gop_novo.h264/.yuv (I420 1920x1080,
em ordem de exibicao). Sao imagens da familia: o dir de saida fica fora do git.
"""
import sys, os, subprocess
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import reconstroi_faixa as RF

W, H = RF.W, RF.H


def ue(v):
    """Exp-Golomb sem sinal, como string de bits."""
    z = (v + 1).bit_length() - 1
    return '0' * z + bin(v + 1)[2:]


def se(v):
    """Exp-Golomb com sinal."""
    return ue(2 * v - 1 if v > 0 else -2 * v)


def escapa(rb):
    """RBSP -> NAL: o 03 de emulacao depois de 00 00 seguido de byte <= 3."""
    out = bytearray(); z = 0
    for x in rb:
        if z >= 2 and x <= 3:
            out.append(3); z = 0
        out.append(x); z = z + 1 if x == 0 else 0
    return bytes(out)


def fecha(bits):
    """Bits -> bytes com o rbsp_stop_one_bit e o alinhamento."""
    bits += '1'
    bits += '0' * (-len(bits) % 8)
    return bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))


def pps1():
    """O PPS 0 do filme (68eb7352) com pps_id 1 e entropy_coding_mode_flag 0."""
    b = (ue(1) + ue(0) + '0' + '0' + ue(0) + ue(2) + ue(2) + '1' + '00' + se(0) + se(0) + se(1)
         + '1' + '0' + '0')
    return bytes([0x68]) + escapa(fecha(b))


def idr_pcm(Y, U, V, idr_pic_id):
    """O NAL de um IDR (PPS 1, sem filtro de blocos) com os 8.160 MBs em I_PCM."""
    cab = (ue(0) + ue(7) + ue(1) + format(0, '08b') + ue(idr_pic_id) + format(0, '08b')
           + '0' + '0' + se(0) + ue(1))
    Yp = np.clip(Y, 1, 255).astype(np.uint8)
    Up = np.clip(U, 1, 255).astype(np.uint8)
    Vp = np.clip(V, 1, 255).astype(np.uint8)
    corpo = bytearray(); bits = cab
    for m in range(8160):
        r, c = divmod(m, 120)
        bits += '000011010'                       # mb_type = 25 (I_PCM) em slice I, ue(25)
        bits += '0' * (-len(bits) % 8)            # pcm_alignment_zero_bit
        corpo += bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)); bits = ''
        corpo += Yp[r * 16:r * 16 + 16, c * 16:c * 16 + 16].tobytes()
        corpo += Up[r * 8:r * 8 + 8, c * 8:c * 8 + 8].tobytes() + Vp[r * 8:r * 8 + 8, c * 8:c * 8 + 8].tobytes()
    nal = bytes([0x65]) + escapa(bytes(corpo) + fecha(bits))
    alvo = np.concatenate([Yp.ravel(), Up.ravel(), Vp.ravel()])
    return nal, alvo


def main():
    import f11, cabecalho_slice as CS
    os.chdir(caminhos.RAIZ)
    t, fil, col, prox, saida = (int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]),
                                int(sys.argv[4]), sys.argv[5])
    tarja = int(sys.argv[6]) if len(sys.argv) > 6 else 962
    os.makedirs(saida, exist_ok=True)
    d, ix = f11.buffer()
    _, o, s, _ = ix[t]
    nal_idr = bytes(d[o + 4:o + s])

    Y, U, V = RF.limpo(nal_idr, filtro=True)
    RF.completa(Y, U, V, fil, col, tarja)
    nal_novo, alvo = idr_pcm(Y, U, V, CS.le_cabecalho(nal_idr)['idr_pic_id'])
    print('IDR novo: %d bytes (original %d)' % (len(nal_novo), len(nal_idr)))

    def gop(idr, com_pps1):
        st = b'\0\0\0\1' + RF.SPS + b'\0\0\0\1' + RF.PPS + (b'\0\0\0\1' + pps1() if com_pps1 else b'')
        st += b'\0\0\0\1' + idr
        for k in range(t + 1, prox):
            _, ok, sk, _ = ix[k]; st += b'\0\0\0\1' + bytes(d[ok + 4:ok + sk])
        return st

    for nome, st in (('orig', gop(nal_idr, False)), ('novo', gop(nal_novo, True))):
        h264 = os.path.join(saida, 'gop_%s.h264' % nome); yuv = os.path.join(saida, 'gop_%s.yuv' % nome)
        open(h264, 'wb').write(st)
        r = subprocess.run([RF.FF, '-hide_banner', '-loglevel', 'error', '-y', '-threads', '1', '-f', 'h264',
                            '-i', h264, '-vsync', 'passthrough', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', yuv],
                           capture_output=True, text=True)
        n = os.path.getsize(yuv) // (W * H * 3 // 2)
        avisos = len(r.stderr.strip().split('\n')) if r.stderr.strip() else 0
        print('%s: %d quadros decodificados; avisos do ffmpeg: %d linhas' % (nome, n, avisos))
    nv = np.fromfile(os.path.join(saida, 'gop_novo.yuv'), np.uint8)[:W * H * 3 // 2]
    print('IDR novo decodificado == imagem alvo (com o piso 1):', np.array_equal(nv, alvo))


if __name__ == '__main__':
    main()
