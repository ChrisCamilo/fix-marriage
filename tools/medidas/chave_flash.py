"""chave_flash.py -- quais bits de um bloco ruim PODEM estar trocados: ~16% deles, com ~95% das trocas.

O dano e de memoria flash que guarda 3 bits por celula, em 3 paginas de 16 KB: a pagina do bloco ruim (p) e as duas
seguintes (p+1 e p+2, que o blocos_ruins.py da como limpas). Dos 8 estados da celula, so um falha. O que se grava passa
antes por um embaralhador; desfeito ele, a troca so acontece onde

    bit certo de p = S0      bit de p+1 = o contrario de S1      bit de p+2 = S2

Sk e a sequencia do embaralhador na pagina p+k: o registrador x^15 + x + 1 (s[c+15] = s[c] ^ s[c+1], periodo 32.767),
reiniciado a cada 1.024 bytes. A coluna c e a posicao do bit modulo 8.192, mais um deslocamento que so vale nos
2.048 primeiros bytes da pagina (a escada: colunas puladas, 32 degraus). Onde a sequencia comeca (a fase) depende da pagina modulo 258
(86 linhas de 3 paginas); no trecho do MP4 depois de 81.641.472 a mesma tabela vale com a pagina menos 34.

SUSPEITO e o bit que esta nesse estado se estiver trocado: p+1 e p+2 batem, e o bit lido difere de S0. O bit que bate com os
tres nao e suspeito: ou esta certo, ou ja foi consertado.

Uso (da raiz):
    python tools/medidas/chave_flash.py confere           refaz as provas (uns 10 s); sai com 0 se tudo se mantem
    python tools/medidas/chave_flash.py refaz             descobre fases e escada do zero, so com o patches.txt, e compara com a
                                                          tabela guardada; --grava troca a tabela
    python tools/medidas/chave_flash.py quadro 13 2304    quantos bits de cada quadro estao em bloco ruim e quantos sao suspeitos
    python tools/medidas/chave_flash.py listas            trocas de cada lista de data/lotes fora do estado: o que rever

    python tools/medidas/chave_flash.py vizinha           a celula da linha seguinte muda a chance de troca? (~2 s)
    python tools/medidas/chave_flash.py segundo           a regra no 2o trecho, o dos dois blocos ruins seguidos (~2 s)
    python tools/medidas/chave_flash.py niveis            as trocas como degraus de carga da celula, e linhas pares x impares (~2 s)

De outro programa: `import chave_flash; sei, suspeito, no_estado = chave_flash.Chave().olha(bits)`.

Limites: indicio forte, nao prova. Uns 5% das trocas provadas caem fora do estado. O `olha` nao cobre o trecho de
77.463.552 a 81.641.472 (dois blocos ruins seguidos), onde a mesma tabela vale mas a regra e outra (ver `segundo`), nem as fases de folga menor que 3. A causa (3 bits por celula) e deducao: o que se
mediu e a regra. A tabela esta em data/medidas/chave_flash.txt. So le; nunca escreve no patches.txt nem no MP4.
"""
import collections, os, sys, zlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, blocos_ruins as BR

TABELA = os.path.join(caminhos.RAIZ, 'data', 'medidas', 'chave_flash.txt')
N = 32767                                         # periodo do embaralhador
SEMENTE = '111111111111111'                             # os 15 primeiros bits: so fixam de onde se contam as fases
ORDEM = '000 100 110 010 011 111 101 001'.split()    # os 8 estados, da celula vazia a mais cheia (ver `niveis`)
SINAL = (0, 1, 0)                                 # no estado que falha, o bit de p+1 e o contrario da sequencia
PAGINA, ORIGEM, COLUNAS = 131072, 32768, 8192     # bits por pagina, bit do MP4 onde comeca a pagina 0, bits ate o reinicio
CICLO, DESLOCA = 258, 34                          # paginas ate as fases se repetirem; deslocamento da tabela no 3o trecho
FOLGA = 3                                         # fase com folga menor que isto nao se usa


