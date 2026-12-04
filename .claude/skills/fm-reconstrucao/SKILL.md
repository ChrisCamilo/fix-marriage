---
name: fm-reconstrucao
description: Montar o vídeo assistível e reconstruir visualmente quadros quebrados no fix-marriage — serie + remontar.py, data/reconstrucao/remontados.txt, reconstroi_faixa.py e o IDR em I_PCM (idr_pcm.py) — sem confundir reconstrução com reparo. Use quando o usuário quiser assistir, exportar um trecho, preencher quadros que faltam ou completar a imagem de um IDR quebrado.
---

# Reconstrução para assistir — não é reparo

`docs/planos/fechados/PLANO_SUBSTITUICAO_REFERENCIA.md` (plano 3) é a fonte da verdade. Leia
antes; esta skill é o procedimento.

**Reconstrução nunca vai para o `patches.txt`**: não afirma nada sobre bits.
Todo quadro inventado é registrado em `data/reconstrucao/remontados.txt`. As imagens (YUV,
PNG, MP4 derivado) são da família: só no scratchpad ou em `output/`, **nunca
no git e nunca publicadas** (`AGENTS.md` §1). **Não aplicar a reconstrução ao
filme inteiro** sem o usuário pedir.

## 1. O vídeo assistível (as três ilhas)

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="Caio & Lizandra - Making- Caio-Balu.mp4"; SB=<scratchpad>
rm -f data/reconstrucao/remontados.txt                       # o remontar.py ANEXA
for tr in "0 12" "2333 2361" "3319 3444"; do set -- $tr
  TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie $1 $2 $SB/f_$1.yuv $SB/m_$1.txt
  python tools/reconstrucao/remontar.py $SB/f_$1.yuv $SB/m_$1.txt "$MP4" index.txt patches.txt $SB/r_$1.yuv
done
```

O `serie` dá os quadros bons pelo critério rigoroso; o `remontar.py` preenche
os recusados pela média ponderada dos vizinhos de **exibição**. Hoje: 168 =
165 decodificados + 3 sintetizados (2359–2361, de 2354 e 2358). Conferir o
`data/reconstrucao/remontados.txt` regerado e commitar como `data:`.

Para ver: `ffmpeg -f rawvideo -pix_fmt yuv420p -s 1920x1080 -r 30000/1001 -i r.yuv ...`
para um arquivo em `output/` (3.445 quadros em 114,95 s: 29,97 fps).

## 2. Completar um IDR quebrado até a tarja

```bash
python tools/reconstrucao/reconstroi_faixa.py <idr> <fileira> <coluna> $SB/q.yuv [tarja=962]
```

- `limpo()` decodifica sem ocultação e sem filtro de blocos: o que vem antes
  do primeiro MB quebrado é verdade (armadilha 60);
- `completa()` preenche da coluna quebrada até a linha da tarja continuando a
  imagem na direção local da estrutura, e a tarja (Y 16, croma 128) embaixo;
- o primeiro MB quebrado vem de **olhar** a imagem limpa — no 1773 foi a
  fileira 57, coluna 100 (MB 6.940), apontado pelo usuário; o `mapa` dizia
  6.950.

## 3. O IDR em I_PCM sob o GOP

Para os P/B do GOP usarem o quadro completo como referência:

```bash
python tools/reconstrucao/idr_pcm.py <idr> <fileira> <coluna> <prox_idr> $SB/pcm [tarja]
```

Imagem com o filtro de blocos (`limpo(filtro=True)`) e completada; PPS 1 = o
PPS 0 em CAVLC; os 8.160 MBs em I_PCM (piso 1); o GOP original decodificado
sobre ele. Esperado no 1773: IDR novo de 3.126.727 bytes, decodificado ==
alvo `True`; tarja dos quadros de exibição 0–10 em ~16–17,5 (era ~190); do 12
em diante volta a subir, porque a cadeia de P do arquivo está quebrada.

## 4. Registrar

Amostra nova: os números no plano 3 e no `RESULTADOS.md` como **reconstrução**,
nunca somados aos quadros consertados (`fm-relatorio`).
