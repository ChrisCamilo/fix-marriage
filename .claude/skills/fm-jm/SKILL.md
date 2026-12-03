---
name: fm-jm
description: Usar, conferir ou remontar o JM 19.1 (ldecod, o decodificador de referência do H.264) no fix-marriage — onde mora (jm.py, JM_DIR), o monta_jm.sh, o confere_jm.py, o JM_MBINFO, o traço do jm_trace.py, a posição no RBSP adiantada e o que o JM aceita que o FFmpeg não aceita. Use quando precisar do juiz da norma, da sintaxe de cada MB ou do estado do CABAC por MB, ou quando um script do tools/anchor disser que não acha o JM.
---

# O JM no fix-marriage

`docs/BIBLIOTECAS.md` (seção do JM) é a fonte da verdade. Leia antes; esta
skill é o procedimento.

## 1. Onde mora

Fora do repositório e do `%TEMP%`: na pasta de `JM_DIR`, ou em `~\tools\jm`.
O caminho mora só no `tools/anchor/jm.py` (`LDEC`, `LDEC_TRACO`, `CFG`); script
novo importa dele e nunca fixa caminho. Na pasta, só `ldecod.exe` (o
`JM_MBINFO`), `ldecod_traco.exe` (o `trace_dec.txt`), `decoder.cfg` e
`PROCEDENCIA.txt`.

Antes de confiar num resultado do JM numa máquina ou sessão nova:

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
python tools/anchor/confere_jm.py $SB/ctl_jm [$SB/anc]   # $SB/anc com o ancora2.exe
```

Tudo `ok` (o GOP 0 sem erro, o traço de `data/f11` idêntico, o `JM_MBINFO`
completo, a tarja pura do 3426 e do 3348); código 1 se algo falhar.

## 2. Remontar (com o usuário)

Quando a pasta sumiu ou o `jm.py` diz que não acha o JM. **Baixar a fonte passa
pelo usuário** — pedir antes, dizendo de onde (o repositório oficial,
`vcgit.hhi.fraunhofer.de/jvet/JM`) e para onde.

```bash
bash tools/monta_jm.sh [destino]       # ~30 s; a pasta de trabalho some no fim
python tools/anchor/confere_jm.py $SB/ctl_jm $SB/anc
```

O script fixa o commit `8b34eee` (o mais novo, e o que gravou os traços),
confere o hash do `image.c`, aplica o `tools/jm_mbinfo.patch` e os três ajustes
só de compilação, e guarda só os quatro arquivos. **Não trocar o commit** sem
rodar o `confere_jm.py` e registrar no `docs/BIBLIOTECAS.md`: os traços de
`data/f11` são a referência. Mudança no patch também vai junto com o controle.

Commits: `fix:`/`feat:` para script, `docs:` para o `BIBLIOTECAS.md`.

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
