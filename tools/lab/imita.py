"""imita.py -- uma copia do video auxiliar codificada do jeito do filme, pronta para os leitores rapidos.

uso (da raiz): python tools/lab/imita.py gera <video> <pasta> [qp=27]
               python tools/lab/imita.py gera_idr <video> <pasta> <qp do IDR>
               python tools/lab/imita.py lista <pasta>
               python tools/lab/imita.py confere <pasta>

  gera     <pasta>/imita.mp4 em x264, com o que se mediu nos 155 quadros integros do filme: Main, CABAC,
           GOP de 29, 3 B que nao sao referencia entre os P, QP fixo por quadro (I = P - 4, B = P + 4),
           croma +1, pesos ligados nos P, sem 8x8 e sem particao menor que 8x8. E o <pasta>/index.txt.
           O QP 27 e o que da P e B do tamanho dos do filme neste video. So o fluxo de imagem, sem SEI.
  gera_idr os mesmos IDRs (um quadro a cada 29) com outro QP, e so eles: os do filme vao de 13 a 24, e na
           copia sao todos 23. Com 23, a imagem deles sai igual a da copia.
  lista    <pasta>/rbsp/<quadro>.rbsp de todos, <pasta>/lista.txt (P e B, o formato do guia_pb.py) e
           <pasta>/lista_idr.txt (quadro arquivo bit0 qp). Os campos que mudam em relacao ao filme (bits
           do frame_num e do POC, QP inicial, referencias) saem do SPS e do PPS da copia.
  confere  le tudo com o leitor_pb.exe, sem regra nenhuma e com cada regra do codificador do filme
           (REGRAS, leitor_pb.h), e com o guia_idr.exe; a imagem de todos os IDRs tem de ser a do
           FFmpeg, pixel a pixel, sem o filtro de blocos.

Medido em 2026-12-23: tudo se le inteiro. O x264 segue as regras 1, 2, 4 e 8 e quebra a 16 (sub-bloco
direto em 8x8) e a 32 (limite do vetor): na copia, usar REGRAS=15. Em metade dos quadros ele deixa um
bit 1 a mais depois do bit de parada, e ai o "fim certo" do leitor_pb da 0 num quadro inteiro.

A pasta fica fora do git (logs/lab/imita). Plano: docs/planos/fechados/PLANO_DANO_DENSO_LAB.md.
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import cabecalho_slice as CS

X264 = ('keyint=29:min-keyint=29:scenecut=0:bframes=3:b-adapt=0:b-pyramid=none:ref=3:weightp=1:weightb=0:aq-mode=0:mbtree=0:'
        '8x8dct=0:partitions=p8x8,b8x8,i4x4:cabac=1:slices=1:direct=spatial:ipratio=1.587:pbratio=1.587:chroma-qp-offset=1:'
        'psy=0:trellis=0:cabac-idc=0:force-cfr=1')


def gera(video, d, qp, so_idr=False):
    os.makedirs(d, exist_ok=True)
    subprocess.run(['ffmpeg', '-hide_banner', '-v', 'error', '-y', '-noautorotate', '-i', video, '-an', '-pix_fmt', 'yuv420p', *(['-vf', 'select=not(mod(n\\,29))', '-fps_mode', 'passthrough', '-force_key_frames', 'expr:1', '-forced-idr', '1'] if so_idr else []), '-c:v', 'libx264',
                    '-profile:v', 'main', '-threads', '12', '-qp', str(qp), '-x264-params', X264, '-bsf:v', 'filter_units=remove_types=6', d + '/imita.mp4'], check=True)
    r = subprocess.run([sys.executable, os.path.join(caminhos.TOOLS, 'lab', 'mp4idx.py'), d + '/imita.mp4', d + '/index.txt'], capture_output=True, text=True, check=True)
    print(r.stdout.strip()); open(d + '/sps_pps.txt', 'w', newline='\n').write('\n'.join(l for l in r.stdout.splitlines() if l[:3] in ('SPS', 'PPS')) + '\n')


def parametros(d):
    """Poe no cabecalho_slice o que o SPS e o PPS da copia dizem. Devolve o chroma_qp_index_offset."""
    sps, pps = (bytes.fromhex(l.split('=')[1]) for l in open(d + '/sps_pps.txt').read().split())
    r = CS.Bits(CS.rbsp(sps)); r.u(32); r.ue(); CS.LOG2_MAX_FN = 4 + r.ue(); assert r.ue() == 0, 'POC tipo 0'; CS.LOG2_MAX_POC = 4 + r.ue()
    r = CS.Bits(CS.rbsp(pps)); r.u(8); r.ue(); r.ue(); assert r.u(1) == 1, 'CABAC'; r.u(1); r.ue(); CS.NREF_L0_PADRAO = 1 + r.ue(); CS.NREF_L1_PADRAO = 1 + r.ue()
    assert r.u(1) == 1, 'pesos ligados nos P'; assert r.u(2) == 0; CS.PIC_INIT_QP = 26 + r.se(); r.se(); return r.se()


def quadros(d):
    """(quadro, NAL) de cada amostra da copia."""
    b = open(d + '/imita.mp4', 'rb').read()
    for l in open(d + '/index.txt'):
        i, o, s, _ = map(int, l.split()); yield i, b[o + 4:o + s]


def lista(d):
    croma = parametros(d); os.makedirs(d + '/rbsp', exist_ok=True); L = []; I = []
    assert croma == 1, 'o guia_idr.c supoe croma +1'
    for i, nal in quadros(d):
        h = CS.le_cabecalho(nal); a = '%s/rbsp/%d.rbsp' % (d, i); open(a, 'wb').write(CS.rbsp(nal)); qp = CS.PIC_INIT_QP + h['qp_delta']; st = h['slice_type'] % 5
        if st == 2: I.append('%d %s %d %d' % (i, a, h['bits'], qp))
        else: L.append('%d %s %d %d %d %d %d %d' % (i, a, h['bits'], qp, st == 1, h['cabac_init'], h['n0'], h['n1']))
    for nome, x in (('lista.txt', L), ('lista_idr.txt', I)): open(d + '/' + nome, 'w', newline='\n').write('\n'.join(x) + '\n')
    print('%d P e B, %d IDRs; log2 frame_num %d, POC %d, QP inicial %d' % (len(L), len(I), CS.LOG2_MAX_FN, CS.LOG2_MAX_POC, CS.PIC_INIT_QP))


def confere(d):
    L = open(d + '/lista.txt').read().split('\n')[:-1]; I = [l.split() for l in open(d + '/lista_idr.txt')]; sps, pps = (bytes.fromhex(l.split('=')[1]) for l in open(d + '/sps_pps.txt').read().split())
    def le(x):
        """As linhas do leitor_pb confere de 1/3 da lista, com a soma de regras x[1]."""
        a = '%s/parte_%d_%d.txt' % (d, *x); open(a, 'w').write('\n'.join(L[x[0]::3]) + '\n')
        o = subprocess.run([os.path.abspath('leitor_pb.exe'), 'confere', a], capture_output=True, text=True, env=dict(os.environ, HABITO='1' if x[1] else '0', REGRAS=str(x[1]))).stdout
        os.remove(a); return x[1], [list(map(int, l.split())) for l in o.splitlines()]
    nals = dict(quadros(d))
    def idr(x):
        """'' se a imagem do guia_idr e a do FFmpeg sem filtro de blocos; senao, o que houve."""
        t = '%s/i_%s' % (d, x[0]); s = subprocess.run([os.path.abspath('guia_idr.exe'), 'confere', x[1], x[2], x[3], t + '.yuv'], capture_output=True, text=True).stdout.strip()
        open(t + '.h264', 'wb').write(b''.join(b'\0\0\0\1' + n for n in (sps, pps, nals[int(x[0])])))
        f = subprocess.run(['ffmpeg', '-v', 'error', '-threads', '1', '-skip_loop_filter', 'all', '-i', t + '.h264', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', '-'], capture_output=True).stdout
        m = open(t + '.yuv', 'rb').read(); os.remove(t + '.yuv'); os.remove(t + '.h264'); w = 1920
        m = m[:w * 1080] + m[w * 1088:w * 1088 + 960 * 540] + m[w * 1088 + 960 * 544:w * 1088 + 960 * 544 + 960 * 540]
        return '' if s.startswith('leu os 8160') and m == f else '%s: %s; imagem %s' % (x[0], s, 'igual' if m == f else 'diferente')
    regras = [0, 1, 2, 4, 8, 16, 32, 15]; R = {r: [] for r in regras}
    with ThreadPoolExecutor(6) as ex:
        E = [e for e in ex.map(idr, I) if e]
        for r, v in ex.map(le, [(k, r) for r in regras for k in range(3)]): R[r] += v
    for nome, t in (('P', 0), ('B', 1)):
        q = {r: [v for v in R[r] if v[1] == t] for r in regras}
        print('%s: %d quadros; leem os 8.160 MBs, por soma de regras: %s; com o fim certo: %d' % (nome, len(q[0]), {r: sum(v[2] == 8160 for v in q[r]) for r in regras}, sum(v[8] for v in q[0])))
    print('IDRs: %d, com imagem igual a do FFmpeg: %d %s' % (len(I), len(I) - len(E), E[:3]))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['gera_idr'] and len(a) == 4: gera(a[1], a[2], int(a[3]) + 4, True)
    elif a[:1] == ['gera'] and len(a) >= 3: gera(a[1], a[2], int(a[3]) if len(a) > 3 else 27)
    elif a[:1] in (['lista'], ['confere']) and len(a) == 2: globals()[a[0]](a[1])
    else: sys.exit(__doc__)
