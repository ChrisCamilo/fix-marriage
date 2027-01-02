# fix-marriage — recuperação de um vídeo de casamento

Recuperação bit a bit de um vídeo de casamento de 2017 danificado por bit-rot.
O MP4 original nunca é modificado: a correção vive no `patches.txt` (uma linha
`offset bit` por bit trocado), e o vídeo reparado é remontado a partir dos dois.
O repositório é público; o vídeo é material de família e não está aqui.

- **Convenções de trabalho:** [AGENTS.md](AGENTS.md) — leia antes de começar.
- **Estado do reparo e contexto técnico:** este arquivo, a partir daqui.
- **Números medidos:** [docs/RESULTADOS.md](docs/RESULTADOS.md); planos e
  investigações em `docs/`.

Estrutura: na raiz só as duas fontes de verdade, o índice, o binário e os
três documentos de entrada; `src/` (o reparador em C e, em `src/testes/`, os
testes), `tools/` (Python, uma pasta por assunto: cabeçalho, escapes, medidas,
buscas, CABAC, JM, reconstrução, testes), `data/` (registros derivados,
versionados: lotes aplicados, propostas, censos, medidas), `docs/` (com os
planos em `docs/planos/`), `output/` (produtos, fora do versionamento em boa
parte) e `logs/` (fora do versionamento). Detalhe na seção de arquivos abaixo.

Arquivo: 114.275.615 bytes. Falha: bit-rot. `moov` corrompido, `mdat` recuperável.

## 1. Parâmetros resolvidos (não reinvestigar)

**Layout real do arquivo** — a aritmética fecha exata:
```
ftyp 0..24 | moov 24..61188 (size 61164) | uuid XMP 61188..110168 | mdat 110168..fim
```
O `moov.size` correto é **61164** (`0xEEFC`→`0xEEEC`, 1 bit). Se alguma anotação antiga
disser 110144, está errada: aquilo engolia o átomo `uuid` do XMP dentro do `moov`.

**SPS — 4 bits corrigidos:**
```
674d4029965200f0044fcb29010101400000fa40003a9821
```
byte 2 `0x41`→`0x40` · byte 4 `0x92`→`0x96` (log2_max_frame_num 7→8) ·
byte 19 `0x44`→`0x40` · byte 23 `0x29`→`0x21` (nal_hrd fantasma)

**PPS — 2 bits corrigidos:**
```
68eb7352
```
cabeçalho NAL `0xe8`→`0x68` · `redundant_pic_cnt_present_flag` 1→0.
**`weighted_pred_flag` fica em 1.** Eu já o "corrigi" para 0 uma vez e isso matou
todos os frames P (25% do filme) — a métrica agregada escondeu porque os B dominam 3:1.

**Estrutura:** 3445 frames, 1 sample = 1 NAL, 1 slice por frame, CABAC, 4:2:0,
Main 4.1, 1920×1080, 29,97 fps, 114,95 s. Áudio AAC-LC 48 kHz estéreo, 5390 frames.
O `stsz` do áudio (3.770 entradas) e o fim do `stsc` caíram num bloco ruim: os bits provados entraram
no `patches.txt` em 2026-12-30, e 1.831 entradas seguem sem tamanho provado. Os tamanhos se leem no próprio AAC
(`data/medidas/audio_tamanhos.txt`). **76,2 s de som inteiro, 1,3 s em parte
(bordas do dano) e 37,4 s perdidos**, calados pelo `build`
([`AUDIO.md`](docs/AUDIO.md)).
`stsz`, `stco`, `stsc` e `ctts` de vídeo estão **100% íntegros**.
Ordem de exibição confirmada por duas fontes independentes (ctts × POC).

**Parâmetros globais:** mvhd.timescale 90000 · duration 10348816 · mdhd.timescale 30000

## 2. Arquivos que importam

> ### NÃO EXISTE OUTRA CÓPIA DESTE ARQUIVO
> Não há backup, não há mídia original de câmera, não há segunda via com quem
> produziu o vídeo. Este MP4 é tudo o que restou deste registro.
>
> Duas consequências práticas: **não sugerir "procurar outra cópia"** — já está
> descartado; e tratar o original com o cuidado que isso exige, nunca
> modificando e conferindo `sha256sum -c data/original/CHECKSUMS.txt` na dúvida. Não há
> segunda chance se ele for corrompido.

O nome do vídeo tem espaços e `&`, então precisa vir sempre entre aspas na linha
de comando.

**Todo comando se roda a partir da raiz do projeto.** Os caminhos relativos dos
programas contam com isso.

