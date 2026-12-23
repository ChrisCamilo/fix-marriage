"""suaviza_audio.py -- tira o corte seco dos buracos do audio, sem tocar no som exato.

Os pacotes de audio perdidos viram silencio no build, e cada buraco comeca e acaba de repente. Aqui
cada ponta e prolongada PARA DENTRO do buraco: um modelo de previsao linear (AR, metodo de Burg),
ajustado so no som exato ao lado, continua as notas que estavam soando enquanto o volume cai ate
zero em CAUDA segundos. Buraco curto demais para as duas caudas tem uma passando para a outra.

E reconstrucao para ouvir, NAO reparo: o que entra no buraco e inventado a partir da vizinhanca.
O som exato sai igual, amostra a amostra, ate a recodificacao final em AAC.

Uso (da raiz), depois do `ferramentas.py build` em output/reparado.mp4:
    python tools/reconstrucao/suaviza_audio.py              gera output/audio_suave.m4a e
                                                            output/reparado_suave.mp4 (video copiado)
    python tools/reconstrucao/suaviza_audio.py controle     abre buracos falsos de 0,21 s em som exato
                                                            e compara com a verdade e com o som de antes
"""
import os, subprocess, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos

FS, Q = 48000, 1024          # amostras por segundo e por quadro AAC
CAUDA = 0.10                 # s, quanto cada ponta avanca no buraco
CONTEXTO, ORDEM = 8192, 512  # amostras exatas para ajustar o modelo, e a ordem dele
_k = np.cumsum(np.kaiser(Q + 1, 4 * np.pi)); JANELA = np.sqrt(_k[:Q] / _k[Q])[:, None]   # a KBD do AAC, a que o filme usa
FILME = os.path.join(caminhos.RAIZ, 'output', 'reparado.mp4')


def le_lista(nome):
    """As linhas de dados de data/medidas/<nome>, em listas de campos."""
    return [l.split() for l in open(os.path.join(caminhos.RAIZ, 'data', 'medidas', nome)) if l[0] != '#']


def quadros_bons(n):
    """Mascara dos n quadros de som que se aproveitam. O quadro k junta os pacotes k-1 e k, e vale
    quando os dois foram lidos ou estao na borda do dano (so o comeco limpo)."""
    tem = np.array([int(p) > 0 for _, _, p in le_lista('audio_tamanhos.txt')])[:n]
    tem[[int(l[0]) for l in le_lista('audio_bordas.txt') if int(l[0]) < n]] = True
    return tem & np.concatenate([[True], tem[:-1]])


def metade(x, sobe):
    """O que um pacote AAC poe num quadro x (Q, canais): o sinal na janela e o espelho dele,
    que so o pacote vizinho cancela. sobe: o quadro e a 1a metade do pacote; senao, a 2a."""
    w = JANELA
    return w * (w * x - w[::-1] * x[::-1]) if sobe else w[::-1] * (w[::-1] * x + w * x[::-1])


def burg(x, ordem):
    """Coeficientes a de x[t] ~ soma a[i] x[t-1-i], pelo metodo de Burg (sempre estavel)."""
    f, b, a = x[1:].copy(), x[:-1].copy(), np.zeros(0)
    for _ in range(ordem):
        den = f @ f + b @ b
        if den < 1e-12: break
        k = 2 * (f @ b) / den
        a = np.concatenate([a - k * a[::-1], [k]])
        f, b = (f - k * b)[1:], (b - k * f)[:-1]
    return a


