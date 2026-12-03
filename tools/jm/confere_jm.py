# confere_jm.py -- controle do JM montado pelo tools/jm/monta_jm.sh (docs/BIBLIOTECAS.md).
#
# O que prova que o JM e o mesmo que gravou os tracos de data/f11:
#   1. o GOP 0 (amostras 0-12 do buffer remendado) no ldecod_traco.exe: sem
#      nenhuma linha de erro ou aviso no log, 13 quadros;
#   2. o traco das POCs de data/f11 (4, 8, 12, 14, 16, 20) identico MB a MB;
#   3. o ldecod.exe com JM_MBINFO: 8.160 linhas por quadro, e a imagem igual a
#      do build de traco;
#   4. com <dir_ancora> (onde esta o ancora2.exe compilado): a tarja pura dos
#      IDRs integros recodificada com os contextos do JM_MBINFO, entrada na
#      fileira 63 -- distancia 0 no 3426 e 23 no 3348 (medido em 2026-10-01).
#
#   python tools/jm/confere_jm.py <dir_trabalho> [dir_ancora]
#
# <dir_trabalho> recebe o fluxo, as imagens e o traco (~140 MB): e imagem da
# familia, fica fora do git (scratchpad ou output/). Sai com codigo 1 se algum
# item falhar. Medido em 2026-12-03: tudo passa, em 11 s.
import sys, os, subprocess, re, shutil
AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(os.path.dirname(AQUI))
os.chdir(RAIZ)
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import f11, jm, jm_trace, reconstroi_faixa as RF

T = sys.argv[1]
ANC = sys.argv[2] if len(sys.argv) > 2 else None
os.makedirs(T, exist_ok=True)
falhas = []


def confere(ok, texto):
    print('%s  %s' % ('ok    ' if ok else 'FALHOU', texto))
    if not ok: falhas.append(texto)


d, ix = f11.buffer()
st = b'\0\0\0\1' + RF.SPS + b'\0\0\0\1' + RF.PPS
for t in range(13):
    _, o, s, _ = ix[t]
    st += b'\0\0\0\1' + bytes(d[o + 4:o + s])
open(os.path.join(T, 'in.h264'), 'wb').write(st)
shutil.copy(jm.CFG, os.path.join(T, 'decoder.cfg'))
for f in ('trace_dec.txt', 'mb.txt', 'out.yuv', 'out2.yuv'):
    if os.path.exists(os.path.join(T, f)): os.remove(os.path.join(T, f))

# 1. o GOP 0 no build de traco
r = subprocess.run([jm.LDEC_TRACO, '-i', 'in.h264', '-o', 'out.yuv'], cwd=T, capture_output=True,
                   text=True, errors='replace', timeout=900)
log = r.stdout + r.stderr
ruins = [l for l in log.splitlines() if re.search(r'error|warning|invalid|unexpected|concealment', l, re.I)]
n = os.path.getsize(os.path.join(T, 'out.yuv')) // (1920 * 1080 * 3 // 2) if os.path.exists(os.path.join(T, 'out.yuv')) else 0
confere(r.returncode == 0 and not ruins and n == 13,
        'GOP 0: exit %d, %d linhas de erro/aviso, %d quadros' % (r.returncode, len(ruins), n))

# 2. o traco contra o do JM antigo
q = jm_trace.le(os.path.join(T, 'trace_dec.txt'))
for poc in (4, 8, 12, 14, 16, 20):
    velho = f11.sintaxe(poc)
    novo = {mb: [(k, tuple(v)) for k, v in se] for mb, se in q.get(poc, {'mbs': {}})['mbs'].items()}
    dif = sum(1 for mb in velho if velho[mb] != novo.get(mb))
    confere(dif == 0 and len(novo) == len(velho), 'traco da POC %2d: %d de %d MBs diferentes' % (poc, dif, len(velho)))

# 3. o build rapido com JM_MBINFO
r = subprocess.run([jm.LDEC, '-i', 'in.h264', '-o', 'out2.yuv'], cwd=T, capture_output=True, text=True,
                   errors='replace', timeout=600, env=dict(os.environ, JM_MBINFO='mb.txt'))
linhas = sum(1 for _ in open(os.path.join(T, 'mb.txt'))) if os.path.exists(os.path.join(T, 'mb.txt')) else 0
iguais = (os.path.exists(os.path.join(T, 'out2.yuv'))
          and open(os.path.join(T, 'out.yuv'), 'rb').read() == open(os.path.join(T, 'out2.yuv'), 'rb').read())
confere(r.returncode == 0 and linhas == 13 * 8160 and iguais,
        'JM_MBINFO: %d linhas (esperado %d), imagem igual a do traco: %s' % (linhas, 13 * 8160, iguais))

# 4. a tarja pura dos integros (opcional)
if ANC:
    sys.argv = [sys.argv[0], ANC]
    import tarja_variante as TV
    TV.AQ = ANC                      # importado como modulo, ele procuraria o exe na pasta corrente
    for t, esperado in ((3426, 0), (3348, 23)):
        _, o, s, _ = TV.ix[t]
        h = TV.pura(TV.d[o + 4:o + s], 63 * 120, top=1)
        dist = h[0][0] if h else None
        confere(dist == esperado, 'tarja pura do %d na fileira 63: distancia %s (esperado %d)' % (t, dist, esperado))

print('JM em %s: %s' % (jm.DIR, 'tudo confere' if not falhas else '%d FALHA(S)' % len(falhas)))
sys.exit(1 if falhas else 0)
