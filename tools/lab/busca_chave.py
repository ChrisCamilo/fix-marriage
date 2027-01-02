"""busca_chave.py -- a busca bloco a bloco do quadro 13 com a chave da memoria e dois juizes: em fileiras boas com erros plantados, ou na 54.

uso (da raiz): python tools/lab/busca_chave.py confere                               as provas (uns 20 s); sai com 0 se tudo se mantem
               python tools/lab/busca_chave.py duvida [semente]                      quanto cada juiz separa a certa das falsas (uns 30 s)
               python tools/lab/busca_chave.py controle <fileira> <coluna> <blocos> <semente> [opcoes]
                                                                                     a busca inteira contra a resposta. Salva a cada
                                                                                     bloco em logs/lab/feixe13/; repetir continua dali
               python tools/lab/busca_chave.py fileira54 <blocos> [opcoes]          a busca de verdade, do bloco 43 em diante, sem resposta para conferir
               python tools/lab/busca_chave.py confianca [vivas.pkl bloco]           quanto crer em cada troca: a regra medida nos controles salvos
                                                                                     com --rede --fora, e aplicada as vivas da fileira 54
               python tools/lab/busca_chave.py largura                               a busca caberia na fileira 54? So conta (~4 s)
  --vagas 140         hipoteses vivas por bloco
  --leituras 200000   leituras por hipotese e bloco. A certa de um bloco de 7 trocas apareceu na 190 mil. Com --rede a lista e guiada pela
                      nota parcial (simbolos.c), e 3000 a 5000 bastam: a certa de um bloco de 8 trocas sai em 3000
  --corte 9           larga a hipotese que fica mais que isto atras da melhor
  --fora              testa tambem bits nao suspeitos (~5% dos erros); sem ela, so os suspeitos, e o limite de leituras rende mais
  --processos 12      programas ao mesmo tempo
  --rede              troca a nota dos simbolos pela da rede do juiz_forte.py (`rede 49` para os controles, `rede 54` para a fileira 54)
  --desiste 0         no controle: para quando a certa sumiu das vivas ha tantos blocos (0 = nunca)
  --celula            com a rede: cada bit tem a sua chance de troca (chave_flash.py, `chance`: metade da pagina, celulas de cima e de baixo, e, fora dos
                      suspeitos, so dois niveis), no lugar de CUSTO e CUSTO_FORA. Nos controles os erros tambem se plantam assim
  --guia              com a rede: a fila de leituras e guiada pelo ganho da rede, nao pela nota rapida
  --folga 0           com a rede: cada hipotese le enquanto o melhor comeco da fila dela fica a ate tantos pontos da 1a, com teto de 20 mil leituras (2 mil nos
                      juizes). No lugar de --leituras e --fundo: as boas leem muito, as ruins quase nada. Usar 12, com --vagas 3000 e --corte 12
  --fundo 0           com a rede: quantas das primeiras hipoteses leem 10 vezes mais fundo e mandam 5 vezes mais leituras aos juizes. Usar 30 a 40: sem
                      isso a certa muitas vezes nem chega a eles (docs/LABORATORIO.md, 18)

O que muda da busca do feixe.py: (1) as trocas testadas sao as que a memoria permite (tools/medidas/chave_flash.py), ate 12 por bloco,
das mais provaveis para as menos; (2) a nota soma dois juizes: o de imagem (as redes de feixe13/) e o de simbolos (simbolos.h). Nota de
um bloco = 0,8 x imagem + 0,6 x simbolos - custo das trocas, em logaritmo natural. Os pesos sairam dos lugares de `duvida`.

Os erros se plantam do jeito que a memoria erra: 1 bit em 8 no estado que falha, e destes 28% trocados; outro 1 em 8 parece suspeito e
esta certo; fora, 0,15%. Precisa de logs/lab/feixe13/ (redes.bin e moldes.npz, fora do git; o treina_juiz.py os refaz). Medidas: docs/LABORATORIO.md, 15.
Os moldes da coluna 43 em diante: treina_juiz.moldes44(). O que sair daqui e hipotese, nunca linha do patches.txt.
"""
import argparse, glob, math, os, pickle, random, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import feixe as F

