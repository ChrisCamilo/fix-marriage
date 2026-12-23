"""guia_idr.py -- prepara as entradas do guia_idr.c: os contextos do slice I e o RBSP de um IDR.

uso (da raiz): python tools/lab/guia_idr.py ctx            grava tools/lab/guia_ctx.h
               python tools/lab/guia_idr.py rbsp <idr> <dir>   grava <dir>/<idr>.rbsp e imprime bit0 e QP
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('anchor', 'cabecalho')]
os.chdir(caminhos.RAIZ)


def ctx():
    """Os pares (m, n) do slice I, da ctx_init.json (JM), numa lista so, e onde cada elemento comeca."""
    T = json.load(open('tools/anchor/ctx_init.json')); v = []; o = {}
    def poe(nome, linha): o[nome] = len(v); v.extend(linha)
    poe('C_MBT', T['INIT_MB_TYPE_I'][0][0]); poe('C_IPR', T['INIT_IPR_I'][0][0]); poe('C_CIPR', T['INIT_CIPR_I'][0][0])
    for k in range(3): poe('C_CBP%d' % k, T['INIT_CBP_I'][0][k])
    poe('C_DQ', T['INIT_DELTA_QP_I'][0][0])
    # tipos do JM na ordem do guia_idr.c: DC16, AC16, luma 4x4, DC croma, AC croma
    tab = [('BCBP', [0, 1, 4, 5, 6]), ('MAP', [0, 1, 5, 6, 7]), ('LAST', [0, 1, 5, 6, 7]), ('ONE', [0, 1, 4, 5, 6]), ('ABS', [0, 1, 4, 5, 6])]
    arr = {}
    for nome, idx in tab:
        arr['C_' + nome] = []
        for t in idx: arr['C_' + nome].append(len(v)); v.extend(T['INIT_%s_I' % nome][0][t])
    with open('tools/lab/guia_ctx.h', 'w', newline='\n') as f:
        f.write('/* gerado por guia_idr.py ctx: (m, n) dos contextos do slice I (JM 19.1) */\n#define N_CTX %d\n#define CHROMA_OFF 1\n' % len(v))
        for k, x in o.items(): f.write('#define %s %d\n' % (k, x))
        for k, x in arr.items(): f.write('static const int %s[5] = {%s};\n' % (k, ', '.join(map(str, x))))
        f.write('static const signed char CTX_MN[N_CTX][2] = {%s};\n' % ', '.join('{%d,%d}' % tuple(x) for x in v))


def rbsp(q, d):
    import f11, cabecalho_slice as CS
    b, ix = f11.buffer(); _, o, s, _ = ix[q]; nal = bytes(b[o + 4:o + s]); h = CS.le_cabecalho(nal)
    out = bytearray(); z = 0
    for x in nal:
        if z >= 2 and x == 3: z = 0; continue
        out.append(x); z = z + 1 if x == 0 else 0
    open(os.path.join(d, '%d.rbsp' % q), 'wb').write(out)
    return -(-h['bits'] // 8) * 8, 26 + h['qp_delta'], len(out)


if __name__ == '__main__':
    if sys.argv[1] == 'ctx': ctx()
    else: print(*rbsp(int(sys.argv[2]), sys.argv[3]))
