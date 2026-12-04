---
name: fm-cabac
description: Recodificar com CABAC um trecho de sintaxe conhecida (tarja de cima, tarja de baixo, quadro inteiro, gêmeos) e comparar com o arquivo para achar bits trocados no fix-marriage — os ancora*.c com OpenMP, cabeca.py, cauda_lote.py, cauda_pb.py, tarja_variante.py, gemeos.py, f11.py, cabac_p.py e residuo.py. Use quando a sintaxe de um trecho é conhecida e se quer prova bit a bit, ou para rodar qualquer ferramenta de tools/anchor.
---

# Recodificar e comparar

`docs/CABAC.md` (por que não há ressincronização), `docs/CENSO_CABECA.md`,
`docs/planos/fechados/PLANO_ANCORA_CAUDA.md` e `docs/planos/fechados/PLANO_RECODIFICA_F11.md` são a fonte da
verdade. Leia antes; esta skill é o procedimento.

## 1. A ideia, e quando vale

Com o estado do CABAC e a sintaxe conhecidos, o codificador gera os bits
certos sem ler o arquivo: cada bit que difere é bit trocado — **enquanto a
hipótese de sintaxe valer**. Hipótese errada diverge do ponto do erro em diante
(~50% de diferença); bit trocado é uma diferença isolada e o fluxo volta a
casar. Pixel certo não é sintaxe certa (armadilha 61: a coluna 1 do 3348 em
croma modo 2).

| trecho | estado de entrada | ferramenta | lote |
|---|---|---|---|
| tarja de cima (MBs 0–959) | exato, do cabeçalho (QP, `cabac_init_idc`, range 510, low 0) | `tools/anchor/cabeca.py` | `lotes/patches_cabeca*.txt` |
| tarja de baixo de IDR | incógnito: range, contextos da coluna 0 | `ancora.c`/`ancora2.c` via `cauda_lote.py` | `patches_cauda.txt` |
| tarja de baixo com coluna variante | idem, mais o padrão | `ancora3.c`/`ancora4.c` via `tarja_variante.py` | — |
| tarja de skips de P/B | range e estado do contexto do skip | `ancora_pb.c` via `cauda_pb.py` | `patches_cauda_pb.txt` |
| B gêmeos (10 e 12) | exato | `gemeos.py` + `cabac_p.py` | `patches_gemeos.txt` |
| quadro inteiro (frame 11) | exato; sintaxe pela física do fade | `f11.py` + `cabac_p.py` + `residuo.py` | `patches_f11.txt` |

As tabelas (`tabelas_cabac.h`, `ctx_init.json`) e a seleção de contexto seguem
o `cabac.c` do JM 19.1 (`fm-jm`). Os que leem contextos do JM
(`cauda_lote.py`, `cauda_pb.py`, `tarja_variante.py`, `ancora_py.py`) precisam
dele montado e conferido (`fm-jm`). O `tarja_variante.py` importado como
módulo procura os `ancora*.exe` na pasta corrente: apontar `TV.AQ`.

## 2. Rodar

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH             # a libgomp-1.dll
gcc -O2 -fopenmp -o $SB/ancora2.exe tools/anchor/ancora2.c
python tools/anchor/cabeca.py censo <censo.txt> <candidatos.txt> [quadro ...]
python tools/anchor/cabeca.py niveis <censo.txt> <mapa_antes.txt> <mapa_com.txt> <proposta.txt>
python tools/anchor/cauda_lote.py $SB <saida.txt> [IDR ...]
python tools/anchor/cauda_pb.py   $SB <saida.txt> <censo.txt>
python tools/anchor/tarja_variante.py $SB <idr> <fileira> [COLS=a:b] [extra=off:bit,...] [top]
python tools/anchor/gemeos.py censo | proposta <saida.txt>
python tools/anchor/f11.py <sub> ...                # subcomandos no cabeçalho do f11.py
```

Rodam da raiz, com o buffer remendado. O `.exe` dos `ancora*` sem a libgomp no
PATH sai sem mensagem; trocando de `ancora`, conferir o parser da saída no
script que o chama. `tarja_variante.py`: ~4,6 s por padrão sem croma variante,
~30 s com (12 threads).

## 3. Comparar certo

- **No NAL, byte a byte** — no RBSP, um escape trocado desloca tudo depois.
- **Controle primeiro**: o íntegro (ou o irmão) recodificado bate em **0
  bits** (6 → todo pulado; 3426 pela tarja pura; 3348 com a coluna 1).
- **Distância e folga**: a condição de cada tipo está no `AGENTS.md` §3
  (caudas ≤ 3 e ≤ 2, empates apontando os mesmos bits, fechamento em distância
  0 sem violação de escape; cabeça nível A 16+ bits iguais depois da última
  troca, nível B folga ≥ 10, nível I dano uniforme).
- Caudas aleatórias chegam a 6–18 de distância: só distância pequena é dano.
- `python tools/escapes/proibidas.py` com a proposta aplicada numa cópia.

Daí, proposta para o usuário: `fm-lote`.
