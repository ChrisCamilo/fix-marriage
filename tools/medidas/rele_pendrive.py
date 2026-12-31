"""rele_pendrive.py -- le de novo o video no pendrive original, varias vezes, e diz se a releitura traz bits certos. NUNCA grava nele.

uso (da raiz): python tools/medidas/rele_pendrive.py acha E:                  o que ha no pendrive com o tamanho do filme (so lista)
               python tools/medidas/rele_pendrive.py le <arquivo> <vezes>     le e grava cada passada em logs/pendrive/ (no computador)
               python tools/medidas/rele_pendrive.py compara                  compara as passadas entre si e com o original.mp4

O arquivo se abre so para leitura e sem o cache do Windows: cada passada vai mesmo ao pendrive. Trecho que da erro se tenta de novo em
pedacos de 4 KB; o que nao se le fica anotado em passada_N.erros (offset, tamanho) e com zeros na passada.

O que decide e a linha das trocas conhecidas: dos bits que o patches.txt prova estarem trocados no original.mp4, quantos vem CERTOS do
pendrive. 0% em toda passada = ele devolve os mesmos erros. Entre 0 e 100%, mudando de uma passada para outra = a releitura informa, e
juntar muitas passadas separa o certo do errado. O erro e quase de mao unica (`chave_flash.py niveis`: 9.192 trocas num sentido, 15 no outro):
num bit suspeito, UMA passada que o traga diferente do original.mp4 ja vale quase como certa, e o voto da maioria joga informacao fora. Nada daqui vai para o patches.txt sem prova e sem o usuario.
"""
import ctypes, mmap, os, sys, time
from ctypes import wintypes
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
sys.path.insert(0, os.path.join(caminhos.RAIZ, 'tools', 'anchor'))

PASTA = os.path.join(caminhos.RAIZ, 'logs', 'pendrive'); ORIGINAL = os.path.join(caminhos.RAIZ, 'original.mp4')
PEDACO, SETOR = 1 << 20, 4096
LER, DIVIDE, EXISTE, SEM_CACHE = 0x80000000, 7, 3, 0x20000000       # GENERIC_READ, FILE_SHARE_*, OPEN_EXISTING, FILE_FLAG_NO_BUFFERING


class Leitor:
    """Um arquivo aberto so para leitura e sem cache. le(offset, n) devolve os bytes, ou None se o aparelho da erro."""
    def __init__(self, nome):
        k = self.k = ctypes.WinDLL('kernel32', use_last_error=True); k.CreateFileW.restype = wintypes.HANDLE; k.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        k.ReadFile.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p]; k.SetFilePointerEx.argtypes = [wintypes.HANDLE, ctypes.c_longlong, ctypes.c_void_p, wintypes.DWORD]; k.CloseHandle.argtypes = [wintypes.HANDLE]
        self.h = k.CreateFileW(nome, LER, DIVIDE, None, EXISTE, SEM_CACHE, None)
        if self.h == wintypes.HANDLE(-1).value: raise SystemExit('nao abre: %s' % ctypes.WinError(ctypes.get_last_error()))
        self.m = mmap.mmap(-1, PEDACO); self.p = ctypes.addressof(ctypes.c_char.from_buffer(self.m))            # memoria alinhada, que o modo sem cache exige

    def le(self, o, n):
        q = wintypes.DWORD()
        if not self.k.SetFilePointerEx(self.h, o, None, 0) or not self.k.ReadFile(self.h, self.p, n, ctypes.byref(q), None): return None
        return self.m[:q.value]

    def fecha(self): self.k.CloseHandle(self.h)


def acha(raiz):
    """Lista os arquivos de 50 MB para cima, marcando os do tamanho do filme. Nao abre nenhum."""
    alvo = os.path.getsize(ORIGINAL); n = 0; raiz = raiz.rstrip('\\/') + '\\'
    if not os.path.isdir(raiz): raise SystemExit('nao ha unidade ou pasta %s' % raiz)
    for d, _, fs in os.walk(raiz, onerror=lambda e: print('  [!] nao se le: %s' % e)):
        for f in fs:
            c = os.path.join(d, f)
            try: t = os.path.getsize(c)
            except OSError as e: print('  [!] %s: %s' % (c, e)); continue
            if t >= 50e6 or t == alvo: n += 1; print('  %s %13d bytes  %s' % ('[=] tamanho do filme' if t == alvo else '                    ', t, c))
    print('%d arquivos grandes; o filme tem %d bytes' % (n, alvo))


