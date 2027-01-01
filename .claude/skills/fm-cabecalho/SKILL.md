---
name: fm-cabecalho
description: Achar e provar bits trocados no cabeçalho de slice do filme (IDR e quadros comuns) pelo que o cabeçalho deveria dizer — molde, ctts, irmãos de GOP e invariantes — sem cair no invariante de dois campos. Use quando um quadro tem cabeçalho inválido ou incoerente (frame_num, POC, slice_type, QP, nal_ref_idc), sai "no frame!", ou para rodar cabecalho_slice.py, molde_idr.py, molde_slice.py ou varre_irmaos.py.
---

# Cabeçalho de slice por prova

`docs/IDRS.md` §4 (o molde) e §11 (as ferramentas), e as armadilhas 57 e 63
são a fonte da verdade. Leia antes; esta skill é o procedimento. Nenhuma destas
ferramentas escreve no `patches.txt`: o que sai é proposta (`fm-lote`).

## 1. O que se sabe sem decodificar

- `slice_type`, `frame_num`, `pic_order_cnt_lsb`: saem do `ctts` (ordem de
  exibição), íntegro; `log2_max_frame_num` e `log2_max_poc_lsb` = 8.
- `first_mb`, `pps_id`, `cabac_init_idc`, deblocking: constantes no filme.
- IDR: 12 campos, 10 constantes — o `molde_idr.py` reproduz o cabeçalho bit a
  bit.
- Irmãos de GOP: P e B de um GOP têm cabeçalhos iguais fora `frame_num`, POC e
  os parâmetros do grupo (QP, n0/n1); os bytes do começo do slice (tarja de
  cima, escapes antes da cena) são gêmeos nos irmãos sãos.
- Os SPS/PPS provados estão no `README.md` §1. **Não mexer no
  `weighted_pred_flag`** (fica 1).

## 2. As ferramentas

```bash
python tools/cabecalho/cabecalho_slice.py [saida.txt]           # inválido ou válido-mas-errado, pelo ctts
python tools/cabecalho/molde_idr.py   "$MP4" index.txt patches.txt
python tools/cabecalho/molde_slice.py "$MP4" index.txt patches.txt <panorama.txt>
python tools/cabecalho/inicio_ctts.py [saida.txt]               # os 31 primeiros bits de P e B, pelo ctts; 0 = nenhum desvio
python tools/cabecalho/cabecalho_chave.py lista [saida.txt]     # n0, n1 e QP pela chave da memória; `controle` e `sorteio` são as provas
python tools/cabecalho/varre_irmaos.py confere                   # os montadores contra o filme
python tools/cabecalho/varre_irmaos.py varre <mapa.txt> <saida.txt>
python tools/cabecalho/cabecalhos.py  "$MP4" index.txt patches.txt [estado_frames.txt]
```

Todas leem o MP4 só para leitura com o `patches.txt` aplicado em memória. Em
código novo: `cabecalho_slice.le_cabecalho(nal)` lê os campos; `f11.buffer()`
dá o buffer remendado e o índice.

## 3. As regras que já custaram caro

- **Quem é IDR se decide pelos quadros seguintes**, não pelo byte NAL — o 1595
  diz IDR sem ser, e 6 "correções" contadas a partir dele tiraram a imagem de
  6 quadros (armadilha 57; `IDRS.md` §3).
- **Invariante de dois campos não diz qual está errado** (armadilha 63):
  "`nal_ref_idc` 0 ⇔ B" consertou o `slice_type` quando o corrompido era o
  `nal_ref_idc` — 26 vezes. Decide um terceiro dado (a cadência de
  `frame_num` dos vizinhos), nunca a ordem de leitura.
- **Solução única**: 1 ou 2 bits, sem empate; empate não entra (o peso da ref0
  do 19 ficou de fora, ambíguo entre três).
- **Medir parse, não emissão**: o `mapa` usa um decodificador para o filme, e
  corrigir POC em qualquer lugar muda quais quadros saem. O MB alcançado não
  pode piorar; quando piora no próprio quadro, olhar a imagem de antes.
- Cabeçalho que o FFmpeg recusa não gera erro de MB (sai `no frame!`); o bit
  de alinhamento CABAC ele não confere (armadilha 55; `docs/BIBLIOTECAS.md`).
- QP errado no cabeçalho se acha pela física da tarja (o 17 e o 19).

## 4. Entrar

Condição do tipo "cabeçalho de slice por coerência" no `AGENTS.md` §3: imagens
dos quadros bons byte a byte iguais com o lote, parse de nenhum quadro pior sem
explicação. Lista: `data/lotes/patches_cabecalho.txt` (ou a do lote); procedimento
`fm-lote`.