CUSTO, CUSTO_FORA = -math.log(.22/.78), -math.log(.0015/.9985)       # de uma troca em bit suspeito e fora dele
IMAGEM, SIMBOLOS = .8, .6*math.log(2)                                # pesos dos juizes; o de simbolos vem em bits
IMAGEM_REDE = .4                                                     # o de imagem quando a rede entra; o dela fica no dos simbolos
PRIMEIRAS = 400                                                      # leituras por hipotese e bloco que passam pela rede e pelo juiz de imagem, as melhores sem eles
FUNDO, FUNDO_JUIZ = 10, 5                                            # quantas vezes mais leituras, e mais PRIMEIRAS, para as hipoteses do --fundo
TETO, TETO_JUIZ = 20000, 2000                                         # com --folga: leituras por hipotese, e as que vao aos juizes, no maximo
LOTE = 6                                                             # hipoteses por programa
NUNCA = 40.                                                          # custo que tira do alcance o bit nao suspeito
LIDA = np.dtype([('t', '<i4', 12), ('bits', '<i4'), ('g', '<f4'), ('rede', '<f4'), ('custo', '<f4')])
REGISTRO = np.dtype([('t', '<i4', 12), ('bits', '<i4'), ('z', '<f4')])
LUGARES = [(50, 48, 6), (51, 49, 6), (51, 58, 3), (51, 70, 6), (51, 112, 6), (52, 47, 6), (53, 49, 6), (53, 55, 6), (53, 64, 3), (53, 70, 6),
           (53, 76, 3), (53, 82, 3), (53, 88, 3), (53, 94, 3), (53, 100, 3), (53, 106, 3), (53, 112, 6)]      # onde ha molde: fileira, coluna, blocos


