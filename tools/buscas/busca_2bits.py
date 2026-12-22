"""Busca exaustiva de 2 bits num quadro do filme: o 1o bit numa zona, o 2o dai ate onde cada caminho para.

Para que serve: o quadro com dois erros perto, em que nenhum bit sozinho se decide (armadilha 70;
LABORATORIO.md 2f). So acha o par quando os dois juntos levam o quadro longe; com um terceiro erro perto,
nao achar nao prova nada.

  1. Pre-passo: o `avanco` dos 1os bits da zona, inteiro e com o NAL cortado (CORTE_ALVO) de PASSO em PASSO.
     O menor corte que da a mesma nota diz ate que byte cada caminho le. Bit trocado depois dali nao muda nada.
  2. Para cada 1o bit, do meio da zona para as pontas: aplica o bit numa copia dos patches e roda o `avanco` de
     1 bit do byte dele ate a parada. Guarda os pares que chegam ao MB <porta> ou mais.
  3. Resumo: os pares que vao mais longe. Quem chega a 8160 fechou o quadro. Nada aqui e prova: o par passa pelo
     `borda` e pelo olho, e so entra no patches.txt com o sim do usuario (fm-lote).

Pode parar a qualquer hora e retomar com o MESMO comando: cada 1o bit terminado e uma linha do feitos.jsonl. Se o
patches.txt, a zona ou a porta mudarem, o script para em vez de misturar.

uso (da raiz): python tools/buscas/busca_2bits.py <alvo> <ini> <fim> <porta> <saida_dir> [--patches arquivo] [--resumo]
  ini, fim   zona do 1o bit, em bytes do NAL com o prefixo de 4 (como o avanco), fim exclusivo
  porta      MB minimo para guardar o par
  saida_dir  fora do git (ex.: logs/busca_2bits/2359)
  --patches  outro arquivo no lugar do patches.txt (controle com erros plantados); nunca e modificado
  --resumo   so mostra o que ja foi feito
"""
import hashlib, json, os, re, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
R = caminhos.RAIZ; os.chdir(R)
a = sys.argv[1:]
SO_RESUMO = '--resumo' in a
if SO_RESUMO: a.remove('--resumo')
PT = 'patches.txt'
if '--patches' in a:
    i = a.index('--patches'); PT = a[i + 1]; del a[i:i + 2]
if len(a) != 5: sys.exit(__doc__)
ALVO, INI, FIM, PORTA, OUT = int(a[0]), int(a[1]), int(a[2]), int(a[3]), a[4]
MP4, EXE = 'Caio & Lizandra - Making- Caio-Balu.mp4', os.path.join(R, 'reparador.exe')
PASSO, FOLGA = 50, 16       # grade dos cortes; bytes que o CABAC le adiante
ENV = dict(os.environ, BASE='0', TETO='0')
ENV['PATH'] = r'C:\msys64\ucrt64\bin' + os.pathsep + ENV['PATH']
os.makedirs(OUT, exist_ok=True)
OFF, TAM = next((int(x[1]), int(x[2])) for x in map(str.split, open('index.txt')) if int(x[0]) == ALVO)
F_CFG, F_PAR, F_FEI = (os.path.join(OUT, n) for n in ('config.json', 'paradas.json', 'feitos.jsonl'))
PRE, F_PT, F_AV = (os.path.join(OUT, n) for n in ('prefixo.txt', 'patches_1bit.txt', 'av.txt'))


def grava(fn, d):
    """Troca atomica: parar no meio deixa o arquivo anterior inteiro."""
    with open(fn + '.tmp', 'w') as f:
        json.dump(d, f); f.flush(); os.fsync(f.fileno())
    os.replace(fn + '.tmp', fn)


def avanco(pt, ini, fim, **env):
    """O avanco de 1 bit em [ini, fim): lista de (byte no NAL, bit, MB). Falhou, para tudo sem salvar."""
    if os.path.exists(F_AV): os.remove(F_AV)
    p = subprocess.run([EXE, MP4, 'index.txt', pt, 'avanco', str(ALVO), '1', str(ini), str(fim), F_AV],
                       capture_output=True, text=True, errors='replace', env=dict(ENV, PREFIXO=PRE, **env))
    if p.returncode or not os.path.exists(F_AV):
        sys.exit('avanco saiu com %d; este passo nao foi salvo\n%s' % (p.returncode, p.stderr[-500:]))
    return [(int(x[0]) - OFF, int(x[1]), int(x[-1])) for x in map(str.split, open(F_AV))], p.stdout


