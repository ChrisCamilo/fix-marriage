---
name: fm-jm
description: Usar ou reconstruir o JM 19.1 (ldecod, o decodificador de referência do H.264) no fix-marriage — o patch JM_MBINFO, o build com ENABLE_TRACING, o jm_trace.py, a posição no RBSP adiantada e o que o JM aceita que o FFmpeg não aceita. Use quando precisar do juiz da norma, da sintaxe de cada MB ou do estado do CABAC por MB, ou quando um script do tools/anchor falhar procurando o JM.
---

# O JM no fix-marriage

`docs/BIBLIOTECAS.md` (seção do JM) é a fonte da verdade. Leia antes; esta
skill é o procedimento.

## 1. Estado: perdido

O JM morava num scratchpad apagado (conferido em 2026-12-03). Não rodam hoje
(lista conferida no `docs/BIBLIOTECAS.md`): os três `sincronia_*.py` (constante
`OLD`), o `tarja_variante.py` (roda o JM pelo `sincronia_tarja.py`), e o
`calib_enc.py`, o `cauda_lote.py`, o `cauda_pb.py` e o `ancora_py.py`, que nem
importam — o `calib_enc.py` quer o `juiz_encoder.py` (perdido, plano 1
refutado) já na importação. Os traços em `data/f11/` seguem valendo
(`f11.py`, `gemeos.py`, `cabeca.py`).

Antes de usar: procurar se já foi reconstruído (`docs/BIBLIOTECAS.md`, a
variável de ambiente registrada lá).

## 2. Reconstruir (com o usuário)

**Baixar a fonte passa pelo usuário** — pedir antes, dizendo de onde
(repositório oficial do JM, 19.x) e para onde.

1. Pasta durável **fora do `%TEMP%`** (ex.: `C:\Users\<user>\tools\JM`) —
   nunca o scratchpad (`AGENTS.md` §9).
2. `git apply tools/jm_mbinfo.patch` (grava por MB: tipo, modos, CBP, QP, e o
   estado do aritmético e dos contextos da tarja no início do MB, sem mudar a
   decodificação).
3. Dois builds com cmake + ninja e o gcc do MSYS2: `relwithdebinfo` (o
   `ldecod.exe` em `bin/ninja/gcc-mingw-16.1/x86_64/relwithdebinfo/`), e um
   com `ENABLE_TRACING` (o `trace_dec.txt`).
4. Copiar o `cfg/decoder.cfg` do JM para a pasta de trabalho.
5. Trocar a constante `OLD` dos `sincronia_*.py` e do `calib_enc.py` por uma
   variável de ambiente, e tirar do `calib_enc.py` a importação do
   `juiz_encoder.py` (só o plano 1 a usava) para o `cauda_lote.py` e o
   `cauda_pb.py` voltarem a importar; registrar a pasta e a variável no
   `docs/BIBLIOTECAS.md`.
6. Controle: o GOP 0 (0–12) decodifica sem erro nem aviso; o traço do 4, 6 e
   8 bate com o `cabac_p.py` (como em 2026-09-29).

Commits: `dev:`/`fix:` para os caminhos, `docs:` para o `BIBLIOTECAS.md`.

## 3. Usar

```bash
python tools/anchor/jm_trace.py <trace_dec.txt> [saida.pkl]   # sintaxe de cada MB, por POC
```

- No traço, `mb_skip_flag` (1) é MB **não** pulado; o `mb_type` de P conta os
  intra a partir de 6; o `@` em CABAC é contador de elementos, não bits.
- Posição do `JM_MBINFO`: **no RBSP** (sem os `03`) e ~2 bytes adiantada
  (armadilha 64) — converter pelo índice do RBSP antes de chamar de byte do
  arquivo; como régua relativa (calibrada nos íntegros) vale.

## 4. O que ele prova e o que não

- É **mais permissivo** que o FFmpeg: decodificar até o fim no JM não prova o
  quadro. Prova junto com o FFmpeg (quadro inteiro recodificado: os dois sem
  erro).
- **Recusa o NAL** com escape inválido (`00 00 03` + byte > 3) e para o fluxo —
  sinal de quadro cortado.
- Um B perfeito num trecho liso é suspeito: conferir no JM que ele lê os
  próprios dados (`AGENTS.md` §3).
- O juiz de QP sozinho deixa passar falso (MB sem resíduo não tem
  `mb_qp_delta`): usar junto com a âncora de posição (`CORTE_ALVO`).
