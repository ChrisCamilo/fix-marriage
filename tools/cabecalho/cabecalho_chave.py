"""cabecalho_chave.py -- o cabecalho de P e B escolhido pela chave da memoria.

Tipo, frame_num e POC ja saem do ctts (inicio_ctts.py). Aqui entra o resto: n0,
n1 e QP, com cabac_init e deblocking nas constantes do filme. Para cada quadro
monta todo cabecalho possivel e soma quatro custos, em bits:

  trocas   1,83 num bit suspeito (chave_flash.py), 9,5 num que a chave isenta
  padrao   o quanto aquele n0/n1 e raro naquele ponto do GOP
  QP       1,3 por passo de distancia ao QP de um irmao perto (ate 9)
  tarja    as trocas que faltam para os 960 MBs da tarja de cima sairem pulados
           (tarja_skip.c); acima de 7,6, vale 9,5

O mais barato e PROVADO quando: a chave vale em todo o cabecalho; as trocas sao
todas em suspeito; o segundo colocado custa 7 bits a mais; e a tarja fecha com no
maximo 3,7 bits (2 suspeitos). As trocas da tarja nao entram na lista.

    python tools/cabecalho/cabecalho_chave.py lista [saida.txt]   o que esta errado hoje (~40 s)
    python tools/cabecalho/cabecalho_chave.py controle [parte]    erros plantados em 560 quadros saos (~40 s)
    python tools/cabecalho/cabecalho_chave.py sorteio             os mesmos quadros, com suspeitos sorteados (~20 s)

Le o MP4 com o patches.txt em memoria. NAO escreve no patches.txt: a saida e
proposta (skill fm-lote). Precisa do gcc; fios em FIOS (padrao 10).
"""
import collections, contextlib, io, math, os, random, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
for p in ('cabecalho', 'medidas', 'anchor', 'lab'): sys.path.insert(0, os.path.join(caminhos.RAIZ, 'tools', p))
import numpy as np
import cabecalho_slice as CS, varre_irmaos as VI, chave_flash as CF, f11

SUSPEITO, ISENTO, SEM_CHAVE, LIMPO = 1.83, 9.5, 5.6, 11.
FOLGA, TARJA_MAX, TETO = 7, 3.7, 34
TMP = tempfile.mkdtemp(prefix='cab_'); EXE = os.path.join(TMP, 'tarja_skip.exe')
d, ix = f11.buffer(); chave = CF.Chave(); ini = [(x[1] + 4)*8 for x in ix]
with contextlib.redirect_stdout(io.StringIO()): ESP = CS.esperado_por_ctts(bytearray(d), [x[1] for x in ix])
H = {t: VI.le(d, ix, t)[1] for t in range(len(ix))}


def normal(t):
    """O cabecalho de hoje e valido e esta nas constantes do filme?"""
    return H[t] is not None and CS.desvios(H[t], ESP[t]) == (0, 0)


def padroes():
    """{(tipo, frame_num ate 6): contagem de (byte NAL, override, n0, n1)} nos cabecalhos normais."""
    P = collections.defaultdict(collections.Counter)
    for t, h in H.items():
        if normal(t) and h['slice_type'] % 5 < 2 and not h.get('luma_denom') and not any(p != (None, None) for p in h.get('pesos', [])):
            P[h['slice_type'] % 5, min(h['frame_num'], 6)][d[ix[t][1] + 4], h['override'], h['n0'], h['n1']] += 1
    return P


PADRAO = padroes()


def irmaos(t):
    """O QP dos quadros normais do mesmo tipo mais perto (3 ou mais, a ate 8 quadros)."""
    o = []
    for k in range(1, 9):
        o += [H[u]['qp_delta'] for u in (t - k, t + k) if u in H and normal(u) and H[u]['slice_type'] == ESP[t][0]]
        if len(o) >= 3: break
    return o


def coberto(t): return bool(chave.olha(np.arange(ini[t], ini[t] + 60))[0].all())


def pela_chave(ab):
    """(custo de trocar, suspeito?) de cada bit do arquivo em ab."""
    sei, sus, _ = chave.olha(ab); ruim = CF.trecho(ab) > 0
    return np.where(sus, SUSPEITO, np.where(sei, ISENTO, np.where(ruim, SEM_CHAVE, LIMPO))), sus


