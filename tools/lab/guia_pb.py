# guia_pb.py -- prepara os quadros P e B para o leitor_pb.c e confere o leitor nos integros.
#
#   uso (da raiz): python tools/lab/guia_pb.py lista [pasta]
#                  python tools/lab/guia_pb.py confere [pasta]
#
#   lista    grava <pasta>/<quadro>.rbsp de todo P e B com cabecalho valido (bytes ja com o
#            patches.txt, sem os 03 de escape) e <pasta>/lista.txt, uma linha por quadro:
#            id arquivo bit0 qp B cabac_init_idc n0 n1
#   confere  roda o leitor_pb.exe na lista, em 8 partes ao mesmo tempo, com e sem as regras do
#            codificador, e diz quantos se leem inteiros; os quadros das ilhas integras (0-12,
#            2333-2358, 3319-3444) tem de se ler inteiros nos dois casos, e as regras nao podem
#            tirar nenhum. O 3444 le os 8.160 MBs e tem enchimento depois do fim.
#   pasta    padrao logs/guia/pb
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, cabecalho_slice as CS


def lista(d):
    os.makedirs(d, exist_ok=True); b, ix = f11.buffer(); L = []; ruim = 0
    for i, o, s, _ in ix:
        nal = bytes(b[o + 4:o + s])
        try: h = CS.le_cabecalho(nal)
        except Exception: ruim += 1; continue
        if h['slice_type'] % 5 == 2: continue
        bits, _ = f11.rbsp(nal); a = '%s/%d.rbsp' % (d, i)
        open(a, 'wb').write(int(bits, 2).to_bytes(len(bits) // 8, 'big'))
        L.append('%d %s %d %d %d %d %d %d' % (i, a, -(-h['bits'] // 8) * 8, 26 + h['qp_delta'], h['slice_type'] % 5 == 1, h['cabac_init'], h['n0'], h['n1']))
    open(d + '/lista.txt', 'w', newline='\n').write('\n'.join(L) + '\n')
    print('%d quadros P e B; %d NALs com cabecalho invalido' % (len(L), ruim))


def confere(d):
    L = open(d + '/lista.txt').read().split('\n')[:-1]; R = []
    for h in '01':
        ps = []
        for k in range(8):
            a = '%s/parte_%d.txt' % (d, k); open(a, 'w').write('\n'.join(L[k::8]) + '\n')
            ps.append(subprocess.Popen([os.path.abspath('leitor_pb.exe'), 'confere', a], stdout=subprocess.PIPE, text=True, env=dict(os.environ, HABITO=h)))
        r = {}
        for p in ps:
            for l in p.communicate()[0].splitlines(): x = list(map(int, l.split())); r[x[0]] = x
        R.append(r)
    ok = [{q for q, x in r.items() if x[2] == 8160} for r in R]; fim = [{q for q, x in r.items() if x[8]} for r in R]
    ilha = [q for q in R[0] if q <= 12 or 2333 <= q <= 2358 or 3319 <= q <= 3444]
    print('%d quadros; leem os 8.160 MBs: %d sem as regras, %d com; bit de parada no lugar: %d e %d' % (len(R[0]), len(ok[0]), len(ok[1]), len(fim[0]), len(fim[1])))
    print('so sem as regras:', sorted(ok[0] - ok[1]), '| inteiros sem o fim certo:', sorted(ok[1] - fim[1]))
    print('ilhas: %d quadros, falham %s' % (len(ilha), [q for q in ilha if q not in fim[1]]))


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1] not in ('lista', 'confere'): sys.exit('uso: python tools/lab/guia_pb.py lista|confere [pasta]')
    (lista if sys.argv[1] == 'lista' else confere)(sys.argv[2] if len(sys.argv) > 2 else 'logs/guia/pb')
