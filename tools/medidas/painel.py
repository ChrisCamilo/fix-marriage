"""painel.py -- painel HTML da saude de cada GOP, IDR e quadro, e do que cada lote fez.

Junta num arquivo so, por quadro: onde o `mapa` para hoje e onde parava sem
patch nenhum, se o `serie` (TARJA=1) da o quadro como bom, se o cabecalho do
slice e coerente com o que o ctts manda, quais lotes de data/lotes/ tocam o
quadro, que propostas de data/propostas/ ainda nao entraram, e se ha sequencia
00 00 0x antes do fim dos dados (o "inteiro" do mapa pode ser o corte). Agrupa
por GOP verdadeiro (o 1595 nao e IDR, armadilha 57) e diz, por GOP, o que
bloqueia: o IDR ou o primeiro quadro quebrado da cadeia.

    TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie 0 3444 NUL serie.txt
    ./reparador.exe "$MP4" index.txt patches.txt mapa > mapa.txt
    ./reparador.exe "$MP4" index.txt vazio.txt mapa > mapa_orig.txt   # vazio.txt: arquivo vazio
    python tools/medidas/painel.py mapa.txt serie.txt mapa_orig.txt [output/painel.html]
    python tools/medidas/painel.py --confere [output/painel.html]

O painel guarda a impressao (SHA-256) do patches.txt e das listas de
data/lotes/ e data/propostas/ com que foi medido. `--confere` compara com os
arquivos de agora: codigo 0 se esta em dia, 1 se esta velho ou nao existe.
Toda mudanca no patches.txt refaz o painel (AGENTS.md, secao 4).

So le: nao escreve no patches.txt. O HTML nao tem imagem do filme, so numeros.
O "proximo passo" de cada GOP e regra fixa sobre as medidas (ver `veredito`),
nao julgamento: a prova de cada bit continua sendo a do docs/CRITERIOS.md.
"""
import bisect
import collections
import contextlib
import datetime
import glob
import hashlib
import io
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import cabecalho_slice as CS
import proibidas as PR

MP4 = 'Caio & Lizandra - Making- Caio-Balu.mp4'
FPS = 30000 / 1001

# Ordem importa: um bit que esta em dois lotes conta no primeiro que casa.
CATEGORIAS = [
    ('recodificado', 'Quadro recodificado inteiro', ['patches_f11', 'patches_gemeos']),
    ('cauda_idr', 'Cauda de IDR', ['patches_cauda']),
    ('cauda_pb', 'Cauda de P/B', ['patches_cauda_pb']),
    ('cabeca', 'Tarja de cima (cabeça)', ['patches_cabeca', 'patches_cabeca_b', 'patches_cabeca_f15',
                                          'patches_cabeca_fis', 'patches_cabeca_gop29', 'patches_cabeca_gop58']),
    ('irmaos', 'Irmãos de GOP', ['patches_irmaos']),
    ('fecho', 'Fecho pela sintaxe', ['patches_fecho']),
    ('cabecalho', 'Cabeçalho de slice', ['patches_cabecalho']),
    ('determ', 'Determinísticos (escapes, prefixos)', ['deterministicos']),
]
BASE_N = 1338          # linhas 1-1338: a base deterministica (README, tabela do patches.txt)


def impressao():
    """SHA-256 do patches.txt e das listas de data/lotes/ e data/propostas/ (da raiz), em ordem fixa."""
    h = hashlib.sha256()
    for f in ['patches.txt'] + sorted(glob.glob('data/lotes/*.txt') + glob.glob('data/propostas/*.txt')):
        h.update(f.replace(os.sep, '/').encode() + b'\0' + open(f, 'rb').read() + b'\0')
    return h.hexdigest()


def confere(caminho):
    """Diz se o painel em `caminho` foi medido com o patches.txt e as listas de agora; devolve o codigo de saida."""
    os.chdir(caminhos.RAIZ)
    if not os.path.exists(caminho):
        print('[!] %s nao existe: gerar o painel (skill fm-relatorio)' % caminho)
        return 1
    m = re.search(r'"impressao":"([0-9a-f]{64})"', open(caminho, encoding='utf-8').read())
    d = re.search(r'"data":"([0-9-]+)"', open(caminho, encoding='utf-8').read())
    agora = impressao()
    if m and m.group(1) == agora:
        print('[+] painel em dia (medido em %s)' % d.group(1))
        return 0
    print('[!] painel VELHO: medido em %s com outro patches.txt ou outras listas -- refazer (skill fm-relatorio)'
          % (d.group(1) if d else '?'))
    return 1


