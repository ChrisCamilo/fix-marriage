---
name: fm-medida
description: Medir ou julgar qualquer coisa no vídeo do fix-marriage sem cair nas 69 armadilhas — hierarquia dos juízes, controle num quadro bom, buffer remendado, ffmpeg determinístico, modo limpo e olhar a imagem. Use antes de inventar uma métrica, escrever um juiz novo, comparar candidatos ou concluir que algo "funcionou" ou "não tem solução".
---

# Medir sem se enganar

`docs/CRITERIOS.md` (a ordem dos juízes) e `docs/ARMADILHAS.md` (o índice por
família no topo) são a fonte da verdade. Leia antes; esta skill é o
procedimento.

## 1. Achar a família

Pelo índice do `ARMADILHAS.md`, ler a família do que se vai medir. As que mais
se repetem:

| vai medir | família |
|---|---|
| quantos quadros saem | contar quadros emitidos (1, 3, 48) |
| se o quadro "decodifica" | "sem erro" não é quadro inteiro (6, 7, 55, 59, 62) |
| onde está o bit | 9, 14, 20, 44, 60, 64, 66 |
| um juiz novo numa busca | a métrica otimizada deixa de medir (2, 8, 17, 19, 39, 46, 53, 65, 67, 69) |
| um campo por invariante | invariante e o campo errado (24, 28, 57, 61, 63) |

## 2. A régua certa

- **A imagem manda** (`CRITERIOS.md` §1); a tarja é subordinada; a aritmética
  é necessária, não suficiente. Gabarito (conteúdo conhecido inteiro: tarja,
  rampa do fade, irmão) vence proxy (blocagem, MBs alcançados).
- **Buffer remendado, nunca o MP4 cru** (armadilha 49): em Python,
  `tools/anchor/f11.py` → `f11.buffer()` devolve os bytes com o `patches.txt`
  aplicado e o índice.
- **`-threads 1`** em todo ffmpeg que compara pixel ou conta quadro (47); o
  `reparador.c` já usa `thread_count = 1`.
- **Modo limpo para achar onde o dano começa**: `-ec 0 -skip_loop_filter all`
  (60). A ocultação ligada esconde o lugar.
- **Separar por tipo** (I, P, B): a média esconde subgrupo.
- **Comparar no NAL**, byte a byte, quando escape pode ter mudado (no RBSP um
  `03` trocado desloca tudo).

## 3. Controle antes do resultado

Toda medida roda primeiro num caso de resposta conhecida:

- o juiz num **quadro bom** (os 6 IDRs íntegros: 2333, 3319, 3348, 3368, 3397,
  3426; as ilhas 0–12, 2333–2361, 3319–3444) — tem que passar;
- um **bit plantado** num quadro íntegro — tem que ser achado, e quantos
  errados passam junto é a taxa de falso (`sincronia_valida.py` fez isso).
  Juiz de candidatos se valida também com **um segundo bit adiante**: com um
  bit só, a verdade é a única que decodifica o quadro inteiro, e qualquer
  juiz que puna o rabo de lixo acerta sem medir nada (armadilha 67);
- recodificação: o irmão íntegro recodificado bate em **0 bits**.

Juiz que reprova o quadro bom dá zero falso; juiz que aprova o bit errado é
burlável — a busca acha esses.

## 4. Olhar

O último juiz é olhar a imagem em resolução cheia (`CRITERIOS.md`, "O último
juiz sou eu olhando"): `dump <alvo> <saida.pgm>` ou PNG pelo `ffmpeg`, no
scratchpad ou em `output/` — **nunca no git, nunca publicado**. Na imagem
decodificada limpa, o primeiro MB errado pode ser quase imperceptível (o 6.940
do 1773 foi apontado pelo usuário).

## 5. Registrar

Medida que enganou vira armadilha nova no `ARMADILHAS.md` (com a família no
índice, e o 66 atualizado em README, AGENTS e onde mais aparece); hipótese
descartada vai para o `INVESTIGACOES.md`.
