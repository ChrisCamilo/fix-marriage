"""feixe.py -- busca em feixe, bloco a bloco, das trocas de bit da fileira 54 do quadro 13.

uso (da raiz): python tools/lab/feixe.py novo <nome> <pai> <bloco> <posicoes, com virgula> [--familia A=1297 --familia B=1294,1334]
               python tools/lab/feixe.py avanca <nome> <blocos> [opcoes]
               python tools/lab/feixe.py controle <0 a 5> <blocos> [opcoes]
               python tools/lab/feixe.py lista <nome> [bloco] [quantas=10]

  novo      parte das hipoteses escolhidas (posicao na lista do pai, a partir de 1) no fim daquele bloco. Familia: as
            hipoteses que tem todos aqueles bits; cada familia fica com a sua parte das vagas
  avanca    segue mais tantos blocos; grava depois de cada um, e chamar de novo continua dali
  controle  o mesmo numa fileira boa com 3,5% de erros plantados: diz em que posicao esta a leitura certa
  lista     as melhores de um bloco: bits do trecho e, para cada um, `offset bit` como no patches.txt

  --vagas 60       hipoteses vivas por bloco
  --processos 8    feixe_bloco ao mesmo tempo (57 MB cada). No i7-14700HX, 6, 8 e 10 levam 15,2, 12,8 e 13,0 s
  --tres 0         quantas das primeiras hipoteses testam ate 3 trocas no bloco, e nao 2 (demora: fica para o 1o bloco)
  --indicio brilho desconto somado ao contorno: brilho, liso, tudo (os dois), contorno (so o contorno) ou nenhum (so o juiz)
  --peso 1         multiplica o indicio inteiro. Com `tudo` e 3, do bloco 100 ao 119, a textura piorou (0,59 -> 0,49)

TUDO QUE SAI DAQUI E HIPOTESE. Nos controles da parede a leitura certa se perde no 3o bloco, porque o juiz da nota melhor
as falsas (docs/RASTREIO.md, quadro 13). Nada daqui vai para o patches.txt sem prova e sem o usuario.

A nota de uma hipotese e a soma do juiz por bloco, menos 3,3 por troca (log de 3,5% de dano). Das vagas, metade e das
melhores so pelo juiz e metade das melhores por juiz mais indicio. O indicio e fraco e por isso limitado: contorno das
flores (+-1 por bloco), menos ate 1 por janela lisa demais, ou menos ate 1 por clarear e ate 1 por escuro que nao continua.

Dados em logs/lab/feixe13/ (fora do git: vem de imagem da familia): redes.bin, moldes.npz, estampa.npz, contorno.npz e um
<nome>.pkl por busca. Foram feitos pelos roteiros de logs/lab/juiz13/. O feixe_bloco.c se compila sozinho (gcc no PATH).
"""
import argparse, glob, math, os, pickle, random, struct, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, reconstroi_faixa as RF

PASTA = os.path.join(caminhos.RAIZ, 'logs', 'lab', 'feixe13')
QUADRO, FILEIRA, COLUNA = 13, 54, 49              # a busca comeca no MB 49 da fileira 54
SLICE = ['168', '10', '3']                        # do cabecalho do 13: bit0 do slice data, QP, referencias ativas
INI = 246848                                      # o bit 0 do trecho: o fim do MB 43 da fileira 54, onde o dano comeca
PRECO = math.log(.035/.965)                       # por troca
CONTROLES = [(53, 49), (51, 49), (50, 48), (52, 47), (53, 70), (51, 70)]    # (fileira, 1o bloco)
REGISTRO = np.dtype([('t', '<i4', 5), ('bits', '<i4'), ('z', '<f4')])
INICIO = b'\0\0\0\1'


# ---- os bits ----

def sem_escape(nal):
    """NAL -> (RBSP, indice no NAL de cada byte do RBSP)."""
    o, ix, z = bytearray(), [], 0
    for i, y in enumerate(nal):
        if z >= 2 and y == 3: z = 0; continue
        o.append(y); ix.append(i); z = z + 1 if y == 0 else 0
    return bytes(o), ix


def com_escape(r):
    """RBSP -> NAL, com os 03 de escape."""
    o, z = bytearray(), 0
    for y in r:
        if z >= 2 and y <= 3: o.append(3); z = 0
        o.append(y); z = z + 1 if y == 0 else 0
    return bytes(o)


def troca(r, bits):
    """Copia de r com os bits trocados."""
    r = bytearray(r)
    for t in bits: r[t >> 3] ^= 128 >> (t & 7)
    return bytes(r)


