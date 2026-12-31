"""treina_juiz.py -- refaz o juiz de imagem do quadro 13 (redes.bin e moldes.npz de logs/lab/feixe13/) so com o repositorio e o filme.

uso (da raiz), nesta ordem: python tools/lab/treina_juiz.py exemplos        janelas certas e erradas das fileiras 10 a 43 (~1 min)
                            python tools/lab/treina_juiz.py moldes          o desenho da parede esperado em cada janela (~2 min)
                            python tools/lab/treina_juiz.py treina [1 2 3]  as redes, uma por semente, ao mesmo tempo (~2 min)
                            python tools/lab/treina_juiz.py junta           grava o redes.bin
                            python tools/lab/treina_juiz.py moldes44        os moldes da coluna 43 em diante, para o busca_chave.py (~10 s)
                            python tools/lab/treina_juiz.py confere         compara com o que esta em feixe13/

Tudo sai em logs/lab/treino13/, que o git ignora: vem de imagem da familia. O `junta` nunca passa por cima do que ja esta em feixe13/; so
copia para la o que faltar. Nada aqui usa a fileira 54, que esta estragada: o treino para na 43, e as fileiras 44 a 53 ficam para testar.

Exemplo: 3 MBs seguidos, com 24 linhas acima e 12 colunas de cada lado. Um certo e 24 errados por lugar. Os errados sao o que se le do
mesmo ponto com 3,5% dos bits trocados, desde que a leitura nao morra. A rede ve um MB por vez: o brilho, o brilho menos o molde, a cor e
a sintaxe, e responde quanto aquilo parece certo. A nota de um MB e a media de 3 redes, que so diferem na semente.

Molde: a parede e um papel que se repete. O trecho logo acima da janela e procurado noutros quadros I e no alto do proprio 13; os 4 mais
parecidos continuam para baixo, e a media deles e o molde. Medidas do juiz: docs/RASTREIO.md, quadro 13.

Para sair igual byte a byte: o Python e o numpy do MSYS2 (/c/msys64/ucrt64/bin na frente do PATH; conferido com o numpy 2.4.6) e 5
nucleos por rede, que o `treina` ja pede. Com outro numpy ou outro numero de nucleos a soma arredonda diferente e os pesos saem outros;
o juiz sai tao bom quanto (docs/LABORATORIO.md, 14).
"""
import os, random, shutil, struct, subprocess, sys, time
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, reconstroi_faixa as RF
import feixe as F, pixels_pb as PX

PASTA = os.path.join(caminhos.RAIZ, 'logs', 'lab', 'treino13'); arq = lambda n: os.path.join(PASTA, n)
FALSAS, TAXA = 24, .035                          # leituras erradas por lugar; parte dos bits trocados


# ---- as imagens ----

def ffmpeg(dados, filtro, formato):
    """Decodifica um Annex B sem esconder erro. Devolve os bytes de todos os quadros, um atras do outro."""
    cmd = [RF.FF, '-v', 'quiet', '-threads', '1', '-ec', '0', '-flags', 'output_corrupt+low_delay', '-f', 'h264', '-i', '-', '-vsync', 'passthrough', '-vf', filtro, '-f', 'rawvideo', '-pix_fmt', formato, '-']
    return np.frombuffer(subprocess.run(cmd, input=dados, capture_output=True).stdout, np.uint8)


def nals():
    """Os NALs do filme, ja com o patches.txt. Devolve a funcao quadro -> bytes."""
    b, ix = f11.buffer(); return lambda k: bytes(b[ix[k][1] + 4:ix[k][1] + ix[k][2]])


def luma(nal, k):
    """O brilho do quadro k: 1080 x 1920. So o 13 precisa dos quadros antes dele; os outros pedidos aqui sao I."""
    d = b''.join(F.INICIO + x for x in [RF.SPS, RF.PPS] + [nal(i) for i in (range(k + 1) if k == F.QUADRO else (k,))]); return ffmpeg(d, 'extractplanes=y', 'gray')[-1920*1080:].reshape(1080, 1920)


def com_escape(r):
    """RBSP -> NAL, com os 03 que o H.264 exige."""
    o = bytearray(); z = 0
    for y in r:
        if z >= 2 and y <= 3: o.append(3); z = 0
        o.append(y); z = z + 1 if y == 0 else 0
    return bytes(o)


