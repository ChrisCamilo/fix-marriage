"""alvos_borda.py -- os quadros quebrados onde o juiz de borda se aplica.

uso (da raiz): python tools/medidas/alvos_borda.py [--saida data/medidas/alvos_borda.txt]

O modo `borda` so julga direito com duas condicoes (CRITERIOS.md, "Juiz de
borda"): a referencia certa e um trecho limpo depois do erro. A primeira se le
da cadeia: o quadro entra se o IDR do GOP e todos os quadros de REFERENCIA
(nal_ref_idc > 0) antes dele chegam a 8160 no `mapa` de hoje. Os B quebrados
nao contaminam a cadeia (ninguem os usa); o primeiro P quebrado contamina tudo
o que vem depois no GOP, e o GOP para ali. A segunda nao se le antes de rodar:
a fileira onde o quadro para so diz se ha fileiras genuinas acima (>= 12) e
espaco abaixo (<= 57) para medir -- quadro com dano denso, como o 13, passa
aqui e o juiz nao escolhe (RASTREIO.md, 2026-12-04).

Le o MP4 com o patches.txt aplicado (o nal_ref_idc pode ter sido consertado)
e roda o `mapa` (~14 s). Nao grava nada alem da saida.

Devolve (saida): uma linha por alvo -- quadro, GOP, tipo, bytes, mb_parada,
fileira, a referencia que o juiz usa e se a fileira e medivel -- e o resumo.
"""
import argparse, os, subprocess, sys
from datetime import date

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(RAIZ, 'tools', 'anchor'))
import f11

MP4 = 'Caio & Lizandra - Making- Caio-Balu.mp4'
TOPO, FUNDO = 12, 57          # fileiras de parada com genuinos acima e espaco abaixo


def mapa():
    """Roda o `mapa` e devolve {quadro: mb_parada}."""
    env = dict(os.environ)
    env['PATH'] = '/c/msys64/ucrt64/bin' + os.pathsep + r'C:\msys64\ucrt64\bin' + os.pathsep + env.get('PATH', '')
    out = subprocess.run([os.path.join(RAIZ, 'reparador.exe'), MP4, 'index.txt', 'patches.txt', 'mapa'],
                         cwd=RAIZ, capture_output=True, text=True, env=env).stdout
    m = {}
    for l in out.splitlines():
        x = l.split()
        if len(x) == 5 and x[0].isdigit():
            m[int(x[0])] = int(x[2])
    if len(m) < 3000:
        sys.exit('o mapa nao rodou (reparador.exe compilado? PATH do UCRT64?)')
    return m


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--saida', default=None)
    a = ap.parse_args()
    d, ix = f11.buffer()
    mp = mapa()
    n = len(ix)
    idrs = [i for i, _, _, idr in ix if idr]
    linhas, gops_ok, gops_idr_ruim, gops_inteiros = [], 0, 0, 0
    for g, anc in enumerate(idrs):
        fim = idrs[g + 1] if g + 1 < len(idrs) else n
        if mp.get(anc, 0) < 8160:
            gops_idr_ruim += 1
            continue
        gops_ok += 1
        ref, achou = anc, False
        for k in range(anc + 1, fim):
            _, off, sz, _ = ix[k]
            eh_ref = (d[off + 4] >> 5) & 3 > 0
            if mp[k] < 8160:
                achou = True
                fil = mp[k] // 120
                linhas.append((k, anc, 'P' if eh_ref else 'B', sz, mp[k], fil, ref, TOPO <= fil <= FUNDO))
                if eh_ref:
                    break              # o primeiro P quebrado contamina o resto do GOP
            elif eh_ref:
                ref = k
        if not achou:
            gops_inteiros += 1
    medi = [l for l in linhas if l[7]]
    out = ['# alvos_borda.txt -- quadros quebrados com a cadeia de referencia inteira:',
           '# onde o modo `borda` tem a referencia certa. Gerado por',
           '# `python tools/medidas/alvos_borda.py` em %s, sobre o patches.txt de hoje.' % date.today().isoformat(),
           '#',
           '# Entra: IDR do GOP e todo P antes do quadro chegam a 8160 no `mapa`. O',
           '# primeiro P quebrado entra e fecha o GOP; B quebrados antes dele entram',
           '# todos. "medivel" = para entre as fileiras %d e %d: ha genuinos acima e' % (TOPO, FUNDO),
           '# espaco abaixo. Nao diz se o dano e esparso -- isso so o juiz mostra.',
           '#',
           '# %d GOPs: %d com IDR inteiro (%d deles sem quadro quebrado), %d com IDR quebrado.' % (
               len(idrs), gops_ok, gops_inteiros, gops_idr_ruim),
           '# %d alvos (%d P, %d B), %d mediveis (%d P, %d B).' % (
               len(linhas), sum(l[2] == 'P' for l in linhas), sum(l[2] == 'B' for l in linhas),
               len(medi), sum(l[2] == 'P' for l in medi), sum(l[2] == 'B' for l in medi)),
           '#',
           '# quadro gop tipo bytes mb_parada fileira referencia medivel']
    for k, anc, t, sz, mb, fil, ref, ok in linhas:
        out.append('%d %d %s %d %d %d %d %s' % (k, anc, t, sz, mb, fil, ref, 'sim' if ok else 'nao'))
    txt = '\n'.join(out) + '\n'
    if a.saida:
        open(os.path.join(RAIZ, a.saida), 'w', newline='\n').write(txt)
    print('\n'.join(out[9:12]))
    if not a.saida:
        print(txt)


if __name__ == '__main__':
    main()
