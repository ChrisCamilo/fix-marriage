"""reconstroi_faixa.py - completa a faixa quebrada de um IDR ate a tarja de baixo.

ISTO NAO E REPARO (ver remontar.py e docs/planos/fechados/PLANO_SUBSTITUICAO_REFERENCIA.md):
nao afirma nada sobre bits, nao toca no MP4 nem no patches.txt. Produz uma
imagem plausivel para ASSISTIR, e o quadro, se for para o video, vai para o
data/reconstrucao/remontados.txt como reconstrucao.

O metodo (amostra do IDR 1773, 2026-10-02):
  1. decodifica o IDR em modo limpo (ffmpeg -ec 0 -skip_loop_filter all): o que
     sai antes do primeiro MB quebrado e a imagem verdadeira. A ocultacao do
     player esconde onde o lixo comeca (armadilha 60);
  2. real = as fileiras acima do MB quebrado inteiras, e a fileira dele ate a
     coluna anterior;
  3. a tarja de baixo (da linha `tarja` em diante) e conhecida: Y 16, croma 128;
  4. a faixa entre as duas e preenchida continuando a imagem real NA DIRECAO
     LOCAL da estrutura: para cada bloco de 16 colunas, o deslocamento
     horizontal (-24..24 px por 16 linhas) que melhor leva as 16 linhas de cima
     nas 16 seguintes; bloco liso (a melhor direcao nao se destaca da mediana
     por 1 nivel) herda a mediana dos vizinhos (+-3 blocos), e depois a direcao
     passa por uma mediana de 5 blocos -- sem isso, emendas verticais entre
     blocos e poste vertical entortado. Cada pixel copia o pixel real mais
     proximo subindo na direcao do seu bloco.

O primeiro MB quebrado vem de quem olha a imagem: no 1773 foi a coluna 100 da
fileira 57 (MB 6.940), apontada pelo usuario por um artefato quase
imperceptivel no cinza -- o mapa e o QP so acusavam o MB 6.950.

  python tools/reconstrucao/reconstroi_faixa.py <idr> <fileira> <coluna> <saida.yuv> [tarja=962]
"""
import sys, os, subprocess
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
W, H = 1920, 1080
FF = r'C:\msys64\ucrt64\bin\ffmpeg.exe'
SPS = bytes.fromhex("674d4029965200f0044fcb29010101400000fa40003a9821"); PPS = bytes.fromhex("68eb7352")


def limpo(nal, filtro=False):
    """O quadro decodificado sem ocultacao: (Y, U, V) int32.

    filtro=False (padrao): sem o filtro de blocos, para localizar o dano
    (armadilha 60). filtro=True: com ele, a imagem que os P/B do GOP usam de
    referencia -- e a do idr_pcm.py."""
    st = b'\0\0\0\1' + SPS + b'\0\0\0\1' + PPS + b'\0\0\0\1' + bytes(nal)
    sem_filtro = [] if filtro else ['-skip_loop_filter', 'all']
    r = subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-ec', '0'] + sem_filtro + ['-threads', '1',
                        '-f', 'h264', '-i', '-', '-frames:v', '1', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', '-'],
                       input=st, capture_output=True)
    b = np.frombuffer(r.stdout, np.uint8)
    return (b[:W*H].reshape(H, W).astype(np.int32), b[W*H:W*H*5//4].reshape(H//2, W//2).astype(np.int32),
            b[W*H*5//4:W*H*3//2].reshape(H//2, W//2).astype(np.int32))


def direcoes(Y, y0):
    """Deslocamento por linha (px) de cada coluna, medido nas 32 linhas acima de y0."""
    nb = W // 16; bloco = np.zeros(nb); conf = np.zeros(nb)
    for b in range(nb):
        x0 = b * 16; res = []
        for s in range(-24, 25):
            xs = np.arange(max(x0, -s, 0), min(x0 + 16, W - max(s, 0)))
            if len(xs) < 8: continue
            res.append((np.abs(Y[y0 - 16:y0, xs] - Y[y0 - 32:y0 - 16, xs + s]).mean(), s))
        res.sort(); bloco[b] = res[0][1] / 16.0
        conf[b] = np.median([r[0] for r in res]) - res[0][0]
    bloco[conf < 1.0] = np.nan                       # bloco liso: sem direcao propria
    v = bloco.copy()
    for b in range(nb):
        if np.isnan(v[b]):
            viz = [bloco[j] for j in range(max(0, b - 3), min(nb, b + 4)) if not np.isnan(bloco[j])]
            v[b] = np.median(viz) if viz else 0.0
    v = np.array([np.median(v[max(0, b - 2):b + 3]) for b in range(nb)])
    return np.repeat(v, 16)


def completa(Y, U, V, fileira, coluna, tarja=962):
    """Preenche Y, U e V (int32, no lugar) da coluna `coluna` da fileira
    `fileira` ate a linha `tarja` pela direcao local, e a tarja (Y 16, croma
    128) dali para baixo. O que vem antes do MB quebrado nao muda."""
    y_mb, x_mb = fileira * 16, coluna * 16
    def real(y, x): return y < y_mb or (y < y_mb + 16 and x < x_mb)
    incl = direcoes(Y, y_mb)
    def preenche(P, esc):
        h, w = P.shape
        for y in range(y_mb // esc, tarja // esc):
            for x in range(w):
                if real(y * esc, x * esc): continue
                k = incl[min(x * esc, W - 1)]; t = 1
                while True:
                    yy = y - t; xx = min(max(int(round(x + k * t)), 0), w - 1)
                    if real(yy * esc, xx * esc): P[y, x] = P[yy, xx]; break
                    t += 1
        P[tarja // esc:, :] = 16 if esc == 1 else 128
    preenche(Y, 1); preenche(U, 2); preenche(V, 2)


def reconstroi(nal, fileira, coluna, tarja=962):
    """O quadro do IDR `nal` completo ate a tarja, em I420 (uint8, plano a plano),
    a partir da decodificacao limpa sem filtro de blocos."""
    Y, U, V = limpo(nal)
    completa(Y, U, V, fileira, coluna, tarja)
    return np.concatenate([Y.ravel(), U.ravel(), V.ravel()]).astype(np.uint8)


if __name__ == '__main__':
    import f11
    os.chdir(caminhos.RAIZ)
    t, fil, col, saida = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    tarja = int(sys.argv[5]) if len(sys.argv) > 5 else 962
    d, ix = f11.buffer()
    _, o, s, _ = ix[t]
    reconstroi(d[o + 4:o + s], fil, col, tarja).tofile(saida)
    print('quadro reconstruido ->', saida)
