"""Busca de 2 bits nos IDRs quebrados, julgada so pela sintaxe, com o idr_pares.c. Salva e retoma.

Para que serve: dizer se o que quebra cada IDR sao dois erros. O 1o bit fica nos ultimos <janela> bytes antes de
onde a leitura morre; o 2o, dali ate onde aquele caminho morre. FECHA = le os 8.160 MBs no QP do slice e acaba no
fim dos dados; CHEGA = le os 8.160 e acaba antes. TARJA = nao fecha, mas comeca a tarja de baixo (fileira 60) no
lugar dela, entre 52 e 86 bytes do fim, e a le como tarja por 15 MBs ou mais: e o par certo quando ha mais erros no
fim do quadro, ou lixo com sorte (no 1773, nenhum em 17,5 milhoes de pares). So acha quando sao dois ate a tarja: com um terceiro erro perto, nao achar nao prova nada. Nada aqui e prova: o par passa pela
imagem e pelo olho, e so entra no patches.txt com o sim do usuario (fm-lote).

Ancoras que matam o lixo: QP constante (IDRS.md 10b), brilho fora da faixa do video (IDRS.md 10c) e bloco marcado com
dados que vem vazio (o codificador nunca faz; RASTREIO, 2026-12-23).

Pode parar a qualquer hora (Ctrl+C ou fechando a janela) e retomar com o MESMO comando: cada bloco de 200
primeiros bits terminado e uma linha do feitos.jsonl; perde-se no maximo o bloco em curso, uns segundos. Os
primeiros 300 bytes de todos os IDRs vem antes do resto, e aumentar a --janela depois aproveita o que ja foi feito.
Se o patches.txt mudar um IDR, so os blocos dele voltam para a fila.

uso (da raiz): python tools/buscas/pares_idr.py <saida_dir> [--janela 1000] [--idr 1773,2304] [--patches arquivo] [--resumo]
  saida_dir  fora do git (ex.: logs/pares_idr)
  --janela   bytes antes da parada (padrao 1000). Quanto cobre, em 245 erros plantados em 5 IDRs integros, com todas as
             ancoras: 263 bytes 90%, 700 99%, 1000 100% (sem a do bloco vazio: 87% e 96% em 700 e 1000)
  --idr      so estes (padrao: todos os que nao leem inteiros)
  --patches  outro arquivo no lugar do patches.txt (controle com erros plantados); nunca e modificado
  --resumo   so mostra o que ja foi feito
  THREADS=n  quantas threads (padrao 12); roda em prioridade baixa
"""
import hashlib, json, os, re, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, cabecalho_slice as CS
os.chdir(caminhos.RAIZ)
a = sys.argv[1:]


def opcao(nome, padrao):
    if nome not in a: return padrao
    i = a.index(nome); v = a[i + 1]; del a[i:i + 2]
    return v


SO_RESUMO = '--resumo' in a
if SO_RESUMO: a.remove('--resumo')
JANELA, SO, PT = int(opcao('--janela', 1000)), opcao('--idr', ''), opcao('--patches', 'patches.txt')
if len(a) != 1 or a[0].startswith('-'): sys.exit(__doc__)
OUT, EXE, BLOCO, FAIXA = a[0], os.path.join(caminhos.RAIZ, 'idr_pares.exe'), 200, 12   # 12 blocos = 300 bytes
REGRA = b'faixa-10-250-20-220 tarja-52-86-7215 habitos1'      # mudou a regra, os blocos antigos nao valem
ENV = dict(os.environ, OMP_NUM_THREADS=os.environ.get('THREADS', '12'))
ENV['PATH'] = r'C:\msys64\ucrt64\bin' + os.pathsep + ENV['PATH']
os.makedirs(OUT, exist_ok=True); F_FEI = os.path.join(OUT, 'feitos.jsonl')


def roda(q, *arg):
    """O idr_pares num IDR. Falhou, para tudo sem salvar."""
    n = 8 * os.path.getsize(q['arq']); porta = '7215,%d,%d' % (n - 8 * 86, n - 8 * 52)
    p = subprocess.run([EXE, q['arq'], str(q['bit0']), str(q['qp']), *map(str, arg)], capture_output=True, text=True, errors='replace',
                       env=dict(ENV, PORTA=porta), creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))
    if p.returncode: sys.exit('idr_pares saiu com %d no IDR %d; este bloco nao foi salvo\n%s' % (p.returncode, q['idr'], p.stderr[-500:]))
    return p.stdout


