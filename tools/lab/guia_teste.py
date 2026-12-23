"""guia_teste.py -- as entradas do teste do guia_idr.c no IDR integro 2333, e o erro de um guia real.

uso (da raiz): python tools/lab/guia_teste.py prepara <dir>
                 precisa de <dir>/2333.rbsp e <dir>/2333_meu.yuv (guia_idr.py rbsp; guia_idr confere).
                 Confere a imagem contra o FFmpeg, grava os guias g1, g2, g4 e g8 (a imagem
                 certa mais ruido gaussiano desse desvio) e planta 3,5% de trocas em 500 bytes
                 de tres trechos: pl_a, pl_b, pl_c (.rbsp danificado, .txt com as posicoes)
               python tools/lab/guia_teste.py ruido <dir>
                 desvio por bloco 16x16 entre um IDR integro e o quadro anterior, com o
                 melhor deslocamento inteiro ate 6 pixels: o erro de um guia de verdade
"""
import os, random, subprocess, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
sys.path[:0] = [os.path.join(caminhos.RAIZ, 'tools', p) for p in ('reconstrucao', 'anchor', 'cabecalho')]
os.chdir(caminhos.RAIZ)
import reconstroi_faixa as RF, f11
W, S = 1920, b'\0\0\0\1'


def decodifica(a, b, arq, fmt, op=()):
    """Os quadros [a, b) do buffer remendado, decodificados sozinhos pelo FFmpeg."""
    d, ix = f11.buffer()
    open(arq, 'wb').write(S + RF.SPS + S + RF.PPS + b''.join(S + bytes(d[ix[k][1] + 4:ix[k][1] + ix[k][2]]) for k in range(a, b)))
    p = subprocess.run([RF.FF, '-v', 'quiet', '-threads', '1', *op, '-i', arq, '-vsync', 'passthrough', '-f', 'rawvideo', '-pix_fmt', fmt, '-'], capture_output=True)
    return np.frombuffer(p.stdout, np.uint8)


def prepara(D):
    meu = np.fromfile(D + '2333_meu.yuv', np.uint8); n = W * 1088
    planos = lambda v, h: (v[:W * h].reshape(h, W), v[W * h:W * h * 5 // 4].reshape(h // 2, W // 2), v[W * h * 5 // 4:].reshape(h // 2, W // 2))
    a = planos(decodifica(2333, 2334, D + 't.h264', 'yuv420p', ('-skip_loop_filter', 'all')), 1080); b = planos(meu, 1088)
    print('pixels diferentes do FFmpeg (Y, U, V):', *[int((x != y[:len(x)]).sum()) for x, y in zip(a, b)])
    r = np.random.default_rng(1)
    for sg in (1, 2, 4, 8): np.clip(np.rint(meu + r.normal(0, sg, meu.shape)), 0, 255).astype(np.uint8).tofile(D + 'g%d.yuv' % sg)
    rb = open(D + '2333.rbsp', 'rb').read()
    for nome, by, L in (('a', 85, 500), ('b', 30000, 500), ('c', 90000, 500)):
        R = random.Random(nome); f = [p for p in range(by * 8, (by + L) * 8) if R.random() < 0.035]; b = bytearray(rb)
        for p in f: b[p >> 3] ^= 128 >> (p & 7)
        open(D + 'pl_%s.rbsp' % nome, 'wb').write(b); open(D + 'pl_%s.txt' % nome, 'w').write('\n'.join(map(str, f))); print(nome, 'byte', by, len(f), 'trocas')


def ruido(D):
    F = decodifica(3319, 3445, D + 'ilha.h264', 'gray').reshape(-1, 1080, W); H0, H1 = 144, 928
    for idr in (3348, 3368, 3397, 3426):
        a, b = (F[idr - 3319 - k].astype(np.float32) for k in (1, 0)); m = None
        for dy in range(-6, 7):
            for dx in range(-6, 7):
                e = ((np.roll(a, (dy, dx), (0, 1)) - b)[H0:H1] ** 2).reshape((H1 - H0) // 16, 16, W // 16, 16).mean((1, 3)); m = e if m is None else np.minimum(m, e)
        print('IDR %d contra o anterior: p25 %.1f mediana %.1f p75 %.1f' % (idr, *np.percentile(np.sqrt(m), [25, 50, 75])))


if __name__ == '__main__': {'prepara': prepara, 'ruido': ruido}[sys.argv[1]](os.path.join(sys.argv[2], ''))
