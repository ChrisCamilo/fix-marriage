# Bibliotecas e ferramentas externas

O que o projeto usa de fora, a versão medida, como é usado e **o que cada uma
faz de inesperado** — quase tudo aqui já virou armadilha. Medido em
2026-12-03. Ambiente e comandos de instalação: `README.md` §3.

| ferramenta | versão | para quê | onde mora |
|---|---|---|---|
| MSYS2 UCRT64 | — | toolchain e DLLs; **UCRT, não MINGW64** (o `%td`) | `C:\msys64\ucrt64` |
| gcc | 16.1.0 | compila o `reparador.c`, os `ancora*.c` e os testes | MSYS2 |
| libavcodec / libavutil (FFmpeg) | 62.28.101 / 60.26.101 (FFmpeg 8.1.1) | o decodificador do `reparador.c` | MSYS2 |
| `ffmpeg` / `ffprobe` | 8.1.1 | decodificar por fora, imagens, traços de cabeçalho | `C:\msys64\ucrt64\bin` |
| libgomp (OpenMP) | a do gcc | paralelismo dos `ancora*.c` (`-fopenmp`) | MSYS2 |
| pkg-config | — | flags do libavcodec na compilação | MSYS2 |
| cmake / ninja | 4.3.3 / 1.13.2 | compilar o JM | MSYS2 |
| JM (`ldecod`) | 19.1 (commit `8b34eee`), com patch | decodificador de referência da norma: juiz e traço por MB | `~\tools\jm` (ou `JM_DIR`), montado pelo `tools/jm/monta_jm.sh` |
| Python | 3.14.5 | as ferramentas de `tools/` | o do MSYS2 (`C:\msys64\ucrt64\bin\python.exe`): com o PATH exportado, é ele que o `python` acha |
| numpy | 2.4.6 | imagens e estatística nas ferramentas | pacote do MSYS2, do Python acima |

Não há PIL nem matplotlib: imagem para olhar sai como PGM (modo `dump`) ou
PNG pelo `ffmpeg`.

## libavcodec dentro do `reparador.c`

- **`ctx->thread_count = 1`, sempre.** Com threads a ocultação depende do
  escalonamento: o mesmo arquivo decodificado duas vezes deu 12% dos quadros
  iguais (armadilha 47). O paralelismo do projeto é por candidato, com um
  contexto por worker (`PARALELIZACAO.md`).
- **O reparador lê o log.** O callback `meu_log` extrai
  `error while decoding MB %d %d, bytestream %td` (onde o decodificador parou)
  e `concealing %d DC` (quantos MBs ocultou). O primeiro precisa da UCRT para o
  `%td`; o segundo sai em nível **INFO**, que o callback descartava até
  2026-09-18 — o slice que acaba cedo passava como perfeito (armadilha 59).
  Conferir as duas strings no `avcodec-62.dll` depois de atualizar o FFmpeg.
- **`err_recognition` não ajuda:** `AV_EF_EXPLODE | AV_EF_BITSTREAM` aceita o
  slice truncado igual (armadilha 7).
- **O que o FFmpeg não confere:** o bit de alinhamento CABAC do cabeçalho
  (quadro com cabeçalho inválido sai com imagem, armadilha 55), `slice_type`
  SP/SI num perfil que não os tem (RASTREIO, "Frame 17"). Cabeçalho que ele
  recusa não gera erro de MB: sai `no frame!` e nenhuma imagem.
- **O leitor de NAL corta em `00 00 0x` (x < 3).** O resto do NAL é
  ignorado e o quadro pode sair "perfeito" lendo 3 bytes (armadilha 62).
  Guarda: `tools/escapes/proibidas.py` depois de todo lote.
- **Reordenação sem profundidade declarada:** o SPS não tem
  `bitstream_restriction_flag`, o h264 reaprende o atraso dos B e descarta
  quadros na saída. Quem abre um decodificador por GOP conta o descarte junto;
  o `mapa` usa um para o filme inteiro (armadilha 55). Corrigir POC em qualquer
  lugar muda quais quadros saem (armadilha 57).

## `ffmpeg` / `ffprobe` na linha de comando

