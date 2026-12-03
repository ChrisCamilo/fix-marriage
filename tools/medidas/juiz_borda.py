# juiz_borda.py -- segundo juiz dos candidatos de uma busca: os MBs que o
# candidato destrava emendam com os vizinhos?
#
# Por que existe (2026-12-03, docs/CRITERIOS.md §"Juiz de borda"): o `avanco` com
# INTACTO_ATE + TARJA_DESCE aprova um candidato sem julgar as fileiras entre a
# linha intacta e a tarja. Num bit plantado no 2342, 606 candidatos passavam
# assim com mb >= 5000; 259 deles tinham ate a GRADE DE TIPOS DE MB igual a do
# quadro bom, e mesmo assim os primeiros MBs novos saiam errados por 6 a 19
# niveis de luma -- quase invisivel, e crescendo depois. Este juiz pega isso.
#
# Como mede (modo limpo: -ec 0 -skip_loop_filter all, -threads 1):
#   excesso(MB) = degrau medio na borda (media da de cima e da esquerda) -
#                 gradiente medio das linhas de dentro e de fora dela
#                 (conteudo continuo da ~0; um bloco deslocado da um degrau)
#   m_c         = primeiro MB em que o candidato difere do quadro base
#   m_lo        = menor m_c entre os candidatos (o estrago nao comeca antes)
#   bloco       = media do excesso em 16 MBs seguidos MENOS a do mesmo bloco
#                 no quadro de referencia anterior (o P/I de antes, inteiro e
#                 certo): borda que a cena ja tinha nao conta, so borda nova
#   escore      = pior bloco de m_lo ate o alcance do candidato (entre m_lo e
#                 m_c, o lixo do base quando o candidato troca um bit DEPOIS
#                 do estrago verdadeiro)
#   veredito    = pela ORDEM, entre os candidatos que alcancam ao menos uma
#                 fileira (120 MBs) depois de m_c: o menor escore e MELHOR;
#                 quem passa de 1,25x esse escore e REPROVADO; os de alcance
#                 menor sao CURTO (pouca evidencia: no 3328, 425 falsos curtos
#                 passavam por qualquer limiar). Dois MELHOR com imagens a no
#                 maximo +-2 sao EMPATE; mais diferentes, DUVIDA -- para o olho.
#   aviso       = escore acima de 1,5x o p99 dos blocos genuinos (fileiras
#                 intactas do proprio base, mesma conta). So aviso: como veto,
#                 reprovou a verdade em 2 dos 7 P novos do banco.
#
# Banco (2026-12-03, 17 bits plantados, CRITERIOS.md §"Juiz de borda"): em
# todos os 15 P medidos a verdade foi o menor escore entre os longos. No B
# 2348 NAO: falsos que copiam conteudo plausivel das referencias ficaram
# abaixo da verdade -- em quadro B o juiz so serve de veto grosso.
#
# A referencia tem que estar certa: na cadeia, o quadro anterior ja reparado.
#
# O que ele NAO separa: troca de bin bypass (sinal de coeficiente, sufixo de
# nivel) que deixa o CABAC no mesmo estado. No 2342 o bit irmao 76757900 4 so
# inverte o sinal do DC luma 16x16 do MB 4814: estado do CABAC identico em
# todos os 8160 MBs, 267 pixels a +-1. Esses saem como EMPATE, para o olho.
#
# uso (da raiz):
#   python tools/medidas/juiz_borda.py <alvo> <candidatos.txt> [--patches arq] [--saida arq] [--threads N]
#
# candidatos.txt: uma linha por candidato, `offset bit [... mb N]` (a saida do
# `avanco` serve como esta). Sem `mb N`, o alcance e o quadro inteiro.
# Imprime o veredito de cada um (MELHOR, EMPATE, DUVIDA, CURTO, REPROVADO),
# do melhor para o pior.
import argparse, contextlib, io, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
import cabecalho_slice as CS

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SPS = bytes.fromhex("674d4029965200f0044fcb29010101400000fa40003a9821")
PPS = bytes.fromhex("68eb7352")
LARG, ALT, NMB = 1920, 1080, 8160
Q = LARG * ALT * 3 // 2
TOPO, FUNDO = 11, 58           # fileiras de imagem medidas (fora das tarjas e da borda delas)
BLOCO = 16
FOLGA = 1.5                    # aviso (nao veto) acima de FOLGA x p99 dos blocos genuinos
RAZAO = 1.25                   # longo com escore acima de RAZAO x o melhor e reprovado (banco: menor razao 1,3)
MIN_ALCANCE = 120              # menos que uma fileira de MBs depois de m_c: pouca evidencia, CURTO
EMPATE_DIF = 2                 # diferenca maxima de pixel entre aprovados para chamar de empate