def le(nome, vezes):
    """Le o arquivo `vezes` vezes. Cada passada vai para logs/pendrive/passada_N.bin; as que ja existem ficam."""
    if os.path.splitdrive(os.path.abspath(nome))[0].lower() == os.path.splitdrive(PASTA)[0].lower() and '--ensaio' not in sys.argv: raise SystemExit('este arquivo esta no disco do computador, nao no pendrive (para ensaiar: --ensaio)')
    os.makedirs(PASTA, exist_ok=True); tam = os.path.getsize(nome); livre = ctypes.c_ulonglong(); ctypes.windll.kernel32.GetDiskFreeSpaceExW(PASTA, ctypes.byref(livre), None, None)
    if livre.value < tam*vezes + (2 << 30): raise SystemExit('faltaria espaco em %s' % PASTA)
    n0 = 1 + max([int(f[8:-4]) for f in os.listdir(PASTA) if f.startswith('passada_') and f.endswith('.bin')], default=0)
    for n in range(n0, n0 + vezes):
        t0 = time.time(); L = Leitor(nome); erros = []; destino = os.path.join(PASTA, 'passada_%d' % n)
        with open(destino + '.parte', 'wb') as f:
            for o in range(0, tam, PEDACO):
                b = L.le(o, PEDACO)
                if b is None:
                    b = b''
                    for s in range(o, min(o + PEDACO, tam), SETOR):
                        x = next((y for y in (L.le(s, SETOR) for _ in range(3)) if y is not None), None)
                        if x is None: erros.append((s, min(SETOR, tam - s))); x = bytes(min(SETOR, tam - s))
                        b += x
                f.write(b[:tam - o])
        L.fecha(); open(destino + '.erros', 'w').write(''.join('%d %d\n' % e for e in erros)); os.replace(destino + '.parte', destino + '.bin')
        s = time.time() - t0; print('passada %d: %d bytes em %.0f s (%.0f MB/s), %d setores com erro' % (n, tam, s, tam/1e6/max(s, .01), len(erros)), flush=True)


def compara():
    """As passadas contra o original.mp4 e entre si. Devolve a parte das trocas conhecidas que veio certa, por passada."""
    import chave_flash as CF, blocos_ruins as BR
    N = sorted(int(f[8:-4]) for f in os.listdir(PASTA) if f.startswith('passada_') and f.endswith('.bin')) if os.path.isdir(PASTA) else []
    if not N: raise SystemExit('nenhuma passada em logs/pendrive/')
    cru = np.fromfile(ORIGINAL, np.uint8); P = [np.memmap(os.path.join(PASTA, 'passada_%d.bin' % n), np.uint8, 'r') for n in N]; tam = min([len(cru)] + [len(p) for p in P]); print('%d passadas; compara %d de %d bytes' % (len(N), tam, len(cru)))
    ruim = np.zeros(tam, bool)
    for a, b in BR.trechos(0, tam): ruim[a:b] = 1
    valido = np.ones(tam, bool)                     # o que alguma passada nao leu nao entra na conta
    for n in N:
        for l in open(os.path.join(PASTA, 'passada_%d.erros' % n)): o, k = map(int, l.split()); valido[o:o + k] = 0
    conta = lambda x, m: int(np.unpackbits(x[m]).sum()); mb, ml = ruim & valido, ~ruim & valido
    import collections; c = collections.Counter(tuple(map(int, l.split()[:2])) for l in open(os.path.join(caminhos.RAIZ, 'patches.txt')) if l[:1].isdigit()); t = np.array(sorted(k for k, n in c.items() if n % 2 and k[0] < tam and valido[k[0]])); bit = lambda x: x[t[:, 0]] >> t[:, 1] & 1
    certas = []
    for n, p in zip(N, P):
        d = cru[:tam] ^ p[:tam]; v = bit(p) != bit(cru); certas.append(float(v.mean())); print('passada %d: difere do original em %d bits nos blocos ruins e %d fora | trocas conhecidas que vieram certas: %d de %d (%.1f%%)' % (n, conta(d, mb), conta(d, ml), v.sum(), len(v), 100*v.mean()))
    if len(P) > 1:
        muda = np.zeros(tam, np.uint8)
        for p in P[1:]: muda |= P[0][:tam] ^ p[:tam]
        ab = np.flatnonzero(np.unpackbits(muda)); sei, sus, ok = CF.Chave().olha(ab) if len(ab) else (np.zeros(0, bool),)*3
        print('bits que mudam de uma passada para outra: %d nos blocos ruins, %d fora' % (conta(muda, mb), conta(muda, ml)) + (' | no estado que a chave aponta: %.0f%% dos %d que ela cobre' % (100*(sus | ok)[sei].mean(), sei.sum()) if sei.any() else ''))
        voto = sum((bit(p) != bit(cru)).astype(int) for p in P); print('trocas conhecidas certas em pelo menos uma passada (o que vale, o erro e de mao unica): %.1f%%; na maioria: %.1f%%' % (100*(voto > 0).mean(), 100*(voto*2 > len(P)).mean()))
    print('[+] a releitura informa' if max(certas) > .02 else '[-] ele devolve os mesmos erros do original.mp4'); return certas


if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if x != '--ensaio']
    if a[:1] == ['acha'] and len(a) == 2: acha(a[1])
    elif a[:1] == ['le'] and len(a) == 3: le(a[1], int(a[2]))
    elif a[:1] == ['compara']: compara()
    else: sys.exit(__doc__)