```
raiz/                   só o que todo comando cita, e o que nunca se move
  original.mp4          original intocado — fonte de verdade, nunca modificar
  patches.txt           lista `offset bit` — a outra fonte de verdade; toda
                        mudança nele passa pelo usuário antes
  index.txt             índice `i offset size idr` das 3445 amostras
  reparador.exe         binário compilado (fora do versionamento)
  README.md AGENTS.md CLAUDE.md

  src/                  programa em C
    reparador.c         o reparador, com libavcodec: o `main` e a tabela dos modos.
                        Inclui as partes abaixo, e o comando de compilar é um só
    partes/             decodificador, busca_1bit, varredura, juiz_trinca,
                        trabalhadores (os workers), patches, modos_reparo,
                        modos_busca, modos_medida, borda e modos_saida
    juizes.c juizes.h   a camada de MEDIDAS: só depende dos argumentos, não lê
                        estado do decodificador. É o que dá para testar sozinho
    testes/
      testes_juizes.c   testa as medidas com quadros SINTÉTICOS, sem decodificar
                        nada:
                          gcc -O2 -Isrc -o testes.exe src/testes/testes_juizes.c
                              src/juizes.c -lm && ./testes.exe

  tools/                programas em Python, uma pasta por assunto
    caminhos.py         põe as pastas de tools/ no sys.path (ver abaixo)
    arquivo/            o MP4 como contêiner
      ferramentas.py    gera índice, patches base, e remonta o MP4
      aac_tamanhos.c    lê no AAC o tamanho de cada pacote de áudio (gera
                        data/medidas/audio_tamanhos.txt, que o build usa)
      aac_bordas.c      aproveita o começo limpo dos pacotes de áudio na borda
                        do dano (gera data/medidas/audio_bordas.txt, idem)
      tabelas_audio.py  os bits trocados nas tabelas do áudio (stsc e stsz), com a
                        prova de cada um (gera a lista do patches_audio.txt)
    cabecalho/          o cabeçalho do slice (skill fm-cabecalho)
      cabecalhos.py     erro de frame_num e poc_lsb por prova aritmética
      molde_idr.py      cabeçalho de IDR pelos 10 campos constantes
      molde_slice.py    cabeçalho de quadro comum pelos 15 primeiros bits
      cabecalho_slice.py  acha bits trocados no cabeçalho pelo que ele
                        deveria dizer (gera data/propostas/cabecalho_slice.txt)
      varre_irmaos.py   o que os irmãos de GOP provam no filme inteiro:
                        cabeçalho remontado, bytes gêmeos da tarja, cruzado
                        com o patches.txt e as retiradas (proposta, não patch)
      inicio_ctts.py    os 31 primeiros bits de todo P e B, pelo que o ctts
                        obriga (sai com 0 se nenhum quadro desvia)
      cabecalho_chave.py  n0, n1 e QP de P e B, escolhidos pela chave da
                        memória, pelos irmãos e pela tarja (proposta, não patch)
      tarja_skip.c      quanto custa a tarja de cima sair toda pulada com um
                        cabeçalho (usado pelo de cima)
    escapes/            as sequências 00 00 0x
      escapes.py        conserta o byte 03 de prevenção de emulação
      proibidas.py      as que cortam o NAL (guarda de todo lote: nenhuma
                        criada por patch)
    medidas/            medir o dano e a imagem (skill fm-medida)
      mapa_dano.py      onde o arquivo está danificado, medido em conteúdo
                        conhecido (gera data/medidas/mapa_dano.txt)
      blocos_ruins.py   quais bytes do MP4 estão em bloco danificado (período de
                        48 KB), por quadro
      chave_flash.py    quais bits de um bloco ruim PODEM estar trocados: 16% deles,
                        com 95% das trocas, e a chance de cada um (usa
                        data/medidas/chave_flash.txt e chave_taxa.txt)
      rele_pendrive.py  lê de novo o vídeo no pendrive original, só leitura, e diz
                        se a releitura traz bits certos (ainda não usado nele)
      ocultacao.py      quantos macroblocos o ffmpeg oculta em cada quadro
      predicao_intra.py as predições intra exatas, vetorizadas no quadro
      conferir_dump.py  diz se um despejo do modo `cresce` ainda vale
      painel.py         painel HTML da saúde de cada GOP, IDR e quadro e do que
                        cada lote fez (gera output/painel.html, só números;
                        modelo em painel_modelo.html)
    buscas/             apoio às varreduras do reparador.c (fm-varredura)
      encadeia.py       busca por etapas com o modo `avanco`
      busca_2bits.py    2 bits num quadro: zona do 1º × até onde ele para; retoma
      pares_idr.py      2 bits nos IDRs quebrados, só pela sintaxe; salva e retoma
      pares_pb.py       1 a 3 bits nos P e B quebrados, idem
      prefixo.py        quadros sintéticos para o PREFIXO= do avanco: ~5x
                        mais rápido no fim do GOP
    anchor/             recodificação CABAC (planos 2 e 5, skill fm-cabac):
                        ancora*.c, tabelas_cabac.h, cabac_enc*.py,
                        cauda_lote.py, cauda_pb.py (a tarja); cabac_p.py
                        (CABAC de slice P nos dois sentidos, com
                        ctx_init.json); residuo.py (transformada e
                        quantização 4x4); f11.py (encaixe, leitura, feixe e
                        o NAL corrigido do frame 11: gera o patches_f11.txt);
                        cabeca.py (censo da tarja de cima: gera o
                        censo_cabeca.txt e o patches_cabeca.txt);
                        gemeos.py (os B 10 e 12 pelos gêmeos 6 e 8);
                        ancora4.c + tarja_variante.py (tarja de IDR pelo fim
                        com uma coluna de modo variante, todas varridas);
                        ancora_py.py (entrada do ancora.exe a partir do
                        JM_MBINFO); calib_enc.py (como módulo: buffer
                        remendado, índice e JM)
    jm/                 o decodificador de referência (skill fm-jm)
      monta_jm.sh       remonta o JM (fonte oficial no commit fixo, com o
      jm_mbinfo.patch   patch) em ~/tools/jm
      jm.py             o único lugar que diz onde o JM mora
      confere_jm.py     prova que o JM montado é o mesmo
      jm_trace.py       lê o trace do JM
      sincronia_1773.py sincronia_valida.py sincronia_tarja.py
                        juízes no JM do plano 4: QP, e a fileira 60 como
                        tarja pura no lugar certo
    reconstrucao/       vídeo para assistir, NÃO reparo (fm-reconstrucao)
      remontar.py       preenche os quadros quebrados do vídeo assistível
      reconstroi_faixa.py  completa um IDR quebrado até a tarja pela direção
                        da estrutura
      idr_pcm.py        o IDR reconstruído recodificado em I_PCM, com o GOP
                        decodificado sobre ele (fluxo derivado)
      suaviza_audio.py  prolonga as pontas do som para dentro dos buracos (gera
                        output/audio_suave.m4a e output/reparado_suave.mp4)
    testes/             provas de que nada quebrou (skill fm-build)
      regressao.sh      uma refatoração não mudou nada, modo a modo
                        (referência em data/regression/)
      confere_doc.py    o padrão de documentação das funções
                        (docs/planos/fechados/REFATORACAO.md, seção 4c)
      confere_feixe.py  a busca bloco a bloco do quadro 13 dá as mesmas notas
    lab/                os juízes num vídeo íntegro de outra câmera
                        (docs/LABORATORIO.md); a saída vai para logs/lab/
      mp4idx.py         índice e SPS/PPS de um MP4 qualquer, lidos do moov
      banda_p.py        a banda natural do ritmo nos P íntegros
      banco_par.py      dois bits plantados a uma distância: avanco + borda
      analisa_banco.py  o resumo do banco por distância
      sem_verdade.py    quem o borda elege quando a verdade não está na lista
      banco_2bits.py    a busca de 2 bits nos casos do banco; retoma de onde parou
      guia_idr.c        decodificador de slice I e a busca guiada por imagem
                        (reprovada); com guia_busca.h, guia_ctx.h, guia_idr.py,
                        guia_ajuste.py e guia_teste.py
      juiz_evidencia.c  quanta evidência a sintaxe e os pixels dão contra o lixo
                        por bit lido (com juiz_evidencia.py): o juiz de regras
                        não chega ao limite de Shannon da zona densa
      idr_pares.c       1 e 2 trocas num IDR só pela sintaxe, retomando do
                        estado salvo (111 mil pares/s)
      leitor_pb.c       o mesmo para P e B, 1 a 3 trocas, com os hábitos do
                        codificador (2 a 3 milhões/s em B); com leitor_pb.h,
                        leitor_pb_ctx.h e guia_pb.py
      pares_falhos.c    se os pares e triplas que falham apontam o erro (com
                        pares_falhos.py): em dano denso, não
      imita.py          a cópia do vídeo auxiliar codificada como o filme
      estraga.py        estraga essa cópia como o filme e guarda a resposta
      evidencia_pb.c    quanta evidência a sintaxe e a imagem de P e B dão contra
                        o lixo por bit lido (com evidencia_pb.py)
      evidencia_idr.c   o mesmo em IDR, sem FFmpeg (com o mesmo evidencia_pb.py)
      juiz_pb.py        o juiz por essa evidência, com o limiar fixado na cópia,
                        contra o `borda` em casos de dano plantado
      pixels_pb.py      a mesma evidência em B com os pixels crus, numa rede de
                        convolução em numpy
      feixe.py          a busca bloco a bloco na fileira 54 do quadro 13, com
                        feixe_bloco.c (até 3 trocas por bloco) e monta_p.h
                        (monta o bloco sem o FFmpeg); dá hipóteses, não
                        consertos
      busca_chave.py    a mesma busca só com as trocas que a memória permite e
                        com o juiz de símbolos (simbolos.c, simbolos.h), em
                        fileiras boas com erros plantados e na 54
      zona.py           conserta um P ou B com dano curto no começo: todas as
                        trocas que a memória permite, e o resto limpo prova
                        (com zona.c)
      juiz_idr.py       ensina o juiz de símbolos com os IDRs de começo limpo e
                        calcula se uma busca caberia num IDR quebrado
      juiz_forte.py     uma rede sobre o juiz de símbolos, no quadro 13: separa 30% a
                        mais (campos_rede.h); rede_juiz.h a leva para a busca
      treina_juiz.py    refaz, só com o filme, as redes e os moldes que as duas
                        buscas usam (falsas.c sorteia as leituras erradas)
      busca_idr.py      a busca bloco a bloco num IDR de começo ruim, com a rede
                        de IDR; dá hipóteses, não consertos
      treina_idr.py     refaz essa rede (com atividade.c, que diz pelos quadros
                        seguintes onde a cena tem desenho)

  docs/                 os documentos que crescem (mapa na seção 4)
    planos/             os planos e a refatoração

  data/                 registros derivados, versionados; cada arquivo traz no
                        topo como foi gerado
    original/
      CHECKSUMS.txt     SHA-256 do original, para detectar novo bit-rot nele
    lotes/              o que JÁ ENTROU no patches.txt, linha a linha, um
                        arquivo por lote -- as 17 listas que o verify pula:
                        deterministicos.txt, patches_cabecalho.txt,
                        patches_cauda.txt, patches_cauda_pb.txt,
                        patches_f11.txt, patches_cabeca.txt e os
                        patches_cabeca_{b,f15,fis,gop29,gop58}.txt,
                        patches_gemeos.txt, patches_irmaos.txt,
                        patches_fecho.txt, patches_audio.txt,
                        patches_ctts.txt,
                        patches_cabecalho_chave.txt; e o
                        cauda_auditoria.txt (as 32 caudas que saíram)
    hipoteses/          as melhores leituras que não são prova, guardadas para
                        retomar: fileira54_quadro13.txt, as 79 trocas da
                        fileira 54 do quadro 13, e idr2304.txt, as 178 do
                        começo do IDR 2304 (92 fortes). NÃO são patches
    propostas/          candidatos -- NÃO são patches, cada um traz sua
                        condição de promoção escrita: cabecalho_slice.txt,
                        candidatos_f13.txt, candidatos_f19.txt,
                        candidatos_idr3047.txt, patches_cabeca_proposta.txt
                        (o nível B do censo da cabeça, de fora)
    censos/             a saída inteira dos censos da tarja (cabeça, cauda de
                        IDR, cauda de P/B), de onde os lotes saíram
    medidas/            mapa_dano.txt alvos.txt alvos_ocultos.txt
                        audio_tamanhos.txt audio_bordas.txt
                        chave_flash.txt chave_taxa.txt
    f11/                sintaxe dos quadros P do fade (trace do JM), as
                        hipóteses e a janela de busca do frame 11 -- a
                        sintaxe de onde sai o patches_f11.txt
                        (python tools/anchor/f11.py nal)
    reconstrucao/
      remontados.txt    os quadros sintetizados do vídeo assistível
    regression/         hash de referência da saída de cada modo (SHA-256
                        cortado em 16 dígitos), para o regressao.sh; e o
                        feixe.txt, do confere_feixe.py

  output/               produtos: novos_*.txt, vídeo remontado, ver_final.html
  logs/                 saída de corrida — fora do versionamento
```