def carrega(patches):
    ix = [tuple(map(int, l.split()[:4])) for l in open(os.path.join(RAIZ, 'index.txt')) if l.strip()]
    d = bytearray(open(os.path.join(RAIZ, CS.MP4), 'rb').read())
    for l in open(patches):
        p = l.split()
        if len(p) >= 2 and p[0].isdigit():
            d[int(p[0])] ^= 1 << int(p[1])
    return d, ix


def le_candidatos(caminho):
    out = []
    for l in open(caminho):
        x = l.split()
        if len(x) >= 2 and x[0].isdigit() and x[1].isdigit():
            mb = int(x[x.index('mb') + 1]) if 'mb' in x[:-1] else NMB
            out.append((int(x[0]), int(x[1]), mb))
    return out


class Quadro:
    """O alvo decodificado do seu IDR ate ele, em modo limpo, com trocas extras sobre o buffer."""

    def __init__(self, d, ix, t, esp=None):
        self.d, self.ix, self.t = d, ix, t
        idrs = [k for k in range(len(ix)) if ix[k][3] and k != 1595]       # 1595 nao e IDR (cabecalho_slice)
        self.g0 = max(k for k in idrs if k <= t)
        if esp is None:
            with contextlib.redirect_stdout(io.StringIO()):
                esp = CS.esperado_por_ctts(bytes(d), [x[1] for x in ix])
        self.esp = esp
        pocs = [esp[k][2] for k in range(self.g0, t + 1)]
        self.saida = sorted(pocs).index(esp[t][2])                          # posicao do alvo na ordem de exibicao

    def luma(self, trocas=()):
        d = self.d
        if trocas:
            d = bytearray(d)
            for o, b in trocas:
                d[o] ^= 1 << b
        s = b'\x00\x00\x00\x01' + SPS + b'\x00\x00\x00\x01' + PPS
        for k in range(self.g0, self.t + 1):
            o, n = self.ix[k][1], self.ix[k][2]
            s += b'\x00\x00\x00\x01' + bytes(d[o + 4:o + n])
        pr = subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-threads', '1', '-ec', '0',
                             '-skip_loop_filter', 'all', '-f', 'h264', '-i', '-', '-pix_fmt', 'yuv420p',
                             '-f', 'rawvideo', '-'], input=s, capture_output=True)
        n = len(pr.stdout) // Q
        if n <= self.saida:
            return None
        i = self.saida * Q
        return np.frombuffer(pr.stdout[i:i + LARG * ALT], np.uint8).reshape(ALT, LARG)