def sequencia():
    """O embaralhador inteiro, N bits (0 ou 1)."""
    s = [int(x) for x in SEMENTE]
    while len(s) < N: s.append(s[-15] ^ s[-14])
    return np.array(s, int)


def trecho(ab):
    """De cada bit do MP4: 0 fora de bloco ruim (ou no 2o trecho, sem tabela), 1 no 1o trecho, 3 no 3o."""
    by = np.asarray(ab)//8; r = np.zeros(by.shape, int)
    for n in (0, 2):
        ini, fim, fase, tam = BR.REGIOES[n]; r[(by >= max(ini, fase)) & (by < fim) & ((by - fase) % BR.FAIXA < tam)] = n + 1
    return r


def trocas():
    """Os bits do MP4 trocados pelo patches.txt (par repetido se cancela), em bloco ruim com tabela."""
    c = collections.Counter(tuple(map(int, l.split()[:2])) for l in open(os.path.join(caminhos.RAIZ, 'patches.txt')) if l[:1].isdigit())
    t = np.array(sorted(o*8 + 7 - b for (o, b), n in c.items() if n % 2)); return t[trecho(t) > 0]


class Chave:
    """A tabela e os bits do filme. fases[linha][k]: onde a sequencia comeca na pagina p+k; folga[linha]; escada: [(1o byte da
    pagina, deslocamento)]. Sem argumentos, le a tabela guardada."""
    def __init__(self, fases=None, folga=None, escada=None):
        self.s = sequencia(); self.certo = np.frombuffer(bytes(f11.buffer()[0]) + bytes(3*PAGINA//8), np.uint8); self.cru = np.memmap(os.path.join(caminhos.RAIZ, 'original.mp4'), np.uint8, 'r')
        self.fases, self.folga, self.escada = (fases, folga, escada) if fases is not None else le_tabela()
        self.desloca = np.zeros(PAGINA//8, int)
        for ini, d in self.escada: self.desloca[ini:] = d

    def bits(self, b, ab): return (b[ab >> 3] >> (7 - (ab & 7))) & 1

    def lugar(self, ab):
        """(linha da tabela, coluna) de cada bit."""
        rel = np.asarray(ab) - ORIGEM; p = rel//PAGINA; return np.where(trecho(ab) == 3, p - DESLOCA, p) % CICLO, rel % COLUNAS + self.desloca[rel % PAGINA//8]

    def olha(self, ab):
        """Para cada bit do MP4: (a chave vale ali, suspeito, no estado mas ja com o valor certo)."""
        ab = np.asarray(ab); g, c = self.lugar(ab); s = [self.s[(c + self.fases[g, k]) % N] for k in range(3)]
        sei = (trecho(ab) > 0) & (self.folga[g] >= FOLGA)
        viz = sei & all_e(self.bits(self.certo, ab + PAGINA) != s[1], self.bits(self.certo, ab + 2*PAGINA) == s[2])
        lido = self.bits(self.cru, ab); return sei, viz & (lido != s[0]), viz & (lido == s[0])

    def no_estado(self, ab):
        """Trocas provadas: o valor certo e os dois vizinhos estao no estado que falha?"""
        g, c = self.lugar(ab); return all_e(*[(self.s[(c + self.fases[g, k]) % N] ^ SINAL[k]) == self.bits(self.certo, ab + k*PAGINA) for k in range(3)])


def all_e(*x): return np.logical_and.reduce(x)


def le_tabela():
    """(fases, folga, escada) de data/medidas/chave_flash.txt."""
    F, G, E = np.zeros((CICLO, 3), int), np.zeros(CICLO), []
    for l in open(TABELA, encoding='utf-8'):
        x = l.split('#')[0].split()
        if x and x[0] == 'fase': F[int(x[1])] = list(map(int, x[2:5])); G[int(x[1])] = float(x[5])
        elif x and x[0] == 'escada': E.append((int(x[1]), int(x[2])))
    return F, G, E


# ---- a descoberta, do zero ----

def acha_fases(ch, t, minimo=1):
    """As fases que mais trocas t explicam, por correlacao com a sequencia. Devolve (fases, folga, trocas por linha); a folga e
    quantas trocas a melhor fase explica a mais que a 2a, na pior das 3 paginas."""
    F, G, n = np.zeros((CICLO, 3), int), np.zeros(CICLO), np.zeros(CICLO, int); fs = np.fft.rfft(1 - 2*ch.s); g, c = ch.lugar(t); D = [ch.bits(ch.certo, t + k*PAGINA).astype(int) for k in range(3)]
    for w in np.unique(g):
        i = np.nonzero(g == w)[0]; m = []
        if len(i) < minimo: continue
        for k in range(3):
            x = np.zeros(N); np.add.at(x, c[i] % N, (1 - 2*D[k][i])*(1 - 2*SINAL[k])); r = np.fft.irfft(np.conj(np.fft.rfft(x))*fs, N); o = np.argsort(-r)[:2]; F[w, k] = o[0]; m.append((r[o[0]] - r[o[1]])/2)
        G[w] = round(float(min(m)), 1); n[w] = len(i)
    return F, G, n


def acha_escada(ch, t):
    """O deslocamento ao longo da pagina que explica mais trocas, mudando de degrau o minimo (programacao dinamica): acerto
    vale log(,93 x 8), erro log(,07 x 8/7), cada degrau custa 7. So ficam degraus com 4 trocas ou mais, sem os negativos."""
    ds = np.arange(-256, 513, 8); g, c = ch.lugar(t); ok = ch.folga[g] >= FOLGA; t, g, c = t[ok], g[ok], c[ok]; by = (t - ORIGEM) % PAGINA//8; o = np.argsort(by, kind='stable'); t, g, c, by = t[o], g[o], c[o], by[o]
    A = np.ones((len(t), len(ds)), bool)
    for k in range(3): A &= (ch.s[(c[:, None] + ch.fases[g, k][:, None] + ds) % N] ^ SINAL[k]) == ch.bits(ch.certo, t + k*PAGINA)[:, None]
    G = np.where(A, np.log(.93*8), np.log(.07*8/7)); M = np.zeros(len(ds)); de = []
    for x in G:
        m = int(np.argmax(M)); v = M >= M[m] - 7; de.append(np.where(v, np.arange(len(ds)), m)); M = np.where(v, M, M[m] - 7) + x
    s = int(np.argmax(M)); r = np.zeros(len(t), int)
    for n in range(len(t) - 1, -1, -1): r[n] = s; s = de[n][s]
    lim = np.r_[0, np.nonzero(np.diff(r))[0] + 1, len(r)]; D = [(int(by[a]), int(by[b - 1]), int(ds[r[a]])) for a, b in zip(lim, lim[1:]) if b - a > 3 and ds[r[a]] >= 0]
    return [(0 if n == 0 else (D[n - 1][1] + d[0] + 1)//2, d[2]) for n, d in enumerate(D)]


def paginas_ruins(ch):
    """(bit do MP4 onde comeca, linha da tabela) de cada pagina ruim com fase segura."""
    pg = np.arange((len(ch.cru)*8 - ORIGEM)//PAGINA - 3); ini = ORIGEM + pg*PAGINA; tr = trecho(ini + PAGINA//2); g = np.where(tr == 3, pg - DESLOCA, pg) % CICLO; v = (tr > 0) & (ch.folga[g] >= FOLGA); return ini[v], g[v]


def forca_dos_degraus(ch, a, z, ds):
    """Para os bytes a a z - 1 da pagina e cada deslocamento de ds: quantos desvios o valor S0 falta entre os bits lidos cujos vizinhos estao no
    estado que falha. So com o que se le, em todas as paginas ruins, consertadas ou nao: ali parte dos S0 virou o contrario. Certo da ~15; errado, ~0."""
    ini, g = paginas_ruins(ch); R = [np.stack([np.unpackbits(np.asarray(f[(i + k*PAGINA)//8 + a:(i + k*PAGINA)//8 + z])) for i in ini]) for k, f in enumerate((ch.cru, ch.certo, ch.certo))]; col = np.arange(8*a, 8*z) % COLUNAS; T = np.zeros((z - a, len(ds)))
    for j, d in enumerate(ds):
        s = [ch.s[(col[None] + d + ch.fases[g, k][:, None]) % N] for k in range(3)]; v = (R[1] != s[1]) & (R[2] == s[2]); q = R[0] == s[0]; T[:, j] = ((v & ~q).sum(0) - (v & q).sum(0)).reshape(-1, 8).sum(1)/np.sqrt(np.maximum(v.sum(0).reshape(-1, 8).sum(1), 1))
    return T


def escada_fina(ch, ate=2100):
    """O degrau de cada byte ate `ate`, pela forca acima; programacao dinamica, cada degrau custa 12. Devolve a escada."""
    ds = np.arange(0, 265, 8); T = np.vstack([forca_dos_degraus(ch, a, min(a + 300, ate), ds) for a in range(0, ate, 300)]); G = T*T.clip(0)/2; M = G[0].copy(); de = []
    for x in G[1:]: m = int(M.argmax()); v = M >= M[m] - 12; de.append(np.where(v, np.arange(len(ds)), m)); M = np.where(v, M, M[m] - 12) + x
    r = [int(M.argmax())]
    for q in de[::-1]: r.append(int(q[r[-1]]))
    r = ds[r[::-1]]; return [(i, int(r[i])) for i in range(ate) if i == 0 or r[i] != r[i - 1]]


def descobre_tudo(t):
    """descobre(), depois a escada fina e as fases com ela. Devolve (Chave, trocas por linha)."""
    ch, _ = descobre(t); ch = Chave(ch.fases, ch.folga, escada_fina(ch)); F, G, n = acha_fases(ch, t); return Chave(F, G, ch.escada), n


def descobre(t):
    """Fases sem escada, a escada com elas, e as fases de novo. Devolve (Chave, trocas por linha)."""
    ch = Chave(np.zeros((CICLO, 3), int), np.zeros(CICLO), [(0, 0)]); F, G, _ = acha_fases(ch, t, 8); ch = Chave(F, G, [(0, 0)])
    ch = Chave(F, G, acha_escada(ch, t)); F, G, n = acha_fases(ch, t); return Chave(F, G, ch.escada), n


def cruzada(t):
    """Descobre com metade das paginas e testa na outra metade: (trocas no estado, trocas testadas)."""
    p = (t - ORIGEM)//PAGINA; h = np.array([zlib.crc32(b'%d' % x) % 2 for x in p]); a = n = 0
    for u in (0, 1): ch, _ = descobre(t[h == u]); x = t[h != u]; x = x[ch.folga[ch.lugar(x)[0]] >= FOLGA]; a += int(ch.no_estado(x).sum()); n += len(x)
    return a, n


def cabecalhos():
    """Bits de valor conhecido sem olhar o dano: os 31 primeiros de cada P e B, pelo ctts. Devolve (bits do MP4, valores)."""
    import inicio_ctts as IC, cabecalho_slice as CS
    d, ix = f11.buffer(); esp = CS.esperado_por_ctts(d, [o for _, o, _, _ in ix]); ab, v = [], []
    for q, o, *_ in ix:
        if esp[q][0] != 7: x = IC.previsto(esp[q]); ab += range(o*8 + 32, o*8 + 32 + len(x)); v += map(int, x)
    return np.array(ab), np.array(v)


# ---- os comandos ----

def confere():
    """As provas. Devolve 0 se todas se mantem."""
    ch, t = Chave(), trocas(); ok = ch.folga[ch.lugar(t)[0]] >= FOLGA; e = ch.no_estado(t[ok]); r = []
    print('fases seguras: %d de %d' % ((ch.folga >= FOLGA).sum(), CICLO//3))
    print('trocas provadas no estado: %d de %d (%.1f%%); o acaso daria 12,5%%' % (e.sum(), len(e), 100*e.mean())); r.append(e.mean() > .9)
    a, n = cruzada(t); print('descoberta com metade das paginas, testada na outra: %d de %d (%.1f%%)' % (a, n, 100*a/n)); r.append(a/n > .9)
    ab, v = cabecalhos(); m = trecho(ab) > 0; ab, v = ab[m], v[m]; sei, sus, _ = ch.olha(ab); er = (ch.bits(ch.cru, ab) != v)[sei]; sus = sus[sei]
    print('comeco dos cabecalhos (valor pelo ctts): %d bits, %d trocados; suspeitos %.1f%% dos bits, com %.1f%% das trocas; taxa neles %.1f%%, fora %.2f%%' % (len(er), er.sum(), 100*sus.mean(), 100*er[sus].sum()/er.sum(), 100*er[sus].mean(), 100*er[~sus].mean())); r.append(er[sus].sum() > .9*er.sum())
    F = ch.fases.copy(); F[:, 1] += 1; torta = Chave(F, ch.folga, ch.escada).no_estado(t[ok]).mean(); print('controle, uma fase errada por 1 bit: %.1f%% no estado' % (100*torta)); r.append(torta < .6)
    print('[+] a regra se mantem' if all(r) else '[!] alguma prova caiu: %s' % r); return 0 if all(r) else 1


def refaz(grava):
    """Descobre tudo de novo e compara com a tabela. Devolve 0 se for igual (ou se gravou)."""
    ch, n = descobre_tudo(trocas())
    L = ['# chave_flash.txt -- as fases do embaralhador da flash, por pagina modulo 258, e as colunas puladas (tools/medidas/chave_flash.py).',
         '# Feito por: python tools/medidas/chave_flash.py refaz --grava, com as trocas do patches.txt em bloco ruim e, para a escada, com tudo o que se le nas paginas ruins.',
         '# fase <pagina mod 258> <fase em p> <em p+1> <em p+2> <folga> <trocas>    folga menor que 3: nao se usa',
         '# escada <1o byte da pagina> <deslocamento da coluna, em bits>', '# So numeros: nao diz qual bit esta trocado, so onde a troca e possivel.']
    L += ['fase %d %d %d %d %.1f %d' % (w, *ch.fases[w], ch.folga[w], n[w]) for w in np.nonzero(n)[0]] + ['escada %d %d' % x for x in ch.escada]; s = '\n'.join(L) + '\n'
    if grava: open(TABELA, 'w', encoding='utf-8', newline='\n').write(s); print('[+] gravada: %d fases, %d degraus' % ((n > 0).sum(), len(ch.escada))); return 0
    igual = s == open(TABELA, encoding='utf-8').read(); print('[+] descoberta de novo, igual a tabela' if igual else '[!] diferente da tabela (o patches.txt mudou?): ver com --grava e git diff'); return 0 if igual else 1


def quadros(ids):
    """Quantos bits de cada quadro estao em bloco ruim com tabela, e quantos sao suspeitos."""
    ch = Chave(); ix = {q: (o, n) for q, o, n, _ in BR.indice()}
    for q in ids: o, n = ix[q]; ab = np.arange((o + 4)*8, (o + n)*8); m = trecho(ab) > 0; sei, sus, _ = ch.olha(ab); print('quadro %d: %d bits, %d em bloco ruim, %d com chave segura, %d suspeitos' % (q, len(ab), m.sum(), sei.sum(), sus.sum()))


def vizinha():
    """A chance de troca no estado que falha, conforme o estado da celula da linha seguinte (paginas p+3 a p+5, mesma coluna), nos
    cabecalhos de valor conhecido. Estado 0: os tres bits iguais aos da sequencia. Controle: linha vizinha de fase incerta."""
    ch = Chave(); ab, v = cabecalhos(); m = trecho(ab) > 0; ab, v = ab[m], v[m]; m = (ch.folga[ch.lugar(ab)[0]] >= FOLGA) & ch.no_estado(ab) & (ch.bits(ch.certo, ab) == v); ab = ab[m]; er = ch.bits(ch.cru, ab) != v[m]
    x = ab + 3*PAGINA; g, c = ch.lugar(x); e = sum((ch.s[(c + ch.fases[g, k]) % N] ^ ch.bits(ch.certo, x + k*PAGINA)).astype(int) << k for k in range(3))
    for nome, k in (('fase da vizinha segura', ch.folga[g] >= FOLGA), ('controle, fase incerta', ch.folga[g] < FOLGA)):
        a, b = er[k & (e == 0)], er[k & (e != 0)]; q = er[k].mean(); print('%-24s estado 0: %.1f%% de %d; outros: %.1f%% de %d; %.1f desvios' % (nome, 100*a.mean(), len(a), 100*b.mean(), len(b), (a.mean() - b.mean())/(q*(1 - q)*(1/len(a) + 1/len(b)))**.5))


def segundo():
    """O 2o trecho tem duas paginas ruins seguidas, p e p+1. A tabela vale com as mesmas DESLOCA paginas a menos do 3o: prova-se testando
    todos os deslocamentos com as trocas conhecidas de p. Depois, quantas trocas cada estado da celula tem (valores certos de p, p+1 e p+2,
    desembaralhados) e a taxa nos cabecalhos de valor conhecido. O valor de p+1 pode ter erro que ninguem consertou."""
    ini, fim, *_ = BR.REGIOES[1]; ch = Chave(); dentro = lambda x: (x >= ini*8) & (x < fim*8)
    c = collections.Counter(tuple(map(int, l.split()[:2])) for l in open(os.path.join(caminhos.RAIZ, 'patches.txt')) if l[:1].isdigit()); t = np.array(sorted(o*8 + 7 - b for (o, b), n in c.items() if n % 2)); t = t[dentro(t)]
    ab, v = cabecalhos(); m = dentro(ab); ab, v = ab[m], v[m]; er = ch.bits(ch.cru, ab) != v; t = np.union1d(t, ab[er])
    def celula(x, val, r, d):                       # x: bits da pagina p+r; val: o valor certo deles. Devolve (estado, fase segura)
        y = x - r*PAGINA - ORIGEM; g = (y//PAGINA - d) % CICLO; c = y % COLUNAS + ch.desloca[y % PAGINA//8]
        return sum(((val if k == r else ch.bits(ch.certo, x + (k - r)*PAGINA)).astype(int) ^ ch.s[(c + ch.fases[g, k]) % N]) << (2 - k) for k in range(3)), ch.folga[g] >= FOLGA
    pag = lambda x: (x - ORIGEM)//PAGINA % 3; T = t[pag(t) == 0]; R = []
    for d in range(1, CICLO, 3): z, ok = celula(T, 1 - ch.bits(ch.cru, T), 0, d); R.append((np.bincount(z[ok], minlength=8).max()/max(1, ok.sum()), ok.sum(), d))
    R.sort(reverse=True); print('deslocamentos testados: %d. Trocas de p num estado so: %s' % (len(R), '; '.join('%d paginas: %.0f%% de %d' % (d, 100*a, n) for a, n, d in R[:3])))
    for r in (0, 1):
        x = t[pag(t) == r]; z, ok = celula(x, 1 - ch.bits(ch.cru, x), r, DESLOCA); m = pag(ab) == r; h, k = celula(ab[m], v[m], r, DESLOCA); e = er[m]
        print('pagina p+%d: trocas por estado: ' % r, ' '.join('%s:%d' % (format(i, '03b'), n) for i, n in enumerate(np.bincount(z[ok], minlength=8)))); print('   nos cabecalhos, trocados de quantos:', ' '.join('%s:%d/%d' % (format(i, '03b'), e[k & (h == i)].sum(), (k & (h == i)).sum()) for i in range(8)))
    return 0 if R[0][2] == DESLOCA and R[0][0] > .8 else 1


def niveis():
    """As trocas da pagina ruim como passagem entre dois niveis de carga vizinhos. A ordem ORDEM e a do codigo de Gray 4-2-1 das memorias de 3
    bits: a pagina p depende de 4 limites de leitura, p+1 de 2 e p+2 de 1. Estado = bits certos de p, p+1 e p+2, desembaralhados. As
    listas da cauda ficam fora: muitas trocas delas estao sob suspeita. Depois, a chance no estado que falha em linhas pares e impares."""
    ch = Chave(); fora = set()
    for f in ('patches_cauda_pb.txt', 'patches_cauda.txt'): fora |= {o*8 + 7 - b for o, b in (map(int, l.split()[:2]) for l in open(os.path.join(caminhos.RAIZ, 'data', 'lotes', f), encoding='utf-8') if l[:1].isdigit())}
    t = np.array([x for x in trocas() if x not in fora]); ab, v = cabecalhos(); m = trecho(ab) > 0; ab, v = ab[m], v[m]; er = ch.bits(ch.cru, ab) != v
    def estado(x, val): g, c = ch.lugar(x); return sum(((val if k == 0 else ch.bits(ch.certo, x + k*PAGINA)).astype(int) ^ ch.s[(c + ch.fases[g, k]) % N]) << (2 - k) for k in range(3)), ch.folga[g] >= FOLGA
    e, k = estado(t, 1 - ch.bits(ch.cru, t)); n = np.bincount(e[k], minlength=8); h, q = estado(ab, v); print('%d trocas em linha segura; limite entre os niveis | descem | sobem | nos cabecalhos, descem e sobem de quantos' % k.sum())
    for i in range(7):
        a, b = int(ORDEM[i], 2), int(ORDEM[i + 1], 2)
        if a ^ b == 4: c = [(er[q & (h == x)].sum(), (q & (h == x)).sum()) for x in (b, a)]; print('   %d (%s) e %d (%s): %5d | %5d | %d/%d e %d/%d' % (i, ORDEM[i], i + 1, ORDEM[i + 1], n[b], n[a], *c[0], *c[1]))
    w = ch.lugar(ab)[0]//3; r = [er[q & (h == 2) & (w % 2 == i)] for i in (0, 1)]; p = np.concatenate(r).mean(); print('chance no estado que falha, cabecalhos: linhas pares %.1f%% de %d, impares %.1f%% de %d; %.1f desvios' % (100*r[0].mean(), len(r[0]), 100*r[1].mean(), len(r[1]), (r[0].mean() - r[1].mean())/(p*(1 - p)*(1/len(r[0]) + 1/len(r[1])))**.5))


def listas():
    """Por lista de data/lotes: quantas trocas caem fora do estado que falha."""
    ch = Chave(); vale = set(trocas().tolist()); d = os.path.join(caminhos.RAIZ, 'data', 'lotes')
    for f in sorted(os.listdir(d)):
        t = np.array(sorted({o*8 + 7 - b for o, b in (map(int, l.split()[:2]) for l in open(os.path.join(d, f), encoding='utf-8') if l[:1].isdigit())} & vale), int)
        if len(t): t = t[ch.folga[ch.lugar(t)[0]] >= FOLGA]
        if len(t) >= 20: e = ch.no_estado(t); print('%-28s fora do estado %4d de %5d (%.1f%%)' % (f, (~e).sum(), len(t), 100*(~e).mean()))


if __name__ == '__main__':
    os.chdir(caminhos.RAIZ); a = sys.argv[1:]
    if a[:1] == ['confere']: sys.exit(confere())
    elif a[:1] == ['refaz']: sys.exit(refaz('--grava' in a))
    elif a[:1] == ['quadro'] and a[1:]: quadros(map(int, a[1:]))
    elif a[:1] == ['listas']: listas()
    elif a[:1] == ['vizinha']: vizinha()
    elif a[:1] == ['niveis']: niveis()
    elif a[:1] == ['segundo']: sys.exit(segundo())
    else: sys.exit(__doc__)