**Script que importa de outra pasta de `tools/`** começa por esta linha, que
acha o `tools/caminhos.py` a partir do próprio arquivo e funciona de qualquer
diretório:

```python
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); import caminhos
```

Depois dela, `import jm`, `import cabac_p` etc. funcionam de onde estiverem, e
`caminhos.RAIZ` / `caminhos.TOOLS` dão a raiz do projeto e a pasta `tools/`.
Script novo vai para a pasta do seu assunto; pasta nova só para assunto novo.

**Por que as duas fontes de verdade ficam na raiz:** elas são citadas em toda
linha de comando e em todo documento, e o MP4 tem 114 MB. Movê-las não arruma
nada e multiplica a chance de um comando errado tocar no original.

O projeto é um repositório git **público, com um remoto só**, criado pelo usuário
em 2026-09-18: `git@github.com:ChrisCamilo/fix-marriage.git`. O vídeo é material
pessoal de família: ele, o som, fotos de pessoas e os nomes do casal nunca entram
num commit (`AGENTS.md` §1). Nunca criar outro remoto nem publicar em outro
lugar. **O push é sempre do usuário** — o agente faz os commits e nunca roda
`git push`. O `.mp4` e o binário compilado
ficam fora do versionamento (ver `.gitignore`); a integridade do original é
conferida com `sha256sum -c data/original/CHECKSUMS.txt`.

**Composição do `patches.txt` — 10.673 linhas:**

