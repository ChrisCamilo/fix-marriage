"""juiz_idr.py -- o juiz de simbolos ensinado com os IDRs de comeco limpo, e se uma busca com ele caberia num IDR quebrado.

uso (da raiz): python tools/lab/juiz_idr.py professores            os IDRs que podem ensinar e ate que MB (~6 s); grava a lista
               python tools/lab/juiz_idr.py ganho 2217 2159        ganho por bit no comeco da cena, sozinho e ensinado (~3 s)
               python tools/lab/juiz_idr.py largura 2304 2217 2641 a busca caberia no 1o, se ele fosse previsivel como os outros?

Professor: IDR cujo comeco esta fora de bloco ruim. Ensina so ate o ultimo MB antes do bloco ruim, e se a leitura morre antes disso
nao ensina nada: o juiz nao pode aprender com lixo. O quadro medido nunca ensina a si mesmo.

Largura: quantas hipoteses vivas a busca precisa para nao perder a certa, em log2, sem rodar busca nenhuma. No caminho certo, MB a MB, a
divida e -log2(chance das trocas) menos o ganho do juiz. As falsas de nota melhor que a certa sao em media ate 2^divida, contada a
partir de onde se separaram dela; a largura e a maior subida da divida. E um teto medio, nao uma contagem: serve para dizer se a busca
e possivel, e erra por alguns bits. As trocas sao sorteadas nos suspeitos verdadeiros do quadro (chave_flash.py).

Precisa do gcc no PATH. Tudo em logs/lab/juiz_idr/ (fora do git). Cada simbolos.exe usa ~60 MB; sao 6 ao mesmo tempo.
"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [AQUI, os.path.dirname(AQUI)]; import caminhos
sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]
import chave_flash as CF, f11, feixe as F

PASTA = os.path.join(caminhos.RAIZ, 'logs', 'lab', 'juiz_idr'); LISTA = os.path.join(PASTA, 'professores.json'); EXE = os.path.join(PASTA, 'simbolos.exe'); REFS = os.path.join(PASTA, 'refs')
PESOS = ','.join(['0', '0'] + ['1', '0']*9)       # o medidor os exige; num IDR nao se usam
CENA = 960                                        # 1o MB da cena: antes e a tarja, que se conhece
TROCA, FORA = .21, .0015                          # chance de troca num suspeito e fora deles ("A chave da memoria", no RASTREIO.md)
FIOS = 6


def prepara():
    """Compila o medidor se o codigo mudou. As referencias vazias so existem porque ele as le."""
    os.makedirs(PASTA, exist_ok=True); fontes = [os.path.join(AQUI, f) for f in ('simbolos.c', 'simbolos.h', 'campos_rede.h', 'rede_juiz.h', 'monta_p.h', 'leitor_pb.h', 'leitor_pb_ctx.h', 'guia_ctx.h')]
    if not os.path.exists(EXE) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(EXE): subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-w', '-o', EXE, fontes[0], '-lm'], check=True)
    if not os.path.exists(REFS): open(REFS, 'wb').write(bytes(3*1920*1088*3//2))


def bits_do_mp4(q):
    """De cada bit do RBSP do quadro q, o bit do MP4."""
    b, ix = f11.buffer(); o, s = ix[q][1], ix[q][2]; r, no = F.sem_escape(bytes(b[o + 4:o + s])); t = np.arange(8*len(r)); return (o + 4 + np.array(no)[t >> 3])*8 + (t & 7)


def le(q, bit0, qp, ate, antes=''):
    """O medidor no IDR q. Devolve uma linha por MB lido: [mb, bits, ganho]."""
    e = dict(os.environ, FATIA_I='1', **({'ANTES': antes} if antes else {}))
    p = subprocess.run([EXE, 'mede', REFS, os.path.join(PASTA, '%d.rbsp' % q), str(bit0), str(qp), '3', PESOS, str(ate)], env=e, capture_output=True, text=True)
    return np.array([list(map(float, l.split())) for l in p.stdout.split('\n') if len(l.split()) == 3]).reshape(-1, 3)


def examina(q):
    """O IDR q pode ensinar? Devolve o registro dele, ou None se o comeco nao e limpo."""
    ruim = CF.trecho(bits_do_mp4(q)) > 0; lim = int(np.argmax(ruim)) if ruim.any() else len(ruim)
    if lim < 8000: return None
    p = subprocess.run([sys.executable, os.path.join(AQUI, 'guia_idr.py'), 'rbsp', str(q), PASTA], capture_output=True, text=True).stdout.split()
    if len(p) < 3: return None
    v = le(q, p[0], p[1], 8160); fim = int(p[0]) + np.cumsum(v[:, 1]) if len(v) else np.zeros(0); ate = int((fim <= lim - 64).sum())
    return dict(q=q, bit0=int(p[0]), qp=int(p[1]), ate=ate, serve=bool(ate > CENA and (len(v) > ate or ate == 8160)))


def professores(refaz=False):
    """{IDR: registro} dos que servem. Guarda a lista; ela se refaz se o patches.txt mudou depois dela."""
    prepara()
    if refaz or not os.path.exists(LISTA) or os.path.getmtime(LISTA) < os.path.getmtime(os.path.join(caminhos.RAIZ, 'patches.txt')):
        b, ix = f11.buffer(); I = [i for i in range(len(ix)) if b[ix[i][1] + 4] & 31 == 5]
        with ThreadPoolExecutor(FIOS) as ex: R = [x for x in ex.map(examina, I) if x]
        json.dump(R, open(LISTA, 'w'))
    return {x['q']: x for x in json.load(open(LISTA)) if x['serve']}


def curva(R, q, n):
    """[mb, bits, ganho] da cena limpa do IDR q, com o juiz ensinado pelos n mais proximos (o mais perto por ultimo)."""
    l = sorted((a for a in R if a != q), key=lambda a: -abs(a - q)); l = l[len(l) - n:]
    v = le(q, R[q]['bit0'], R[q]['qp'], R[q]['ate'], ';'.join('%s,%d,%d,%d' % (os.path.join(PASTA, '%d.rbsp' % a), R[a]['bit0'], R[a]['qp'], R[a]['ate']) for a in l)); return v[v[:, 0] >= CENA]


def ganho(ids):
    """Tabela do ganho por bit nas 3 primeiras fileiras de cena, por quantos professores."""
    R = professores(); T = [(q, n) for q in ids for n in (0, 2, 8, 20, len(R) - 1)]
    with ThreadPoolExecutor(FIOS) as ex: V = list(ex.map(lambda t: curva(R, *t), T))
    for (q, n), v in zip(T, V):
        f = [v[(v[:, 0] >= a) & (v[:, 0] < b)] for a, b in ((960, 1080), (1080, 1200), (1200, 1320), (960, 1320))]
        print('%d QP %d, %2d professores:' % (q, R[q]['qp'], n), ' | '.join('%s %5d bits %.3f' % (k, x[:, 1].sum(), x[:, 2].sum()/max(1, x[:, 1].sum())) for k, x in zip(('fileira 8', '9', '10', 'juntas'), f)))


def subida(d):
    """A maior subida da soma acumulada de d."""
    c = np.r_[0, np.cumsum(d)]; return float((c - np.minimum.accumulate(c)).max())


def largura(alvo, modelos, sorteios=100):
    """A conta da largura para o trecho ruim do comeco da cena do alvo, com a previsibilidade de cada modelo."""
    R = professores(); ab = bits_do_mp4(alvo); ch = CF.Chave(); ruim = CF.trecho(ab) > 0; fim = int(np.argmin(ruim)); ini = 622
    if not ruim[0] or ruim[fim:].any(): raise SystemExit('o %d nao tem um trecho ruim so, no comeco' % alvo)
    sei, sus, _ = ch.olha(ab[ini:fim]); print('%d, bits %d a %d do RBSP: %.0f%% com chave segura, %d suspeitos (%.1f%%)' % (alvo, ini, fim, 100*sei.mean(), sus.sum(), 100*sus.mean()))
    p = np.where(sus, TROCA, FORA); rng = np.random.default_rng(1); print('largura em log2 (mediana / 10% melhores dos sorteios):')
    for q in modelos:
        v = curva(R, q, 20); lim = np.r_[0, np.cumsum(v[:, 1])].astype(int); lim = lim[lim <= len(sus)]; g = v[:len(lim) - 1, 2]; out = []
        for k in (1, 1.25, 1.5, 2):
            X = []
            for _ in range(sorteios): t = rng.random(len(p)) < p; c = np.r_[0, np.cumsum(-np.log2(np.where(t, p, 1 - p)))]; X.append(subida(np.diff(c[lim]) - k*g))
            out.append('juiz x%.2f: %3.0f / %3.0f' % (k, np.median(X), np.quantile(X, .1)))
        print('  como o %d (%5d bits, %.3f por bit):' % (q, lim[-1], g.sum()/lim[-1]), ' ; '.join(out))


if __name__ == '__main__':
    os.chdir(caminhos.RAIZ); a = sys.argv[1:]
    if a[:1] == ['professores']: R = professores(True); print('%d professores, %d MBs de cena limpos' % (len(R), sum(x['ate'] - CENA for x in R.values()))); print(' '.join('%d:%d' % (q, x['ate']) for q, x in R.items()))
    elif a[:1] == ['ganho'] and a[1:]: prepara(); ganho(list(map(int, a[1:])))
    elif a[:1] == ['largura'] and a[2:]: prepara(); largura(int(a[1]), list(map(int, a[2:])))
    else: sys.exit(__doc__)