def quadros():
    """Os IDRs que nao leem inteiros: {idr: arquivo do RBSP, bit0, QP, bit em que a leitura morre, marca do conteudo}."""
    d = bytearray(open(f11.MP4, 'rb').read()); r = {}
    for l in open(PT):
        p = l.split()
        if len(p) >= 2 and p[0].isdigit(): d[int(p[0])] ^= 1 << int(p[1])
    quer = {int(x) for x in SO.split(',') if x}
    for l in open('index.txt'):
        i, o, s, idr = map(int, l.split()[:4])
        if not idr or i == 1595 or (quer and i not in quer): continue      # o 1595 nao e IDR (IDRS.md 3)
        nal = bytes(d[o + 4:o + s]); h = CS.le_cabecalho(nal); bits, idx = f11.rbsp(nal)
        rb = int(bits, 2).to_bytes(len(bits) // 8, 'big').rstrip(b'\0'); q = dict(idr=i, off=o + 4, nal=nal, idx=idx, bit0=-(-h['bits'] // 8) * 8, qp=26 + h['qp_delta'])
        q['h'] = hashlib.sha256(b'%d %d ' % (q['bit0'], q['qp']) + REGRA + rb).hexdigest()[:16]; q['arq'] = os.path.join(OUT, '%d.rbsp' % i)
        open(q['arq'], 'wb').write(rb); m = re.search(r'morre MB (\d+) byte \d+ de \d+ bit (\d+)', roda(q, 0, 0))
        if m: q['mb'], q['pos'] = int(m[1]), int(m[2]); r[i] = q
    return r


def feitos(Q):
    """As linhas inteiras do feitos.jsonl que valem para o conteudo de hoje; a ultima pode ter ficado pela metade."""
    d = {}
    if os.path.exists(F_FEI):
        for l in open(F_FEI):
            try: x = json.loads(l)
            except ValueError: continue
            if x['idr'] in Q and x['h'] == Q[x['idr']]['h']: d[x['idr'], x['j']] = x
    return d


def no_arquivo(q, bits):
    """Os bits do RBSP como linhas `offset bit` do patches.txt; e se as trocas mexem num escape."""
    n = bytearray(q['nal']); v = []
    for p in bits: i, b = q['idx'][p >> 3], 7 - (p & 7); n[i] ^= 1 << b; v.append('%d %d' % (q['off'] + i, b))
    esc = lambda x: [m.start() for m in re.finditer(rb'(?=\x00\x00[\x00-\x03])', x)]
    return ' + '.join(v) + ('   MEXE EM ESCAPE' if esc(bytes(n)) != esc(q['nal']) else '')


def mostra(q, x):
    for tipo, *b in x['acha']: print('*** %s o IDR %d: %s' % (tipo, q['idr'], no_arquivo(q, b)), flush=True)
    for u, v, m4 in x['tarja']: print('TARJA ate o MB %d no IDR %d: %s' % (m4, q['idr'], no_arquivo(q, (u, v))), flush=True)


def resumo(Q, d, fila):
    n = sum(x['n'] for x in d.values()); na = [k for k in fila if k in d]
    print('\n%d de %d blocos da janela de %d bytes; %.3g pares testados; %d IDRs com a janela completa, de %d' % (len(na), len(fila), JANELA, n,
          sum(all(k in d for k in fila if k[0] == i) for i in Q), len(Q)))
    ach = [k for k in sorted(d) if d[k]['acha']]
    for k in ach: mostra(Q[k[0]], dict(d[k], tarja=[]))
    if not ach: print('nenhum quadro fecha')
    tj = sorted(((x[2], k[0], x) for k in d for x in d[k]['tarja']), reverse=True); print('%d pares so ate a tarja' % len(tj))
    for m4, i, x in tj[:15]: mostra(Q[i], dict(acha=[], tarja=[x]))
    for m, i in sorted({i: max(d[k]['melhor'] for k in d if k[0] == i) for i, _ in d}.items(), key=lambda t: Q[t[0]]['mb'] - t[1])[:5]:
        print('  IDR %d: morre no MB %d, o melhor par chega ao %d' % (m, Q[m]['mb'], i))


Q = quadros()
fila = sorted(((i, j) for i, q in Q.items() for j in range(-(-8 * JANELA // BLOCO)) if q['pos'] - j * BLOCO > q['bit0']), key=lambda k: (k[1] // FAIXA, k))
d = feitos(Q)
if SO_RESUMO: resumo(Q, d, fila); sys.exit()
falta = [k for k in fila if k not in d]
print('%d IDRs, %d blocos; ja feitos %d, faltam %d' % (len(Q), len(fila), len(fila) - len(falta), len(falta)), flush=True)
torto = os.path.exists(F_FEI) and os.path.getsize(F_FEI) and open(F_FEI, 'rb').read()[-1:] != b'\n'
fj = open(F_FEI, 'a')
if torto: fj.write('\n')
t0 = ult = time.time(); feito = 0
try:
    for k, (i, j) in enumerate(falta, 1):
        q = Q[i]; u1 = q['pos'] - j * BLOCO; u0 = max(q['bit0'], u1 - BLOCO); o = roda(q, 0, BLOCO, u0, u1)
        m = re.search(r'^pares: (\d+) em .*melhor MB (\d+)', o, re.M)
        if not m: sys.exit('saida inesperada no IDR %d; este bloco nao foi salvo\n%s' % (i, o[-500:]))
        x = dict(idr=i, j=j, h=q['h'], n=int(m[1]), melhor=int(m[2]), acha=[[t, *map(int, b.split())] for t, b in re.findall(r'^(FECHA|CHEGA) \d: ([\d ]+)$', o, re.M)])
        cand = {tuple(b[1:]) for b in x['acha']}
        x['tarja'] = [[u, v, m4] for u, v, m4 in (tuple(map(int, t)) for t in re.findall(r'^PASSA 2: (\d+) (\d+) \d+ \d+ \d+ (\d+)$', o, re.M)) if (u, v) not in cand]
        fj.write(json.dumps(x) + '\n'); fj.flush(); os.fsync(fj.fileno())
        d[i, j] = x; feito += x['n']; mostra(q, x)
        if time.time() - ult > 60 or k == len(falta):
            ult = time.time(); s = ult - t0
            print('%s  %d/%d blocos  %.0f pares/s  faltam ~%.1f h' % (time.strftime('%H:%M'), len(fila) - len(falta) + k, len(fila), feito / s, s / k * (len(falta) - k) / 3600), flush=True)
except KeyboardInterrupt: print('\nparado; o mesmo comando retoma daqui')
resumo(Q, d, fila)