Sempre a partir de Annex B montado à mão: `00 00 00 01` + SPS + `00 00 00 01`
+ PPS + `00 00 00 01` + NAL (os SPS/PPS provados estão no README §1;
`tools/reconstrucao/reconstroi_faixa.py` tem as constantes).

| opção | por quê |
|---|---|
| `-threads 1` | **sempre** que for comparar pixel ou contar quadro (armadilha 47) |
| `-ec 0 -skip_loop_filter all` | modo limpo: sem ocultação e sem deblocking, o primeiro MB que muda entre duas versões é onde o bit age (armadilha 60). A ocultação ligada mente sobre onde o dano começa |
| `-pix_fmt yuv420p -f rawvideo` | ler a luma do yuv420p; a saída `gray` deu diferenças espúrias |
| `-vsync passthrough` | não duplicar nem descartar quadro na saída de um GOP |
| `-debug pict` | uma linha por slice com a ocultação logo depois — `tools/medidas/ocultacao.py` |
| `-bsf:v trace_headers` | cabeçalho válido pela norma (a 3ª parte da régua de "quadro inteiro", armadilha 55) |
| `ffprobe ... frame=pkt_pos` | quais quadros emitiram imagem |

## JM 19.1 — o decodificador de referência

**Para que serve aqui.** É a norma executável: lê a sintaxe de cada MB (tipo,
modos intra, CBP, `mb_qp_delta`, coeficientes) e serve de juiz onde o FFmpeg é
cego. As tabelas de CABAC dos codificadores do projeto
(`tools/anchor/tabelas_cabac.h`, `ctx_init.json`) e o `cabac_p.py` seguem o
`source/app/ldecod/cabac.c` dele.

**Comportamentos que enganam:**

- é **mais permissivo** que o FFmpeg: decodificar até o fim nele não prova
  nada (RASTREIO, "IDR 1773 no JM");
- **recusa o NAL** com emulação de escape inválida (`00 00 03` seguido de
  byte > 3) e para o fluxo Annex B ali — sinal útil de quadro cortado
  (armadilha 62);
- o `@` do traço em CABAC é contador de elementos de sintaxe, não posição em
  bits;
- a posição que o patch `JM_MBINFO` grava é **no RBSP** (sem os `03`) e ~2
  bytes adiantada (armadilha 64): converter pelo índice do RBSP antes de
  chamar de byte do arquivo.

**Onde mora e como se monta.** Fora do repositório e fora do `%TEMP%`, na
pasta da variável `JM_DIR` ou, sem ela, em `~\tools\jm`. Os scripts acham a
pasta pelo `tools/jm/jm.py`, o único lugar com o caminho. Ficam lá só
quatro arquivos:

| arquivo | o que é |
|---|---|
| `ldecod.exe` | RelWithDebInfo, sem traço: com `JM_MBINFO=<arquivo>` grava uma linha por MB |
| `ldecod_traco.exe` | Release com `ENABLE_TRACING=ON` (`TRACE=1`): grava o `trace_dec.txt` que o `tools/jm/jm_trace.py` lê |
| `decoder.cfg` | o `cfg/decoder.cfg` do JM; os scripts o copiam para a pasta de cada decodificação |
| `PROCEDENCIA.txt` | commit, SHA-256 do patch, ajustes, versão do gcc e SHA-256 de cada arquivo |

```bash
bash tools/jm/monta_jm.sh [destino]      # baixa a fonte oficial: passa pelo usuário
```

O `tools/jm/monta_jm.sh` baixa a fonte oficial (`vcgit.hhi.fraunhofer.de/jvet/JM`)
no commit fixo `8b34eee`, o `master` de 2026-04-13. É o mais novo que existe
(a última tag é a `JM-19.1`, e o `master` só acrescenta a opção de traço no
CMake e a leitura de um SEI novo) e é o mesmo de 2026-09, que gravou os traços
de `data/f11/`. O script confere o hash do `image.c` (`404e268`, o que o patch
registra), aplica o `tools/jm/jm_mbinfo.patch` (grava, por MB, tipo, modos, CBP,
QP e o estado do decodificador aritmético e dos contextos da tarja no início
do MB, sem mudar a decodificação) e compila só o `ldecod`, com cmake + ninja e
o gcc do MSYS2. A pasta de trabalho é apagada no fim.