| faixa | quantas | o que é |
|---|---|---|
| 1–1338 | 1.338 | base determinística (prefixos de NAL e cabeçalhos). Reconferido: regerar com `base` reproduz os mesmos 1338 byte a byte |
| 1339–1790 | 452 | destas, **440** também estão em `data/lotes/deterministicos.txt`. Saíram em 2026-09-18 a `77528965 2` (reparo antigo do 2361) e a `114260576 3` (reparo antigo do 3442, que era o próprio defeito); em 2026-09-30 a `2993169 2` (determinística do 63: o `molde_slice` fez o `slice_type` B para casar com o `nal_ref_idc` corrompido) e em 2026-10-01 mais 25 do mesmo erro (e mais 10 em 2026-12-30, pelo `ctts`; armadilha 63, `data/lotes/patches_irmaos.txt`), e em 2026-12-23 outras 2, a `92620186 2` e a `107893999 2`; em 2026-09-29 a `147444 0` (determinística, frame 10) e a `150538 0` (reparo do 12) — as duas trocavam o escape `03` do byte 13 do NAL por `02`, o ffmpeg cortava o NAL e o B virava interpolação (armadilha 62; `data/lotes/patches_gemeos.txt`) |
| | **11** | os reparos reais, que é o que o `verify` testa com `BASE_N=1338` — hoje todos "insuficientes" pelo critério de ocultação |
| | 1 | a linha 1378, `77528961 0` — o `frame_num` do reparo antigo do 2361, que ficou. Reclassificada como cabeçalho: está em `data/lotes/patches_cabecalho.txt` (por isso ele tem 783 linhas, não 782; e mais 8 desde 2026-09-29, os cabeçalhos do 14 e do 15 e o QP do 17 e do 19: 791; e mais 9 em 2026-09-30, os do GOP 29, e 12 do GOP 58: 812; os cabeçalhos do lote dos irmãos estão em `data/lotes/patches_irmaos.txt`) e o `verify` a pula |
| 1791–2572 | 782 | **cabeçalhos de slice** consertados por coerência (2026-09-18), 570 quadros — linha a linha em `data/lotes/patches_cabecalho.txt`, que o `verify` também pula. Provam o cabeçalho; não trazem imagem nova (o dano segue no corpo). As imagens dos 167 quadros bons foram conferidas byte a byte antes de entrar |
| 2573 | 1 | `77496469 0` — o `00 00 02` proibido do 2360 restaurado para `03` (armadilha 27, revista); também em `data/lotes/deterministicos.txt` |
| 2574–2606 | 33 | **caudas de IDR** provadas pela tarja recodificada com CABAC (2026-09-24), 13 IDRs, todas com encaixe desde as fileiras 63–65 — linha a linha em `data/lotes/patches_cauda.txt`, que o `verify` também pula. Provam os bits do fim do NAL; o dano do meio continua. Entraram 65; as 32 de encaixe nas fileiras 66–67 saíram em 2026-09-25 (sintaxe variante na tarja, armadilha 61; `data/lotes/cauda_auditoria.txt`). `mapa` idêntico nas duas mudanças. Ver `docs/planos/fechados/PLANO_ANCORA_CAUDA.md` |
| 2607–2914 | 308 | **caudas de P/B** provadas pela tarja de skips recodificada (2026-09-24), hoje 234 quadros — linha a linha em `data/lotes/patches_cauda_pb.txt`, que o `verify` também pula. Nível A (dist 0–1): 189 quadros, 196 bits; nível B (dist 2): 136 quadros, 279 bits, na entrada. Em 2026-12-31 saíram 167 linhas de 102 quadros: a chave da memória mostrou que a leitura escolhida ali era outra (`docs/RASTREIO.md`). `mapa` muda só no 2189 (erro do MB 7356 para o 7358, quadro que já era lixo antes da tarja) |
| 2915–3787 | 873 | **o frame 11 recodificado inteiro** (plano 5, 2026-09-28): a sintaxe do quadro reconstruída pela física do fade e recodificada com CABAC; 818 bits no slice, 55 no enchimento, 3,87% uniforme; o NAL corrigido fecha no tamanho exato — linha a linha em `data/lotes/patches_f11.txt`, que o `verify` também pula (só as 873 juntas fecham o quadro). `mapa` muda só no 11 (MB 1 → 8.160 inteiro); `serie` do filme de 163 para **165** (o 11 e o 12). Ver `docs/planos/fechados/PLANO_RECODIFICA_F11.md` |
| 3788–4730 | 943 | **a tarja de cima recodificada** (censo da cabeça, 2026-09-28): os 960 MBs das fileiras 0–7 recodificados com CABAC a partir do estado exato do começo do slice e comparados com o arquivo byte a byte no NAL; 232 quadros — nível A, 197 P/B com 243 bits (distância 1–3, 16+ bits iguais depois da última troca), e nível I, 35 IDRs com 700 bits (dano uniforme de 1,5–6,6%). Linha a linha em `data/lotes/patches_cabeca.txt`, que o `verify` também pula. `mapa` muda só nesses 232, todos para a frente (184 passam da tarja, 45 avançam; parados na tarja de cima: 789 → 602; os 3 que pareciam fechar — 263, 1638, 2459 — eram o NAL cortado num `00 00 02` logo depois da janela, corrigido em 2026-09-29, linhas 5314–5320); `serie` igual (165). O nível B (362 quadros) ficou de fora. Ver `docs/CENSO_CABECA.md` |
| 4731–5136 | 406 | **os B 10 e 12 recodificados pelos gêmeos** (2026-09-29): o 10 todo pulado como o 6 (81 bits, 3,9%), o 12 com a sintaxe do 8 (325 bits nos 1.135 bytes de dados, 3,6%; enchimento limpo); os dois NALs fecham no tamanho exato e o JM decodifica o GOP 0 do 0 ao 12 sem erro nem aviso. Linha a linha em `data/lotes/patches_gemeos.txt`, que o `verify` também pula. `mapa`, `panorama` e `serie` idênticos — a imagem já era a interpolação, agora vem dos dados. Ver `tools/anchor/gemeos.py` |
| 5137–5143 | 7 | **escapes restaurados** (2026-09-29): o `03` onde um `00 00 02` (59, 263, 407, 1610, 1638, 2459) ou `00 00 01` (2971, criado pela linha 4.806 do lote da cabeça) cortava o NAL — o quadro parecia inteiro no `mapa` sem ler os dados. Com o escape, os 6 falsos inteiros param no dano real (MB 805–1.278) e o 2971 vai de 960 a 998; `serie` igual. Também em `data/lotes/deterministicos.txt`. Guarda: `tools/escapes/proibidas.py` (armadilha 62) |
| 5144–5468 | 325 | **nível B da tarja de cima** (2026-09-29): 163 quadros, distância 1–3 com folga ≥ 10 bits depois da última troca — calibrado nos 26 quadros de controle com evento real na cabeça, onde nenhuma rajada verdadeira passa como troca com essa folga. Linha a linha em `data/lotes/patches_cabeca_b.txt`, que o `verify` também pula. `mapa`: os 163 andam (121 passam da tarja); `serie` igual |
| 5469–5519 | 51 | **escapes `00 00 02` → `00 00 03`** em 49 quadros (2026-09-29, `tools/escapes/proibidas.py`): nos quadros bons há 705 escapes contra 2 casos da alternativa de 1 bit (byte de 1 bit zerado antes de um `02`), ~350:1. Ficaram fora os 10 `00 00 00` (voltar custa 2 bits; a alternativa de 1 bit é ~3× mais provável) e o 3444 (legítimo). O `mapa` não julga: o corte dava avanço falso, e 5 quadros recuam para o dano real. Também em `data/lotes/deterministicos.txt` |
| 5520–5525 | 6 | **cabeçalhos do 14 e do 15** (2026-09-29): o 14 com 4 bits pelo molde dos B do GOP 0 (4, 6, 8, 10, 12 e 16 idênticos fora `frame_num`/POC; fica QP 18 como os irmãos, tarja de cima com distância 0); o 15 com a solução A das duas de 2 bits (pesos na progressão do fade; a B dava deslocamento +125). Também em `data/lotes/patches_cabecalho.txt`. `mapa`: o 14 de sem imagem ao MB 896, o 15 ao MB 1 — os corpos estão na zona densa |
| 5526–5573 | 48 | **a tarja de cima do frame 15 com o MB 0 pela física** (2026-09-29): pelos pesos do cabeçalho, o MB 0 é inter da ref0 (o 13, tarja 16 → 17) com resíduo −1 na luma e −1 no Cr; os MBs 1–959, I16x16 DC. Das 45 variantes testadas, a prevista bate em 1,8% (48 de 2.696 bits, uniforme) e a segunda fica em 18%. Linha a linha em `data/lotes/patches_cabeca_f15.txt`, que o `verify` também pula. `mapa`: o 15 vai do MB 1 ao 965; `serie` igual |
| 5574–5702 | 129 | **o QP e a tarja de cima do 17 e do 19** (2026-09-29): o QP do cabeçalho estava errado (17: bit 164, 15 → 11; 19: bit 159, 14 → 12), achado pela física da tarja depois de corrigir o critério do censo; com ele, a tarja bate em 59 de 2.760 bits (17) e 68 de 2.704 (19). O QP em `data/lotes/patches_cabecalho.txt`, as 127 trocas da cabeça em `data/lotes/patches_cabeca_fis.txt` (o `verify` pula as duas). O peso da ref0 do 19 tem 1 bit errado, ambíguo entre três — não entrou. `mapa`: 17 de 9 a 1.151, 19 de 1 a 1.080; `serie` igual |
| 5703–5724 | 22 | **cabeçalhos e tarja de cima do GOP 29** (2026-09-30; o IDR 29 segue quebrado, o GOP inteiro depende dele): o QP do 30 (+8 → −8, como os P irmãos; a tarja pulada bate em 56 de 56 bits) e 1 bit da tarja dele; 3 bits da tarja do 54 que o separam dos P irmãos 38/42/46/50 (bytes idênticos); o cabeçalho do 47 (POC 48 → 34, que duplicava o do P 50, e `n1`) e o do 49 (inválido; QP −5 ou −6 ambíguo, ficou −5, 2 trocas a menos) pelo molde dos B irmãos; e 1–2 bits da tarja dos B 35, 37, 48, 49, 55 e 57, que paravam **dentro** da tarja pulada (nível C do censo). O cabeçalho em `data/lotes/patches_cabecalho.txt`, a tarja em `data/lotes/patches_cabeca_gop29.txt` (o `verify` pula as duas). `mapa`: 30 1 → 1.184, 35 276 → 1.003, 37 542 → 891, 48 e 49 sem imagem → 862 e 985, 54 1 → 990, 55 792 → 997, 57 600 → 987; o 437 e o 438 (quebrados, 159 e 980) deixam de sair — o ffmpeg aprende a profundidade de reordenação dos B mais tarde sem o POC errado do 47; `serie` igual. Fica de fora o QP do B 39 (+6 contra −6 dos irmãos, 1 bit): com ele o quadro para antes |
| 5725–5751 | 27 | **cabeçalhos e tarja de cima do GOP 58** (2026-09-30; o IDR 58 segue quebrado): o 63 era o P de referência com o `nal_ref_idc` corrompido — saiu a linha 1.474 (`2993169 2`, que o fazia B), entrou o `nal_ref_idc` e o QP −6, o único que casa com a tarja, + 2 bits dela; o 79, o 80 e o 83 pelo molde dos irmãos (o 83 tinha `frame_num` 68); a tarja pulada dos B 62, 76 e 84; o escape `03` antes da cena no 72 (`07`), 76 (`41`) e 84 (`43`); e o 1º byte depois do escape no 74 (`41` → `01`, como os irmãos 68–73). O cabeçalho em `data/lotes/patches_cabecalho.txt`, a tarja em `data/lotes/patches_cabeca_gop58.txt`. `mapa`: 62 731 → 996, 63 sem imagem → 991, 72 935 → 988, 74 848 → 1.107, 76 82 → 1.102, 79 17 → 992, 80 sem imagem → 1.024, 84 79 → 990; nada muda fora do GOP; `serie` igual |
| 5752–6412 | 661 | **o que os irmãos de GOP provam, no filme inteiro** (2026-10-01, `tools/cabecalho/varre_irmaos.py`, níveis A e B): **A** — bytes gêmeos do começo do slice (tarja de cima e o escape antes da cena) diferentes de todos os irmãos sãos do mesmo grupo (mesmo tipo, tamanho de cabeçalho, QP, n0/n1); **B** — cabeçalho inválido ou incoerente remontado pelos campos esperados (montador conferido em 3.076 cabeçalhos), sem empate. Saíram 25 determinísticas do `slice_type` que casavam com o `nal_ref_idc` corrompido (armadilha 63). `mapa`: 305 quadros andam, nenhum recua — 186 passam a tarja, 102 que não tinham imagem passam a sair; `serie` 165 igual; nenhuma sequência proibida criada. Fica fora o nível C (41 cabeçalhos com empate) e os 147 em que a correção não muda nada. Eram 675 linhas; 4, do 3208 e do 3213, saíram em 2026-12-23, e mais 10 em 2026-12-30 (o lote do `ctts`, abaixo). Linha a linha em `data/lotes/patches_irmaos.txt` |
| 6413–6414 | 2 | **a tarja do P 137** (GOP 128, 2026-10-01): os 2 bits que o separam do irmão 141 (mesmo QP e n0; bytes idênticos até a cena) — o censo da cabeça aponta os mesmos. A varredura dos irmãos não o pegava (exige 2 irmãos sãos). `mapa`: 137 de 97 a 970, nada mais muda; `serie` igual. Também em `data/lotes/patches_irmaos.txt` |
| 6415 | 1 | **o `21` → `01` do fim do IDR 1773** (2026-10-01): o 2º byte da violação de escape `00 00 03 21` (o `02` → `03` já estava). Das 23 trocas de 1 bit que desfazem a violação, só esta fecha a fileira 67 da tarja recodificada em distância 0 (as outras deixam 3–4) e é a melhor desde a 66. Tinha saído em 2026-09-25 com o lote da cauda; volta com a prova nova. Não muda imagem (o 1773 quebra no byte ~32.721, MB 6.940). Também em `data/lotes/deterministicos.txt` |
| 6416 | 1 | **o quadro 336 lido até o fim** (2026-12-23, `11948030 2`): a única troca que fecha entre as 116,7 milhões de trocas de 1 bit possíveis nos 2.265 P e B quebrados. `mapa`: só o 336 muda (MB 1.033 → 8.160); `serie` 165 igual. A imagem segue ruim: o IDR 323 e o P 335 estão quebrados. Também em `data/lotes/patches_fecho.txt` |
| 6417–6418 | 2 | **o fim do quadro 1295** (2026-12-23, `43634690 0` e `1`): o último byte passa de `83` para `80`, porque a norma só admite zeros depois do bit de parada; 981 de 981 P e B lidos inteiros são assim. Só os 3 últimos bytes dele caem em bloco danificado. `mapa` idêntico, `serie` 165 igual, e a imagem não muda. Também em `data/lotes/deterministicos.txt` |
| 6419–6429 | 11 | **os cabeçalhos do 3207, do 3213 e do 2777** (2026-12-23), com a saída de 6 linhas erradas. O 3207 e o 2777 são B que uma determinística lia como P (armadilha 63); o 3207, contado como referência, adiantou em 1 o `frame_num` esperado dos seguintes, e a varredura errou o 3208 e o 3213. No 3208 bastou a retirada. `mapa`: 3207 de 100 a 855, 2777 de 350 a 394, nada mais muda; `serie` 165 igual; nenhuma imagem nova. Também em `data/lotes/patches_irmaos.txt` |
| 6430–10409 | 3.980 | **as tabelas do áudio no `moov`** (2026-12-30, `tools/arquivo/tabelas_audio.py`), todas no bloco ruim de 36.864 a 53.248: 293 do `stsc` remontado inteiro (248 entradas, fecha no byte exato), 5 do cabeçalho do `stsz`, 2.702 de tamanhos lidos no próprio AAC, 6 pela soma exata do chunk e 974 zeros obrigatórios pela norma. Controle na parte limpa: 1.129 de 1.129 tamanhos e 1.692 de 1.692 bytes do `stsc`. `mapa` idêntico, `serie` 165 igual, `reparado.mp4` idêntico: **não muda som nem imagem**. Também em `data/lotes/patches_audio.txt` |
| 10410–10612 | 203 | **o começo do cabeçalho de P e B pelo `ctts`** (2026-12-30, `tools/cabecalho/inicio_ctts.py`), 116 quadros, com a saída de 20 linhas erradas (10 determinísticas do `slice_type`, armadilha 63, e 10 do lote dos irmãos). A ordem de exibição, em bytes limpos, fixa o tipo, o `frame_num` e o POC, e com eles os 31 primeiros bits do NAL; uma linha passa disso, a `53276505 6` do 1613, pelo irmão 1614. Controle: 981 de 981 P e B inteiros iguais ao previsto. `mapa`: 22 quadros andam, 6 já quebrados recuam, inteiros 988 → 990; `serie` 165, saída idêntica; **nenhuma imagem boa nova**. Também em `data/lotes/patches_ctts.txt` |
| 10613–10620 | 8 | **o quadro 2792 lido até o fim** (2026-12-31, `tools/lab/zona.py`): a única combinação que fecha entre as 67,6 milhões de até 9 trocas nos bits que a memória pode ter trocado. `mapa`: só o 2792 muda (MB 965 → 8.160), inteiros 990 → 991; `serie` 165 igual. A imagem segue ruim: o IDR 2786 está quebrado. Também em `data/lotes/patches_fecho.txt` |
| 10621–10673 | 53 | **o resto do cabeçalho de 28 P e B pela chave da memória** (2027-01-01, `tools/cabecalho/cabecalho_chave.py`): o n0, o n1 e o QP, com todas as trocas em bit suspeito, 7 bits de folga para o segundo colocado e a tarja de cima pulada. Controle: 376 certos de 377 acusados em 1.680 quadros sãos com dano plantado, nenhum são acusado. `mapa`: 11 avançam (5 que não tinham imagem passam a sair), 10 não mudam e 7 já quebrados recuam, porque eram lidos com o QP errado; inteiros 991 igual; `serie` 165 igual; **nenhuma imagem boa nova**. Também em `data/lotes/patches_cabecalho_chave.txt` |