def cabecalho_solto(r):
    """Os 21 bytes do cabecalho do quadro 13 como nao-referencia (nal_ref_idc 0, sem dec_ref_pic_marking), com o mesmo
    tamanho: e assim que o quadro entrou no treino do juiz. So serve para este quadro."""
    fim = '0' + '1' + '00000100001' + '1' + '011' + '011'
    h = ''.join(f'{x:08b}' for x in r[:21]); i = h.rfind(fim)
    if i <= 0 or not set(h[i + len(fim):]) <= {'1'}: raise SystemExit('o cabecalho do quadro 13 mudou')
    n = '000' + h[3:i] + h[i + 1:i + len(fim)]; n += '1'*(-len(n) % 8)
    return int(n, 2).to_bytes(len(n)//8, 'big')


class Fita:
    """O quadro 13 (com o patches.txt aplicado) e os 13 quadros antes dele."""
    def __init__(self):
        b, ix = f11.buffer(); self.off = ix[QUADRO][1] + 4
        nal = [bytes(b[ix[k][1] + 4:ix[k][1] + ix[k][2]]) for k in range(QUADRO + 1)]
        self.rbsp, self.no_nal = sem_escape(nal[QUADRO]); self.cab = cabecalho_solto(self.rbsp)
        ps = INICIO + RF.SPS + INICIO + RF.PPS
        self.antes = [ps + INICIO + nal[0]] + [INICIO + n for n in nal[1:QUADRO]]

    def quadro(self, r, ate=None):
        """O NAL do quadro 13 com o RBSP r, cortado no byte `ate`."""
        return INICIO + com_escape(self.cab + r[21:ate] + (b'\x80' if ate else b''))

    def no_arquivo(self, t):
        """`offset bit` do MP4 para o bit t do RBSP, como no patches.txt."""
        return '%d %d' % (self.off + self.no_nal[t >> 3], 7 - (t & 7))


# ---- o feixe_bloco ----

def compila():
    """Compila o feixe_bloco.c se ele for mais novo que o executavel. Devolve o caminho do executavel."""
    aqui = os.path.dirname(os.path.abspath(__file__)); exe = os.path.join(PASTA, 'feixe_bloco.exe')
    fontes = [os.path.join(aqui, f) for f in ('feixe_bloco.c', 'leitor_pb.h', 'leitor_pb_ctx.h')]
    if not os.path.exists(exe) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(exe):
        lib = subprocess.run(['pkg-config', '--cflags', '--libs', 'libavcodec', 'libavutil'], capture_output=True, text=True, check=True).stdout.split()
        subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-w', '-o', exe, fontes[0], *lib, '-lm'], check=True)
    return exe


def comecos(exe, r, mb):
    """O bit em que comeca cada MB do RBSP r, de 0 a mb-1."""
    f = os.path.join(PASTA, 'tmp', '%d_pos.rbsp' % os.getpid()); open(f, 'wb').write(r)
    try: return list(map(int, subprocess.run([exe, 'pos', f, *SLICE, str(mb)], capture_output=True, text=True, check=True).stdout.split()))
    finally: os.remove(f)


class Demora(Exception): """Uma parte com 3 trocas passou do tempo."""


def le_bloco(exe, fita, r, fil, col, j, ini, molde, k, nome, senha=None, parte=(0, 1)):
    """Todas as leituras do MB col+j com ate k trocas. r: o RBSP da hipotese; ini: o bit em que o MB comeca.
    parte: (qual, de quantas), para repartir o trabalho. Devolve (registros, impressao); registros None = repetida, outro
    processo tem a resposta. Com 3 trocas, passar de 90 s levanta Demora."""
    d = os.path.join(PASTA, 'tmp', '%d_%s_%d_' % (os.getpid(), nome, parte[0])); fim = ini + 200; arq = {x: d + x for x in ('pacotes', 'rbsp', 'molde', 'saida')}
    open(arq['rbsp'], 'wb').write(r); molde.astype(np.float32).tofile(arq['molde'])
    open(arq['pacotes'], 'wb').write(b''.join(struct.pack('i', len(x)) + x for x in fita.antes + [fita.quadro(r, fim//8 + 80)]))
    travou = 0
    try:
        for vez in range(4):
            if os.path.exists(arq['saida']): os.remove(arq['saida'])
            cmd = [exe, 'busca', arq['pacotes'], arq['rbsp'], os.path.join(PASTA, 'redes.bin'), arq['molde'], *SLICE, str(fil*120 + col), str(j), str(ini), str(fim), str(k), arq['saida']]
            try: p = subprocess.run(cmd + [senha if senha and vez == 0 else '-', *map(str, parte)], capture_output=True, text=True, timeout=90 if k >= 3 else 20)
            except subprocess.TimeoutExpired:           # ha leitura que trava o decodificador
                if k >= 3: raise Demora
                travou += 1
                if travou < 2: continue
                print('   PULADA: a hipotese %s travou o decodificador 2 vezes' % nome, flush=True); return np.zeros(0, REGISTRO), 'morta' + nome
            if p.returncode == 0 and p.stdout.strip(): return np.fromfile(arq['saida'], REGISTRO), p.stdout.split()[1]
            if p.returncode == 7: return None, p.stdout.split()[1]
            if p.returncode == 3: return np.zeros(0, REGISTRO), 'morta' + nome
    finally:
        for f in arq.values():
            if os.path.exists(f): os.remove(f)
    raise SystemExit('o feixe_bloco caiu: %s' % p)


def le_com_tres(ex, partes, nome, *resto):
    """O le_bloco com ate 3 trocas, repartido em `partes` processos pelo executor ex; se demorar, fica com 2 trocas e avisa.
    resto: de exe a molde. Devolve o mesmo que o le_bloco, na ordem de um processo so."""
    F = [ex.submit(le_bloco, *resto, 3, nome, None, (p, partes)) for p in range(partes)]
    try: R = [f.result() for f in F]
    except Demora: print('   CORTADA: a hipotese %s passou de 90 s com 3 trocas; fica com 2' % nome, flush=True); return ex.submit(le_bloco, *resto, 2, nome).result()
    y = np.concatenate([r[0] for r in R]); t = y['t']
    return y[np.lexsort([t[:, i] for i in range(4, -1, -1)] + [(t >= 0).sum(1)])], R[0][1]


# ---- o indicio: contorno, liso e brilho, na imagem em meia resolucao ----

def tira(fita, r, de, ate):
    """O brilho do quadro 13 em meia resolucao (540x960), so nas fileiras de..ate; fora delas e NaN, para nenhuma medida ler
    fora sem aviso. So a tira do ultimo quadro sai do FFmpeg: os 14 quadros inteiros custavam 5 vezes mais e, com varios
    juntos, 1 ou 2 em 100 vinham com lixo depois do ponto em que a leitura para."""
    h = (ate - de + 1)*16; n = h*1920; d = b''.join(fita.antes) + fita.quadro(r)
    cmd = [RF.FF, '-v', 'quiet', '-threads', '1', '-ec', '0', '-flags', 'output_corrupt+low_delay', '-f', 'h264', '-i', '-', '-vsync', 'passthrough',
           '-vf', 'select=gte(n\\,%d),extractplanes=y,crop=1920:%d:0:%d' % (QUADRO - 1, h, de*16), '-f', 'rawvideo', '-pix_fmt', 'gray', '-']
    for _ in range(4):
        p = subprocess.run(cmd, input=d, capture_output=True).stdout
        if len(p) and len(p) % n == 0: break
    else: raise SystemExit('tira: saida quebrada, %d bytes' % len(p))
    a = np.frombuffer(p, np.uint8)[-n:].reshape(h, 1920).astype(float); q = np.full((540, 960), np.nan)
    q[de*8:de*8 + h//2] = (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2])/4
    return q


def parecido(a, b):
    """Correlacao de duas areas, com piso no denominador para area lisa."""
    a = a - a.mean(); b = b - b.mean(); return float((a*b).mean()/(a.std()*b.std() + 1e-3))


class Indicio:
    """A nota de contorno e os descontos. As faixas dos descontos saem das fileiras certas 48 a 53 do proprio quadro."""
    def __init__(self, fita, tipo):
        self.fita, self.tipo = fita, tipo
        if tipo == 'nenhum': return
        e = np.load(os.path.join(PASTA, 'estampa.npz')); self.janelas, self.estampa = e['blocos'].tolist(), e['E']      # E[janela, fileira-48, 3, 8, 96]
        m = np.load(os.path.join(PASTA, 'contorno.npz')); self.media, self.desvio, self.peso = m['media'], m['desvio'], m['peso']
        q = tira(fita, fita.rbsp, 42, 53)
        if tipo in ('liso', 'tudo'):
            v = np.array([self.textura(q, r, c) for r in range(48, 54) for c in range(66, 119)]); self.liso = float(np.quantile(v, .25)), float(v.std())
        if tipo in ('brilho', 'tudo'):
            onde = [(r, c) for r in range(48, 54) for c in range(60, 119)]
            self.clareia = np.quantile(np.abs([self.degrau(q, *x) for x in onde]), [.75, .95]); self.escuro = np.quantile(np.array([self.segue_escuro(q, *x) for x in onde]), [.25, .02])

    def contorno(self, q, r, c):
        """Regressao logistica de 6 medidas nos blocos c-2..c. Separa a certa da falsa lisa com 0,76 fora do treino (0,5 = sorte)."""
        i = max(k for k, b in enumerate(self.janelas) if b <= c - 2); o = (c - 2 - self.janelas[i])*8; x = (c - 2)*8
        w, a = q[r*8:r*8 + 8, x:x + 24], q[r*8 - 8:r*8, x:x + 24]; P = [p[:, o:o + 24] for p in self.estampa[i, r - 48]]; m = np.mean(P, 0)
        bordas = lambda a: np.concatenate([np.diff(a, axis=1).ravel(), np.diff(a, axis=0).ravel()]); s = np.log((w.std() + .3)/(a.std() + .3))
        v = [np.mean([parecido(w, p) for p in P]), parecido(bordas(w), bordas(m)), parecido(np.diff(w[0]), np.diff(a[-1])),
             parecido(np.diff(w[:3].mean(0)), np.diff(a[-3:].mean(0))), s, abs(s)]
        return (np.c_[(np.atleast_2d(v) - self.media)/self.desvio, np.ones(1)] @ self.peso)[0]

    def textura(self, q, r, c):
        """Log da textura dos blocos c-2..c sobre a da fileira de cima."""
        x = (c - 2)*8; return float(np.log((q[r*8:r*8 + 8, x:x + 24].std() + .1)/(q[r*8 - 8:r*8, x:x + 24].std() + .1)))

    def degrau(self, q, r, c):
        """Quanto os blocos c-5..c sao mais claros que as 8 linhas de cima."""
        a, b = max(c - 5, 55)*8, c*8 + 8; return float(q[r*8:r*8 + 8, a:b].mean() - q[r*8 - 4:r*8, a:b].mean())

    def segue_escuro(self, q, r, c):
        """Das colunas escuras logo acima dos blocos c-5..c, quantas seguem escuras (1 se forem poucas para medir)."""
        a, b = max(c - 5, 55)*8, c*8 + 8; ref = np.median(q[r*8 - 48:r*8, 55*8:119*8]); m = q[r*8 - 2:r*8, a:b].mean(0) < ref - .25
        return float((q[r*8:r*8 + 8, a:b].mean(0)[m] < ref).mean()) if m.sum() >= 8 else 1.

    def nota(self, r, fil, c):
        """O indicio do bloco c para o RBSP r; 0 antes do 66, onde ainda nao ha 3 blocos com estampa."""
        if self.tipo == 'nenhum' or c - 2 < self.janelas[0]: return 0.
        q = tira(self.fita, r, fil - 6, fil); v = float(np.clip(self.contorno(q, fil, c)/3, -1, 1)); corta = lambda x: float(np.clip(x, 0, 1))
        if self.tipo in ('liso', 'tudo'): v -= corta((self.liso[0] - self.textura(q, fil, c))/self.liso[1])
        if self.tipo in ('brilho', 'tudo'):
            (d1, d2), (e1, e2) = self.clareia, self.escuro; v = v - corta((abs(self.degrau(q, fil, c)) - d1)/(d2 - d1)) - corta((e1 - self.segue_escuro(q, fil, c))/(e1 - e2))
        return v


# ---- a busca ----

def caminho(nome): return os.path.join(PASTA, nome + '.pkl')


def abre(nome):
    """A busca gravada: partida (bits do trecho), familias, etapas (lista por bloco de (soma, bit, trocas, notas, bits por
    bloco)) e indicio (soma por conjunto de trocas)."""
    if not os.path.exists(caminho(nome)): raise SystemExit('nao ha a busca %s em %s' % (nome, PASTA))
    return pickle.load(open(caminho(nome), 'rb'))


def grava(nome, d):
    """Grava num arquivo a parte e troca: uma parada no meio nao estraga a busca."""
    pickle.dump(d, open(caminho(nome) + '.novo', 'wb')); os.replace(caminho(nome) + '.novo', caminho(nome))


def avanca(nome, d, blocos, op, fil=FILEIRA, col=COLUNA, certos=None, pos=None):
    """Avanca a busca d. certos e pos: nos controles, os erros plantados e o comeco de cada MB da fileira boa."""
    fita = op.fita; base = troca(fita.rbsp, certos if certos is not None else [INI + x for x in d['partida']]); ind = Indicio(fita, op.indicio)
    m = np.load(os.path.join(PASTA, 'moldes.npz')); moldes = {(int(r), int(c)): g for (r, c), g in zip(m['rc'], m['G'])}
    fam = lambda t: next((f for f, b in d['familias'].items() if {INI + x for x in b} <= set(t)), '-'); soma = d['indicio']; V = op.vagas
    for _ in range(blocos):
        n = len(d['etapas']) - 1; c = col + n; j = n % 3; B = d['etapas'][-1]; t0 = time.time()
        if c > 119: print('fim da fileira'); break
        if (fil, c - j) not in moldes: print('sem molde para o bloco %d' % c); break
        senha = os.path.join(PASTA, 'tmp', '%d_senha%d_' % (os.getpid(), c))
        def de(i): return op.exe, fita, troca(base, B[i][2]), fil, c - j, j, B[i][1], moldes[fil, c - j]
        with ThreadPoolExecutor(op.processos) as ex:
            R = [le_com_tres(ex, op.processos, '%s_%d' % (nome, i), *de(i)) for i in range(min(op.tres, len(B)))]
            R += ex.map(lambda i: le_bloco(*de(i), 2, '%s_%d' % (nome, i), senha), range(len(R), len(B)))
        for f in glob.glob(glob.escape(senha) + '*'): os.remove(f)
        dono = {(i < op.tres, h): y for i, (y, h) in enumerate(R) if y is not None}; repetidas = sum(y is None for y, _ in R)
        R = [dono[i < op.tres, h] if y is None else y for i, (y, h) in enumerate(R)]; t1 = time.time(); H = []
        for (s, p, t, z, b), y in zip(B, R):            # os filhos: no maximo V por hipotese
            v = y['z'] + (y['t'] >= 0).sum(1)*PRECO
            for k in np.argsort(-v)[:V]:
                H.append((s + float(v[k]), p + int(y['bits'][k]), t + tuple(p + int(x) for x in y['t'][k] if x >= 0), z + [round(float(y['z'][k]), 1)], b + [int(y['bits'][k])], soma.get(t, 0.)))
        if not H: print('nenhuma hipotese le o bloco %d' % c); break
        H.sort(key=lambda x: -x[0]); fs = sorted({fam(x[2]) for x in H}); nf = len(fs)
        def escolhe(h, a, q):                           # as a melhores so pelo juiz e, do resto, as q melhores com o indicio
            um_ = h[:a]; ja = {x[2] for x in um_}; return um_ + [x for x in sorted(h, key=lambda x: -x[0] - x[5]) if x[2] not in ja][:q]
        olha = [x for f in fs for x in escolhe([x for x in H if fam(x[2]) == f], 3*V//2//nf, 3*V//2//nf)]
        with ThreadPoolExecutor(op.processos) as ex: k = list(ex.map(lambda x: op.peso*ind.nota(troca(base, x[2]), fil, c), olha))
        olha = sorted([x[:5] + (x[5] + y,) for x, y in zip(olha, k)], key=lambda x: -x[0]); N = []
        for f in fs:
            a = escolhe([x for x in olha if fam(x[2]) == f], V//2//nf, V//nf - V//2//nf); N += a; m1 = max(a, key=lambda x: x[0] + x[5])
            if nf > 1: print('   familia %s: juiz %.1f, indicio somado %.2f, trocas ...%s' % (f, m1[0], m1[5], [x - INI for x in m1[2][-5:]]), flush=True)
        N.sort(key=lambda x: -x[0] - x[5]); soma.update({x[2]: x[5] for x in N}); d['etapas'].append([x[:5] for x in N]); grava(nome, d); s = ''
        if certos is not None:
            fim = pos[fil*120 + c + 1]; e = tuple(x for x in certos if x < fim); perto = lambda t: tuple(y for y in t if y < fim - 9)
            ok = [i for i, x in enumerate(N) if x[2] == e and x[1] == fim]; quase = [i for i, x in enumerate(N) if x[1] == fim and perto(x[2]) == perto(e)]
            s = ' | certa (%d erros): %s' % (len(e), 'posicao %d' % (ok[0] + 1) if ok else 'quase, na %d' % (quase[0] + 1) if quase else 'perdida')
        print('%s bloco %d | %d leituras | melhor: juiz %.1f, indicio somado %.2f, %d trocas novas%s | repetidas %d | %.0f s, %.0f nas trocas' % (
            nome, c, sum(map(len, R)), N[0][0], N[0][5], len(N[0][2]), s, repetidas, time.time() - t0, t1 - t0), flush=True)


def controle(q, blocos, op):
    """Uma fileira boa com 3,5% de erros plantados (sorteio fixo) e o comeco certo, sempre desde o 1o bloco."""
    fil, col = CONTROLES[q]; pos = comecos(op.exe, op.fita.rbsp, 54*120); ini = pos[fil*120 + col]; g = random.Random(900 + q)
    certos = [p for p in range(ini, ini + 4000) if g.random() < .035]
    avanca('controle%d' % q, dict(partida=(), familias={}, etapas=[[(0., ini, (), [], [])]], indicio={}), blocos, op, fil, col, certos, pos)


def novo(nome, pai, bloco, quais, familias):
    """Busca nova a partir das hipoteses `quais` do pai no fim do bloco. pai `bits:15,32,...` comeca do zero, no MB 49."""
    if os.path.exists(caminho(nome)): raise SystemExit('a busca %s ja existe' % nome)
    if pai.startswith('bits:'):
        partida = tuple(map(int, pai[5:].split(','))); ini = comecos(compila(), troca(Fita().rbsp, [INI + x for x in partida]), FILEIRA*120 + COLUNA + 1)[-1]
        d = dict(partida=partida, familias=familias, etapas=[[(0., ini, (), [], [])]], indicio={})
    else:
        d = abre(pai); k = bloco - COLUNA + 1; N = d['etapas'][k]; d['etapas'] = d['etapas'][:k] + [[N[i - 1] for i in quais]]; d['familias'] = familias or d['familias']
    grava(nome, d); print('%s: %d hipoteses, no fim do bloco %d' % (nome, len(d['etapas'][-1]), COLUNA + len(d['etapas']) - 2))


def lista(nome, bloco, quantas):
    """Imprime as melhores hipoteses de um bloco."""
    d = abre(nome); fita = Fita(); k = bloco - COLUNA + 1 if bloco else len(d['etapas']) - 1
    print('# HIPOTESES, nao consertos. Partida: %s = %s' % (d['partida'], ' | '.join(fita.no_arquivo(INI + x) for x in d['partida'])))
    for i, (s, p, t, z, b) in enumerate(d['etapas'][k][:quantas]):
        print('%d. ate o bloco %d | soma %.1f | trocas novas %s | notas %s | no arquivo: %s' % (i + 1, COLUNA + k - 1, s, [x - INI for x in t], z, ' | '.join(map(fita.no_arquivo, t))))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); s = a.add_subparsers(dest='modo', required=True)
    x = s.add_parser('novo'); x.add_argument('nome'); x.add_argument('pai'); x.add_argument('bloco', type=int); x.add_argument('posicoes'); x.add_argument('--familia', action='append', default=[])
    for m, q in (('avanca', str), ('controle', int)):
        x = s.add_parser(m); x.add_argument('nome', type=q); x.add_argument('blocos', type=int); x.add_argument('--vagas', type=int, default=60); x.add_argument('--processos', type=int, default=8)
        x.add_argument('--tres', type=int, default=0); x.add_argument('--indicio', choices=('brilho', 'liso', 'tudo', 'contorno', 'nenhum'), default='brilho'); x.add_argument('--peso', type=float, default=1.)
    x = s.add_parser('lista'); x.add_argument('nome'); x.add_argument('bloco', type=int, nargs='?'); x.add_argument('quantas', type=int, nargs='?', default=10)
    op = a.parse_args(); os.makedirs(os.path.join(PASTA, 'tmp'), exist_ok=True)
    if op.modo == 'novo': return novo(op.nome, op.pai, op.bloco, [int(i) for i in op.posicoes.split(',')], {f.split('=')[0]: tuple(map(int, f.split('=')[1].split(','))) for f in op.familia})
    if op.modo == 'lista': return lista(op.nome, op.bloco, op.quantas)
    op.fita, op.exe = Fita(), compila()
    if op.modo == 'controle': controle(op.nome, op.blocos, op)
    else: avanca(op.nome, abre(op.nome), op.blocos, op)


if __name__ == '__main__': main()