class Banca:
    """O quadro, os programas e os moldes; uma por corrida."""
    def __init__(self, rede=None):
        self.rede = rede and os.path.join(caminhos.RAIZ, 'logs', 'lab', 'juiz_forte', 'rede_%d.bin' % rede); self.fita, self.exe, self.sim = F.Fita(), F.compila(), compila(); self.molde = {(int(r), int(c)): g for a in ('moldes44.npz', 'moldes.npz') if os.path.exists(os.path.join(F.PASTA, a)) for m in [np.load(os.path.join(F.PASTA, a))] for (r, c), g in zip(m['rc'], m['G'])}
        self.custos, self.guia = None, False                        # custo da troca de cada bit, e quem guia a fila: ver --celula e --guia
        self.pos = F.comecos(self.exe, self.fita, self.fita.rbsp, 54*120); self.tmp = os.path.join(F.PASTA, 'tmp', 'chave%d_' % os.getpid())

    def janela(self, fil, col, c):
        """O lugar do bloco c na janela de 3: contada de col, ou do 44 se col for 43. No fim da fileira, a que tiver molde."""
        j = 0 if c == 43 else (c - max(col, 44)) % 3; return next(k for k in (j, 0, 1, 2) if (fil, c - k) in self.molde)

    def le(self, r, fil, c, col, ini, suspeitos, leituras, fora, nome):
        """As leituras do bloco c do RBSP r, que comeca no bit ini, com a nota do juiz de imagem. A janela dele tem 3 blocos, contados de col, ou do 44 se
        col for 43, que fica com uma janela so dele."""
        d = self.tmp + nome + '_'; j = self.janela(fil, col, c); open(d + 'r', 'wb').write(r); self.molde[fil, c - j].astype(np.float32).tofile(d + 'm'); np.r_[suspeitos.astype(np.uint8), np.zeros(4096, np.uint8)].tofile(d + 'k')
        try:
            p = subprocess.run([self.exe, 'busca', self.fita.refs, d + 'r', os.path.join(F.PASTA, 'redes.bin'), d + 'm', *self.fita.slice, self.fita.pesos, str(fil*120 + c - j), str(j), str(ini), str(ini + 200), '0', d + 's', '-', '0', '1', '0', '0',
                                d + 'k', str(CUSTO), str(CUSTO_FORA if fora else NUNCA), str(leituras), '16'], capture_output=True, text=True, timeout=300)
            if p.returncode not in (0, 3): raise SystemExit('o feixe_bloco caiu: %s' % p)
            return np.fromfile(d + 's', REGISTRO) if p.returncode == 0 else np.zeros(0, REGISTRO)
        finally:
            for x in 'rmks':
                if os.path.exists(d + x): os.remove(d + x)

    def simbolos(self, base, mb0, trocas, andados, q, nome, resto=None):
        """O ganho em bits de cada leitura q (12 trocas, bits do RBSP, -1 = nada) da hipotese que partiu do MB mb0, ja andou `andados`
        blocos e tem `trocas`. Devolve (ganho, bits lidos); com a rede e o resto da nota (em bits), tambem o ganho dela, -99 fora das PRIMEIRAS."""
        d = self.tmp + nome + '_'; open(d + 'b', 'wb').write(base); r = resto is not None; e = np.concatenate([[mb0, len(trocas), andados, len(q)], list(trocas), np.asarray(q).ravel()]).astype(np.int32).tobytes(); open(d + 'e', 'wb').write(e + (np.asarray(resto, np.float32).tobytes() if r else b''))
        try: subprocess.run([self.sim, 'nota', self.fita.refs, d + 'b', *self.fita.slice, self.fita.pesos, d + 'e', d + 'n'], check=True, timeout=300, env=dict(os.environ, REDE=self.rede, PRIMEIRAS=str(PRIMEIRAS)) if r else None); return np.fromfile(d + 'n', np.float32).reshape(-1, 2 + r).T
        finally:
            for x in 'ben':
                if os.path.exists(d + x): os.remove(d + x)

    def julga(self, base, fil, col, c, ini, trocas, suspeitos, leituras, fora, nome):
        """Le o bloco c depois da hipotese `trocas` e da a nota. Devolve (leituras, imagem, simbolos, custo). Com a rede, os simbolos sao a
        nota dela, so das PRIMEIRAS leituras."""
        y = self.le(F.troca(base, trocas), fil, c, col, ini, suspeitos, leituras, fora, nome); q = y['t']; ok = q >= 0
        if not len(y): return y, *np.zeros((3, 0))
        cu = np.where(ok, np.where(suspeitos[np.minimum(ini + q, len(suspeitos) - 1)], CUSTO, CUSTO_FORA), 0).sum(1); im = y['z'].astype(float)
        g, b, *r = self.simbolos(base, fil*120 + col, trocas, c - col, np.where(ok, q + ini, -1), nome, (IMAGEM*im - cu)/math.log(2) if self.rede else None)
        if (b != y['bits']).any(): raise SystemExit('os dois programas leram diferente no bloco %d' % c)
        if r: k = r[0] > -99; return y[k], im[k]*IMAGEM_REDE/IMAGEM, r[0][k].astype(float), cu[k]
        return y, im, g.astype(float), cu

    def lote(self, base, fil, col, c, V, suspeitos, leituras, fora, nome, primeiras=None, pisos=None):
        """O bloco c para varias hipoteses V [(bit, trocas)], com a rede: o simbolos.c enumera e da a nota rapida a todas as leituras; so as
        PRIMEIRAS de cada uma passam pela rede e pelo juiz de imagem. pisos: de cada hipotese, a nota (sem a imagem) abaixo da qual ela para de ler.
        Devolve [(leituras, imagem ja no peso da rede, rede, custo)]."""
        d = self.tmp + nome + '_'; open(d + 'b', 'wb').write(base); np.concatenate([[fil*120 + col]] + [[len(t), c - col, int(1000*p/math.log(2)) or 1 if pisos else 0, *t] for (_, t), p in zip(V, pisos or [0]*len(V))]).astype(np.int32).tofile(d + 'e'); np.r_[suspeitos.astype(np.uint8), np.zeros(4096, np.uint8)].tofile(d + 'k')
        j = self.janela(fil, col, c); self.molde[fil, c - j].astype(np.float32).tofile(d + 'm'); custos = [str(CUSTO), str(CUSTO_FORA if fora else NUNCA)]; R = []; amb = dict(os.environ, REDE=self.rede)
        if self.guia: amb['GUIA_REDE'] = '1'
        if self.custos is not None: self.custos.tofile(d + 'c'); amb['CUSTOS'] = d + 'c'
        try:
            subprocess.run([self.sim, 'busca', self.fita.refs, d + 'b', *self.fita.slice, self.fita.pesos, d + 'e', d + 'n', d + 'k', *custos, str(leituras), str(primeiras or PRIMEIRAS)], check=True, timeout=900, env=amb); x = open(d + 'n', 'rb').read(); o = 0
            for ini, t in V:
                n = int.from_bytes(x[o:o + 4], 'little'); y = np.frombuffer(x, LIDA, n, o + 4); o += 4 + n*LIDA.itemsize; im = np.zeros(0)
                if n:
                    open(d + 'r', 'wb').write(F.troca(base, t)); y['t'].tofile(d + 'l')
                    subprocess.run([self.exe, 'busca', self.fita.refs, d + 'r', os.path.join(F.PASTA, 'redes.bin'), d + 'm', *self.fita.slice, self.fita.pesos, str(fil*120 + c - j), str(j), str(ini), str(ini + 400), '0', d + 's', '-', '0', '1', '0', '0',
                                    d + 'k', *custos, '1', '16'], check=True, capture_output=True, timeout=300, env=dict(os.environ, LISTA=d + 'l')); z = np.fromfile(d + 's', REGISTRO)
                    if len(z) != n or (z['bits'] != y['bits']).any() or (z['t'] != y['t']).any(): raise SystemExit('os dois programas leram diferente no bloco %d' % c)
                    im = z['z'].astype(float)*IMAGEM_REDE/IMAGEM
                R.append((y, im, y['rede'].astype(float), y['custo'].astype(float)))
            return R
        finally:
            for x in 'benkmrlsc':
                if os.path.exists(d + x): os.remove(d + x)

    def problema(self, fil, col, blocos, semente, celula=False):
        """Erros plantados a partir do bloco (fil, col). Devolve (bit onde comeca, suspeitos, erros, RBSP estragado). Com `celula`, cada suspeito tem a sua
        chance, e self.custos fica com os custos."""
        ini = self.pos[fil*120 + col]
        if celula: q, err = planta_celula(len(self.fita.rbsp)*8, ini, self.pos[min(fil*120 + col + blocos, 54*120 - 1)] - ini + 600, np.random.default_rng(semente*7919 + fil)); self.custos = custo(q); return ini, q > .01, err, F.troca(self.fita.rbsp, err)
        sus, err = planta(len(self.fita.rbsp)*8, ini, self.pos[min(fil*120 + col + blocos, 54*120 - 1)] - ini + 600, random.Random(semente*7919 + fil)); return ini, sus, err, F.troca(self.fita.rbsp, err)


    def fileira54(self, celula=False):
        """O dano de verdade: (bit onde comeca o bloco 43, suspeitos pela chave, None, RBSP como esta). O dano comeca 37 bits depois, no F.INI,
        dentro do 43; nada se troca antes dele. Com `celula`, self.custos fica com os custos."""
        sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]; import chave_flash as CF
        n = 8*len(self.fita.rbsp); t = np.arange(F.INI, n); sus = np.zeros(n, bool); ab = (self.fita.off + np.array(self.fita.no_nal)[t >> 3])*8 + (t & 7); ch = CF.Chave(); sus[t] = ch.olha(ab)[1]
        if celula: q = np.zeros(n); q[t] = ch.chance(ab); self.custos = custo(q)
        return F.comecos(self.exe, self.fita, self.fita.rbsp, 54*120 + 44)[-1], sus, None, self.fita.rbsp