**18 pares de linhas duplicadas** se cancelam de propósito (XOR duas vezes é
identidade), desfazendo reparos que foram aceitos por engano. Conferido par a
par: remover qualquer um deles piora o filme. Não "limpar" duplicata sem medir.

O `patches.txt` **não** é append-only, mas **toda mudança nele passa pelo
usuário antes**.

## 3. Comandos

Ambiente: **Windows com MSYS2 UCRT64** (não é Linux, não há `apt-get`). Toda
sessão começa exportando o PATH, senão o `gcc`, o `pkg-config` e as DLLs do
ffmpeg não são encontrados:

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="original.mp4"
```

Toolchain já instalado e validado: **gcc 16.1.0**, **ffmpeg 8.1.1 /
libavcodec 62**. Se precisar reinstalar, no shell UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-ffmpeg mingw-w64-ucrt-x86_64-pkgconf
```

O Python que roda as ferramentas é o do MSYS2 (3.14.5, com numpy): com o PATH
acima exportado, `python` acha ele antes do `C:\Python314` do Windows (3.14.7),
que só vale sem o export. Detalhes em `docs/BIBLIOTECAS.md`.

```bash
gcc -O2 -o reparador.exe src/reparador.c src/juizes.c $(pkg-config --cflags --libs libavcodec libavutil)

python tools/arquivo/ferramentas.py base  "$MP4" patches.txt   # só na 1a vez; hoje aborta (ver abaixo)
python tools/arquivo/ferramentas.py index "$MP4" index.txt patches.txt

./reparador.exe "$MP4" index.txt patches.txt repair 0 500 4096
BASE_N=1338 ./reparador.exe "$MP4" index.txt patches.txt verify
python tools/arquivo/ferramentas.py build "$MP4" patches.txt output/reparado.mp4
```

