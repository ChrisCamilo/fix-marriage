"""treina_idr.py -- a rede do juiz em IDR, que a busca_idr.py usa. Refaz tudo so com o filme e o patches.txt; os pesos ficam na maquina.

uso (da raiz): python tools/lab/treina_idr.py atividade 2304      onde os ate 12 quadros P e B seguintes gastam bits, em cada professor e no alvo (~1 min)
               python tools/lab/treina_idr.py campos              os campos de cada simbolo das fileiras 7 a 11 dos professores (1,8 GB em disco)
               python tools/lab/treina_idr.py grupo <0 a 9>       treina um grupo de simbolos (menos o 8) e mede nos 4 quadros de teste (um de cada vez: 1 a 3 GB)
               python tools/lab/treina_idr.py junta               os grupos num arquivo so, logs/lab/juiz_idr/rede_idr.bin

Nesta ordem. Antes, guia_pb.py lista (os quadros P e B) e juiz_idr.py professores. Ensinam os IDRs de QP 9 a 17 com o comeco fora de bloco ruim; os 4 de
TESTE nunca ensinam, nem a rede nem o juiz de simbolos dos outros. A rede e a do juiz_forte.py com mais 12 entradas, as de atividade (campos_rede.h).
"""
import glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [AQUI, os.path.dirname(AQUI)]; import caminhos
sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]
import busca_idr as B, juiz_forte as JF, juiz_idr as J

PASTA = J.PASTA; ATIV, CAMPOS = (os.path.join(PASTA, p) for p in ('ativ', 'campos')); TESTE = [2217, 2159, 2641, 2583]; W, MBS = 120, 1600
LISTA = os.path.join(caminhos.RAIZ, 'logs', 'guia', 'pb', 'lista.txt'); SIMBOLOS = 150000   # o teto de simbolos de treino por grupo


def quadros():
    """(registro dos professores, os que a rede usa)."""
    R = J.professores(); return R, TESTE + [q for q in R if 9 <= R[q]['qp'] <= 17 and R[q]['ate'] >= 1300 and q not in TESTE]


def atividade(alvos):
    """Grava ativ/<q>.f: a media dos ate 12 quadros seguintes que chegam vivos ao MB 1.700 (atividade.c)."""
    exe = os.path.join(PASTA, 'atividade.exe'); os.makedirs(ATIV, exist_ok=True); subprocess.run(['gcc', '-O2', '-march=native', '-w', '-o', exe, os.path.join(AQUI, 'atividade.c'), '-lm'], check=True); L = {int(l.split()[0]): l.split()[1:] for l in open(LISTA)}

    def um(q): return q, int(subprocess.run([exe, os.path.join(ATIV, '%d.f' % q), '1700', *[','.join(L[k]) for k in range(q + 1, q + 13) if k in L]], capture_output=True, text=True, check=True).stdout.split()[0])
    with ThreadPoolExecutor(8) as ex: print(' '.join('%d:%d' % r for r in ex.map(um, quadros()[1] + alvos)))


def campos():
    """Grava campos/<q>.npy, com o juiz de simbolos ensinado pelos 20 IDRs mais proximos."""
    exe = os.path.join(PASTA, 'mede_idr.exe'); os.makedirs(CAMPOS, exist_ok=True); B.compila(exe); R, Q = quadros()

    def um(q):
        f = os.path.join(CAMPOS, '%d.npy' % q)
        if os.path.exists(f): return 0
        l = sorted((a for a in R if a != q and (q in TESTE or a not in TESTE)), key=lambda a: -abs(a - q))[-20:]; t = f + '.tmp'
        e = dict(os.environ, FATIA_I='1', ATIV=os.path.join(ATIV, '%d.f' % q), ANTES=';'.join('%s,%d,%d,%d' % (os.path.join(PASTA, '%d.rbsp' % a), R[a]['bit0'], R[a]['qp'], R[a]['ate']) for a in l), TIRA=t)
        subprocess.run([exe, 'mede', J.REFS, os.path.join(PASTA, '%d.rbsp' % q), str(R[q]['bit0']), str(R[q]['qp']), '3', J.PESOS, str(min(R[q]['ate'], 1440))], env=e, capture_output=True); a = np.fromfile(t, np.float32).reshape(-1, 84); a = a[a[:, 4] >= 840]; np.save(f, a); os.remove(t); return len(a)
    with ThreadPoolExecutor(8) as ex: print('%d quadros, %d simbolos novos' % (len(Q), sum(ex.map(um, Q))))