def excesso(y):
    """Excesso de borda de cada MB (media da borda de cima e da esquerda), em ordem raster (NMB).

    nan fora das fileiras TOPO..FUNDO. A borda da esquerda entrou porque um MB errado por dentro (154 niveis
    no 4817 do 2350) pode ter a primeira linha certa: a de cima nao ve, a da esquerda ve."""
    y = y.astype(np.int16)
    cima = np.full((NMB // 120, 120), np.nan)
    esq = np.full((NMB // 120, 120), np.nan)
    x0 = np.arange(1, 120) * 16
    for r in range(TOPO, FUNDO + 1):
        y0 = 16 * r
        deg = np.abs(y[y0] - y[y0 - 1]).reshape(120, 16).mean(1)
        grad = (np.abs(y[y0 - 1] - y[y0 - 2]) + np.abs(y[y0 + 1] - y[y0])).reshape(120, 16).mean(1) / 2
        cima[r] = deg - grad
        f = y[y0:y0 + 16]
        deg = np.abs(f[:, x0] - f[:, x0 - 1]).mean(0)
        grad = (np.abs(f[:, x0 - 1] - f[:, x0 - 2]) + np.abs(f[:, x0 + 1] - f[:, x0])).mean(0) / 2
        esq[r, 1:] = deg - grad
    esq[:, 0] = cima[:, 0]                      # a coluna 0 nao tem vizinho a esquerda
    return ((cima + esq) / 2).reshape(-1)


def media(ex, ini, fim):
    v = ex[ini:fim]
    v = v[~np.isnan(v)]
    return float(v.mean()) if len(v) else None


def blocos(ex, exr, ini, fim):
    """Excesso de cada bloco de BLOCO MBs em [ini, fim) menos o do mesmo bloco no quadro de referencia.

    A referencia tira o conteudo da conta: uma borda que ja existe na cena (e no quadro anterior) nao pesa;
    o que pesa e borda nova. Sem ela, o limiar das fileiras de cima nao valia para as de baixo (a verdade
    do 3381 dava 2,55 contra 1,32 so por ter mais borda embaixo)."""
    out = []
    for s in range(ini, fim, BLOCO):
        e = min(s + BLOCO, fim)
        if e - s < BLOCO // 2 and s != ini:
            continue
        a, b = media(ex, s, e), media(exr, s, e)
        if a is not None and b is not None:
            out.append(a - b)
    return out


def escore(ex, exr, m_lo, alc):
    """Pior bloco entre m_lo e o alcance do candidato.

    De m_lo a m_c a imagem e a do base (o lixo do base entra quando o candidato troca um bit DEPOIS do
    estrago verdadeiro); de m_c ao alcance, a do candidato. Ate 2026-12-03 a janela parava em m_c+64, e um
    falso do 2350 com o bloco 4882 em 9,4 passava: o defeito pode vir cem MBs depois de m_c."""
    bl = blocos(ex, exr, m_lo, alc)
    return max(bl) if bl else None


def primeiro_dif(a, b):
    """Primeiro MB (raster) em que as duas imagens diferem."""
    linhas = np.nonzero((a != b).any(1))[0]
    if not len(linhas):
        return NMB
    r = linhas[0] // 16
    fil = (a[16 * r:16 * r + 16] != b[16 * r:16 * r + 16]).any(0).reshape(120, 16).any(1)
    return 120 * r + int(np.argmax(fil))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('alvo', type=int)
    ap.add_argument('candidatos')
    ap.add_argument('--patches', default=os.path.join(RAIZ, 'patches.txt'))
    ap.add_argument('--saida')
    ap.add_argument('--threads', type=int, default=8)
    a = ap.parse_args()

    d, ix = carrega(a.patches)
    Qd = Quadro(d, ix, a.alvo)
    base = Qd.luma()
    if base is None:
        sys.exit('o quadro %d nao sai do decodificador (GOP do IDR %d)' % (a.alvo, Qd.g0))
    ref = max([k for k in range(Qd.g0, a.alvo) if Qd.esp[k][0] in (5, 7)], default=None)
    if ref is None:
        sys.exit('o quadro %d e o proprio IDR: nao ha quadro de referencia anterior' % a.alvo)
    yr = Quadro(d, ix, ref, Qd.esp).luma()
    if yr is None:
        sys.exit('a referencia %d nao sai do decodificador' % ref)
    exr = excesso(yr)
    cands = le_candidatos(a.candidatos)
    print('[+] quadro %d (IDR %d, %d na exibicao), referencia %d: %d candidatos' % (
        a.alvo, Qd.g0, Qd.saida, ref, len(cands)), flush=True)

    def um(c):
        y = Qd.luma([(c[0], c[1])])          # a imagem nao fica: 2 MB por candidato, e sao milhares
        return (c, False, None, None) if y is None else (c, True, primeiro_dif(base, y), excesso(y))

    with ThreadPoolExecutor(a.threads) as ex:
        res = list(ex.map(um, cands))
    validos = [r for r in res if r[1] and r[2] < NMB]
    if not validos:
        sys.exit('nenhum candidato muda a imagem do quadro')
    m_lo = min(r[2] for r in validos)
    gen = blocos(excesso(base), exr, TOPO * 120, 120 * (m_lo // 120))
    p99 = float(np.percentile(gen, 99)) if len(gen) >= 100 else None
    print('[+] m_lo %d (fileira %d) | genuino: %s' % (
        m_lo, m_lo // 120, 'p99 %.2f em %d blocos intactos (aviso acima de %.2f)' % (p99, len(gen), FOLGA * p99)
        if p99 is not None else 'so %d blocos intactos, sem aviso absoluto' % len(gen)))
    if Qd.esp[a.alvo][0] == 6:
        print('[!] quadro B: no banco (2348) o juiz de borda NAO separou -- falsos de conteudo copiado plausivel '
              'tiveram escore menor que a verdade. Usar so como veto grosso, nunca para escolher.')

    linhas = []
    for c, ok, m_c, ex_ in res:
        if not ok or m_c >= NMB:
            linhas.append([c, None, m_c, 'SEM EFEITO' if ok else 'SEM QUADRO', None])
            continue
        e = escore(ex_, exr, m_lo, c[2])
        v = 'SEM MEDIDA' if e is None else ('CURTO' if c[2] - m_c < MIN_ALCANCE else 'LONGO')
        linhas.append([c, e, m_c, v, None])
    # a ordem decide, nao o limiar: no banco a verdade foi o menor escore entre os longos em todos os 15 P
    # medidos (1,3x a 5x abaixo do falso seguinte), e o limiar absoluto reprovou a verdade em 2 dos 7 P novos
    longos = sorted([l for l in linhas if l[3] == 'LONGO'], key=lambda l: l[1])
    melhor = longos[0][1] if longos else None
    for l in longos:
        l[3] = 'MELHOR' if l[1] <= RAZAO * max(melhor, 0.05) else 'REPROVADO'
    topo = [l for l in longos if l[3] == 'MELHOR'][:50]
    for l in topo:
        l[4] = Qd.luma([(l[0][0], l[0][1])])
    for i, l in enumerate(topo):
        for l2 in topo[i + 1:]:
            dif = np.abs(l[4].astype(np.int16) - l2[4].astype(np.int16))
            rot = 'EMPATE' if dif.max() <= EMPATE_DIF else 'DUVIDA'
            for x, outro in ((l, l2), (l2, l)):
                if x[3] != 'DUVIDA':
                    x[3] = rot
                x.append('%s com %d %d: %d pixels, max +-%d' % (rot.lower(), outro[0][0], outro[0][1],
                                                                int((dif > 0).sum()), int(dif.max())))
    for l in topo:
        if p99 is not None and l[1] > FOLGA * p99:
            l.append('aviso: %.1fx o p99 genuino' % (l[1] / p99))
    ordem = {'MELHOR': 0, 'EMPATE': 1, 'DUVIDA': 2, 'CURTO': 3, 'REPROVADO': 4, 'SEM MEDIDA': 5, 'SEM EFEITO': 6,
             'SEM QUADRO': 7}
    linhas.sort(key=lambda l: (ordem[l[3]], l[1] if l[1] is not None else 1e9))
    out = []
    for l in linhas:
        (o, b, mb), e, m_c, v = l[:4]
        m_c = m_c if m_c is not None else -1
        out.append('%d %d mb %d  m_c %d  escore %s  %s%s' % (o, b, mb, m_c, '%.2f' % e if e is not None else '-', v,
                                                             '  (' + '; '.join(l[5:]) + ')' if len(l) > 5 else ''))
    cont = {}
    for l in linhas:
        cont[l[3]] = cont.get(l[3], 0) + 1
    print('[+] ' + ', '.join('%s %d' % (k, cont[k]) for k in ordem if k in cont))
    for s in out[:40]:
        print(s)
    if a.saida:
        open(a.saida, 'w', newline='\n').write('# juiz_borda %d: melhor %s, m_lo %d\n' % (
            a.alvo, '%.2f' % melhor if melhor is not None else '-', m_lo) +
                                               '\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