`patches.txt` é carregado inteiro na inicialização: o processo é retomável,
idempotente (pula frames já bons) e incremental por faixa.

Os 26 modos do reparador e as variáveis de ambiente: [`docs/MODOS.md`](docs/MODOS.md).

**Vídeo assistível** — o `serie` extrai cada trecho com o critério rigoroso e o
`remontar.py` preenche o que ele recusa pela média dos vizinhos de exibição,
registrando cada quadro inventado em `data/reconstrucao/remontados.txt`. O `remontar.py`
**anexa** a esse registro: para remontar o filme todo, apagar o arquivo antes.
Os YUVs são imagens da família — fora do git (`output/` ou o scratchpad).

```bash
rm -f data/reconstrucao/remontados.txt
for tr in "0 12" "2333 2361" "3319 3444"; do set -- $tr
  TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie $1 $2 $SB/f_$1.yuv $SB/m_$1.txt
  python tools/reconstrucao/remontar.py $SB/f_$1.yuv $SB/m_$1.txt "$MP4" index.txt patches.txt $SB/r_$1.yuv
done
```

**O modo `base` recusa sobrescrever um `patches.txt` existente.** Ele abria a
saída com `"w"` e truncava, então rodar a linha acima apagaria os reparos reais.
Para regerar do zero, mova o arquivo atual para outro nome antes.

