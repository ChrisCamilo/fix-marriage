# pares_pb.py -- 1, 2 ou 3 trocas de bit nos quadros P e B quebrados, com o leitor_pb.exe; salva e retoma.
#
#   uso (da raiz): python tools/buscas/pares_pb.py <pasta_saida> [opcoes]
#     --trocas k     1, 2 (padrao) ou 3
#     --janela n     o 1o bit fica nos ultimos n bits antes de onde a leitura morre (padrao 3000).
#                    Medido no GOP 2333: o erro esta ali em 99,5% dos casos em B e 91% em P
#     --quadros a,b  so estes (padrao: todos os P e B quebrados)
#     --patches arq  outra lista de patches (padrao patches.txt; ele nunca e gravado)
#     --resumo       so mostra o que ja foi feito
#
# Trabalha em blocos de 1.000 bits, do mais perto da morte para tras, todos os quadros em cada
# bloco. Cada bloco pronto vira uma linha de <pasta_saida>/feitos.jsonl: repetir o comando
# continua de onde parou, e uma janela maior so faz os blocos que faltam. A linha guarda um
# resumo dos bytes do quadro: se um patch mudar o quadro, ele e refeito.
#
# Saida: "FECHA quadro: offset bit ..." em offset do MP4, como no patches.txt. Fecha = le os
# 8.160 MBs e o bit de parada cai no lugar; "MUDA ESCAPE" avisa que a troca mexe num 03. Com 2
# trocas pode haver empate: no 2355 com dois erros plantados fecha tambem um par vizinho, com o 2o
# bit 8 posicoes antes. E candidato: conferir no FFmpeg (mapa) e passar
# pelo usuario antes de qualquer linha no patches.txt. THREADS=n limita (padrao 12, prioridade baixa).
import argparse, hashlib, json, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor, as_completed
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos

REGRA = 'habitos2'                       # muda se as regras do leitor_pb.h mudarem
EXE = os.path.abspath('leitor_pb.exe'); BLOCO = 1000


def roda(args):
    r = subprocess.run([EXE, 'busca', *map(str, args)], capture_output=True, text=True, env=dict(os.environ, OMP_NUM_THREADS='1'),
                       creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))
    if r.returncode: raise RuntimeError('leitor_pb %s: codigo %d %s' % (args, r.returncode, r.stderr[:200]))
    return r.stdout


def mexe_escape(b, o, s, g):
    """True se as trocas criam ou desfazem um 00 00 03: ai o fluxo lido nao e o que o leitor viu."""
    import f11
    x = bytearray(b[o + 4:o + s]); i0 = f11.rbsp(bytes(x))[1]
    for t, k in g: x[t - o - 4] ^= 1 << k
    return f11.rbsp(bytes(x))[1] != i0


def main():
    p = argparse.ArgumentParser(); p.add_argument('saida'); p.add_argument('--trocas', type=int, default=2); p.add_argument('--janela', type=int, default=3000)
    p.add_argument('--quadros'); p.add_argument('--patches'); p.add_argument('--resumo', action='store_true'); a = p.parse_args()
    import f11, cabecalho_slice as CS
    os.makedirs(a.saida, exist_ok=True); arq = os.path.join(a.saida, 'feitos.jsonl'); feitos = {}
    if os.path.exists(arq):
        for l in open(arq):
            try: x = json.loads(l)
            except ValueError: continue               # linha cortada por uma parada
            feitos[x['chave']] = x
    if a.resumo:
        print('%d blocos, %.1f milhoes de tentativas' % (len(feitos), sum(x['n'] for x in feitos.values()) / 1e6))
        for x in feitos.values():
            for f in x['fecha']: print('FECHA %d: %s' % (x['q'], '  '.join('%d %d' % tuple(t) for t in f)))
        return
    b, ix = f11.buffer()
    if a.patches:                                    # controle: refaz o buffer com a outra lista
        def linhas(f): return [tuple(map(int, l.split()[:2])) for l in open(f) if l[:1].isdigit()]
        for f in ('patches.txt', a.patches):
            for o, k in linhas(f): b[o] ^= 1 << k
    so = set(map(int, a.quadros.split(','))) if a.quadros else None; Q = []; pasta = os.path.join(a.saida, 'rbsp'); os.makedirs(pasta, exist_ok=True)
    for q, o, s, _ in ix:
        if so and q not in so: continue
        nal = bytes(b[o + 4:o + s])
        try: h = CS.le_cabecalho(nal)
        except Exception: continue
        if h['slice_type'] % 5 == 2: continue
        bits, idx = f11.rbsp(nal); d = int(bits, 2).to_bytes(len(bits) // 8, 'big'); w = '%s/%d.rbsp' % (pasta, q); open(w, 'wb').write(d)
        Q.append((q, (o, s), idx, hashlib.sha1(d).hexdigest()[:12], [w, -(-h['bits'] // 8) * 8, 26 + h['qp_delta'], int(h['slice_type'] % 5 == 1), h['cabac_init'], h['n0'], h['n1']]))
    n = int(os.environ.get('THREADS', '12')); t0 = time.time()
    with ThreadPoolExecutor(n) as ex, open(arq, 'a', newline='\n') as sai:
        # onde cada um morre: uma troca so, num lugar qualquer
        def morte(x):
            m = re.search(r'morre MB (\d+) bit (\d+) de (\d+)', roda([*x[4], 1, x[4][1], x[4][1] + 1])); return x, m and tuple(map(int, m.groups()))
        V = [(x, m) for x, m in ex.map(morte, Q) if m]; T = []
        for k in range(-(-a.janela // BLOCO)):
            for x, (mb, pos, nb) in V:
                u1 = min(pos, nb) - k * BLOCO; u0 = max(x[4][1], u1 - BLOCO)
                ch = '%d %s %s %d %d' % (x[0], x[3], REGRA, a.trocas, k)
                if u1 > u0 and ch not in feitos: T.append((ch, x, u0, u1))
        print('%d quadros quebrados, %d blocos a fazer, %d ja feitos' % (len(V), len(T), len(feitos)), flush=True)
        def bloco(t): return t, roda([*t[1][4], a.trocas, t[2], t[3]])
        tot = 0; fut = [ex.submit(bloco, t) for t in T]; ult = time.time()
        try:
            for i, f in enumerate(as_completed(fut), 1):
                (ch, x, u0, u1), o = f.result(); q, (off, tam), idx = x[:3]; fe = []
                for l in re.findall(r'FECHA \d+: ([\d ]+)', o): fe.append([[off + 4 + idx[u >> 3], 7 - (u & 7)] for u in map(int, l.split())])
                c = int(re.search(r'trocas: (\d+) em', o).group(1)); mb = int(re.search(r'melhor MB (\d+)', o).group(1)); tot += c
                sai.write(json.dumps(dict(chave=ch, q=q, u0=u0, u1=u1, n=c, mb=mb, longe=o.count('LONGE'), fecha=fe)) + '\n'); sai.flush()
                for g in fe: print('FECHA %d: %s%s' % (q, '  '.join('%d %d' % tuple(t) for t in g), ' (MUDA ESCAPE)' if mexe_escape(b, off, tam, g) else ''), flush=True)
                if time.time() - ult > 60 or i == len(T): ult = time.time(); print('%d de %d blocos, %.1f milhoes, %.0f min' % (i, len(T), tot / 1e6, (ult - t0) / 60), flush=True)
        except KeyboardInterrupt:
            for f in fut: f.cancel()
            print('parado; o que terminou esta salvo. Repita o comando para continuar.')


if __name__ == '__main__': main()