def le(q, nome):
    """As linhas da cena do quadro q no grupo `nome`, com o que o juiz ganhou nos MBs ao lado, como o rede_juiz.h; e o MB de cada uma."""
    a = np.load(os.path.join(CAMPOS, '%d.npy' % q)); m = a[:, 4].astype(int); c = JF.custo_cabac(a); g, n = np.bincount(m, c - JF.bits(a[:, 0], a[:, 6]), minlength=MBS), np.bincount(m, c, minlength=MBS); x = np.zeros((MBS, 3), np.float32)
    for j, d in enumerate((1, W, W - 1)): i = np.arange(d, MBS); x[i, j] = np.clip(g[i-d]/(n[i-d] + 8), -1, 1)
    s = JF.GRUPOS[nome](a[:, 1], a[:, 2]) & (m >= J.CENA); return np.c_[a[s], x[m[s]], np.log1p(n)[m[s] - 1]].astype(np.float32), m[s]


def entradas(a): return np.hstack([JF.entradas(np.c_[a[:, :72], a[:, 84:]]), a[:, 72:84]]).astype(np.float32)


def grupo(k):
    """Treina as 3 redes do grupo k. Um quadro em 8 so valida."""
    nome = list(JF.GRUPOS)[k]; Q = [q for q in sorted(int(os.path.basename(f)[:-4]) for f in glob.glob(os.path.join(CAMPOS, '*.npy'))) if q and q not in TESTE]; r = np.random.default_rng(k); A, V = [], []
    for n, q in enumerate(Q): a, m = le(q, nome); u = np.unique(m); a = a[np.isin(m, r.permutation(u)[:max(1, int(len(u)*min(1, SIMBOLOS//len(Q)/max(1, len(a)))))])]; (V if n % 8 == 3 else A).append(a)
    A, V = np.concatenate(A), np.concatenate(V)[:60000]; X = entradas(A); me, de = X.mean(0), X.std(0) + 1e-3; norma = lambda a: np.clip((a - me)/de, -6, 6); X = norma(X); Y = norma(entradas(V)); P = [JF.treina(X, A[:, 0], A[:, 6], Y, V[:, 0], V[:, 6], s, epocas=14, lote=2048) for s in range(3)]
    np.concatenate([np.ravel(x) for x in [me, de] + [p for q in P for p in q]]).astype(np.float32).tofile(os.path.join(PASTA, 'idr_grupo%d.f' % k)); o = []
    for q in TESTE: a, m = le(q, nome); c = JF.custo_cabac(a); z = a[:, 6] + sum(JF.camadas(norma(entradas(a)), p)[1] for p in P)/3; o.append('%d: %.1f%% -> %.1f%%' % (q, 100*(1 - JF.bits(a[:, 0], a[:, 6]).sum()/c.sum()), 100*(1 - JF.bits(a[:, 0], z).sum()/c.sum())))
    print('%-12s treino %7d | %s' % (nome, len(A), ' | '.join(o)))


def junta():
    """Os 10 grupos em ordem. O 8, dos vetores, nao existe num IDR: vai zerado, com desvio 1, e o juiz de simbolos fica como esta."""
    P = [None if k == 8 else np.fromfile(os.path.join(PASTA, 'idr_grupo%d.f' % k), np.float32) for k in range(len(JF.GRUPOS))]; z = np.zeros_like(P[0]); z[101:202] = 1
    np.concatenate([z if p is None else p for p in P]).tofile(B.REDE); print(B.REDE)


if __name__ == '__main__':
    os.chdir(caminhos.RAIZ); a = sys.argv[1:]; J.prepara()
    if a[:1] == ['atividade']: atividade(list(map(int, a[1:])))
    elif a == ['campos']: campos()
    elif a[:1] == ['grupo'] and len(a) == 2: grupo(int(a[1]))
    elif a == ['junta']: junta()
    else: sys.exit(__doc__)