**Por que UCRT64 e não MINGW64:** o `src/reparador.c` localiza o byte corrompido
lendo as mensagens de erro do decoder, e o ffmpeg emite o resto do bytestream
com `%td`. A UCRT interpreta `%td`; a msvcrt antiga do MINGW64 não, e a
heurística falharia **em silêncio**, caindo na busca binária — muito mais lenta,
sem nenhum aviso. Conferido no `avcodec-62.dll`: as duas strings que o reparador
consome (`error while decoding MB %d %d, bytestream %td` e `concealing %d DC`)
continuam presentes no ffmpeg 8.1.1.

## 4. Onde está o resto

Este arquivo guarda só o que se lê no começo de toda sessão: parâmetros
resolvidos, arquivos e comandos. O que cresce fica separado:

| arquivo | o que tem |
|---|---|
| [`RESULTADOS.md`](docs/RESULTADOS.md) | números medidos: quantos frames, quantos segundos, o que os reparos renderam |
| [`FLUXOGRAMAS.md`](docs/FLUXOGRAMAS.md) | **o conserto em desenhos**: o caminho de um bit, a busca, o juiz e os conceitos de IA, com exemplos |
| [`CRITERIOS.md`](docs/CRITERIOS.md) | **como julgar um candidato** — a imagem manda, a tarja é subordinada |
| [`ARMADILHAS.md`](docs/ARMADILHAS.md) | **70 maneiras de medir errado** que já produziram conclusão falsa aqui |
| [`CABAC.md`](docs/CABAC.md) | **por que não existe ressincronização dentro do slice**, e o que dá para explorar |
| [`INVESTIGACOES.md`](docs/INVESTIGACOES.md) | hipóteses testadas, o que foi resolvido e o que segue aberto |
| [`IDRS.md`](docs/IDRS.md) | **tudo sobre os quadros-chave** — censo, molde do cabecalho, o que ja foi tentado |
| [`LABORATORIO.md`](docs/LABORATORIO.md) | **os juízes num vídeo íntegro de outra câmera**: banda do ritmo em P, banco de dois erros perto, tempo (C, Rust ou o desenho) |
| [`RASTREIO.md`](docs/RASTREIO.md) | **toda varredura já feita**, por alvo — consultar antes de disparar qualquer corrida |
| [`AUDIO.md`](docs/AUDIO.md) | **tudo sobre o som**: o que voltou, o que está perdido, como refazer, o que já foi testado |
| [`ALVOS.md`](docs/ALVOS.md) | mapa dos alvos: em que macrobloco cada quadro para, medido pelo modo `mapa` |
| [`PREFIXOS.md`](docs/PREFIXOS.md) | registro de um erro: os 702 prefixos AVCC "corrompidos" já estavam consertados no `patches.txt` |
| [`MELHORIAS.md`](docs/MELHORIAS.md) | o que foi feito, o que falta e o que foi descartado no `reparador.c` |
| [`PARALELIZACAO.md`](docs/PARALELIZACAO.md) | por que `thread_count` fica em 1 e como a varredura paralela preserva determinismo |
| [`MODOS.md`](docs/MODOS.md) | **os 26 modos do `reparador.c`** e as variáveis de ambiente: o que cada um responde, quem grava |
| [`BIBLIOTECAS.md`](docs/BIBLIOTECAS.md) | **o que vem de fora** — FFmpeg, JM, gcc/OpenMP, Python — com versão e o comportamento que engana; como remontar o JM |
| [`REFATORACAO.md`](docs/planos/fechados/REFATORACAO.md) | **plano de refatoração do `reparador.c`** — o que separar, o que unificar e por que quicksort não se aplica |
| [`CENSO_CABECA.md`](docs/CENSO_CABECA.md) | a tarja de cima recodificada com CABAC: o censo e os lotes que entraram |
| [`PLANO_JUIZ_ENCODER.md`](docs/planos/fechados/PLANO_JUIZ_ENCODER.md) | plano 1 — juiz de escolha ótima do encoder (refutado) |
| [`PLANO_ANCORA_CAUDA.md`](docs/planos/fechados/PLANO_ANCORA_CAUDA.md) | plano 2 — a tarja de baixo recodificada: as caudas de IDR e de P/B |
| [`PLANO_SUBSTITUICAO_REFERENCIA.md`](docs/planos/fechados/PLANO_SUBSTITUICAO_REFERENCIA.md) | plano 3 — reconstrução visual para assistir (não é reparo); amostra do 1773 |
| [`PLANO_ESCAPES_1773.md`](docs/planos/fechados/PLANO_ESCAPES_1773.md) | plano 4 — o IDR 1773: escapes, a frente no MB 6.940, buscas locais |
| [`PLANO_RECODIFICA_F11.md`](docs/planos/fechados/PLANO_RECODIFICA_F11.md) | plano 5 — o frame 11 recodificado inteiro pela física do fade |
| [`PLANO_JUIZ_RITMO.md`](docs/planos/fechados/PLANO_JUIZ_RITMO.md) | o juiz de ritmo do `borda`: bytes por MB contra o irmão íntegro que acompanha (armadilha 69); fases 0 a 3 feitas |
| [`PLANO_JUIZ_IDR.md`](docs/planos/PLANO_JUIZ_IDR.md) | **aberto** — o juiz de borda em quadro I, com as réguas de consumo |
| [`PLANO_DANO_DENSO_LAB.md`](docs/planos/fechados/PLANO_DANO_DENSO_LAB.md) | dano denso simulado no vídeo auxiliar: a busca não alcança, e o juiz ordena melhor só com erros a 100 bits ou mais, em P, B e IDR |

