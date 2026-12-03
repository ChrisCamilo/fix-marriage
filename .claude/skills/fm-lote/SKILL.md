---
name: fm-lote
description: Propor, provar e aplicar um lote de bits no patches.txt do fix-marriage — rascunho para o usuário, condição de entrada do tipo de prova, lista em data/, aplicação e conferências. Use quando uma busca ou recodificação achar bits candidatos, ou quando o usuário pedir para aplicar, remover ou corrigir linhas do patches.txt.
---

# Um lote no `patches.txt`

`AGENTS.md` §2 e §3 (as condições de entrada por tipo de prova) são a fonte da
verdade. Leia antes; esta skill é o procedimento. Cada linha afirma "este bit
estava corrompido": **nada entra nem sai sem o usuário aprovar antes.**

## 1. Escolher a via

- **Critério rigoroso** (o quadro passa a fechar: quadros == pacotes, zero
  log, cadeia boa, zero ocultados): vai para o fim do `patches.txt` e o
  `verify` o julga.
- **Prova por conteúdo conhecido** (cabeçalho, tarja, escape, quadro inteiro
  recodificado, irmãos): o quadro não fecha; entra pela condição do tipo na
  tabela do `AGENTS.md` §3, com a lista própria em `data/`, que o `verify` pula.

Tipo de prova novo, sem linha na tabela, precisa de condição aprovada pelo
usuário antes do primeiro bit.

## 2. Provar e montar o rascunho

- Conferir a condição de entrada inteira (empates, distância, folga, controle
  num quadro bom, `mapa` antes/depois na cópia).
- `python tools/escapes/proibidas.py` com o lote aplicado numa **cópia**: nenhum
  `00 00 0x` novo (armadilha 62).
- A lista em `data/`: cabeçalho de linhas `#` (o que prova, a data, a
  aprovação, as linhas do `patches.txt` que ocupa) e depois uma linha
  `offset bit` por bit, sem nada atrás — o `verify` lê com `sscanf`.
  Referência por **offset bit**, nunca por número de linha do `patches.txt`
  (muda quando sai linha).
- Linha que sai: conferir se tem par duplicado (os 18 pares se cancelam de
  propósito) e medir os dois estados.

## 3. Mostrar ao usuário e esperar o sim

O rascunho tem: quantos bits, em quantos quadros, o tipo de prova e a condição
cumprida, o que o `mapa` faz (andam / recuam / passam da tarja), o que fica de
fora e por quê. Sem "sim" claro, nada muda no `patches.txt`.

## 4. Aplicar e conferir

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="Caio & Lizandra - Making- Caio-Balu.mp4"; SB=<scratchpad>
./reparador.exe "$MP4" index.txt patches.txt mapa > $SB/mapa_antes.txt
grep -v '^#' data/lotes/<lote>.txt >> patches.txt    # ou a remoção aprovada
wc -l patches.txt
./reparador.exe "$MP4" index.txt patches.txt mapa > $SB/mapa_depois.txt
TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie 0 3444 NUL $SB/m.txt   # o yuv teria ~10 GB
python tools/escapes/proibidas.py
BASE_N=1338 ./reparador.exe "$MP4" index.txt patches.txt verify | tail -3
: > $SB/vazio.txt; ./reparador.exe "$MP4" index.txt $SB/vazio.txt mapa > $SB/mapa_orig.txt
python tools/medidas/painel.py $SB/mapa_depois.txt $SB/m.txt $SB/mapa_orig.txt
python tools/medidas/painel.py --confere           # tem que dar 0
```

O painel é refeito a cada lote aplicado ou retirado (`AGENTS.md` §4): é ele
que mostra ao usuário o que o lote mudou GOP a GOP.

Lista nova em `data/` precisa entrar no vetor `listas[]` do `verify`
(`src/reparador.c`, com o tamanho e o laço; teto de 16.384 pulados) — senão os
bits dela aparecem como falsos. É mudança no `src/`: `fm-build` e um `feat:`
próprio.

O `serie` não pode cair; um quadro que recua no `mapa` precisa de explicação
(escape com NAL cortado recua de verdade).

## 5. Registrar

1. `patch:` com o `patches.txt` e a lista de `data/lotes/`, aprovação no
   corpo, e o painel em dia (`--confere` dando 0; `fm-commit`).
2. `docs:` com os números (`fm-relatorio`): a linha do lote no `README.md` §2,
   o `RESULTADOS.md`, os totais do `verify` no `AGENTS.md` §3.