Três ajustes só de compilação, nenhum muda a decodificação: sem
warnings-as-errors (o gcc 16 acusa avisos no código do JM); o `typedef
intptr_t` do `win32.h` só para MSVC (no MinGW ele conflita); e `-lws2_32`,
porque o JM usa `ntohl`/`ntohs`. Os executáveis dependem só de DLLs do Windows
(CRT, `KERNEL32` e, da `WS2_32`, só essas duas funções de ordem de bytes —
nada de rede). O CMake do JM não baixa nada.

**Controle depois de montar** — `python tools/jm/confere_jm.py
<dir_trabalho> [dir_com_o_ancora2.exe]`, 11 s, código 1 se algo falhar
(2026-12-03, os três passaram):

- o GOP 0 (amostras 0–12, buffer remendado) decodifica os 13 quadros sem
  nenhuma linha de erro ou aviso, e os dois builds dão a mesma imagem;
- o traço das 6 POCs de `data/f11/` (4, 8, 12, 14, 16, 20) bate MB a MB com o
  do JM antigo — 0 diferenças em 8.160 MBs cada;
- a tarja pura recodificada com os contextos do `JM_MBINFO` dá distância 0 no
  3426 e 23 no 3348 (`tools/anchor/tarja_variante.py`, função `pura`), como em
  2026-10-01.

O `ldecod.exe` não sai com o mesmo SHA-256 a cada montagem: a informação de
depuração guarda o caminho da pasta de trabalho. Quem prova a montagem é o
controle, não o hash.

**Histórico.** De 2026-09-23 a 2026-12-03 o JM morou no scratchpad de uma
sessão, e a limpeza de temporários o apagou. A montagem não estava escrita em
lugar nenhum. Nesse intervalo pararam os três `sincronia_*.py`, o
`tarja_variante.py`, o `cauda_lote.py`, o `cauda_pb.py` e o `ancora_py.py`.
Foi remontado em 2026-12-03 pelo `tools/jm/monta_jm.sh`. Só não volta a calibração
do `calib_enc.py` (o `__main__`), que quer o `juiz_encoder.py` do plano 1
refutado, perdido junto.

## OpenMP nos `ancora*.c`

```bash
gcc -O2 -fopenmp -o <scratch>/ancora4.exe tools/anchor/ancora4.c
```

O executável precisa da `libgomp-1.dll`: rodar com o `C:\msys64\ucrt64\bin`
no PATH, senão ele sai sem mensagem nenhuma. A saída do `ancora2` não é o
formato que o `cauda_lote.py` esperava na primeira versão — conferir o parser
quando trocar de `ancora`.

## Python

- **Há dois Pythons, e o PATH decide** (conferido em 2026-12-03). Com o
  `export PATH=/c/msys64/ucrt64/bin:$PATH` de toda sessão, `python` (e
  `python3`) é o do MSYS2: 3.14.5, numpy 2.4.6 — o que roda as ferramentas e
  o `regressao.sh`. Sem o export, é o `C:\Python314`: 3.14.7, numpy 2.5.3.
  Até 2026-12-03 os documentos davam o do Windows com as versões do MSYS2.
  Comparar resultado só entre corridas no mesmo Python.
- Caminho dentro de string de `python -c` vai como `C:/...`; o Git Bash só
  converte `/c/...` quando é argumento.
- **Script com `\n` ou aspas não vai em heredoc do bash**: o `\n` vira quebra
  de linha de verdade e o arquivo sai quebrado sem aviso. Escrever o script num
  arquivo (no scratchpad) e rodar (`AGENTS.md` §9).
- A calibração do `tools/anchor/calib_enc.py` (o `__main__`) importa um
  `juiz_encoder.py` que ficou num scratchpad apagado — o plano 1 foi refutado,
  então não há o que rodar; fica registrado para ninguém procurar. Como
  módulo, o `calib_enc.py` funciona (o buffer, o índice e o JM).

Skills: `fm-ffmpeg`, `fm-jm`, `fm-cabac`, `fm-build`.
