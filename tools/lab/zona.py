"""zona.py -- conserta um P ou B cujo dano fica num trecho curto do comeco: testa todas as trocas que a memoria permite, e o resto limpo prova.

uso (da raiz): python tools/lab/zona.py confere                                    as provas (uns 25 s); sai com 0 se tudo se mantem
               python tools/lab/zona.py controle <erros> <casos> [semente]         quadros integros com esse numero de erros plantados
               python tools/lab/zona.py busca <quadro> <min> <max> [parte partes]  o quadro do filme, com o patches.txt aplicado, de min a max
                                                                                   trocas. Partes: para cortar em corridas curtas
Precisa de logs/guia/pb/ (python tools/lab/guia_pb.py lista). Numero de fios: OMP_NUM_THREADS (padrao 12).

Os suspeitos vem do tools/medidas/chave_flash.py; os do cabecalho e da tarja de cima (antes do bit TARJA) ficam de fora, porque ali o
conteudo ja e conhecido. O trecho acaba no ultimo bit de bloco ruim do quadro. A busca (zona.c) nao olha a imagem, e por isso serve com as
referencias quebradas; pelo mesmo motivo, fechar nao quer dizer imagem boa. Fechar tambem nao basta: ver docs/LABORATORIO.md, 16.
Nada aqui escreve no patches.txt: a busca imprime as linhas `offset bit` de quem fechou, para o rascunho do lote.
"""
import os, random, subprocess, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
sys.path.insert(0, os.path.join(caminhos.RAIZ, 'tools', 'medidas'))
import chave_flash as CF, f11, feixe as F

TARJA, PASTA, LISTA = 93, os.path.join(caminhos.RAIZ, 'logs', 'lab', 'zona'), os.path.join(caminhos.RAIZ, 'logs', 'guia', 'pb', 'lista.txt')


def compila():
    """Compila o zona.c se ele ou o leitor forem mais novos que o executavel. Devolve o caminho."""
    aqui = os.path.dirname(os.path.abspath(__file__)); exe = os.path.join(PASTA, 'zona.exe'); fontes = [os.path.join(aqui, f) for f in ('zona.c', 'leitor_pb.h', 'leitor_pb_ctx.h')]; os.makedirs(PASTA, exist_ok=True)
    if not os.path.exists(exe) or max(map(os.path.getmtime, fontes)) > os.path.getmtime(exe): subprocess.run(['gcc', '-O3', '-march=native', '-fopenmp', '-w', '-o', exe, fontes[0]], check=True)
    return exe


def quadros():
    """{quadro: [arquivo rbsp, bit0, qp, B, cabac_init_idc, n0, n1]}, a lista do guia_pb.py."""
    return {int(l.split()[0]): l.split()[1:] for l in open(LISTA)}


def roda(rbsp, slice_, sus, minimo, maximo, parte=0, partes=1):
    """Todas as combinacoes de minimo a maximo trocas nos bits de `sus` (mascara, um por bit do trecho). Devolve (as que fecham, leituras)."""
    exe = compila(); d = os.path.join(PASTA, 'tmp%d_%d_' % (os.getpid(), parte)); open(d + 'r', 'wb').write(rbsp); sus.astype(np.uint8).tofile(d + 's')
    try: o = subprocess.run([exe, d + 'r', *slice_, str(len(sus)), d + 's', str(minimo), str(maximo), str(parte), str(partes)], capture_output=True, text=True, check=True, env=dict({'OMP_NUM_THREADS': '12'}, **os.environ)).stdout.split('\n')
    finally:
        for x in 'rs': os.remove(d + x)
    return [list(map(int, l.split(':')[1].split())) for l in o if l.startswith('FECHA')], int([l for l in o if l.startswith('total')][0].split()[1])