def compila():
    """Compila o simbolos.c se ele for mais novo que o executavel. Devolve o caminho."""
    aqui = os.path.dirname(os.path.abspath(__file__)); exe = os.path.join(F.PASTA, 'simbolos.exe'); fontes = [os.path.join(aqui, f) for f in ('simbolos.c', 'simbolos.h', 'campos_rede.h', 'rede_juiz.h', 'monta_p.h', 'leitor_pb.h', 'leitor_pb_ctx.h')]
    if not os.path.exists(exe) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(exe): subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-w', '-o', exe, fontes[0], '-lm'], check=True)
    return exe


def planta(total, ini, n, g):
    """Suspeitos e erros em n bits desde ini, como a memoria faz (ver o topo). g: random.Random. Devolve (mascara, lista de erros)."""
    sus = np.zeros(total, bool); err = []
    for p in range(ini, ini + n):
        if g.random() < .25:
            if g.random() < .5:
                if g.random() < .28: err.append(p); sus[p] = 1
            else: sus[p] = 1
        elif g.random() < .0015: err.append(p)
    return sus, err


def custo(q):
    """O custo da troca de cada bit, pela chance dela; 0 vira NUNCA."""
    return np.where(q > 0, -np.log(np.maximum(q, 1e-12)/(1 - q)), NUNCA).astype(np.float32)


def planta_celula(total, ini, n, g, metade=.243):
    """Como planta(), mas com a chance de cada celula: a taxa da metade da pagina da fileira 54 vezes a razao medida para celulas de cima e de baixo sorteadas, e,
    fora dos suspeitos, so os niveis 4 e 5. g: np.random.Generator. Devolve (chance de troca de cada bit, lista de erros)."""
    sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]; import chave_flash as CF
    R = CF.le_taxas()[1]; z, u = g.integers(0, 8, n), g.random(n); x = metade*R[g.integers(0, 8, n), g.integers(0, 8, n)]; q = np.zeros(total)     # z: 0 = o estado que falha; 1 = o que se confunde com ele; 2 e 3 = niveis 4 e 5
    e = u < np.where(z == 0, x, np.where(z == 1, 0, np.where(z < 4, CF.FORA, CF.NUNCA))); q[ini:ini + n] = np.where((z == 1) | (z == 0) & e, x/(1 + x), np.where((z == 2) | (z == 3), CF.FORA, CF.NUNCA)); return q, [int(p) for p in ini + np.nonzero(e)[0]]