Os planos ficam em `docs/planos/`: na raiz, os abertos; em
`docs/planos/fechados/`, os feitos, refutados ou encerrados por decisão (o
cabeçalho de cada um diz qual). Quando um plano fecha, ele vai para lá com
`git mv` no mesmo commit que o fecha, e as referências a ele são atualizadas.

Os procedimentos (commitar, aplicar um lote, varrer, medir, compilar,
relatar, usar o FFmpeg, o JM e o CABAC) estão nas skills de
`.claude/skills/fm-*`, listadas no `CLAUDE.md`; elas apontam para estes
documentos em vez de repeti-los.

**Se for medir qualquer coisa, leia o `ARMADILHAS.md` primeiro.** É o arquivo
que mais economiza tempo: quase toda métrica óbvia deste problema já foi tentada
e já enganou alguém.

## 5. Cadeia aberta no IDR 3047

Alvo mais extremo fora das três ilhas: decodifica 6,7% do payload, o resto é
borrão. Não tem tarja, então quem julga é a estrutura do borrão — é o único
tipo de alvo com juiz utilizável fora das ilhas.

| etapa | bit | fronteira do borrão | respingo | desvio U / V da faixa liberada |
|---|---|---|---|---|
| base | — | 264 | 2 | 2,79 / 2,21 (borrão puro) |
| 1 | `103419946 b5` | 296 | 7 | 4,19 / 9,56 — **fora** |
| 2 | `103420786 b6` | **316** | **2** | **7,54 / 6,59 — dentro** |

Alvo dos quadros intactos: U 5,99–8,52, V 3,40–7,42. A etapa 2 é a primeira
vez na sessão que a faixa liberada entra nessa faixa nos dois planos — 30 dos
734 sobreviventes conseguem.

**Nada disso está no `patches.txt` e não deve entrar.** Ponto de partida de
busca não é conserto: o quadro segue borrado da linha 316 para baixo. A cadeia
está em [`data/propostas/candidatos_idr3047.txt`](data/propostas/candidatos_idr3047.txt) com a
condição de promoção escrita.

Como retomar:

```bash
cat patches.txt data/propostas/candidatos_idr3047.txt | grep -E '^[0-9]+ [0-9]+$' > $SB/cad.txt
VISUAL=1 PISO_TRINCA=1 PISO_CROMA=1 BASE=-1 ./reparador.exe "$MP4" index.txt $SB/cad.txt avanco 3047 1 4450 20000 $SB/e3.txt
VISUAL=1 ./reparador.exe "$MP4" index.txt $SB/cad.txt trinca 3047 <lista>   # mede os sobreviventes
```

## 6. Mapa de dano (2026-09-18, período achado em 2026-12-23)

**O dano tem período de 48 KB: em cada faixa de 49.152 bytes, o mesmo bloco de 16 KB está
danificado e o resto está limpo.** 33% dos bytes de quadro caem em bloco ruim. Os 7 IDRs
íntegros são exatamente os 7 que não encostam em nenhum. Antes de escolher um alvo:

```bash
python tools/medidas/blocos_ruins.py quadro 2304 13   # os trechos ruins de cada quadro
```

**E dentro do bloco ruim, só uns 16% dos bits podem estar trocados** (2026-12-31). A memória
embaralha os dados antes de gravar; desfeito isso, 95% das trocas caem num único estado da
célula. Toda busca de bits nova deve partir daqui:

```bash
python tools/medidas/chave_flash.py quadro 13 765     # quantos suspeitos há em cada quadro
```

A regra, as provas e o que ela reabre estão no `docs/RASTREIO.md`, "A chave da memória".

Regiões, provas e exceções no `docs/RASTREIO.md`, "O dano tem período de 48 KB". O resto
desta seção é a medida de setembro, que via as zonas mas não o padrão.

O bit-rot vem em **zonas** de 2–5% dos bits trocados; fora delas o arquivo está
praticamente limpo. Medido em conteúdo conhecido, no MP4 original
(`python tools/medidas/mapa_dano.py`, detalhe em
[`data/medidas/mapa_dano.txt`](data/medidas/mapa_dano.txt)):

| régua | limpo | danificado |
|---|---|---|
| enchimento `00 00 03` | 0,11–0,13 MB · 48–50 MB · 104 MB · 113–114 MB | **0,147–0,150 MB (frames 10–11: 4–4,5%)** · **59,8–60,4 MB (~2%)** |
| 5 primeiros bytes de cada quadro | 2.669 quadros sem troca | 776 com 1–5; distribuição **não binomial** (39 quadros com 4 trocas; uniforme daria 2) |

Consequência: quadro com payload em zona de ~4% tem centenas de bits trocados —
o frame 11 tinha 873 — e nenhuma busca de 1–3 bits o consertava (entrou
inteiro em 2026-09-28, recodificado a partir do conteúdo conhecido: plano 5). **Consultar o mapa
antes de escolher alvo de varredura.** Tamanho e alinhamento dos blocos de dano,
medidos em 2026-09-29 nas 1.279 trocas provadas em zona densa: não há bloco nem
alinhamento (bit no byte e posição uniformes), mas as trocas se repelem a menos
de 8 bits (1/3 do esperado) e raramente caem duas no mesmo byte (RASTREIO,
"Frame 13 — o dano denso").

**Os 1.439 quadros não inteiros, por onde está o dano** ([`data/medidas/alvos.txt`](data/medidas/alvos.txt)):
435 com **cabeçalho do slice inválido** pela norma (o caso do frame 11; 151 P,
279 B), 407 que param antes de 512 bytes, 57 entre 512 B e 2 KB, 517 depois de
2 KB, 23 sem imagem sem causa visível. "Inteiro" = MB final **e** imagem emitida
**e** cabeçalho válido: 2.006 quadros, não os 2.376 do `mapa` (armadilha 55).
O dano se concentra no começo dos quadros: 492 param antes de 512 bytes, contra
~27 esperados se o dano fosse uniforme no payload.
