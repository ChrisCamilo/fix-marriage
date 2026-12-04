---
name: fm-relatorio
description: Medir o estado real do reparo do vídeo e atualizar o README, o docs/RESULTADOS.md e o docs/RASTREIO.md com os números, separando o que foi consertado do que já estava intacto; e relatar ao usuário no chat. Use depois de toda corrida ou lote que mude resultado, ou quando o usuário pedir status, progresso, relatório ou "como está o filme".
---

# Relatório de progresso do fix-marriage

`AGENTS.md` §4 (documentação viva) é a fonte da verdade. Leia antes; esta
skill é o procedimento. **Número que entra é medido hoje, nunca estimado nem
copiado de outro documento.**

## 1. Medir o estado real

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="Caio & Lizandra - Making- Caio-Balu.mp4"; SB=<scratchpad>
wc -l patches.txt
BASE_N=1338 ./reparador.exe "$MP4" index.txt patches.txt verify | tail -3
TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie 0 3444 $SB/f.yuv $SB/m.txt
grep -c ' ok$' $SB/m.txt                     # m.txt: '<quadro> ok|quebrado'
./reparador.exe "$MP4" index.txt patches.txt mapa > $SB/mapa_depois.txt
python tools/escapes/proibidas.py
TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie 0 3444 NUL $SB/serie.txt  # sem gravar ~10 GB
: > $SB/vazio.txt; ./reparador.exe "$MP4" index.txt $SB/vazio.txt mapa > $SB/mapa_orig.txt
python tools/medidas/painel.py $SB/mapa_depois.txt $SB/serie.txt $SB/mapa_orig.txt
python tools/medidas/painel.py --confere     # 0: em dia com o patches.txt e as listas
```

O `painel.py` junta tudo por quadro e por GOP em `output/painel.html` (fora do
git, só números): bom / dados completos / para no meio / sem imagem, o
cabeçalho, os bits líquidos de cada lote (os pares repetidos se anulam), as
propostas pendentes e o que bloqueia cada GOP. Refazer depois de todo lote:
o commit `patch:` não entra com o painel velho (`AGENTS.md` §4).

Para dizer o que um lote mudou, o `mapa` **antes** (sem o lote, numa cópia do
`patches.txt`) contra o **depois**: quantos quadros andam, quantos recuam,
quantos passam da tarja, quantos ganham imagem. Medir por tipo (I, P, B) —
média agregada esconde subgrupo (`AGENTS.md` §3).

O `report` (modo padrão) usa o critério de 2026-09-13: **não serve** para estado
atual. A régua é o `serie` com `TARJA=1`, e "quadro bom" é o que se olhou.

## 2. Comparar com o que está escrito

- topo do `docs/RESULTADOS.md` ("Estado de hoje"): `patches.txt`, quadros bons,
  `serie`, IDRs que decodificam, `verify`, vídeo assistível;
- tabela do `patches.txt` no `README.md` §2: faixa de linhas, quantas, o que
  provam, o arquivo de `data/` do lote;
- as contagens repetidas no `AGENTS.md` §3 (pulados do `verify`, a lista dos
  arquivos de `data/` com o número de cada um).

Toda divergência é corrigida com o número medido e a data da medida.

## 3. Escrever

1. `docs/RESULTADOS.md`: atualizar o topo e acrescentar a seção do dia com a
   tabela **antes | depois** e a linha **"Consertado por reparo: … Já eram
   bons antes: …"** — nunca somar os dois num número só.
2. `README.md`: a linha do lote na tabela do `patches.txt` (o que entrou, onde
   está a lista, o que o `mapa` e o `serie` fizeram).
3. `docs/RASTREIO.md`: uma seção datada por alvo varrido — faixa, k, tempo,
   veredito (`reparado` / `reprovado` / `sem solução` / `INVÁLIDA`).
4. Hipótese descartada vai para o `docs/INVESTIGACOES.md`; armadilha nova,
   para o `docs/ARMADILHAS.md` (e o número 68 muda em todo lugar que o cita).

Commits separados (`fm-commit`): o lote é `patch:`, os números são `docs:`.

## 4. Relatar no chat

Curto, em tabela quando há antes e depois:

- o que mudou, com os números medidos (linhas, `mapa`, `serie`, `verify`);
- **consertado por reparo** contra **já estava intacto**;
- o que segue aberto e o próximo passo que a medida indica;
- os commits feitos, e que o push é do usuário.