def certa(y, ini, fim, err):
    """O indice da leitura certa em y, ou None."""
    e = [x - ini for x in err if ini <= x < fim]; k = np.nonzero((y['t'] == (e + [-1]*12)[:12]).all(1) & (y['bits'] == fim - ini))[0] if len(e) <= 12 else []; return int(k[0]) if len(k) else None


def controle(b, fil, col, blocos, semente, op):
    """A busca com os erros plantados. Cada bloco grava as vivas; diz a nota e o lugar da certa. Devolve o lugar dela no fim, ou None."""
    ini, sus, err, base = b.problema(fil, col, blocos, semente, op.celula) if fil < 54 else b.fileira54(op.celula); b.guia = op.guia; arq = os.path.join(F.PASTA, 'chave_%d_%d_s%d_v%d_l%d%s.pkl' % (fil, col, semente, op.vagas, op.leituras, ('_fora' if op.fora else '') + ('_rede' if op.rede else '') + ('_f%d' % op.fundo if op.fundo else '') + '_celula'*op.celula + '_guia'*op.guia + ('_folga%g' % op.folga if op.folga else '')))
    E = pickle.load(open(arq, 'rb')) if os.path.exists(arq) else []; lug = None              # E[n]: as vivas depois do bloco n: (nota, onde parou, trocas, [(imagem, simbolos)])
    viu = -1                                                                                # ultimo bloco em que a certa estava viva
    for n in range(blocos):
        c = col + n; fim = b.pos[fil*120 + c + 1] if fil < 54 else 0; t0 = time.time()
        if n == len(E):
            topo = [-1e9]                            # a maior nota ja vista no bloco: o que fica abaixo dela menos o corte nao entra na memoria
            def filhas(i, y, im, si, cu):
                s, p, t, z = V[i]; v = IMAGEM*im + SIMBOLOS*si - cu; topo[0] = max(topo[0], s + float(v.max()) if len(v) and (fil < 54 or n) else -1e9)
                return [(s + float(v[k]), p + int(y['bits'][k]), t + tuple(p + int(x) for x in y['t'][k] if x >= 0), z + [(round(float(im[k]), 1), round(float(si[k]), 1))]) for k in np.argsort(-v)[:op.vagas] if s + v[k] > topo[0] - op.corte and (fil < 54 or n or all(p + x >= F.INI for x in y['t'][k] if x >= 0))], len(y)
            V = E[-1] if E else [(0., ini, (), [])]
            def algumas(q):
                fundo = q[0] < op.fundo
                if op.folga: return [filhas(i, *r) for i, r in zip(q, b.lote(base, fil, col, c, [V[i][1:3] for i in q], sus, TETO, op.fora, 'h%d' % q[0], TETO_JUIZ, [V[0][0] - op.folga - V[i][0] for i in q]))]
                if op.rede: return [filhas(i, *r) for i, r in zip(q, b.lote(base, fil, col, c, [V[i][1:3] for i in q], sus, op.leituras*(FUNDO if fundo else 1), op.fora, 'h%d' % q[0], PRIMEIRAS*(FUNDO_JUIZ if fundo else 1)))]
                return [filhas(i, *b.julga(base, fil, col, c, *V[i][1:3], sus, op.leituras, op.fora, 'h%d' % i)) for i in q]
            Q = [range(i, min(i + LOTE, len(V))) for i in range(0, len(V), LOTE)] if op.rede else [[i] for i in range(len(V))]
            with ThreadPoolExecutor(op.processos) as ex: R = [r for x in ex.map(algumas, Q) for r in x]
            H = sorted((h for r, _ in R for h in r), key=lambda h: -h[0])
            if not H: print('nenhuma hipotese le o bloco %d' % c); return None
            E.append([h for h in H[:op.vagas] if h[0] > H[0][0] - op.corte]); pickle.dump(E, open(arq + '.novo', 'wb')); os.replace(arq + '.novo', arq); conta = ' de %d leituras, %.0f s' % (sum(x for _, x in R), time.time() - t0)
        else: conta = ' (ja feito)'
        if fil == 54:
            w = np.exp([h[0] - E[n][0][0] for h in E[n]]); w /= w.sum(); print('bloco %d: vivas %3d%s | a 1a: nota %.1f, %d trocas, para no bit %d, %.0f%% do peso' % (c, len(E[n]), conta, E[n][0][0], len(E[n][0][2]), E[n][0][1] - ini, 100*w[0]), flush=True); continue
        q = {x for x in err if x < fim}; lug = next((i + 1 for i, h in enumerate(E[n]) if set(h[2]) == q), None); m = E[n][0]
        print('bloco %d: %2d erros ate aqui | vivas %3d%s | certa em %s | a 1a: nota %.1f, %d trocas certas, %d inventadas, faltam %d' % (c, len(q), len(E[n]), conta, lug, m[0], len(q & set(m[2])), len(set(m[2]) - q), len(q - set(m[2]))), flush=True)
        viu = n if lug else viu
        if op.desiste and n - viu >= op.desiste: print('a certa sumiu ha %d blocos: parei' % op.desiste); return None
    w = np.exp([h[0] - E[-1][0][0] for h in E[-1]]); w /= w.sum()
    if fil == 54: return E
    for d in range(col, col + blocos): a, f = b.pos[fil*120 + d], b.pos[fil*120 + d + 1]; e = {x for x in err if a <= x < f}; ok = np.array([{x for x in h[2] if a <= x < f} == e for h in E[-1]]); print('  bloco %d, %d erros: certo em %.0f%% do peso das vivas' % (d, len(e), 100*w[ok].sum()))
    return lug


