---
name: fm-ffmpeg
description: Usar o FFmpeg (libavcodec dentro do reparador.c, e ffmpeg/ffprobe na linha de comando) no fix-marriage sem que ele minta — Annex B montado à mão, -threads 1, modo limpo, log de erro e de ocultação, NAL cortado em 00 00 0x e reordenação. Use para decodificar um quadro ou GOP por fora, extrair imagem, ler cabeçalhos com trace_headers, ou ao mexer no callback de log ou atualizar o FFmpeg.
---

# FFmpeg no fix-marriage

`docs/BIBLIOTECAS.md` (seções do libavcodec e do `ffmpeg`) é a fonte da
verdade. Leia antes; esta skill é o procedimento.

## 1. Montar o fluxo

Sempre Annex B a partir do buffer remendado (`f11.buffer()`, armadilha 49):

```python
import sys; sys.path.insert(0, 'tools'); sys.path.insert(0, 'tools/anchor')
import f11, reconstroi_faixa as RF
d, ix = f11.buffer()                 # bytes com o patches.txt aplicado, e o índice
_, o, s, _ = ix[t]                   # amostra t: offset e tamanho (com o prefixo AVCC)
nal = bytes(d[o + 4:o + s])
st = b'\0\0\0\1' + RF.SPS + b'\0\0\0\1' + RF.PPS + b'\0\0\0\1' + nal
```

Para um GOP: o IDR e as amostras seguintes até o próximo IDR, cada uma com o
seu start code. `RF.FF` é o caminho do `ffmpeg.exe` do MSYS2.

## 2. Decodificar por fora

```bash
ffmpeg -hide_banner -loglevel error -threads 1 -f h264 -i in.h264 \
       -vsync passthrough -f rawvideo -pix_fmt yuv420p out.yuv
```

| quero | opções |
|---|---|
| comparar pixel, contar quadro | `-threads 1` sempre (armadilha 47) |
| onde o dano começa | `-ec 0 -skip_loop_filter all` (modo limpo, armadilha 60) |
| a imagem que os P/B referenciam | `-ec 0` com o filtro de blocos (`limpo(filtro=True)`) |
| quantos MBs foram ocultados | `-debug pict` (`tools/medidas/ocultacao.py`), ou `concealing N` no log |
| cabeçalho válido pela norma | `-bsf:v trace_headers -f null -` |
| quais quadros saem | `ffprobe -show_entries frame=pkt_pos` |

Luma de `yuv420p`, nunca `gray` (diferenças espúrias). Imagem para olhar: PNG
ou PGM em `output/` ou no scratchpad, fora do git.

## 3. O que ele não diz

- **Quadros emitidos não medem nada**: a ocultação emite cinza (armadilha 1).
- **"Sem erro" não é inteiro**: slice que acaba cedo só aparece no
  `concealing N`, em nível INFO (armadilha 59).
- **`00 00 0x` (x < 3) corta o NAL** e o quadro parece inteiro lendo 3 bytes
  (armadilha 62): `python tools/escapes/proibidas.py` depois de todo lote.
- Não confere o bit de alinhamento CABAC nem `slice_type` SP/SI (armadilha 55);
  cabeçalho recusado sai `no frame!`, sem erro de MB.
- `err_recognition` não ajuda (armadilha 7).
- O SPS não declara profundidade de reordenação: o h264 descarta quadros na
  saída, e corrigir POC em qualquer lugar muda quais saem (armadilhas 55, 57).
  Por GOP, contar o descarte junto.

## 4. Dentro do `reparador.c`

`thread_count = 1`; o callback `meu_log` lê `error while decoding MB %d %d,
bytestream %td` e `concealing %d DC`. Depois de atualizar o FFmpeg: conferir as
duas strings no `avcodec-*.dll`, rodar a regressão (`fm-build`) e anotar a
versão nova no `docs/BIBLIOTECAS.md`.