def le_pares(caminho):
    """(offset, bit) de cada linha de uma lista no formato do patches.txt; ignora '#' e o resto da linha."""
    out = []
    for l in open(caminho, encoding='utf-8', errors='replace'):
        p = l.split('#')[0].split()
        for k in range(0, len(p) - 1, 2):
            if p[k].isdigit() and p[k + 1].isdigit():
                out.append((int(p[k]), int(p[k + 1])))
    return out


def le_saida(caminho, campos):
    """{quadro: [colunas]} de uma saida do reparador com `campos` colunas."""
    out = {}
    for l in open(caminho):
        x = l.split()
        if len(x) == campos and x[0].isdigit():
            out[int(x[0])] = x[1:]
    return out


def estado_cabecalho(nal, esp):
    """'ok', 'mole' (so campos de padrao do filme), 'duro' (tipo, frame_num, POC ou first_mb) ou 'invalido'."""
    try:
        h = CS.le_cabecalho(bytes(nal))
    except CS.Invalido:
        return 'invalido'
    duro, mole = CS.desvios(h, esp)
    return 'duro' if duro else ('mole' if mole else 'ok')


def veredito(g, Q):
    """Proximo passo de um GOP, por regra fixa sobre as medidas.

      g  o GOP (dict com 'quadros', a lista em ordem de decodificacao)
      Q  os quadros (lista de dicts)

    Devolve: (classe, texto). Classes: 'bom', 'idr', 'cadeia'.
    """
    qs = [Q[t] for t in g['quadros']]
    if all(q['e'] == 'bom' for q in qs):
        return 'bom', 'Não mexer: GOP inteiro bom'
    idr = qs[0]
    if idr['e'] != 'bom':
        if idr['cab'] in ('invalido', 'duro'):
            return 'idr', 'IDR: cabeçalho %s' % ('inválido' if idr['cab'] == 'invalido' else 'fora do esperado')
        if idr['e'] == 'sem':
            return 'idr', 'IDR sem imagem'
        if idr['e'] == 'inteiro':
            return 'idr', 'IDR chega ao fim no mapa mas não passa no serie (dessincronização silenciosa?)'
        return 'idr', ('IDR para no MB %d (fileira %d, %.1f%%)' % (idr['mb'], idr['mb'] // 120, idr['pct'])).replace('.', ',')
    for q in qs[1:]:
        if q['e'] not in ('bom', 'inteiro'):
            onde = 'sem imagem' if q['e'] == 'sem' else 'fileira %d' % (q['mb'] // 120)
            return 'cadeia', 'Cadeia quebra no %d (%s, %s)' % (q['t'], q['tipo'], onde)
    return 'cadeia', 'Todos chegam ao fim, mas o serie recusa a partir do %d' % next(
        q['t'] for q in qs if q['e'] != 'bom')


def coleta(f_mapa, f_serie, f_orig):
    """Mede tudo e devolve o dicionario que o HTML usa."""
    os.chdir(caminhos.RAIZ)
    ix = [tuple(map(int, l.split()[:4])) for l in open('index.txt') if l.strip()]
    pos = [o for _, o, _, _ in ix]
    raw = open(MP4, 'rb').read()
    d = bytearray(raw)
    linhas = []
    for n, l in enumerate(open('patches.txt'), 1):
        p = l.split()
        if len(p) >= 2 and p[0].isdigit():
            linhas.append((n, int(p[0]), int(p[1])))
            d[int(p[0])] ^= 1 << int(p[1])
    # Linha repetida se cancela no XOR (AGENTS.md, secao 2: 18 pares de proposito).
    # Conta-se o efeito liquido: o par so vale se aparece um numero impar de vezes.
    vezes = collections.Counter((o, b) for _, o, b in linhas)
    primeira = {}
    for n, o, b in linhas:
        primeira.setdefault((o, b), n)
    aplicados = {par for par, k in vezes.items() if k % 2}
    cancelados = sum(1 for k in vezes.values() if k % 2 == 0)

    def quadro_de(off):
        k = bisect.bisect_right(pos, off) - 1
        return k if 0 <= k < len(ix) and off < pos[k] + ix[k][2] else None

    # categoria de cada linha do patches.txt
    lote = {}
    for cat, _, nomes in CATEGORIAS:
        for nome in nomes:
            for par in le_pares(os.path.join('data', 'lotes', nome + '.txt')):
                lote.setdefault(par, cat)
    bits = collections.defaultdict(collections.Counter)
    for o, b in aplicados:
        cat = lote.get((o, b)) or ('base' if primeira[(o, b)] <= BASE_N else 'outros')
        t = quadro_de(o)
        if t is not None:
            bits[t][cat] += 1

    # propostas que ainda nao entraram
    pend = collections.Counter()
    for f in sorted(glob.glob(os.path.join('data', 'propostas', '*.txt'))):
        if os.path.basename(f) == 'cabecalho_slice.txt':
            continue          # lista de 2026-09-18 em outro formato; o cabecalho e medido abaixo, hoje
        for par in le_pares(f):
            t = quadro_de(par[0])
            if t is not None and par not in aplicados:
                pend[t] += 1

    # cabecalho, hoje e no arquivo cru
    with contextlib.redirect_stdout(io.StringIO()) as aviso:
        esp = CS.esperado_por_ctts(d, pos)
    cab, cab0, tipo = [], [], []
    for t, (_, off, sz, _) in enumerate(ix):
        n = min(64, sz - 4)
        cab.append(estado_cabecalho(d[off + 4:off + 4 + n], esp[t]))
        cab0.append(estado_cabecalho(raw[off + 4:off + 4 + n], esp[t]))
        tipo.append('IPB'[[7, 5, 6].index(esp[t][0])] if esp[t][0] in (7, 5, 6) else '?')

    cortes = collections.defaultdict(list)
    for t, _, i, _, k, s, _, cru, _ in PR.varre():
        if i < k:
            cortes[t].append((i, s, 'cru' if cru else 'patch'))

    mapa, orig, serie = le_saida(f_mapa, 5), le_saida(f_orig, 5), le_saida(f_serie, 2)
    assert len(mapa) == len(ix) == len(orig), 'mapa com %d quadros, indice com %d' % (len(mapa), len(ix))
    assert len(serie) == len(ix), 'serie com %d quadros: rodar 0 3444' % len(serie)
    Q = []
    for t in range(len(ix)):
        mb, mb0 = int(mapa[t][1]), int(orig[t][1])
        ok = serie[t][0] == 'ok'
        e = 'bom' if ok else ('inteiro' if mb >= 8160 else ('sem' if mb <= 0 else 'parcial'))
        Q.append(dict(t=t, tipo=tipo[t], bytes=ix[t][2], mb=mb, mb0=mb0, pct=float(mapa[t][3]),
                      e=e, cab=cab[t], cab0=cab0[t], bits=dict(bits[t]), pend=pend[t],
                      corte=cortes.get(t, []), idx_idr=ix[t][3]))

    idrs = [t for t in range(len(ix)) if esp[t][0] == 7]
    G = []
    for j, g in enumerate(idrs):
        fim = idrs[j + 1] if j + 1 < len(idrs) else len(ix)
        gop = dict(n=j, idr=g, quadros=list(range(g, fim)))
        gop['classe'], gop['passo'] = veredito(gop, Q)
        qs = [Q[t] for t in gop['quadros']]
        gop['cont'] = dict(collections.Counter(q['e'] for q in qs))
        gop['bits'] = sum(sum(q['bits'].values()) for q in qs)
        gop['ganho'] = sum(max(q['mb'], 0) - max(q['mb0'], 0) for q in qs)
        gop['pend'] = sum(q['pend'] for q in qs)
        gop['cabruim'] = sum(q['cab'] in ('invalido', 'duro') for q in qs)
        G.append(gop)

    return dict(
        data=datetime.date.today().isoformat(), impressao=impressao(), linhas=len(linhas), liquidos=len(aplicados), cancelados=cancelados,
        quadros=Q, gops=G,
        categorias=[(c, nome) for c, nome, _ in CATEGORIAS] + [('base', 'Base determinística (linhas 1–1338)'),
                                                            ('outros', 'Outros (reparos do verify)')],
        avisos=[l for l in aviso.getvalue().split('\n') if l.strip()], fps=FPS)


def main():
    if len(sys.argv) > 1 and sys.argv[1] == '--confere':
        sys.exit(confere(os.path.abspath(sys.argv[2]) if len(sys.argv) > 2
                         else os.path.join(caminhos.RAIZ, 'output', 'painel.html')))
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    f_mapa, f_serie, f_orig = (os.path.abspath(a) for a in sys.argv[1:4])
    saida = os.path.abspath(sys.argv[4]) if len(sys.argv) > 4 else os.path.join(caminhos.RAIZ, 'output', 'painel.html')
    dados = coleta(f_mapa, f_serie, f_orig)
    modelo = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'painel_modelo.html'), encoding='utf-8').read()
    html = modelo.replace('/*DADOS*/null', json.dumps(dados, ensure_ascii=False, separators=(',', ':')))
    open(saida, 'w', encoding='utf-8', newline='\n').write(html)
    Q = dados['quadros']
    c = collections.Counter(q['e'] for q in Q)
    print('[+] %s: %d quadros (%s), %d GOPs -> %s' % (dados['data'], len(Q), dict(c), len(dados['gops']), saida))
    for a in dados['avisos']:
        print('    ' + a)


if __name__ == '__main__':
    main()