def subidas(E, fim):
    """Para cada bloco da 1a de E[fim]: (bloco, bit onde comeca, bit onde para, subida, trocas dele). Subida = a maior nota dali ate o fim menos a de antes do
    bloco: o quanto o que veio depois confirma a leitura dele."""
    h = E[fim][0]; s, p, r = [], [], []
    for n in range(fim + 1):                         # o antepassado da 1a entre as vivas de cada bloco
        a = [x for x in E[n] if x[3] == h[3][:n + 1] and x[2] == h[2][:len(x[2])] and not any(t < x[1] for t in h[2][len(x[2]):])]; s.append(a[0][0] if a else np.nan); p.append(a[0][1] if a else None)
    for n in range(fim + 1):
        if p[n] is not None and (n == 0 or p[n - 1] is not None): a = p[n - 1] if n else -1; r.append((n, a, p[n], np.nanmax(s[n:]) - (s[n - 1] if n else 0), [t for t in h[2] if a <= t < p[n]]))
    return r


def confianca(b, arq=None, bloco=84):
    """A regra da subida: em todo ponto de parada dos controles salvos, quantos blocos e trocas da 1a estavam certos em cada faixa de subida. Depois, as
    trocas de arq (as vivas da fileira 54) ate o bloco pedido, com a subida de cada uma. As buscas contam mais que os blocos: os de uma so andam juntos."""
    L = []; faixas = [-99, 2, 5, 10, 15, 20, 30, 999]
    for a in sorted(glob.glob(os.path.join(F.PASTA, 'chave_*_fora_rede.pkl'))):
        f, c, s = map(int, re.match(r'chave_(\d+)_(\d+)_s(\d+)_', os.path.basename(a)).groups()); E = pickle.load(open(a, 'rb')) if f < 54 else []
        if len(E) < 6: continue
        _, sus, err, _ = b.problema(f, c, len(E), s)
        for fim in range(5, len(E)):
            for n, i, z, r, t in subidas(E, fim): i = max(i, b.pos[f*120 + c]); q = [x for x in err if i <= x < z]; L.append(((f, c, s), r, q == t and z == b.pos[f*120 + c + n + 1], len(t), len(set(q) & set(t)), sum(not sus[x] for x in t), sum(not sus[x] for x in set(q) & set(t))))
    print('controles: %d trechos plantados\n      subida  blocos  exatos   trocas  certas   fora dos suspeitos  trechos  com bloco errado' % len({x[0] for x in L}))
    for i, z in zip(faixas, faixas[1:]):
        d = [x for x in L if i <= x[1] < z]; n, k, o, q = (sum(x[j] for x in d) for j in (3, 4, 5, 6))
        if d: print('%4d a %4d %7d %6.1f%% %8d %6.1f%% %12d de %4d %8d %8d' % (i, z, len(d), 100*np.mean([x[2] for x in d]), n, 100*k/max(n, 1), q, o, len({x[0] for x in d}), len({x[0] for x in d if not x[2]})))
    if not arq: return
    sus = b.fileira54()[1]; print('\nfileira 54, a 1a do bloco %d (bits contados do %d; * = fora dos suspeitos)' % (bloco, F.INI))
    for n, _, _, r, t in subidas(pickle.load(open(arq, 'rb')), bloco - 43): print('  bloco %d | subida %4.0f | %s' % (43 + n, r, ' '.join('%d%s' % (x - F.INI, '' if sus[x] else '*') for x in t) or '-'))