def tarja(bits, resto, sus, b0, st, n0, n1, qp):
    """O custo de a tarja de cima sair toda pulada com este cabecalho: (custo, trocas)."""
    x = bits + resto; fd, f = tempfile.mkstemp(dir=TMP); os.close(fd)
    try:
        open(f, 'wb').write(int(x, 2).to_bytes(len(x)//8, 'big')); m = np.zeros(len(x) + 4096, np.uint8); m[:len(sus)] = sus[:len(x)]; m.tofile(f + 's')
        y = subprocess.run([EXE, f, str(b0), str(n0), str(n1), f + 's', str(26 + qp), '0', '7.6', str(st)], capture_output=True, text=True, timeout=4).stdout.split()
    except subprocess.TimeoutExpired: y = []
    finally: os.remove(f); os.path.exists(f + 's') and os.remove(f + 's')
    return (float(y[0]), [int(z) for z in y[2:]]) if y else (9.5, [])


def resolve(t, nal=None, custos=pela_chave):
    """Os 6 cabecalhos mais baratos do quadro t, com a tarja ja somada.

      nal     os bytes do NAL (padrao: os de hoje)
      custos  funcao que da (custo, suspeito) por bit do arquivo

    Devolve: (lista de dicts em ordem de total, bits de hoje, posicao de cada bit
    no arquivo, suspeitos)."""
    nal = bytes(d[ix[t][1] + 4:ix[t][1] + ix[t][2]]) if nal is None else bytes(nal)
    r, idx = f11.rbsp(nal[:400]); r = ''.join(map(str, r)); tipo, fn, poc = ESP[t]; st = tipo % 5
    ab = np.array([ini[t] + idx[i >> 3]*8 + (i & 7) for i in range(min(len(r), 900))]); c, sus = custos(ab); viz = irmaos(t); P = PADRAO[st, min(fn, 6)]; n = sum(P.values()); L = []
    for (nb, ov, n0, n1), k in P.items():
        for qp in range(-16, 13):
            b = VI.monta(dict(nal=nb, tipo='PB'[st], fn=fn, poc=poc, override=ov, n0=n0, n1=n1, qp=qp, cinit=0, deblock=0, alpha=-1, beta=-1)); tr = [i for i in range(len(b)) if b[i] != r[i]]
            tot = float(c[tr].sum()) - math.log2(k/n) + (min(1.3*min(abs(qp - v) for v in viz), 9) if viz else 4)
            if tot < TETO: L.append(dict(total=tot, bits=b, trocas=tr, qp=qp, n=(n0, n1)))
    L.sort(key=lambda z: z['total']); L = L[:6]
    for z in L: z['tarja'], z['na_tarja'] = tarja(z['bits'], r[len(z['bits']):], sus, len(z['bits']), st, *z['n'], z['qp']); z['total'] += z['tarja']
    return sorted(L, key=lambda z: z['total']), r, ab, sus


def folga(L): return L[1]['total'] - L[0]['total'] if len(L) > 1 else 20.


def provado(L, sus):
    """O criterio do topo do arquivo, menos a cobertura da chave (coberto)."""
    return bool(L) and all(sus[i] for i in L[0]['trocas']) and folga(L) >= FOLGA and L[0]['tarja'] <= TARJA_MAX


def em_fios(f, xs):
    with ThreadPoolExecutor(int(os.environ.get('FIOS', 10))) as ex: return list(ex.map(f, xs))


def lista(saida=None):
    """Os quadros com cabecalho provado e diferente do de hoje."""
    T = [t for t in H if ESP[t] and ESP[t][0] % 5 < 2 and coberto(t)]; Z = [(t, *z) for t, z in zip(T, em_fios(resolve, T))]; Z = [z for z in Z if provado(z[1], z[4]) and z[1][0]['trocas']]; out = []
    for t, L, r, ab, sus in Z:
        z = L[0]; h = H[t]; hoje = 'invalido' if h is None else 'QP %d, n %d/%d, deblock %s' % (h['qp_delta'], h['n0'], h['n1'], (h['deblock'], h.get('alpha'), h.get('beta')))
        out.append('# %d %s: hoje %s; certo QP %d, n %d/%d; irmaos %s; folga %.1f; tarja %.1f' % (t, 'PB'[ESP[t][0] % 5], hoje, z['qp'], *z['n'], irmaos(t), folga(L), z['tarja']))
        out += ['%d %d' % (ab[i] >> 3, 7 - (ab[i] & 7)) for i in z['trocas']]
    print('\n'.join(out)); print('%d quadros com a chave; %d provados e diferentes de hoje, %d bits' % (len(T), len(Z), sum(len(z[1][0]['trocas']) for z in Z)))
    if saida: open(saida, 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')


def controle(parte=0):
    """Quadros saos, com suspeitos e erros sorteados na proporcao da chave: o cabecalho certo volta?"""
    T = [t for t in H if normal(t) and H[t]['slice_type'] % 5 < 2 and not (CF.trecho(np.arange(ini[t], ini[t] + 400)) > 0).any() and not any(p != (None, None) for p in H[t].get('pesos', []))]
    random.Random(5).shuffle(T); T = T[parte*560:(parte + 1)*560]

    def um(t):
        g = random.Random(t); nal = bytearray(d[ix[t][1] + 4:ix[t][1] + ix[t][2]]); sus = np.zeros(400, bool); nerr = 0
        for i in range(400):
            no_estado = g.random() < .125; erro = no_estado and g.random() < .25; sus[i] = erro or (not no_estado and g.random() < .11)
            if erro or g.random() < .0014: nal[i >> 3] ^= 128 >> (i & 7); nerr += i < H[t]['bits']

        def custos(ab):
            i = ab - ini[t]; s = np.where(i < 400, sus[np.minimum(i, 399)], False); return np.where(s, SUSPEITO, ISENTO), s
        L, r, ab, s = resolve(t, nal, custos); return nerr, provado(L, s), bool(L) and ''.join(map(str, f11.rbsp(bytes(d[ix[t][1] + 4:ix[t][1] + 204]))[0])).startswith(L[0]['bits']), bool(L) and bool(L[0]['trocas']), t
    Z = em_fios(um, T); A = [z for z in Z if z[1] and z[3]]
    print('%d quadros, %d com erro no cabecalho; provados com troca %d, certos %d, errados %s; saos acusados %d' % (len(Z), sum(z[0] > 0 for z in Z), len(A), sum(z[2] for z in A), [z[4] for z in A if not z[2]], sum(z[0] == 0 for z in A)))


def sorteio(vezes=6):
    """Os quadros fora do padrao, com os suspeitos do comeco embaralhados: quantos passam por acaso?"""
    T = [t for t in H if not normal(t) and ESP[t] and ESP[t][0] % 5 < 2 and coberto(t)]

    def um(a):
        g = np.random.default_rng(a[0]*100 + a[1])

        def custos(ab):
            s = pela_chave(ab)[1].copy(); s[:90] = g.permutation(s[:90]); return np.where(s, SUSPEITO, ISENTO), s
        L, _, _, s = resolve(a[0], None, custos); return provado(L, s)
    R = em_fios(um, [(t, k) for k in range(vezes) for t in T]); V = [z for z in em_fios(resolve, T)]
    print('%d quadros; passam com a chave %d; com suspeitos sorteados %s' % (len(T), sum(provado(z[0], z[3]) for z in V), [sum(R[k*len(T):(k + 1)*len(T)]) for k in range(vezes)]))


if __name__ == '__main__':
    subprocess.run(['gcc', '-O3', '-march=native', '-w', '-Itools/lab', '-o', EXE, 'tools/cabecalho/tarja_skip.c', '-lm'], check=True, cwd=caminhos.RAIZ)
    a = sys.argv[1:] or ['lista']
    try: {'lista': lista, 'controle': lambda p=0: controle(int(p)), 'sorteio': sorteio}[a[0]](*a[1:])
    finally:
        for f in os.listdir(TMP): os.remove(os.path.join(TMP, f))
        os.rmdir(TMP)