class Copias:
    """Decodifica muitas versoes do quadro 13 de uma vez. Cada uma vira um quadro que nao serve de referencia: assim todas vem depois do
    12 no mesmo arquivo, e uma nao atrapalha a outra."""
    def __init__(self, nal, rbsp):
        n = int(F.le_cabecalho(rbsp)[0])//8; b = ''.join(f'{x:08b}' for x in rbsp[:n]); fim = '0' + '1' + '00000100001' + '1' + '011' + '011'      # do bit da marcacao de referencia ao fim do cabecalho
        i = b.rfind(fim); assert i > 0 and set(b[i + len(fim):]) <= {'1'}; b = '000' + b[3:i] + b[i + 1:i + len(fim)]; b += '1'*(-len(b) % 8)          # nal_ref_idc 0 e sem o bit da marcacao
        self.n, self.cab, self.antes = n, int(b, 2).to_bytes(len(b)//8, 'big'), b''.join(F.INICIO + x for x in [RF.SPS, RF.PPS] + [nal(k) for k in range(F.QUADRO)])

    def janelas(self, rs, fil, col, fim):
        """A janela do MB (fil, col) em cada RBSP de rs, cortado no byte fim. Devolve (brilho n x 40 x 72, cor n x 2 x 20 x 36)."""
        x0 = min(max(0, (col - 6)*16), 1712); d = self.antes + b''.join(F.INICIO + com_escape(self.cab + r[self.n:fim] + b'\x80') for r in rs)
        a = ffmpeg(d, 'crop=208:48:%d:%d' % (x0, (fil + 1)*16 - 48), 'yuv420p').reshape(-1, 208*72)[-len(rs):]; o = col*16 - 12 - x0
        return a[:, :208*48].reshape(-1, 48, 208)[:, 8:, o:o + 72].copy(), a[:, 208*48:].reshape(-1, 2, 24, 104)[:, :, 4:, o//2:o//2 + 36].copy()


# ---- exemplos ----

def compila():
    """Compila o falsas.c se ele for mais novo que o executavel. Devolve o caminho."""
    aqui = os.path.dirname(os.path.abspath(__file__)); exe = arq('falsas.exe'); fontes = [os.path.join(aqui, f) for f in ('falsas.c', 'leitor_pb.h', 'leitor_pb_ctx.h')]
    if not os.path.exists(exe) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(exe): subprocess.run(['gcc', '-O3', '-march=native', '-w', '-o', exe, fontes[0]], check=True)
    return exe


def exemplos():
    """Grava lugares.npy (fileira, coluna), brilho.npy, cor.npy e sintaxe.npy: em cada lugar, a leitura certa e as erradas."""
    t0 = time.time(); fita, nal, exe = F.Fita(), nals(), compila(); rb = fita.rbsp; pos = F.comecos(F.compila(), fita, rb, 54*120); copias = Copias(nal, rb); q = luma(nal, F.QUADRO); certo = arq('certo.rbsp'); open(certo, 'wb').write(rb)
    conta = lambda *a: subprocess.run([exe, a[0], *fita.slice, *map(str, a[1:])], capture_output=True, text=True).stdout.splitlines()

    def lugar(p):
        fil, col = p; mb = fil*120 + col; r = random.Random(fil*1000 + col)
        for _ in range(400):                         # estraga o trecho ate caberem 5 trocas depois dos 3 MBs
            e = [x for x in range(pos[mb], min(len(rb)*8 - 8, pos[mb] + 20000)) if r.random() < TAXA]
            if pos[mb + 3] <= e[5]: break
        else: return None
        ruim = F.troca(rb, e); f = arq('ruim_%d.rbsp' % mb); open(f, 'wb').write(ruim); L = conta(f, 'sorteia', mb, pos[mb], e[5], r.randrange(30000), FALSAS); os.remove(f)
        if len(L) < FALSAS: return None
        X = [list(map(int, l.split())) for l in L]; y, k = copias.janelas([F.troca(ruim, t) for t in [e[:5]] + [x[:5] for x in X]], fil, col, e[5]//8 + 120)
        if len(y) <= FALSAS or (y[0][-16:, 12:56] != q[fil*16:(fil + 1)*16, col*16:col*16 + 44]).any(): return None      # desfeitas as trocas, tem de voltar a imagem certa
        return p, y, k, np.array(list(map(int, conta(certo, 'verdade', mb)[0].split())) + [a for x in X for a in x[5:]], np.int32).reshape(FALSAS + 1, 3, 12)
    P = [(f, c) for f in range(10, 44) for c in range(2 + f % 3, 113, 3) if c >= 6 or f < 21]                # sem a borda esquerda das fileiras 21 em diante: o treino original a perdia, e sem isso os pesos sairiam outros
    with ThreadPoolExecutor(8) as ex: R = [x for x in ex.map(lugar, P) if x]
    for i, n in enumerate(('lugares', 'brilho', 'cor', 'sintaxe')): np.save(arq(n + '.npy'), np.stack([x[i] for x in R]))
    print('%d lugares de %d, %d leituras em cada, %.0f s' % (len(R), len(P), FALSAS + 1, time.time() - t0))


# ---- moldes: tudo em meia resolucao ----

LADO, ACIMA, LARGO = (512, 1024), 48, 80         # a tela da busca; o trecho de cima que se procura: 48 linhas x 80 colunas
QUADROS_I = {87: (136, 254), 128: (136, 238), 352: (136, 254), 381: (136, 318), 564: (136, 302), 982: (136, 334)}      # as linhas boas de cada um


def meia(a): a = a.astype(np.float32); return (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2])/4


def escala(a, z):
    """a, aumentada z vezes, por interpolacao."""
    h, w = int(a.shape[0]*z), int(a.shape[1]*z); y = np.linspace(0, a.shape[0] - 1.001, h); x = np.linspace(0, a.shape[1] - 1.001, w); i = y.astype(int); j = x.astype(int); fy = (y - i)[:, None]; fx = x - j
    return (a[i][:, j]*(1 - fy) + a[i + 1][:, j]*fy)*(1 - fx) + (a[i][:, j + 1]*(1 - fy) + a[i + 1][:, j + 1]*fy)*fx


def fontes_i(Y):
    """Os pedacos de parede dos quadros I, em varias escalas. Y: {quadro: imagem em meia resolucao}."""
    o = []
    for k, (a, b) in QUADROS_I.items():
        for z in (.6, .65, .7, .75, .8, .85, .9, .95, 1., 1.05, 1.1): t = escala(Y[k][a//2:b//2], z); o += [t[:LADO[0] - ACIMA, x:x + LADO[1] - LARGO] for x in range(0, max(1, t.shape[1] - 200), 900)]
    return [u for u in o if u.shape[0] >= ACIMA + 8]


def fontes_13(q, ate, parede):
    """O proprio quadro 13 acima da linha `ate`: so a parede, ou o quadro todo (homem e cortina)."""
    if parede: return [escala(q[68:ate, 440:958], z)[-(LADO[0] - ACIMA):] for z in (.8, .85, .9, .95, 1., 1.05, 1.1, 1.15, 1.2)]
    o = []
    for z in (.8, .9, 1., 1.1, 1.2): t = escala(q[68:ate], z)[-(LADO[0] - ACIMA):]; o += [t[:, x:x + LADO[1] - LARGO] for x in range(0, t.shape[1] - 200, 900)]
    return o


def moldes_da_fileira(a):
    """a: (13 em meia resolucao, fontes, fileira, [(indice, coluna)], parede, liso: desvio abaixo do qual um trecho nao serve). Devolve [(indice, molde 40 x 72)]; lugar sem molde fica de fora."""
    q, fontes, fil, L, parede, liso = a; fft = lambda u: np.fft.rfft2(u.astype(np.float32), LADO); o = []; FT = []
    for u in fontes + fontes_13(q, fil*8, parede): u = u - u.mean(); FT.append((u, fft(u), fft(u*u)))
    for i, col in L:
        x = col*8 - 28
        if parede and (x + LARGO > 958 or x < 440): continue
        x = min(max(x, 0), 960 - LARGO); T0 = q[fil*8 - ACIMA:fil*8, x:x + LARGO]
        if fil*8 - ACIMA < 68 or T0.std() <= liso: continue
        T = T0 - T0.mean(); n = T.size; ft = np.conj(fft(T)); um = np.conj(fft(np.ones_like(T))); st = (T*T).sum(); K = []
        for u, fu, fu2 in FT:                        # correlacao normalizada em todas as posicoes; fica a melhor de cada fonte
            h, w = u.shape[0] - ACIMA - 8, u.shape[1] - LARGO
            if h < 1 or w < 1: continue
            cc, m = (np.fft.irfft2(g, LADO)[:h, :w] for g in (fu*ft, fu*um)); v = np.fft.irfft2(fu2*um, LADO)[:h, :w] - m*m/n; c = cc/np.sqrt(np.maximum(v, n*.05)*st); y, g = np.unravel_index(c.argmax(), c.shape); K.append((float(c[y, g]), u[y:y + ACIMA + 8, g:g + LARGO]))
        K.sort(key=lambda k: -k[0]); s = w = 0
        for c, u in K[:4]:                           # a media das 4 melhores, cada uma com o brilho e o contraste acertados
            A = u[:ACIMA].ravel()
            if not np.isfinite(c) or A.std() <= liso: continue
            a_, b_ = np.polyfit(A, T0.ravel(), 1); p = max(c, 0)**4 + 1e-3; s = s + p*(a_*u + b_); w += p
        if w: v = col*8 - 6 - x; m = (s/w)[ACIMA - 12:, v:v + 36]; o.append((i, np.pad(m, ((0, 0), (0, 36 - m.shape[1])), 'edge').repeat(2, 0).repeat(2, 1).astype(np.float32)))      # na borda da tela, repete a ultima coluna
    return o


def faz_moldes(lugares, parede_desde, liso):
    """O molde de cada lugar; da coluna parede_desde em diante, procura so na parede. liso: ver moldes_da_fileira. Devolve (moldes, quais existem)."""
    nal = nals(); q = meia(luma(nal, F.QUADRO)); fontes = fontes_i({k: meia(luma(nal, k)) for k in QUADROS_I}); P = {}; G = np.zeros((len(lugares), 40, 72), np.float32); tem = np.zeros(len(lugares), bool)
    for i, (f, c) in enumerate(lugares):
        if f >= 17: P.setdefault((int(f), c >= parede_desde), []).append((i, int(c)))
    with ProcessPoolExecutor(6) as ex:
        for o in ex.map(moldes_da_fileira, [(q, fontes, f, L, p, liso) for (f, p), L in P.items()]):
            for i, m in o: G[i] = m; tem[i] = True
    return G, tem


def lugares_da_busca():
    """Os lugares em que o feixe.py e o busca_chave.py julgam: a fileira 54 e os controles nas boas."""
    L = [(54, c) for c in range(49, 119, 3)] + [(f, c + 3*i) for f, c in ((53, 49), (51, 49), (50, 48), (52, 47)) for i in range(4)]
    return L + [(53, c) for c in range(64, 119, 6)] + [(53, 73), (53, 115), (51, 70), (51, 73), (51, 112), (51, 115), (51, 118)]


def moldes44():
    """Os moldes que o busca_chave.py usa para comecar na coluna 43, onde comeca o dano: fileiras 49 a 54, coluna 43 e 44 em diante. Grava moldes44.npz ao lado das redes."""
    L = [(f, c) for f in range(49, 55) for c in (43, *range(44, 119, 3))]; g, tem = faz_moldes(L, 999, .3); np.savez(os.path.join(F.PASTA, 'moldes44.npz'), rc=np.array([l for l, t in zip(L, tem) if t]), G=g[tem]); print('%d de %d lugares com molde' % (tem.sum(), len(L)))


def moldes():
    """Grava molde.npz (para o treino) e moldes.npz (para a busca). Os do treino aceitam trecho liso, como no original; os da busca, nao."""
    t0 = time.time(); L = lugares_da_busca()
    with ThreadPoolExecutor(2) as ex: (G, h), (g, tem) = ex.map(lambda a: faz_moldes(*a), ((np.load(arq('lugares.npy')), 60, 0), (L, 999, .3)))
    assert tem.all(); np.savez(arq('molde.npz'), G=G, tem=h); np.savez(arq('moldes.npz'), rc=np.array(L), G=g)
    print('%d de %d lugares do treino com molde, e os %d da busca, %.0f s' % (h.sum(), len(h), len(L), time.time() - t0))


# ---- as redes ----

CONTAS = [0, 1, 2, 3, 4, 5, 6, 7, 10]            # quais dos 12 numeros da sintaxe entram


def cortes(S): return [np.unique(np.quantile(S[:, :, :, c], np.arange(.1, 1, .1))) for c in CONTAS]


def lote(I, G, tem, S, K, Q, a, f, j):
    """As entradas da rede para o MB j da leitura f do lugar a (vetores). O que vem depois do MB na janela vai zerado: a busca ainda nao o
    leu. Devolve ([brilho e brilho - molde, cor], sintaxe em faixas)."""
    e = np.arange(len(a))[:, None, None]; y = np.arange(40); k = 16*j[:, None] + y; x = I[a, f].astype(np.float32)[e, y[None, :, None], k[:, None, :]]; g = G[a][e, y[None, :, None], k[:, None, :]]
    m = x[:, :24].mean((1, 2), keepdims=True); d = (x - g)*(tem[a][:, None, None]/2.); x = (x - m)/2; x[:, 24:, 28:] = 0; d[:, 24:, 28:] = 0
    y = np.arange(20); k = 8*j[:, None] + y; c = K[a, f].transpose(0, 2, 1, 3).astype(np.float32)[e, y[None, :, None], :, k[:, None, :]]; c = c - c[:, :12].mean((1, 2), keepdims=True); c[:, 12:, 14:] = 0
    s = S[a, f, j]; return [np.stack([np.clip(x, -6, 6), np.clip(d, -6, 6)], 3).astype(np.float32), np.clip(c, -6, 6).astype(np.float32)], np.concatenate([np.eye(len(q) + 1, dtype=np.float32)[np.searchsorted(q, s[:, c], 'right')] for c, q in zip(CONTAS, Q)], 1)


def treina(semente, voltas=4, por_volta=80000, L=256):
    """Uma rede: pares (errada, certa) do mesmo MB, Adam, passo que sobe 100 lotes e desce ate zero. Grava rede_<semente>.npz."""
    t0 = time.time(); r = np.random.default_rng(semente); I, K, S = (np.load(arq(n + '.npy')) for n in ('brilho', 'cor', 'sintaxe')); m = np.load(arq('molde.npz')); G, tem = m['G'], m['tem']; Q = cortes(S)
    par = np.argwhere(np.stack([(I[:, :, 24:, 16*j + 12:16*j + 28] != I[:, :1, 24:, 16*j + 12:16*j + 28]).any((2, 3)) for j in range(3)], 2)); n = len(par)                  # so os MBs em que a errada difere da certa
    N = PX.Rede([(40, 2), (20, 2)], sum(len(q) + 1 for q in Q), r); P = N.pesos(); A, B = ([np.zeros_like(p) for p in P] for _ in range(2)); nb = por_volta//(2*L); fim = voltas*nb; y = np.r_[np.zeros(L, bool), np.ones(L, bool)]; t = 0
    for _ in range(voltas):
        o = r.permutation(n); ac = []
        for b in range(nb):
            i = par[o[np.arange(b*L, b*L + L) % n]]; X, s = lote(I, G, tem, S, K, Q, np.r_[i[:, 0], i[:, 0]], np.r_[i[:, 1], np.zeros(L, int)], np.r_[i[:, 2], i[:, 2]])
            z = N.vai(X, s); g = ((1/(1 + np.exp(-np.clip(z, -30, 30))) - y)/(2*L)).astype(np.float32); ac.append(((z > 0) == y).mean()); t += 1; passo = .001*min(1, t/100)*(1 - t/(fim + 1))
            for k, d in enumerate(N.volta(g)): d = d + 1e-4*P[k]; A[k] = .9*A[k] + .1*d; B[k] = .999*B[k] + .001*d*d; P[k] -= (passo*A[k]/(1 - .9**t)/(np.sqrt(B[k]/(1 - .999**t)) + 1e-8)).astype(np.float32)
    np.savez(arq('rede_%d.npz' % semente), **{'p%02d' % k: p for k, p in enumerate(P)}, **{'q%02d' % k: q for k, q in enumerate(Q)}); print('semente %d: %d pares, acerto no fim do treino %.3f, %.0f s' % (semente, n, np.mean(ac[-50:]), time.time() - t0), flush=True)


def junta():
    """As 3 redes no formato do feixe_bloco.c: entradas da 1a densa, tamanho da sintaxe; cada lista de cortes; os pesos. Copia para feixe13/ o que faltar la."""
    R = [np.load(arq('rede_%d.npz' % s)) for s in (1, 2, 3)]; Q = [R[0][k] for k in sorted(R[0].files) if k[0] == 'q']; P = [[r[k] for k in sorted(r.files) if k[0] == 'p'] for r in R]
    o = struct.pack('2i', P[0][8].shape[0], sum(len(q) + 1 for q in Q)) + b''.join(struct.pack('i', len(q)) + np.ceil(q).astype(np.int32).tobytes() for q in Q)                    # a sintaxe e inteira: arredondar o corte para cima nao muda nada
    open(arq('redes.bin'), 'wb').write(o + b''.join(p.astype(np.float32).tobytes() for r in P for p in r)); os.makedirs(F.PASTA, exist_ok=True)
    for n in ('redes.bin', 'moldes.npz'):
        if os.path.exists(os.path.join(F.PASTA, n)): print('%s: ja existe em feixe13/, e ficou como estava' % n)
        else: shutil.copy(arq(n), F.PASTA); print('%s: copiado para feixe13/' % n)


def confere():
    """Compara com o que esta em feixe13/. Devolve 0 se for igual, byte a byte nas redes e ponto a ponto nos moldes."""
    a, b = (open(os.path.join(d, 'redes.bin'), 'rb').read() for d in (PASTA, F.PASTA)); n = min(len(a), len(b))//4*4; x, y = (np.frombuffer(d[len(d) - 4*(n//4 - 80):], np.float32) for d in (a, b)); iguais = a == b
    print('redes: %s' % ('iguais, %d bytes' % len(a) if iguais else 'DIFERENTES; correlacao dos pesos %.6f, maior diferenca %.2g' % (np.corrcoef(x, y)[0, 1], abs(x - y).max())))
    A, B = ({(int(f), int(c)): g for (f, c), g in zip(m['rc'][:, :2], m['G'])} for m in (np.load(arq('moldes.npz')), np.load(os.path.join(F.PASTA, 'moldes.npz')))); falta = set(B) - set(A); d = max(abs(A[k] - B[k]).max() for k in A if k in B)
    print('moldes: %d lugares, faltam %d, maior diferenca %.2g niveis de brilho' % (len(A), len(falta), d)); return 0 if iguais and not falta and d == 0 else 1


def main():
    a = sys.argv[1:]; os.chdir(caminhos.RAIZ); os.makedirs(PASTA, exist_ok=True); os.makedirs(os.path.join(F.PASTA, 'tmp'), exist_ok=True)
    if a[:1] == ['treina'] and not set(a[1:]) <= set('123'): print('as sementes sao 1, 2 e 3'); return 1
    if a[:1] == ['treina'] and not os.environ.get('TREINA_SO_ESTA'):      # um processo por semente, sempre com 5 nucleos: ver o topo
        amb = dict(os.environ, TREINA_SO_ESTA='1', OMP_NUM_THREADS='5', OPENBLAS_NUM_THREADS='5'); return max(x.wait() for x in [subprocess.Popen([sys.executable, os.path.abspath(__file__), 'treina', s], env=amb) for s in a[1:] or '123'])
    if a[:1] == ['treina']: treina(int(a[1])); return 0
    if len(a) != 1 or a[0] not in ('exemplos', 'moldes', 'moldes44', 'junta', 'confere'): print(__doc__); return 1
    return {'exemplos': exemplos, 'moldes': moldes, 'moldes44': moldes44, 'junta': junta, 'confere': confere}[a[0]]() or 0


if __name__ == '__main__': sys.exit(main())