def duvida(b, semente, leituras=30000, processos=12):
    """Com o comeco certo, em cada bloco de LUGARES: a duvida que sobra, em bits (log2 de 1/chance da certa), e o lugar dela. Devolve {juiz: media}."""
    P = {L: b.problema(*L, semente) for L in LUGARES}; B = [(L, c) for L in LUGARES for c in range(L[1], L[1] + L[2])]
    def um(k):
        (fil, col, n), c = B[k]; _, sus, err, base = P[fil, col, n]; p, fim = b.pos[fil*120 + c], b.pos[fil*120 + c + 1]; y, im, si, cu = b.julga(base, fil, col, c, p, tuple(x for x in err if x < p), sus, leituras, True, 'd%d' % k); i = certa(y, p, fim, err); r = []
        if i is None: return None
        for a, s in ((0, 0), (1, 0), (0, .8*math.log(2)), (IMAGEM, SIMBOLOS)): v = a*im + s*si - cu; r.append(((np.logaddexp.reduce(v) - v[i])/math.log(2), int((v > v[i]).sum())))
        return r
    with ThreadPoolExecutor(processos) as ex: R = list(ex.map(um, range(len(B))))
    T = np.array([r for r in R if r]); print('%d blocos; a certa entre as lidas em %d. Duvida media, em bits por bloco:' % (len(R), len(T))); o = {}
    for k, n in enumerate(('so a chave', 'juiz de imagem', 'juiz de simbolos', 'os dois')): o[n] = T[:, k, 0].mean(); print('  %-18s %.2f | certa em 1o %d, entre as 5 %d, entre as 60 %d' % (n, o[n], (T[:, k, 1] == 0).sum(), (T[:, k, 1] < 5).sum(), (T[:, k, 1] < 60).sum()))
    return o


def largura(b, sorteios=300):
    """Quantas hipoteses vivas, em log2, a busca precisa para nao perder a certa do bloco 44 da fileira 54 em diante: a maior subida da divida
    (preco das trocas menos ganho do juiz) no caminho certo, como no juiz_idr.py. Suspeitos verdadeiros do trecho ruim, trocas sorteadas, e a
    previsibilidade das fileiras 44 a 53. O segundo juiz entra como o de simbolos vezes 1,24, a razao entre o que os dois e o que ele sozinho
    tiram da duvida nos lugares de `duvida`. E um teto medio, feito so com o que se ve no fim de cada bloco."""
    sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('medidas', 'anchor')]; import chave_flash as CF, juiz_idr as J
    d = b.tmp + 'rbsp'; open(d, 'wb').write(b.fita.rbsp); s = subprocess.run([b.sim, 'mede', b.fita.refs, d, *b.fita.slice, b.fita.pesos, str(54*120)], capture_output=True, text=True).stdout; os.remove(d)
    v = np.array([list(map(float, l.split())) for l in s.splitlines()]); t = np.arange(F.INI, 8*len(b.fita.rbsp)); ab = (b.fita.off + np.array(b.fita.no_nal)[t >> 3])*8 + (t & 7); sus = CF.Chave().olha(ab)[1]; p = np.where(sus, J.TROCA, J.FORA); g = np.random.default_rng(1)
    print('do bit %d ao fim: %d bits, %d suspeitos; duvida %.3f bit por bit, ganho do juiz de simbolos nas fileiras 44 a 53 %.3f' % (F.INI, len(p), sus.sum(), -(p*np.log2(p) + (1 - p)*np.log2(1 - p)).mean(), v[44*120:, 2].sum()/v[44*120:, 1].sum()))
    for nome, k in (('juiz de simbolos', 1), ('os dois juizes', 1.24), ('2 vezes o de simbolos', 2)):
        r = []
        for n in (6, 12, 24, 76, 500):
            X = []
            for _ in range(sorteios):
                i = g.integers(44, 54)*120 + 44 if n <= 76 else g.integers(44*120, 54*120 - n); w = v[i:i + n]; lim = np.r_[0, np.cumsum(w[:, 1])].astype(int); q = p[:lim[-1]]; q = np.r_[q, p[:lim[-1] - len(q)]]; z = g.random(len(q)) < q
                c = np.r_[0, np.cumsum(-np.log2(np.where(z, q, 1 - q)))]; X.append(J.subida(np.diff(c[lim]) - k*w[:, 2]))
            r.append('%d blocos %3.0f / %3.0f' % (n, np.median(X), np.quantile(X, .1)))
        print('  %-22s log2 das vivas (mediana / 10%% melhores): ' % nome + ' | '.join(r))