def paradas():
    """Ate que byte le cada 1o bit da zona: {'byte bit': [MB, byte da parada]}."""
    if os.path.exists(F_PAR): return json.load(open(F_PAR))
    cheio = {(o, b): m for o, b, m in avanco(PT, INI, FIM)[0]}
    par, corte = {}, FIM + PASSO
    while len(par) < len(cheio) and corte < TAM:
        for o, b, m in avanco(PT, INI, FIM, CORTE_ALVO=str(corte))[0]:
            if (o, b) not in par and m >= cheio[o, b]: par[o, b] = corte
        print('pre-passo: corte %d, %d de %d caminhos ja pararam' % (corte, len(par), len(cheio)), flush=True)
        corte += PASSO if corte < FIM + 1500 else 1000
    d = {'%d %d' % k: [m, min(par.get(k, TAM) + FOLGA, TAM)] for k, m in cheio.items()}
    grava(F_PAR, d)
    return d


def feitos():
    """As linhas inteiras do feitos.jsonl; a ultima pode ter ficado pela metade."""
    d = {}
    if os.path.exists(F_FEI):
        for l in open(F_FEI):
            try: x = json.loads(l)
            except ValueError: continue
            d[x['o'], x['b']] = x
    return d


def resumo(d, total):
    n = sum(x['n'] for x in d.values())
    top = sorted((-m, o, b, o2, b2) for (o, b), x in d.items() for o2, b2, m in x['pares'])
    print('\n%d de %d primeiros bits, %d pares testados; %d chegam ao MB %d; %d fecham o quadro' % (
        len(d), total, n, len(top), PORTA, sum(-t[0] >= 8160 for t in top)))
    for m, o, b, o2, b2 in top[:15]:
        print('  MB %d   %d %d + %d %d   (bytes %d e %d do NAL)' % (-m, OFF + o, b, OFF + o2, b2, o, o2))


cfg = dict(alvo=ALVO, ini=INI, fim=FIM, porta=PORTA, patches=hashlib.sha256(open(PT, 'rb').read()).hexdigest())
if os.path.exists(F_CFG):
    if json.load(open(F_CFG)) != cfg: sys.exit('%s e de outra busca (patches, zona ou porta mudaram); use outra saida_dir' % OUT)
elif SO_RESUMO: sys.exit('nada feito em %s' % OUT)
else: grava(F_CFG, cfg)
if SO_RESUMO:
    resumo(feitos(), 8 * (FIM - INI)); sys.exit()
if not os.path.exists(PRE):
    subprocess.run([sys.executable, 'tools/buscas/prefixo.py', str(ALVO), PRE + '.tmp'], check=True, capture_output=True)
    os.replace(PRE + '.tmp', PRE)
par, d = paradas(), feitos()
fila = sorted((tuple(map(int, k.split())) for k in par), key=lambda k: (abs(2 * k[0] - INI - FIM + 1), k))
falta = [k for k in fila if k not in d]
pares = lambda ks: sum(8 * (par['%d %d' % k][1] - k[0]) for k in ks)
print('%d primeiros bits, %d pares; ja feitos %d, faltam %d pares' % (len(fila), pares(fila), len(d), pares(falta)), flush=True)
base_pt = open(PT).read().rstrip('\n') + '\n'
t0, feito = time.time(), 0
fj = open(F_FEI, 'a')
if os.path.getsize(F_FEI) and open(F_FEI, 'rb').read()[-1:] != b'\n': fj.write('\n')
for i, (o, b) in enumerate(falta, 1):
    with open(F_PT, 'w', newline='\n') as f: f.write(base_pt + '%d %d\n' % (OFF + o, b))
    ps, so = avanco(F_PT, o, par['%d %d' % (o, b)][1], PORTA=str(PORTA))
    n = 8 * (par['%d %d' % (o, b)][1] - o)
    m = re.search(r'melhor macrobloco alcancado: (-?\d+)', so)
    fj.write(json.dumps(dict(o=o, b=b, n=n, melhor=int(m[1]) if m else None, pares=ps)) + '\n')
    fj.flush(); os.fsync(fj.fileno())
    d[o, b] = dict(n=n, pares=ps); feito += n
    fecha = [p for p in ps if p[2] >= 8160]
    for p in fecha: print('*** FECHA O QUADRO: %d %d + %d %d' % (OFF + o, b, OFF + p[0], p[1]), flush=True)
    if i % 10 == 0 or i == len(falta):
        v = feito / (time.time() - t0)
        print('%s  %d/%d  %.0f pares/s  faltam %.1f h  (melhor MB %s)' % (time.strftime('%H:%M'), len(d), len(fila), v,
              pares(falta[i:]) / v / 3600, max((p[2] for x in d.values() for p in x['pares']), default='< porta')), flush=True)
resumo(d, len(fila))
