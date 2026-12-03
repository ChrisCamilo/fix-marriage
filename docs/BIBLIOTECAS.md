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
| JM (`ldecod`) | 19.1, com patch | decodificador de referência da norma: juiz e traço por MB | **perdido** — ver abaixo |
| Python | 3.14.5 | as ferramentas de `tools/` | `C:\Python314`, chamado `python` |
| numpy | 2.4.6 | imagens e estatística nas ferramentas | pip do Python acima |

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
  Guarda: `tools/proibidas.py` depois de todo lote.
- **Reordenação sem profundidade declarada:** o SPS não tem
  `bitstream_restriction_flag`, o h264 reaprende o atraso dos B e descarta
  quadros na saída. Quem abre um decodificador por GOP conta o descarte junto;
  o `mapa` usa um para o filme inteiro (armadilha 55). Corrigir POC em qualquer
  lugar muda quais quadros saem (armadilha 57).

## `ffmpeg` / `ffprobe` na linha de comando

Sempre a partir de Annex B montado à mão: `00 00 00 01` + SPS + `00 00 00 01`
+ PPS + `00 00 00 01` + NAL (os SPS/PPS provados estão no README §1;
`tools/reconstroi_faixa.py` tem as constantes).

| opção | por quê |
|---|---|
| `-threads 1` | **sempre** que for comparar pixel ou contar quadro (armadilha 47) |
| `-ec 0 -skip_loop_filter all` | modo limpo: sem ocultação e sem deblocking, o primeiro MB que muda entre duas versões é onde o bit age (armadilha 60). A ocultação ligada mente sobre onde o dano começa |
| `-pix_fmt yuv420p -f rawvideo` | ler a luma do yuv420p; a saída `gray` deu diferenças espúrias |
| `-vsync passthrough` | não duplicar nem descartar quadro na saída de um GOP |
| `-debug pict` | uma linha por slice com a ocultação logo depois — `tools/ocultacao.py` |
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

**Como era montado.** Fonte do JM 19.1, com o `tools/jm_mbinfo.patch`
aplicado (grava, por MB, tipo, modos, CBP, QP e o estado do decodificador
aritmético e dos contextos da tarja no início do MB, sem mudar a
decodificação), compilado com cmake + ninja e o gcc do MSYS2 em dois builds:
`relwithdebinfo` (o `ldecod.exe` em
`bin/ninja/gcc-mingw-16.1/x86_64/relwithdebinfo/`) e um com `ENABLE_TRACING`
(o `trace_dec.txt` que o `tools/anchor/jm_trace.py` lê). Rodava com o `cfg/decoder.cfg` do próprio JM
copiado para a pasta de trabalho.

**Estado: perdido (conferido em 2026-12-03).** O JM morava no scratchpad da
sessão de 2026-09-23 (`%TEMP%\claude\...\7b294410-...\scratchpad\JM`), e a
limpeza de temporários (provavelmente a do Windows) apagou a árvore —
sobraram 3 arquivos, sem fonte, sem `ldecod.exe` e sem `decoder.cfg`. Quem depende dele **não roda
hoje** (conferido importando cada um em 2026-12-03):

- `tools/anchor/sincronia_1773.py`, `sincronia_valida.py` e
  `sincronia_tarja.py` — o caminho está fixo na constante `OLD`;
- `tarja_variante.py` — importa, mas roda o JM pelo `sincronia_tarja.py`;
- `calib_enc.py`, `cauda_lote.py`, `cauda_pb.py` e `ancora_py.py` — nem
  importam: o `calib_enc.py` procura o `juiz_encoder.py` (perdido também) já na
  importação e monta o caminho do JM trocando o id da sessão, e os outros três
  o importam;
- o modo de linha de comando do `cabac_p.py` (usa o `calib_enc.py`);
- qualquer traço novo para o `jm_trace.py`.

Rodam: `cabeca.py`, `gemeos.py`, `f11.py`, `prefixo.py`, `residuo.py`, o
`cabac_p.py` como biblioteca e os `ancora*.c` direto. Os traços já gravados
no repositório (`data/f11/`) seguem valendo — é deles que o `f11.py` lê.

**Para reconstruir:** obter a fonte do JM 19.x do repositório oficial,
aplicar o `tools/jm_mbinfo.patch`, compilar num lugar **durável fora do
`%TEMP%`**, e trocar a constante `OLD` dos `sincronia_*.py` e do `calib_enc.py`
por uma variável de ambiente (no `calib_enc.py`, separar também o
`juiz_encoder.py`, que só o plano 1 usava, para o `cauda_lote.py` e o
`cauda_pb.py` voltarem a importar). Baixar a fonte passa pelo usuário.

## OpenMP nos `ancora*.c`

```bash
gcc -O2 -fopenmp -o <scratch>/ancora4.exe tools/anchor/ancora4.c
```

O executável precisa da `libgomp-1.dll`: rodar com o `C:\msys64\ucrt64\bin`
no PATH, senão ele sai sem mensagem nenhuma. A saída do `ancora2` não é o
formato que o `cauda_lote.py` esperava na primeira versão — conferir o parser
quando trocar de `ancora`.

## Python

- **Sem `python3`** no UCRT64: é o Python do Windows, `python`. Caminho dentro
  de string de `python -c` vai como `C:/...`; o Git Bash só converte `/c/...`
  quando é argumento.
- **Script com `\n` ou aspas não vai em heredoc do bash**: o `\n` vira quebra
  de linha de verdade e o arquivo sai quebrado sem aviso. Escrever o script num
  arquivo (no scratchpad) e rodar (`AGENTS.md` §9).
- `tools/anchor/calib_enc.py` e o modo `juiz` do `cabac_p.py` importam um
  `juiz_encoder.py` que ficou num scratchpad apagado — o plano 1 foi refutado,
  então não há o que rodar; fica registrado para ninguém procurar.

Skills: `fm-ffmpeg`, `fm-jm`, `fm-cabac`, `fm-build`.