def confere(b):
    """As provas. Devolve 0 se todas passam."""
    d = b.tmp + 'rbsp'; open(d, 'wb').write(b.fita.rbsp); mede = lambda *x: subprocess.run([b.sim, 'mede', b.fita.refs, d, *b.fita.slice, b.fita.pesos, str(54*120), *x], capture_output=True, text=True)
    with ThreadPoolExecutor(3) as ex: n, c, s = ex.map(lambda x: mede(*x), ((), ('causal',), ('sorteia',)))
    os.remove(d); g = [np.array([list(map(float, l.split())) for l in x.stdout.splitlines()])[44*120:, 2].mean() for x in (n, s)]; igual, muda = map(int, c.stdout.split()[-2:]); r = [c.returncode == 0 and muda == 0 and igual > 5000, g[0] > 6, g[1] < 0]
    print('nenhuma previsao olha para a frente: %d alteracoes, %d mudam o que veio antes' % (igual + muda, muda)); print('ganho nas fileiras 44 a 53: %.2f bits por bloco; com valores sorteados, %.2f' % tuple(g))
    ini, sus, err, base = b.problema(50, 48, 12, 1); p, fim = b.pos[50*120 + 50], b.pos[50*120 + 51]; y, im, si, cu = b.julga(base, 50, 48, 50, p, tuple(x for x in err if x < p), sus, 200000, False, 'c'); i = certa(y, p, fim, err); v = IMAGEM*im + SIMBOLOS*si - cu
    lug = None if i is None else int((v > v[i]).sum()) + 1; r.append(lug == 1); print('bloco de %d bits com %d erros: a certa em %s de %d leituras' % (fim - p, sum(p <= x < fim for x in err), lug, len(y)))
    pesos = os.path.join(caminhos.RAIZ, 'logs', 'lab', 'juiz_forte', 'rede_49.bin')
    if os.path.exists(pesos):                        # a lista guiada: as notas parciais batem (PROVA) e a certa de 8 trocas aparece em 3000 leituras
        b.rede = pesos; ini, sus, err, base = b.problema(52, 83, 12, 1); p, fim = b.pos[52*120 + 85], b.pos[52*120 + 86]; os.environ['PROVA'] = '1'
        y = b.lote(base, 52, 83, 85, [(p, tuple(x for x in err if x < p))], sus, 3000, True, 'g')[0][0]; del os.environ['PROVA']; i = certa(y, p, fim, err); r.append(i is not None); print('lista guiada: bloco com %d erros, a certa %s em 3000 leituras' % (sum(p <= x < fim for x in err), 'nao aparece' if i is None else 'aparece'))
    print('[+] tudo se mantem' if all(r) else '[!] alguma prova caiu: %s' % r); return 0 if all(r) else 1


def main():
    os.chdir(caminhos.RAIZ); a = argparse.ArgumentParser(usage=__doc__); a.add_argument('modo', choices=('confere', 'duvida', 'controle', 'fileira54', 'confianca', 'largura')); a.add_argument('n', nargs='*')
    a.add_argument('--vagas', type=int, default=140); a.add_argument('--leituras', type=int, default=200000); a.add_argument('--corte', type=float, default=9); a.add_argument('--fora', action='store_true'); a.add_argument('--rede', action='store_true'); a.add_argument('--fundo', type=int, default=0); a.add_argument('--folga', type=float, default=0); a.add_argument('--desiste', type=int, default=0); a.add_argument('--celula', action='store_true'); a.add_argument('--guia', action='store_true'); a.add_argument('--processos', type=int, default=12); op = a.parse_args()
    op.n = [int(x) if x.isdigit() else x for x in op.n]
    if not all(os.path.exists(os.path.join(F.PASTA, x)) for x in ('redes.bin', 'moldes.npz')): print('[-] sem as redes em logs/lab/feixe13/: o treina_juiz.py as refaz'); return 0
    os.makedirs(os.path.join(F.PASTA, 'tmp'), exist_ok=True)
    if op.modo == 'controle' and len(op.n) != 4: a.error('controle <fileira> <coluna> <blocos> <semente>')
    if op.modo == 'fileira54' and len(op.n) != 1: a.error('fileira54 <blocos>')
    b = Banca((54 if op.modo == 'fileira54' else 49) if op.rede else None)
    if op.modo == 'fileira54': controle(b, 54, 43, op.n[0], 0, op); return 0
    if op.modo == 'confere': return confere(b)
    if op.modo == 'confianca': confianca(b, *op.n); return 0
    if op.modo == 'largura': largura(b)
    elif op.modo == 'duvida': duvida(b, op.n[0] if op.n else 1, processos=op.processos)
    else: controle(b, *op.n, op)
    return 0


if __name__ == '__main__': sys.exit(main())