def prolonga(x, n):
    """n amostras depois do fim de x, pela previsao linear ajustada em x."""
    ordem = min(ORDEM, len(x) // 3)
    if ordem < 8: return np.zeros(n)
    a = burg(x, ordem)[::-1]; o = len(a); y = np.concatenate([x[-o:], np.zeros(n)]) if o else np.zeros(n)
    for i in range(o, o + n if o else 0): y[i] = a @ y[i-o:i]
    y = y[o:] if o else y
    teto = np.abs(x[-2048:]).max(); return np.clip(y, -teto, teto)


def suaviza(x, bom):
    """x (amostras, canais) com os buracos (quadros False em bom) preenchidos pelas caudas.

    O 1o e o ultimo quadro do buraco ja trazem a metade do pacote bom vizinho: ela fica, e as caudas
    entram so com a metade que falta."""
    y = x.copy(); n = len(bom); k = 0
    while k < n:
        if bom[k]: k += 1; continue
        f = k
        while f < n and not bom[f]: f += 1
        a, b = k * Q, f * Q; L = min(int(CAUDA * FS), b - a); e = np.zeros((b - a, x.shape[1])); cheio = Q if b - a > L else 0
        g = np.concatenate([np.ones(cheio), np.cos(np.linspace(0, np.pi/2, L - cheio)) ** 2])
        i = k
        while i > 0 and bom[i-1] and (k - i) * Q < CONTEXTO: i -= 1
        j = f
        while j < n and bom[j] and (j - f) * Q < CONTEXTO: j += 1
        peso = np.zeros(b - a); peso[:L] += g; peso[b-a-L:] += g[::-1]; peso = np.maximum(peso, 1)
        for c in range(x.shape[1]):
            if i < k: e[:L, c] += g * prolonga(x[i*Q:a, c], L)
            if j > f: e[b-a-L:, c] += (g * prolonga(x[b:j*Q, c][::-1], L))[::-1]
        e /= peso[:, None]; y[a:b] = e
        if i < k and f - k > 1: y[a:a+Q] = x[a:a+Q] + metade(e[:Q], True)
        if j > f and f - k > 1: y[b-Q:b] = x[b-Q:b] + metade(e[-Q:], False)
        k = f
    return y


def le_som():
    """O som do filme montado, em float: (amostras, 2)."""
    r = subprocess.run(['ffmpeg', '-v', 'error', '-i', FILME, '-map', '0:a', '-f', 'f32le', '-'], stdout=subprocess.PIPE, check=True)
    x = np.frombuffer(r.stdout, np.float32).reshape(-1, 2).astype(float); return x[:len(x) // Q * Q]


def degrau(x, a):
    """Queda de nivel em dB dos 10 ms antes da amostra a para os 10 ms que comecam 10 ms depois."""
    r = lambda i: 10 * np.log10((x[i:i+480] ** 2).mean() + 1e-10)
    return r(a - 480) - r(a + 480)


def controle(x, bom):
    """Buracos falsos de 10 quadros em som exato: contra a verdade e contra o silencio."""
    cand = [k for k in range(8, len(bom) - 18) if bom[k-8:k+18].all()]; rng = np.random.default_rng(1)
    r, d0, d1, dv, h = [], [], [], [], 10 * Q
    for k in rng.choice(cand, 100, replace=False):
        a = k * Q; i0 = a - 8*Q; v = x[i0:a + h + 8*Q]; m = np.ones(26, bool); m[8:18] = False
        s = v.copy(); s[8*Q:18*Q] = 0; s[8*Q:9*Q] = metade(v[8*Q:9*Q], False); s[17*Q:18*Q] = metade(v[17*Q:18*Q], True)   # como o decodificador entrega
        y = suaviza(s, m); assert np.array_equal(y[:8*Q], v[:8*Q]) and np.array_equal(y[18*Q:], v[18*Q:])
        t, e = v[8*Q:18*Q], y[8*Q:18*Q]
        db = lambda p, q: 10 * np.log10(((p**2).sum() + 1e-12) / (((p - q)**2).sum() + 1e-12))
        r.append((db(t[:Q], e[:Q]), db(t[:Q], s[8*Q:9*Q]), db(t[:4*Q], e[:4*Q]), db(t, e), db(t, s[8*Q:18*Q]), np.abs(e).max() / np.abs(v[:8*Q]).max()))
        d0.append(degrau(s, 8*Q)); d1.append(degrau(y, 8*Q)); dv.append(degrau(v, 8*Q))
    r = np.array(r); print('100 buracos falsos de 0,21 s, sinal/ruido contra a verdade')
    for n, i in (('primeiros 21 ms, suavizado', 0), ('primeiros 21 ms, como estava', 1), ('primeiros 85 ms, suavizado', 2), ('buraco todo, suavizado', 3), ('buraco todo, como estava', 4)): print('  %s: mediana %.1f dB, pior decimo %.1f' % (n, np.median(r[:, i]), np.quantile(r[:, i], .1)))
    print('  pico dentro do buraco / pico do som ao lado: mediana %.2f, maior %.2f' % (np.median(r[:, 5]), r[:, 5].max()))
    print('  queda de nivel na entrada, em 10 ms (mediana): como estava %.0f dB, suavizado %.1f dB, musica intacta %.1f dB' % (np.median(d0), np.median(d1), np.median(dv)))


if __name__ == '__main__':
    x = le_som(); bom = quadros_bons(len(x) // Q)
    if sys.argv[1:] == ['controle']: controle(x, bom); sys.exit()
    if sys.argv[1:]: sys.exit(__doc__)
    y = suaviza(x, bom); m = np.repeat(bom, Q); assert np.array_equal(x[m], y[m])
    s = np.abs(y).max(1) == 0; print('[+] pico %.3f; silencio absoluto %.1f s -> %.1f s' % (np.abs(y).max(), (np.abs(x).max(1) == 0).sum() / FS, s.sum() / FS))
    som, filme = (os.path.join(caminhos.RAIZ, 'output', n) for n in ('audio_suave.m4a', 'reparado_suave.mp4'))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'f32le', '-ar', str(FS), '-ac', '2', '-i', '-', '-c:a', 'aac', '-b:a', '320k', som], input=y.astype(np.float32).tobytes(), check=True)
    subprocess.run(['ffmpeg', '-v', 'fatal', '-y', '-i', FILME, '-i', som, '-map', '0:v', '-map', '1:a', '-c', 'copy', filme], check=True)
    print('[+] %s e %s' % (som, filme))