def quadro(q):
    """O quadro q como esta hoje. Devolve (rbsp, slice, suspeitos do trecho, [(offset, bit)] de cada bit do trecho)."""
    l = quadros()[q]; b, ix = f11.buffer(); o, s = ix[q][1], ix[q][2]; r, nn = F.sem_escape(bytes(b[o + 4:o + s])); t = np.arange(8*len(r)); ab = (o + 4 + np.array(nn)[t >> 3])*8 + (t & 7)
    if r.rstrip(b'\0') != open(l[0], 'rb').read().rstrip(b'\0'): raise SystemExit('o rbsp de logs/guia/pb/ e velho: rodar o guia_pb.py lista')
    ruim = CF.trecho(ab) > 0; fim = int(np.nonzero(ruim)[0][-1]) + 1; sei, sus, _ = CF.Chave().olha(ab[:fim])
    if not sei[TARJA:].all(): print('[!] a chave nao cobre %d bits do trecho: ali nada e testado' % (~sei[TARJA:]).sum())
    sus = sus.copy(); sus[:TARJA] = 0; return r, l[1:], sus, [(int(a) >> 3, 7 - (int(a) & 7)) for a in ab[:fim]]


def integros():
    """Os B que se leem inteiros sem troca nossa no caminho, nas ilhas boas do filme, de tamanho parecido."""
    return [q for q, l in quadros().items() if l[3] == '1' and (q <= 12 or 2333 <= q <= 2358 or 3319 <= q <= 3443) and 3500 < os.path.getsize(l[0]) < 40000]


def planta(q, erros, g, fim=400):
    """O quadro integro q com `erros` trocas como as da memoria. Devolve (rbsp estragado, slice, suspeitos, erros)."""
    import busca_chave as B
    l = quadros()[q]; r = open(l[0], 'rb').read()
    while True:
        sus, err = B.planta(8*len(r), TARJA, fim - TARJA, g)
        if len(err) == erros and all(sus[x] for x in err): return F.troca(r, err), l[1:], sus[:fim], err


def controle(erros, casos, semente=1):
    """Diz em quantos casos a certa fecha e e a unica de menos trocas. Procura ate uma troca a mais que a certa. Devolve se foi em todos."""
    g = random.Random(semente); certos = 0
    for q in g.sample(integros(), casos):
        r, s, sus, err = planta(q, erros, g); f, n = roda(r, s, sus, 0, erros + 1); m = [x for x in f if len(x) == min(map(len, f))]; certos += m == [err]
        print('quadro %d, %d suspeitos, %d erros: %d leituras, %d fecham; a certa %s' % (q, sus.sum(), erros, n, len(f), 'e a unica de menos trocas' if m == [err] else 'NAO e a unica de menos trocas'), flush=True)
    return certos == casos


def confere():
    """As provas da §16 do LABORATORIO.md: a certa volta em quadros integros, e lista de suspeitos sorteada nao fecha o 2792."""
    ok = controle(6, 3); r, s, sus, onde = quadro(2792); P = set(l.strip() for l in open(os.path.join(caminhos.RAIZ, 'patches.txt')))
    r = F.troca(r, [i for i in range(TARJA, len(sus)) if '%d %d' % onde[i] in P]); f, n = roda(r, s, sus, 0, 8)      # como era antes do lote que o consertou
    print('2792: %d leituras, fecham %s' % (n, f)); ok &= len(f) == 1; tot = 0
    for i in range(6):
        m = np.zeros(len(sus), bool); m[np.random.default_rng(i).choice(np.arange(TARJA, len(sus)), int(sus.sum()) or 49, False)] = 1; x, n = roda(r, s, m, 1, 7); tot += n; ok &= not x
    print('2792 com suspeitos sorteados, 6 listas: %d leituras, nenhuma deve fechar' % tot); print('[+] tudo se mantem' if ok else '[-] algo mudou'); return 0 if ok else 1


def main():
    """O uso do topo."""
    a = sys.argv[1:]
    if a[:1] == ['confere'] and len(a) == 1: return confere()
    if a[:1] == ['controle'] and len(a) in (3, 4): return 0 if controle(*map(int, a[1:])) else 1
    if a[:1] == ['busca'] and len(a) in (4, 6):
        r, s, sus, onde = quadro(int(a[1])); print('%d suspeitos entre os bits %d e %d' % (sus.sum(), TARJA, len(sus)), flush=True); f, n = roda(r, s, sus, *map(int, a[2:])); print('%d leituras, %d fecham' % (n, len(f)))
        for x in f: print('%d trocas, bits do RBSP %s; para o rascunho:' % (len(x), x)); print('\n'.join('%d %d' % onde[i] for i in x))
        return 0
    print(__doc__); return 1


if __name__ == '__main__': sys.exit(main())
