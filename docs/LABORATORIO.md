# Laboratório: os juízes num vídeo íntegro de outra câmera

O método dos juízes (borda, ritmo, o banco de bits plantados) é geral para
H.264 com CABAC. Os números (limiares, bandas), não: saem deste filme, com
poucos quadros íntegros e quase uma cena só. O laboratório é um vídeo íntegro e
longo, em que a resposta é conhecida por construção. Ali se mede o que o filme
não tem amostra para medir.

**Regra:** número medido no laboratório não se transfere para o filme. Ele
mostra qual medida separa a verdade; o limiar final é recalibrado e validado
no banco do filme (`CRITERIOS.md`, "Limiar não se transfere entre quadros").

## O vídeo

`data/20261204_180623.mp4`, um vídeo de celular gravado para isso. Fica fora
do git pela regra `*.mp4` do `.gitignore`. Nada dele entra no repositório, nem
imagem.

| | laboratório | o filme |
|---|---|---|
| codificador | H.264 High 4.0 (transformada 8×8) | H.264 Main 4.1 |
| entropia | CABAC | CABAC |
| resolução | 1920×1080 (8.160 MBs) | 1920×1080 (8.160 MBs) |
| quadros | 1.945, ~30 fps, 65 s | 3.445, 29,97 fps |
| tipos | só I e P: 66 IDRs, GOP de 30 | I, P e B (B ~75%) |
| quadros de referência | 1 | mais de um |
| predição ponderada | desligada | ligada nos P |
| slices e NALs | 1 slice por quadro, 1 NAL por amostra, prefixo de 4 bytes | o mesmo |
| taxa | ~16,8 Mb/s, ~70 KB por quadro | ~8 Mb/s |

```
SPS=67640028acb403c0113f2cd40404041e285540
PPS=68ee0d8b
```

Um primeiro vídeo (`data/20260216_183632.mp4`) foi descartado: HEVC em 4K,
outro codificador, sem quadros B.

**Preparação (2026-12-10):**
- `python tools/lab/mp4idx.py <video> <index.txt>`: o índice no formato do
  `index.txt`, lido do moov de verdade. O `ferramentas.py index` tem os
  offsets do moov do filme escritos à mão e não serve.
- O `reparador.c` roda sem mudança, com `SPS=` e `PPS=` e um `patches` vazio.
  O `mapa` dá os 1.945 quadros inteiros (8.160) em 16 s. A imagem do `dumpyuv`
  é idêntica byte a byte à do `ffmpeg -threads 1` nos quadros 45 e 1000.

## 1. A banda natural do ritmo em P

`python tools/lab/banda_p.py <video> <index.txt> <SPS> <PPS> logs/lab/banda 6 1000`:
as curvas bytes → MB de 319 quadros P íntegros (11 GOPs, um a cada seis, um
ponto a cada 1.000 bytes; 6 min). Mesma regra do C: o irmão que acompanha entre
os 6 P mais próximos do GOP, `r_pre` em [0,8; 1,25], irmão com ≥ 1 B/MB no
trecho.

| trecho | medidos | < 0,4 | < 0,5 | < 0,6 | mínimo | p1 | p50 | p99 | máximo |
|---|---|---|---|---|---|---|---|---|---|
| 240 MBs | 9.281 | **0%** | 0,03% | 0,12% | 0,42 | 0,71 | 1,00 | 1,40 | 2,36 |
| 960 MBs | 8.336 | **0%** | 0,02% | 0,14% | 0,46 | 0,73 | 1,00 | 1,36 | 2,19 |

Sem medida: só "não acompanha" (3%). Nenhum irmão liso.

**Leitura:** o limiar de 0,4 é seguro em P, com outra câmera e outro
codificador. No filme a banda dos P tinha ~0,2% abaixo de 0,4 em 515 trechos;
aqui, 0 em 9.281. A ressalva dos quadros B continua sem resposta, porque este
vídeo não tem B.

## 2. O banco de pares: dois erros a uma distância controlada

`python tools/lab/banco_par.py <video> <index.txt> <SPS> <PPS> logs/lab/banco 102,282,436,607,787,967,1147,1327 300,1000,3000,longe`,
e o resumo pelo `tools/lab/analisa_banco.py logs/lab/banco`.

Em cada caso:
- o bit 1 (a verdade) a 40% do NAL;
- o bit 2, que fica, a 300, 1.000 ou 3.000 bytes depois, ou "longe" (25% do
  NAL). A ~8,6 bytes por MB, 300 bytes são umas 35 MBs, e 3.000 umas 350;
- o `avanco` de 1 bit em [b1 − 600, b1 + 300), sem pisos;
- o `borda`, com o ritmo.

São 8 quadros P no 12º lugar do GOP, 32 casos e 1,8 h.

| distância | MELHOR sozinha | para o olho | REPROVADA | fora da lista do `avanco` |
|---|---|---|---|---|
| 300 bytes | 0 | 1 | 3 | **4** |
| 1.000 bytes | 1 | 1 | 3 | **3** |
| 3.000 bytes | 5 | 1 | 2 | 0 |
| longe | 5 | 2 | 1 | 0 |

No banco do filme, com o segundo erro a 20–30% do NAL, a verdade foi MELHOR
sozinha em 28 de 33 casos e nunca foi REPROVADA.

**a. O ritmo nunca vetou a verdade.** Das 25 verdades que entraram na lista,
21 deram ok (r exato de 0,77 a 1,15, nas 17 em que ele saiu) e 4 deram trecho
curto. Em 4 casos ele tirou da frente falsos que tinham corrida maior que a
da verdade (436_300: 7, 436_1000: 3, 1147_300: 2, 282_1000: 1), mas nesses
casos a borda já perdia a verdade por outro motivo.

**b. Com o segundo erro perto, a verdade nem entra na lista** (armadilha 70).
O `avanco` só grava quem passa do MB da base. A base, desviada pelo bit 1,
costuma andar mais que a verdade, que para no bit 2. Fora da lista em 7 dos
16 casos a 300 ou 1.000 bytes; em nenhum a 3.000 ou longe. Isso muda a
leitura do 2359 (`RASTREIO.md`, a correção do rejulgamento).

**c. A borda tem um teto neste vídeo.** No 436, no 787 e no 1327, todos os
candidatos param no mesmo bloco, a verdade junto, mesmo com o segundo erro
longe: 31, 15 e 18 blocos. No 1327 longe, a verdade (imagem idêntica à
original até o bit 2) fica com 18, e um falso com 23: REPROVADA. É um bloco
**genuíno** da imagem acima do limiar. O limiar sai de 2× o p99 dos blocos
das fileiras de cima (98 blocos no 1327, fileiras 11–24), e a parte de baixo
do quadro tem outra textura. A subtração da referência não resolve com a
câmera na mão. No filme, com a cena parada, isso só apareceu no 3323.

**d. Longe, a borda funciona como no filme, menos o teto:** nos 5 quadros
sem o bloco genuíno alto, a verdade é MELHOR sozinha em todos os casos de
3.000 bytes e longe, com corrida de 19 a 146 contra 7 a 46 do melhor falso.

**e. Com `BASE=0`, a verdade entra na lista, mas a borda não a acha.** O
`avanco` já tinha o `BASE=n`, que troca a base medida; com `BASE=0` ele
grava todo candidato da faixa. Mesmo banco, com o 8º argumento `0` do
`banco_par.py` (`logs/lab/banco_base0`, 32 casos, 7.200 candidatos em cada,
contra 117 a 5.305 antes):

| distância | MELHOR sozinha | para o olho | REPROVADA | fora da lista |
|---|---|---|---|---|
| 300 bytes | 0 | 0 | 8 | 0 |
| 1.000 bytes | 1 | 1 | 6 | 0 |
| 3.000 bytes | 5 | 1 | 2 | 0 |
| longe | 5 | 1 | 2 | 0 |

- As 7 verdades que estavam fora voltaram, e todas saem REPROVADAS, com
  ritmo curto: a corrida delas (7 a 23 blocos) perde para falsos com 13 a
  44.
- Com o segundo erro a 300 bytes, a verdade não se distingue: de 20 a 2.450
  candidatos têm corrida maior ou igual à dela (282_300: 849; 436_300:
  2.450; 607_300: 653). A 1.000 bytes, de 1 a 166 (7 em 8 casos com 48 ou
  menos), uma lista que o olho percorre.
- Custo: dois casos que antes iam para o olho caíram para REPROVADO
  (102_300 e 436_longe), porque os candidatos novos mudam o `m_lo` e o
  limiar. Os outros 23 casos que já tinham a verdade na lista ficaram com o
  mesmo veredito.
- O `borda` lê `limpo -  SEM EFEITO` nos candidatos que não mudam a nota da
  base; só aparecem com `BASE=0` e não correm.

**Leitura:** com dois erros a ~35 MBs um do outro, um bit sozinho não se
decide pela borda: o caminho certo é parar no segundo erro, e centenas de
caminhos errados param ali também. O que separa a verdade é consertar os
dois, uma busca de 2 bits. A ~120 MBs (1.000 bytes), a lista com `BASE=0`
ordenada pela corrida já serve ao olho. Para o 2359, isso diz rodar com
`BASE=0` e olhar os primeiros, sem esperar MELHOR sozinha.

**f. A busca de 2 bits separa a verdade nos 8 casos de 300 bytes**
(2026-12-21, `tools/lab/banco_2bits.py`, `logs/lab/banco_2bits`). Cada 1º
bit é aplicado numa cópia, e o `avanco` de 1 bit varre os 500 bytes
seguintes. Os 1ºs bits testados: a verdade, os 10 falsos de maior corrida e
até 10 sorteados entre os que correm tanto quanto ela (159 falsos ao todo).

| caso | corrida do 1º bit certo | par certo: MB, `borda` | melhor par falso: MB |
|---|---|---|---|
| 102_300 | 9 | 8.160, MELHOR 287/287 | 5.560 |
| 282_300 | 8 | 8.160, MELHOR 234/322 | 4.858 |
| 436_300 | 9 | 8.160, MELHOR 23/313 | 5.584 |
| 607_300 | 15 | 8.160, MELHOR 122/358 | 4.226 |
| 787_300 | 8 | 8.160, MELHOR 101/334 | 4.371 |
| 967_300 | 7 | 8.160, MELHOR 305/305 | 5.004 |
| 1147_300 | 6 | 8.160, MELHOR 359/359 | 3.910 |
| 1327_300 | 10 | 8.160, MELHOR 9/317 | 4.613 |

- **O juiz aqui é fechar o quadro, não a corrida.** O par certo foi o único
  a passar do MB 7.000, e com o 2º bit que foi plantado. Nenhum dos ~636 mil
  pares que partem de um 1º bit falso passou do 5.584. O MELHOR da `borda` só
  confirma: ela julgou um par sozinho. A corrida continua com o teto do item c
  (9/317 no 1327).
- **Até onde isso vale.** O quadro do laboratório tem dois erros e mais
  nada, e a janela de 500 bytes contém o segundo. Com um terceiro erro, o par
  certo também para no meio, e isso não foi medido. Então, no filme, um par
  que fecha o quadro é evidência forte; nenhum par fechar não prova nada. Os
  falsos são uma amostra: 20 por caso, de até 2.449.
- **O 1º bit não pode ser filtrado por "limpo até onde para".** Só a verdade
  do 607_300 passa nesse filtro com corrida 8 ou mais (15/15); as outras 7
  sujam antes de parar (9/23, 8/10, 9/12, 8/10, 7/11, 6/18, 10/12).

**g. Um caminho errado morre cedo, e isso virou juiz** (2026-12-22). Com
o segundo erro longe, a verdade avança de 1.993 a 2.937 MBs nos 8 casos, e o
melhor falso, 1.538. O alcance a põe em 1º até onde a corrida bate no teto do
item c (436, 787, 1327). Com o erro perto, ele não ajuda: a corrida continua a
melhor ordem. O juiz, a validação no filme e os limites estão no
`CRITERIOS.md`, "Juiz do acaso".

**h. O limite de DÚVIDA do ritmo parece baixo.** Dos 9 MELHOR falsos, 5
tinham r de 0,62 a 0,68, e nenhuma das 17 verdades com r exato ficou abaixo de
0,77. No filme, porém, há verdades com r 0,63 (2342) e 0,66 (3337): subir de
0,6 para 0,7 as mandaria para o olho. Não mudou.

## 3. Tempo: C, Rust ou o desenho

Medido no banco: dos 3.028 s do `avanco`, o `reparador.exe` mediu 3.024 s
por dentro. O Python que orquestra gastou 4 s, 0,1%. O resto é o libavcodec
decodificando: cada candidato decodifica o GOP desde o IDR (13 quadros aqui,
~11 ms por quadro). No `borda` (3.370 s), 71% foi o ritmo: as curvas dos
irmãos e os cortes de cada candidato.

**Reescrever em C ou Rust não acelera.**
- Os scripts Python não estão no laço quente; o ganho máximo é 0,1%.
- O `reparador.c` em Rust chamaria o mesmo libavcodec pelo FFI: o mesmo tempo
  de decodificação.

**O que acelera é o desenho.** Feito em 2026-12-10, com saída idêntica byte
a byte (no 2359, no caso 102_1000 do banco, em `THREADS=1` e na regressão):

1. **Um corte da base por byte, e não por candidato.** O m0 de cada candidato
   vem de um corte da base no byte do bit. Os candidatos do mesmo byte (até 8
   bits) repetiam o corte: no 102_1000 eram 4.558 candidatos em 893 bytes.
   Os cortes de curva caíram de 5.585 para 1.920.
2. **Prefixo sintético nos cortes do ritmo.** Os cortes só leem o MB
   alcançado, e a leitura CABAC só depende da estrutura do DPB, não dos
   pixels: o `PREFIXO=` do `avanco` agora vale no `borda`, só nos cortes. A
   borda continua na imagem real. Ele é gerado para o último quadro do GOP,
   porque há irmãos depois do quadro julgado.

| | `borda` inteiro | ritmo |
|---|---|---|
| 2359, antes | 83 s | 51 s |
| 2359, corte por byte | 61 s | 29 s |
| 2359, corte por byte + prefixo | **36 s** | **6 s** |
| banco 102_1000, antes | 222 s | 186 s |
| banco 102_1000, corte por byte | 96 s | 51 s |

O que sobra no 2359 é o juiz de borda, que precisa da imagem. O cache das
curvas dos irmãos entre corridas ficou sem razão: com o prefixo, o ritmo
inteiro custa 6 s. E pular os bits que a base nunca lê é tarefa do `avanco`,
não do `borda`.

**O prefixo no laboratório:** o `tools/buscas/prefixo.py` lê os cabeçalhos
com as constantes do filme (`log2` do frame_num e do POC, POC tipo 0, tabela
de pesos nos P). O vídeo do laboratório tem POC tipo 2 e não tem pesos. Para
usá-lo aqui, o leitor de cabeçalho precisa ler o SPS e o PPS, e esse custo é o
mesmo em Python ou em C.

**C em vez de Python para gerar o prefixo?** A memória não pesa: o
`prefixo.py` usa 239 MB de pico (o filme remendado inteiro) por 0,9 s, uma vez
por GOP, antes da corrida; o `reparador.exe` usa 375 MB no `borda` com 12
threads (132 MB do vídeo, o resto dos 12 decodificadores). Em C, dentro do
`reparador`, o ganho seria outro: o prefixo gerado sozinho, sem o passo
manual e sem arquivo velho. O custo: o leitor de cabeçalho e o codificador
CABAC dos pulados em C (as tabelas já estão em `tools/anchor/tabelas_cabac.h`).
Vale quando o laboratório precisar do prefixo, não antes.

**Atualização (2026-12-23):** o desenho rendeu mais uma vez. O `avanco` reusa o
decodificador em alvo não-referência e ficou 6× mais rápido no 2359
(`MELHORIAS.md`). E há um lugar em que C próprio renderia, que esta conta não
via: um leitor CABAC que retome do bit trocado, em vez do libavcodec inteiro.
Feito
só para slice I (`tools/lab/idr_pares.c`): 111 mil pares/s com 12 threads em 16
IDRs. Para P e B, `tools/lab/leitor_pb.c`: 2 a 3 milhões por segundo no 2359, porque
as regras do codificador matam o lixo cedo (`RASTREIO.md`, 2026-12-23).

**Se fosse tudo em Rust,** um workspace assim:

```
crates/
  fm-mp4     índice (stsz, stco/co64, stsc, avcC), patches, escapes, RBSP
  fm-ffi     libavcodec por ffmpeg-sys-next, mais um shim em C de ~30 linhas
             para o callback de log (va_list não se define em Rust estável)
  fm-decode  decodificar o GOP, cortar, mb_alcancado, modo limpo, prefixo
  fm-juizes  o juizes.c e os testes sintéticos
  fm-cabac   o CABAC dos ancora*.c, cabac_p.py e cabeca.py
  reparador  o binário com os 28 modos (clap), paralelo com rayon
```

- **Custo:** portar ~5.100 linhas de C e o que valer das ~5.700 de Python,
  e provar de novo os 28 modos byte a byte no arnês de regressão. O Rust não
  está instalado (seria pelo `pacman` do MSYS2 ou pelo rustup, alvo
  `x86_64-pc-windows-gnu`, para linkar com o FFmpeg do UCRT64).
- **Ganho:** segurança de memória, testes e paralelismo mais simples, ou seja,
  manutenção. Velocidade, não.
- **Onde Rust ou C rápido valeria:** as ferramentas de recodificação CABAC
  em Python (`tools/anchor/`, `tools/cabecalho/`), quando voltarem a ser o
  gargalo. Hoje não estão em nenhuma bateria.

Recomendação: não reescrever. As duas acelerações do `borda` estão feitas.

## 4. A cópia que imita o filme, e o estrago (2026-12-23)

Fase 0 do [`PLANO_DANO_DENSO_LAB.md`](planos/fechados/PLANO_DANO_DENSO_LAB.md). Isto é laboratório: nada aqui muda
o filme.

```bash
python tools/lab/imita.py gera data/20261204_180623.mp4 logs/lab/imita    # ~15 s
python tools/lab/imita.py lista logs/lab/imita && python tools/lab/imita.py confere logs/lab/imita
python tools/lab/estraga.py estraga logs/lab/imita logs/lab/estragada     # ~11 s
python tools/lab/estraga.py compara logs/lab/imita logs/lab/estragada     # ~50 s
```

**A cópia:** 1.945 quadros em x264, 68 IDRs, 470 P e 1.407 B, com a estrutura dos quadros íntegros do
filme (GOP de 29, 3 B entre os P, QP fixo por quadro, I = P − 4, B = P + 4). Os leitores rápidos leem
todos os P e B até o MB 8.160, e a imagem dos 68 IDRs é igual à do FFmpeg pixel a pixel.

| regra do codificador do filme (`REGRAS`) | P que a seguem, de 470 | B, de 1.407 |
|---|---|---|
| 1 `mb_qp_delta` 0; 2 bloco marcado nunca vazio; 4 direto sem resíduo é pulado; 8 sem sub-bloco menor | todos | todos |
| 16 sem sub-bloco direto em 8x8 | todos | **18** |
| 32 limite do vetor | **194** | **1.163** |

As duas últimas são hábitos do codificador do filme, não da norma: ficam fora do que se medir na cópia.

**O estrago:** 1.040 blocos ruins de 16 KB, um a cada 48 KB, 4.770.348 trocas (3,50% dos bits deles).
O gabarito aplicado de volta devolve a cópia byte a byte. Onde o bloco ruim começa no meio do quadro:

| | cópia | filme |
|---|---|---|
| quadros sem bloco ruim que se leem inteiros | 682 de 682 | 951 de 968 |
| com bloco ruim a partir do meio | 0 de 547 | 15 de 1.207 |
| P: a leitura morre a quantos bits da entrada (p25, mediana, p75) | 160, **368**, 844 | 144, **344**, 742 |
| B: idem | 104, **256**, 568 | 72, **144**, 272 |

**Leitura:** em P o estrago imita bem o do filme. Em B o lixo vive quase o dobro na cópia, sem causa
medida: número de B tirado dela tende a ser pessimista. A taxa por bloco na cópia é quase constante (3,35 a
3,66%), e no filme se estima de 2 a 5%.

## 5. Evidência por bit em P e B: a busca não alcança, a cópia ajuda (2026-12-23)

Fase 1 do [`PLANO_DANO_DENSO_LAB.md`](planos/fechados/PLANO_DANO_DENSO_LAB.md). Quanto a sintaxe e a imagem de cada
MB separam a leitura certa do lixo, por bit lido (`tools/lab/evidencia_pb.c` e `.py`). Para consertar os
3,5% de trocas dos blocos ruins são precisos **0,219**.

| por bit lido, com a morte pelas regras | P | B |
|---|---|---|
| ajuste e medida no filme (6 GOPs, um de fora) | 0,015 | 0,033 |
| ajuste e medida na cópia (18 GOPs, três de fora) | 0,014 | 0,042 |
| **ajuste na cópia, medida no filme** | **0,022** | **0,046** |
| dano que o melhor alcança | 1 erro a cada ~470 bits | 1 a cada ~200 |
| falta para 0,219 | 10 vezes | 4,7 vezes |

- **Controle:** com os rótulos embaralhados, a evidência fica entre 0,0000 e 0,0005.
- **A imagem diz mais que a sintaxe.** Em B no filme, sozinhas: 0,010 contra 0,003.
- **Mais dados ajudam cada vez menos:** em B na cópia, o piso vai de 0,024 com 3 GOPs a 0,032 com 6 e
  0,036 com 12. Rede quatro vezes maior não muda nada.
- **A cópia ensina o filme:** o ajuste nela vale mais no filme do que o ajuste no próprio filme, que tem
  poucos quadros. É o ganho que passa para o juiz (fase 2).
- **O filme não tem dano tão leve.** Em 269 trechos com 6 ou mais trocas provadas, a taxa mais baixa é
  1,39%, que pede 0,106 bits.
- **Os números são otimistas:** as referências são íntegras, e a soma supõe que cada MB traga coisa nova.

**O viés que quase passou:** a troca sorteada cai onde há mais bits. Comparar o lixo com a verdade do quadro
todo fez o modelo reconhecer o lugar, e deu quase o dobro (P 0,028, B 0,057). A verdade tem de sair dos
mesmos MBs. A medida dos IDRs (`INVESTIGACOES.md`) não tinha esse cuidado; refeita com ele, deu o mesmo (§7).

```bash
python tools/lab/evidencia_pb.py roda <exe> logs/lab/evid_filme filme 400               # ~75 s
python tools/lab/evidencia_pb.py roda <exe> logs/lab/evid_copia logs/lab/imita 250 18   # ~3 min
python tools/lab/evidencia_pb.py mede logs/lab/evid_filme B
python tools/lab/evidencia_pb.py cruza logs/lab/evid_copia logs/lab/evid_filme B
```

## 6. O juiz pela evidência: ordena melhor, mas não no dano denso (2026-12-23)

Fase 2 do [`PLANO_DANO_DENSO_LAB.md`](planos/fechados/PLANO_DANO_DENSO_LAB.md), `tools/lab/juiz_pb.py`. Em P e B
íntegros, erros plantados a uma distância média, e ~150 trocas de 1 bit por lista, com a que desfaz o 1º
erro entre elas. A nota soma a evidência da §5, ajustada só na cópia. 478 casos no filme, 960 na cópia.

**Corrigido no mesmo dia:** 4 dos 12 GOPs do banco da cópia (174, 609, 1044 e 1479) estavam também no ajuste.
O `nota` agora os tira do ajuste, e os números abaixo são os refeitos. O filme nunca entrou no ajuste.

Posto do certo **no filme** (0 = primeiro, 0,5 = acaso):

| erros a cada | P: até onde chegou | P: evidência | B: até onde chegou | B: evidência |
|---|---|---|---|---|
| 28 bits | 0,46 | 0,51 | 0,44 | 0,35 |
| 100 bits | 0,41 | **0,33** | 0,28 | **0,15** |
| 300 bits | 0,27 | **0,14** | 0,14 | **0,06** |
| 1.000 bits | 0,12 | **0,05** | 0,06 | 0,04 |
| 3.000 bits | 0,04 | **0,00** | 0,01 | 0,04 |

O certo sai em primeiro em 67% (P) e 69% (B) dos casos a 1.000 bits, contra 27% e 42%. **A 28 bits, a
densidade dos blocos ruins, não há ganho em P** (+0,04, com erro de 0,05), e em B ele fica no limite do erro
(-0,09, com erro de 0,05): mesmo ali o certo fica, em média, depois de um terço da lista.

**Eleger sozinho.** O escore é a folga para o 2º colocado, que na cópia elege mais que a nota do 1º. O
limiar é o maior falso da cópia: 40,4 bits em P e 47,4 em B.

| no filme | certos eleitos | falsos, com o certo na lista | falsos, sem o certo |
|---|---|---|---|
| P (240 casos) | 37 | **1** | **2** |
| B (238 casos) | 26 | 0 | 0 |

Nenhum certo é eleito a 28 ou a 100 bits. Os falsos são do 3433 (100 bits, folga
de 48,2) e do 3429 (28 bits, 40,8, com e sem o certo). O GOP deles (3426) já era o que mais fugia dos outros
na §5, e as sete maiores folgas de falso em P vêm todas de lá.

**O `borda` nos mesmos casos** (120, um por quadro em metade dos quadros): elegeu 14 certos e 3 falsos, e
4 falsos sem o certo na lista. A evidência elegeu 18 certos e nenhum falso. Em B o `borda` elege mais
certos (11 contra 7). São listas de ~150 candidatos, perto do mínimo de 100 da régua do acaso.

**Decisão: não entra no `reparador.c`.** O plano pedia nenhum falso, e houve 3 em P, em 2 casos. Fica como ferramenta
de laboratório, para ordenar candidatos quando o erro seguinte está a 300 bits ou mais.

**Referências quebradas**, que são a regra no filme: com elas este juiz deixa de servir (§11). IDR e listas de milhares de
candidatos estão na §7.

**O lugar do certo na janela não infla a nota.** O certo é sempre o 1º erro depois do ponto sorteado, e a
tabela só tira a tendência da posição de "até onde chegou". Controle: os quatro candidatos vizinhos do certo
ficam em 0,55 (P) e 0,46 (B) a 28 bits, e em 0,34 e 0,29 a 300, sempre pior que o certo. Tirando a
tendência também da nota, o ganho a 100 e a 300 bits fica: 0,12 e 0,11 em P, 0,11 e 0,05 em B.

**Um erro no caminho:** o banco guarda 200 MBs por candidato, e a primeira nota parava ali. Em B a 3.000
bits, todos os que iam longe empatavam, e a evidência perdia para "até onde chegou". Dali em diante passou
a contar a sobrevivência às regras, por bit.

```bash
python tools/lab/juiz_pb.py roda <exe> logs/lab/juiz_filme filme 2                  # ~4,5 min
python tools/lab/juiz_pb.py roda <exe> logs/lab/juiz_copia logs/lab/imita 2 12      # ~12,5 min: menos GOPs por vez
python tools/lab/juiz_pb.py nota logs/lab/evid_copia P logs/lab/juiz_filme logs/lab/juiz_copia    # e B, ~1,5 min
python tools/lab/juiz_pb.py mede logs/lab/juiz_filme
python tools/lab/juiz_pb.py limiar logs/lab/juiz_copia logs/lab/juiz_filme
python tools/lab/juiz_pb.py roda <exe> logs/lab/juiz_borda filme 1
python tools/lab/juiz_pb.py borda logs/lab/juiz_borda logs/lab/juiz_borda/saida 28,100,300,1000,3000   # ~7 min, retoma
python tools/lab/juiz_pb.py resumo logs/lab/juiz_borda/saida logs/lab/juiz_filme
```

## 7. IDR: o mesmo juiz, sem nenhum falso e sem alcance (2026-12-23)

O que faltava da fase 2. `tools/lab/evidencia_idr.c` lê o slice I sem FFmpeg: 6.000 trocas em 6 IDRs em
menos de 1 s. Os IDRs do filme têm QP de 13 a 24 e os da cópia, todos 23: `imita.py gera_idr` faz os mesmos
68 quadros com QP 13, 18 e 23. Dos 204, 28 saem da faixa de brilho do filme e ficam de fora.

| evidência por bit lido, com a morte pelas regras | IDR |
|---|---|
| ajuste e medida no filme (6 IDRs, um de fora) | 0,0076 |
| ajuste e medida na cópia (31 cenas) | 0,0066 |
| **ajuste na cópia, medida no filme** | **0,0086** |
| dano que o melhor alcança | 1 erro a cada ~1.400 bits |
| falta para 0,219 | **25 vezes** |

O controle embaralhado dá 0,0000 antes da morte. Confirma os ~0,008 da medida antiga: o MB de IDR gasta
muito mais bits para dizer quase a mesma coisa que o de P ou B.

**Posto do certo no filme** (240 casos por linha, 40 por IDR, ~150 candidatos por lista):

| erros a cada | até onde chegou | evidência | certo em 1º |
|---|---|---|---|
| 28 bits | 0,47 | 0,43 (diferença no erro: ±0,03) | 1% → 6% |
| 100 bits | 0,40 | **0,32** | 2% → 17% |
| 300 bits | 0,33 | **0,20** | 3% → 31% |
| 1.000 bits | 0,19 | **0,10** | 16% → 62% |
| 3.000 bits | 0,09 | **0,03** | 38% → 82% |

O 3319 é a exceção: a 300 e a 1.000 bits, a evidência perde para "até onde chegou" (0,36 contra 0,30; 0,26
contra 0,21).

**Eleger sozinho.** Folga para o 2º, com o limiar da cópia (111,1 bits, 2.250 casos): no filme, **41 certos e
nenhum falso** em 1.200 listas com o certo e 1.200 sem ele. O maior falso do filme tem 32,9. Mas os 41 são
todos a 1.000 bits (9) e a 3.000 (32): **nenhum a 300 ou menos**.

**O falso que fixa o limiar é um bit gêmeo:** 3 bits depois do certo, e a leitura morre no mesmo bit que a
dele. Com o certo na lista a folga entre os dois é de 1,3; sem ele, o gêmeo fica sozinho com 111. O falso
seguinte da cópia tem 18. Um eleito com folga alta pode ser o vizinho do certo.

**Listas de milhares** (94 listas do filme com 1.000 a 7.980 candidatos, erros a 100, 300 e 1.000 bits). A
folga dos falsos não cresce: p95 de 3,9 com 150 candidatos e 4,8 com todos, máximo de 29,3. O que cai é o
certo vencer: 38% com 150, 27% com 1.000, 24% com todos.

**Contra o `borda`:** não há comparação, ele recusa IDR por não ter quadro anterior.

**Decisão: não entra no `reparador.c`.** Passa no critério de nenhum falso, mas só elege com erros a 1.000
bits ou mais, e o trecho provado mais leve do filme tem 1 a cada 72 (§5). Aqui não há o alívio das
referências íntegras de P e B, porque IDR não tem referência. Mas o começo do quadro foi lido certo até o
ponto sorteado, o que num IDR quebrado só vale até o primeiro bloco ruim.

```bash
python tools/lab/imita.py gera_idr data/20261204_180623.mp4 logs/lab/imita_i13 13            # e 18 e 23, segundos
C=logs/lab/imita_i13,logs/lab/imita_i18,logs/lab/imita_i23
python tools/lab/evidencia_pb.py roda_idr <exe> logs/lab/evid_idr_filme filme 6000           # <exe>: evidencia_idr
python tools/lab/evidencia_pb.py roda_idr <exe> logs/lab/evid_idr_copia $C 1000
python tools/lab/evidencia_pb.py cruza logs/lab/evid_idr_copia logs/lab/evid_idr_filme I     # ~20 s
python tools/lab/juiz_pb.py roda_idr <exe> logs/lab/juiz_idr_filme filme 40
python tools/lab/juiz_pb.py roda_idr <exe> logs/lab/juiz_idr_copia $C 5                      # ~11 s
python tools/lab/juiz_pb.py roda_idr <exe> logs/lab/juiz_idr_todos filme 12 20000 100,300,1000
python tools/lab/juiz_pb.py nota logs/lab/evid_idr_copia I logs/lab/juiz_idr_filme logs/lab/juiz_idr_copia   # ~1,5 min
python tools/lab/juiz_pb.py limiar logs/lab/juiz_idr_copia logs/lab/juiz_idr_filme
```

## 8. Cor, brilho e vizinhos: o que cada pista acrescenta (2026-12-23)

Pergunta do usuário: as cores estimadas, os macroblocos saudáveis em volta e outros valores melhoram a
filtragem? Quase todos já estão na evidência das §5 e §7; aqui, cada grupo sozinho e o conjunto sem ele.
Bits por bit lido, ajuste na cópia e medida nos íntegros do filme, **sem** a morte pelas regras (0,0019 em P,
0,0080 em B e 0,0012 em IDR). A régua é 0,219.

| pista | P | B | IDR |
|---|---|---|---|
| degrau de brilho na borda do MB | 0,0069 | 0,0262 | 0,0025 |
| cor: degrau na borda (em IDR, também a média contra os vizinhos) | 0,0002 | 0,0047 | 0,0008 |
| brilho médio contra os vizinhos | 0,0002 | 0,0028 | 0,0000 |
| textura e estouro | 0,0009 | 0,0055 | 0,0008 |
| quadros vizinhos no tempo | -0,0000 | -0,0019 | não se aplica |
| sintaxe dos MBs vizinhos | 0,0027 | 0,0004 | 0,0002 |
| imagem inteira | 0,0073 | 0,0139 | 0,0050 |
| sintaxe inteira | 0,0037 | 0,0067 | 0,0019 |
| **tudo** | **0,0176** | **0,0317** | **0,0059** |
| tudo, sem a cor | 0,0159 | 0,0311 | 0,0054 |
| tudo, sem os vizinhos no tempo | 0,0193 | 0,0430 | não se aplica |

- **A borda do brilho é a pista que mais vale, e a cor quase não soma.** É o que o `borda` já mede.
- **Os vizinhos no tempo não passam da cópia para o filme.** Sem eles o conjunto sobe em B, mas os dois
  sorteios variam quase tanto (0,025 e 0,038 com eles; 0,040 e 0,047 sem). Visto depois de olhar o
  resultado, e não confirmado em outros quadros: é hipótese, não ganho.
- **Vizinho saudável só há acima e à esquerda:** o CABAC não ressincroniza, e abaixo do erro o quadro é lixo.
- **Cor e imagem estimadas já falharam na busca:** o guia quase perfeito num IDR (`INVESTIGACOES.md`) e a
  guarda de faixa de croma, que só trocou lixo saturado por lixo pastel (`RASTREIO.md`).

**Conclusão:** servem para ordenar, não para filtrar os blocos ruins. Mais pistas do mesmo tipo não cobrem a
falta. O filtro forte que existe é o lugar do dano no arquivo (`tools/medidas/blocos_ruins.py`).

**Como se mediu:** `evid_copia`, `evid_filme` e os dois `evid_idr_*` das §5 e §7, rede de 32 unidades, 4
épocas, 250 mil MBs sorteados da cópia, nota limitada a ±5 bits, média de 2 sorteios. Por isso "tudo" sai
um pouco abaixo do `cruza`. O script foi avulso e não está no repositório.

## 9. Pixels crus em quadros B: ganham dos resumos, e não alcançam (2026-12-23)

Pergunta do usuário. Até a §8 a rede só via resumos feitos à mão. `tools/lab/pixels_pb.py` lê os pixels: 24x24
de brilho e 12x12 de cor, com o MB e 8 pixels já lidos em cima e à esquerda, e as duas referências. Duas
camadas de convolução em numpy. Cada MB de lixo faz par com a verdade do mesmo MB, então o lugar não conta.

Ajuste em 15 GOPs da cópia (105 mil pares), medida nos 24 B íntegros do filme (51 mil pares), sem a morte
pelas regras (0,008). O **piso** (Donsker-Varadhan) é o que a nota garante; a média só vale se a escala dela
estiver certa. Médias de 1 a 3 sorteios:

| entrada | média por bit | piso por bit | verdade acima do lixo |
|---|---|---|---|
| só o degrau de brilho | 0,027 | 0,009 | 58% |
| pixels do brilho | 0,036 | 0,013 | 62% |
| brilho e cor | 0,038 | 0,013 | 63% |
| brilho, cor e referências | 0,022 | 0,014 | 63% |
| os 30 resumos | 0,034 | 0,020 | 66% |
| **resumos e pixels do brilho** | **0,054** | **0,026** | **68%** |
| resumos, brilho e cor | 0,050 | 0,028 | 68% |
| controle, rótulos sorteados | -0,001 | 0,000 | 49% |

- **Há coisa nova nos pixels:** o piso sobe uns 30 a 40% sobre os resumos, e a verdade fica acima do lixo mais
  vezes nos 6 GOPs do filme (de +0,9 ponto no 3426 a +4,4 no 2333).
- **Cor e referências não somam,** como na §8.
- **Mais dados ajudam pouco no filme:** com 8, 15 e 30 GOPs de outra amostra da cópia, piso de 0,023, 0,024 e
  0,029. Os resumos ficam em 0,017 (8) e 0,019 (30). Na cópia o ganho é maior (0,045, 0,052 e 0,063).
- **A distância que sobra:** com 30 GOPs e a morte pelas regras, 0,061 por bit, 1 erro a cada ~140 bits. Faltam
  **3,6 vezes** para 0,219, contra 5,7 dos resumos no mesmo ajuste. Pelo piso, 6 vezes.

**Conclusão:** é o melhor sinal medido até aqui, e não abre os blocos ruins; a §5 continua valendo. **Não
medido:** IDR, e rede maior; em P, só o quadro 13 (até 0,069 por bit com sintaxe e cor, `RASTREIO.md`). O efeito no posto do certo está na §10.

```bash
python tools/lab/pixels_pb.py prova                                                  # ~5 s: gradiente e degrau
python tools/lab/pixels_pb.py roda <exe> logs/lab/pix_filme filme 400 6 2            # ~30 s; <exe>: evidencia_pb
python tools/lab/pixels_pb.py roda <exe> logs/lab/pix_copia logs/lab/imita 250 18 3  # ~90 s; pix_copia2: 36 GOPs
python tools/lab/pixels_pb.py mede logs/lab/pix_copia logs/lab/pix_filme yr 1        # ~1 min; r, y, yc, yct, yctrx
```

## 10. Os pixels no juiz: a posição do certo melhora pouco (2026-12-23)

Os mesmos 238 casos em B da §6 (candidatos conferidos um a um), com duas notas ajustadas nos mesmos 204 mil
pares da cópia (29 GOPs, nenhum do banco, média de 2 sorteios): só os resumos, e resumos mais os pixels do
brilho (`pixels_pb.py treina` e `banco`). Posto do certo no filme:

| erros a cada | até onde chegou | resumos | com pixels | certo em 1º | nos 10% melhores |
|---|---|---|---|---|---|
| 28 bits | 0,44 | 0,38 | 0,35 | 10% → 15% | 35% → 40% |
| 100 bits | 0,28 | 0,18 | 0,15 | 35% → 33% | 62% → 69% |
| 300 bits | 0,14 | 0,06 | **0,03** | 65% → 71% | 83% → 90% |
| 1.000 bits | 0,06 | 0,04 | **0,02** | 75% → 77% | 88% → 94% |
| 3.000 bits | 0,01 | 0,03 | 0,02 | 85% → 89% | 91% → 96% |

- **O ganho é real e pequeno:** nas cinco distâncias juntas, -0,026 no posto (95%, por quadro: -0,046 a
  -0,007); melhora 64 casos, piora 30 e empata 144. Na cópia, -0,018 (-0,034 a -0,003).
- **A 28 e a 100 bits, sozinhas, não se distingue de zero** no filme (-0,035 e -0,033, com intervalos que
  passam do zero). Em negrito, onde se distingue.
- **Eleger sozinho não muda.** Limiar da cópia de 69,8 bits (51,9 só com resumos): 28 certos contra 27,
  nenhum falso nas duas, e nenhum certo a 28 ou a 100 bits. O maior falso do filme tem 25,7.

**Conclusão:** a nota com pixels é a melhor para ordenar em B, e não muda o que dá para fazer nos blocos ruins.
Não entra no `reparador.c`. **Não medido:** P, IDR e listas de milhares. Referências quebradas: §11.

```bash
P=logs/lab/pix_juiz
python tools/lab/pixels_pb.py treina logs/lab/pix_copia2 logs/lab/evid_copia yr 1 $P/yr1.pkl       # ~2 min; e yr 2, r 1, r 2
python tools/lab/pixels_pb.py banco <exe> $P/filme filme 6 $P/yr1.pkl $P/yr2.pkl $P/r1.pkl $P/r2.pkl        # ~3 min
python tools/lab/pixels_pb.py banco <exe> $P/copia logs/lab/imita 12 $P/yr1.pkl $P/yr2.pkl $P/r1.pkl $P/r2.pkl   # ~8,5 min, retoma
python tools/lab/juiz_pb.py limiar $P/copia/yr $P/filme/yr
```

## 11. Referências quebradas: treinar no dano recupera a ordem, e só com pixels (2026-12-23)

As §5 a §10 mediram com as referências íntegras, e no filme quase nenhum quadro quebrado as tem. Aqui só as
referências vêm estragadas como o filme (16 KB ruins a cada 48 KB, 3,5% dos bits, fase sorteada por quadro;
`OCULTA=1`), decodificadas com a ocultação de erro do FFmpeg. O quadro medido fica íntegro. No filme, ~78%
dos MBs medidos ficam com a referência mudada em mais de 4 níveis.

Os mesmos 238 casos em B da §10, com os mesmos candidatos. "Treino íntegro" são as redes da §10; "treino
quebrado", as mesmas redes ajustadas na cópia com as referências estragadas (29 GOPs, 204 mil pares). Posto
do certo no filme, média de dois sorteios do dano:

| erros a cada | até onde chegou | referência íntegra, pixels (§10) | quebrada: treino íntegro, pixels | quebrada: treino quebrado, resumos | quebrada: treino quebrado, pixels | certo em 1º (última nota) |
|---|---|---|---|---|---|---|
| 28 bits | 0,44 | 0,35 | 0,45 | 0,41 | 0,37 | 16% |
| 100 bits | 0,28 | 0,15 | 0,26 | 0,21 | **0,19** | 21% |
| 300 bits | 0,14 | 0,03 | 0,28 | 0,14 | 0,11 | 48% |
| 1.000 bits | 0,06 | 0,02 | 0,29 | 0,10 | **0,03** | 69% |
| 3.000 bits | 0,01 | 0,02 | 0,28 | 0,03 | 0,02 | 83% |
| todas | 0,19 | 0,11 | 0,31 | 0,18 | **0,15** | 47% |

Em negrito, onde a última nota ganha de "até onde chegou" com 95% por quadro (todas: -0,042, de -0,069 a -0,017).

- **O juiz treinado com referência íntegra não serve no filme:** nas cinco distâncias juntas fica pior que "até onde
  chegou". Vale para as redes das §6 e §10. Mudou a imagem da própria verdade, e ele a toma por lixo.
- **Treinar no dano recupera a maior parte**, e aqui os pixels pesam mais que na §10: -0,036 sobre os
  resumos (-0,054 a -0,019), nos 6 GOPs. Só com os resumos, o juiz empata com "até onde chegou".
- **A 28 bits continua sem ganho provado:** -0,07 (-0,16 a +0,02). O primeiro sorteio sozinho dava -0,10 e parecia
  ganho; o segundo deu -0,03.
- **A evidência cai a um terço:** 0,019 por bit lido contra 0,054 (piso de 0,009 contra 0,028). Com a morte pelas
  regras (0,008), faltam umas **8 vezes** para 0,219, e não 3,6.

**Conclusão:** a conta das §5 a §10 era mesmo a do caso favorável. No filme real a distância é maior, e o dano
denso segue fora do alcance. Para ordenar candidatos num quadro B de referência quebrada, a rede é a treinada
no dano (`yrq`). **Não medido:** P, IDR (não tem referência), eleição com limiar da cópia, e o dano sorteado contra
o das referências reais do filme.

```bash
P=logs/lab/pix_juiz; export OCULTA=1                                                    # 2: outro sorteio do dano
python tools/lab/pixels_pb.py roda <exe> logs/lab/pixq_filme filme 400 6 2              # ~25 s
python tools/lab/pixels_pb.py roda <exe> logs/lab/pixq_copia logs/lab/imita 250 36 3    # ~2 min
python tools/lab/pixels_pb.py treina logs/lab/pixq_copia logs/lab/evid_copia yr 1 $P/yrq1.pkl   # ~2 min; yrq2, rq1, rq2
python tools/lab/pixels_pb.py banco <exe> $P/filmeq filme 6 $P/yrq1.pkl $P/yrq2.pkl $P/rq1.pkl $P/rq2.pkl   # ~2,5 min
```

## 12. Cenas paradas: a evidência sobe, e não chega (2026-12-23)

A média das §5 a §11 podia esconder os quadros parados, em que a verdade é quase a referência. Aqui, a evidência
quadro a quadro, com a morte pelas regras, pelos bits por MB de cena (fileiras 8 a 59): quanto menos bits, mais
parado. Os 30 resumos, rede ajustada na cópia (2 sorteios); a própria cópia, com o GOP medido fora do ajuste. O
**piso** é o que a nota garante. São precisos 0,219.

| quadros | bits por MB | quantos | íntegra: média, piso | quebrada (§11): média, piso |
|---|---|---|---|---|
| B do filme | até 4 | 4 | 0,091, 0,075 | 0,021, 0,023 |
| B do filme | 4 a 8 | 4 | 0,038, 0,034 | 0,018, 0,017 |
| B do filme | mais de 8 | 12 | 0,028, 0,021 | 0,015, 0,012 |
| B da cópia | até 4 | 14 | 0,096, 0,062 | 0,056, 0,033 |
| B da cópia | mais de 16 | 20 | 0,028, 0,037 | 0,009, 0,014 |
| P do filme | até 25 | 3 | 0,054, 0,030 | 0,026, 0,015 |
| P do filme | mais de 100 | 4 | 0,012, 0,007 | 0,009, 0,003 |
| fade do fim (GOP 3426), B | até 4 | 2 | 0,368, 0,112 | 0,094, 0,065 |
| fade do fim (GOP 3426), P | até 25 | 4 | 0,515, 0,059 | 0,433, 0,038 |

- **Parado ajuda de 3 a 4 vezes com a referência íntegra**, e o melhor B de cena do filme (3370) fica em 0,10: metade
  do preciso. Com os pixels, os 4 B mais parados vão a 0,11.
- **Com a referência quebrada o ganho quase some:** esses 4 B ficam em 0,02 (0,03 com os pixels). Faltam 7 a 10 vezes.
- **Só o fade passa de 0,219, e só pela média.** O piso dele não passa de 0,13. São P e B quase lisos, e o
  jeito que já funcionou neles é a recodificação (o 11, o 10 e o 12).
- **O filme quebrado quase não tem quadro tão parado.** Dos 1.483 B com bloco ruim, 6 têm até 4 bits por MB (10,
  12, 60, 518, 1079 e 3186), e o 10 e o 12 já estão recodificados. Dos 796 P, fora o 11 e o 3207, o mais leve tem 24.

**Conclusão:** cena parada não abre os blocos ruins. **Limites:** poucos quadros parados no filme (4 B e 3 P, do
GOP 3368); bits por MB mede o quadro inteiro, e não uma região parada dentro dele.

**Como se mediu:** `evid_copia` e `evid_filme` (§5), e os mesmos com `OCULTA=1` (`evidq_*`); o script foi avulso.

## 13. O MB de parada em dano denso: um bit certo recua quase metade das vezes (2026-12-26)

A pergunta: um bit certo pode fazer o quadro parar mais cedo no `mapa`? Pode, e dentro de bloco ruim é comum. Cinco
quadros com a resposta conhecida: o 11, com o dano real (as 873 linhas de `patches_f11.txt`), e quatro quadros bons com
3,5% dos bits trocados do byte 40 em diante, até 16 KB. Em cada teste os `k` primeiros erros já estão consertados, e
se compara onde o quadro para antes e depois de trocar mais um bit:

- **certo:** o primeiro erro que falta;
- **errado:** um bit são sorteado do último erro consertado até 27 bits depois do primeiro que falta.

| quadro | testes | certo: avança, igual, recua | errado: avança, igual, recua |
|---|---|---|---|
| 11 (dano real) | 75 | 52%, 13%, **35%** | 33%, 25%, 41% |
| 2334 (P) | 150 | 47%, 3%, **51%** | 59%, 0%, 41% |
| 2335 (B) | 150 | 46%, 2%, **52%** | 51%, 0%, 49% |
| 3320 (P) | 150 | 49%, 1%, **50%** | 53%, 3%, 44% |
| 3321 (B) | 150 | 51%, 1%, **48%** | 49%, 2%, 49% |

- **Por quê:** o MB de parada é onde o decodificador percebe o erro, não onde o erro está. O trecho lido certo nunca
  encolhe com um bit certo, mas o erro seguinte pode ser percebido mais cedo.
- **O tamanho do recuo:** mediana de 45 (o 11) a 111 MBs, máximo de 747.
- **Fora de ordem** (um dos 9 erros seguintes, com o primeiro ainda errado): recua em 21% no 11 e em 45% a 54% nos outros.
- **Só no 11 o avanço separa um pouco** o certo do errado (52% contra 33%); nos quatro de cena, não separa.

**Conclusão:** em dano denso, um passo do `mapa` não prova nem reprova um bit. **Limites:** dois sorteios do
dano por quadro (o 11 tem o real), ±8 pontos em 150 testes e ±11 em 75, e trocas que criariam `00 00 0x` ficaram fora. Com um
erro só no quadro não vale: ali o bit certo o leva até o fim.

**Como se mediu:** o `mapa` sobre uma cópia temporária do MP4 com as versões no fim do arquivo, cada uma depois do seu
IDR e do que ela referencia; sem dano, as cinco dão 8.160. O script é avulso (`logs/lab/recuo.py` e `recuo2.py`, só na máquina).

## 14. A busca bloco a bloco do quadro 13: `feixe.py` e `feixe_bloco.c` (2026-12-29)

**O que é:** a busca da fileira 54 do quadro 13, que anda um bloco por vez e guarda as 60 melhores hipóteses. O que ela achou está no
`RASTREIO.md`; aqui fica só a ferramenta. **Tudo o que sai dela é hipótese:** nos controles da parede a leitura certa se perde no 3º bloco.

```bash
python tools/lab/feixe.py lista olho81b 87 5          # as 5 melhores do bloco 87, com `offset bit`
python tools/lab/feixe.py novo olho93b olho81b 87 1   # busca nova, só com a 1ª da lista
python tools/lab/feixe.py avanca olho93b 6            # seis blocos adiante (~2 s cada; com --tres 60, ~14 s)
python tools/lab/feixe.py controle 4 3 --tres 4       # o mesmo numa fileira boa, com erros plantados
```

- **O que fica só na máquina:** as redes do juiz, os moldes da parede e as buscas, em `logs/lab/feixe13/` (vêm de imagem da família). Sem essa
  pasta a ferramenta não roda.
- **As redes e os moldes se refazem** desde 2026-12-31, só com o repositório e o filme: `python tools/lab/treina_juiz.py`, com `exemplos`, `moldes`, `treina` e `junta`, nessa
  ordem (~5 min ao todo). Saem iguais aos de `feixe13/`: os 2.590.612 bytes das redes e os 57 moldes. Isso exige o numpy do MSYS2 e 5 núcleos por rede; com o Python do Windows os
  pesos saem outros (correlação de 0,99), porque a soma arredonda diferente, e o juiz sai tão bom quanto: dúvida de 2,43 e 3,01 bits por bloco com os dois juízes (sorteios 3 e 4 da §15), iguais às das redes em uso.
- **Ainda só em roteiros avulsos** (`logs/lab/juiz13/`): a estampa e o contorno das flores, que são os indícios da busca da fileira 54, e as provas antigas do juiz.
- **Só serve ao quadro 13:** o cabeçalho, a fileira e o começo do dano estão fixos no topo do `feixe.py`.
- **Quem monta a imagem é o `monta_p.h`** (desde 2026-12-30), só o bloco que se lê; o FFmpeg só faz as 3 referências, uma vez. Não faz o filtro de borda,
  que no QP 10 deste quadro não age; se o cabeçalho pedir outra coisa, o `feixe.py` para.
- **Mexeu nesses arquivos? Rodar `python tools/testes/confere_feixe.py`** (~8 s): 21 casos contra a referência, notas que não dependem da ordem e a peneira.
- **Prova:** os blocos 82 a 93 refeitos desde a partida dão as mesmas hipóteses que os roteiros avulsos, na mesma ordem e com os mesmos bits e notas,
  nos 12 blocos; a soma muda na 6ª casa decimal, por arredondamento. O controle 4 também saiu igual nos 2 blocos comparados. As imagens das opções
  e a cópia em `logs/hipoteses_q13/` ainda saem dos roteiros avulsos.

## 15. A busca com a chave da memória e o juiz de símbolos (2026-12-31)

**O que é:** a busca bloco a bloco do quadro 13, refeita em cima de dois achados. Só testa as trocas que a memória permite (`RASTREIO.md`, "A chave da memória"), até 12 por
bloco, e soma ao juiz de imagem um segundo juiz. Pela primeira vez a leitura certa **sobrevive e vai para o 1º lugar** em vez de se perder no 3º bloco.

```bash
python tools/medidas/chave_flash.py confere                # a chave: as provas (~3 s)
python tools/lab/busca_chave.py confere                    # o juiz e a busca: as provas (~12 s)
python tools/lab/busca_chave.py duvida 3                   # quanto cada juiz separa, com o sorteio de erros 3 (~13 s)
python tools/lab/busca_chave.py controle 50 48 12 1        # a busca inteira contra a resposta (minutos; salva a cada bloco)
```

**O juiz de símbolos** (`simbolos.h`). Um modelo prevê cada símbolo que o CABAC lê, com o que veio antes: vizinhos, DCT da previsão, salto na borda, brilho. A nota é quanto ele
acerta a mais que o próprio CABAC. Leitura certa é previsível; lixo sai como sorteio. Aprende em ordem, no próprio quadro, até o bloco que vai julgar; não tem treino à parte.
- **Ganho nas fileiras 44 a 53:** 6,8 bits por bloco. Vem dos sinais (29%), do nível acima de 1 (32%) e dos blocos com resíduo (11%). Com valores sorteados, -0,17.
- **O vazamento que quase passou:** a primeira versão dava 12,6 bits por bloco. Nos blocos intra, a "previsão" consultada já tinha o resíduo somado: o modelo via a resposta. Repondo o defeito
  de propósito (só nos blocos intra 4x4), o ganho vai a 9,4 e o controle sorteado continua em -0,17: ele não acusa. Quem acusa é mudar um coeficiente e exigir iguais todas as previsões anteriores: 2.459
  mudanças com o defeito, 0 em 5.865 sem ele. **Juiz novo que olha a imagem passa por essa prova** (armadilha 71).

**Quanto separa.** Erros plantados como a memória erra, começo certo, 78 blocos das fileiras 50 a 53. A dúvida é log2 de 1/(chance da certa):

| dúvida média, em bits por bloco | sorteio 1 | sorteio 3 | sorteio 4 |
|---|---|---|---|
| só a chave | 7,90 | 7,30 | 7,80 |
| com o juiz de imagem | 4,22 | 3,26 | 4,33 |
| com o de símbolos | 3,94 | 3,33 | 3,86 |
| **com os dois** | **2,85** | **2,43** | **3,01** |
| certa em 1º: imagem → os dois | 29 → 37 | 32 → 39 | 33 → 44 |

Blocos em que a certa foi lida: 68, 74 e 76 de 78. Os pesos (0,8 e 0,6) saíram dos sorteios 1 e 2; o 3 e o 4 são novos, nos mesmos lugares.

**A busca encadeada,** feita com a versão de laboratório, de mesma conta:
- **Fileira 50, colunas 48 a 59, sorteio 1** (140 vagas, 200 mil leituras, 24 processos, 464 s): a certa vai de 21º a 132º e, no bloco de 7 trocas, a **1º**, com 3 hipóteses vivas. Os 7
  primeiros blocos (17 trocas) saem certos em todas as vivas. No 12º a certa está em 31º: os últimos blocos só se decidem com os seguintes.
- **Fileira 51, colunas 49 a 52, sorteio 2** (400 vagas, 40 mil leituras): 164º, 100º, **1º**, 1º; 9 de 9 trocas certas e nenhuma inventada. Cortada por tempo no 4º bloco.
- **Fileira 50, sorteio 2:** cortada por tempo no 2º bloco, com a certa em 302º de 500.

**Os limites, para não prometer demais:**
- Os dois casos que chegaram **não tinham erro fora dos suspeitos**, e a busca só olhava os suspeitos. No filme, uns 5% ficam fora. Com `--fora` ela os alcança, mas gasta o limite de leituras.
- **Fileira 52, colunas 48 a 50:** a certa fica uns 35 atrás nos dois sorteios. O juiz de imagem não gosta dela. Não resolvido.
- **Limite pequeno engana:** com 15 mil leituras a certa de um bloco de 7 trocas (a 190 mil) nem é lida, e a busca também não acha as falsas boas; por isso, comparar a soma da certa com a da melhor achada parece melhor do que é.
- **Na fileira 54** rodou com a rede da §18 e a parede aparece até o bloco 82 (`RASTREIO.md`, "Fileira 54 do quadro 13"). Só serve ao quadro 13, e precisa das redes e dos moldes de `logs/lab/feixe13/`, que o `treina_juiz.py` refaz. O juiz de símbolos não precisa deles.

**Peças:** `simbolos.c` e `simbolos.h`; ganchos no `leitor_pb.h` e no `monta_p.h` (vazios para quem não os liga); o modo pela chave no `feixe_bloco.c`. A busca antiga (§14) dá as mesmas notas,
byte a byte. O ganho por bloco varia com o arredondamento do compilador (até 1,8 bit num bloco; a média não muda): sem `-ffast-math`, esta versão e a de laboratório
dão valores idênticos nos 6.480 blocos.

## 16. Dano curto no começo do quadro: a prova pelo resto limpo (2026-12-31)

**O que é:** `tools/lab/zona.py`, para P e B em que o bloco ruim só pega o começo. Testa **todas** as combinações de trocas em bits suspeitos (`RASTREIO.md`, "A chave da memória") e lê o
quadro até o fim com cada uma. Quem prova é o resto limpo: leitura errada morre nele. Não usa juiz de imagem nem de símbolos, e por isso serve com as referências quebradas.

```bash
python tools/lab/guia_pb.py lista                 # os quadros como estão hoje, em logs/guia/pb/
python tools/lab/zona.py confere                  # as provas (~25 s)
python tools/lab/zona.py controle 7 2             # 2 quadros íntegros com 7 erros plantados
python tools/lab/zona.py busca 2792 0 9           # o quadro do filme, até 9 trocas (~20 s)
```

| teste | leituras | resultado |
|---|---|---|
| 5 B íntegros, 6 a 8 erros plantados em 307 bits, 46 a 52 suspeitos | 490 milhões | a certa volta nos 5, e é a única de menos trocas |
| os mesmos, com uma troca a mais que a certa | (incluídas) | em 2 dos 5 fecham também 1 ou 2 leituras com uma troca a mais |
| **2792**, até 9 trocas | 67,6 milhões | **uma fecha, com 8 trocas** |
| 2792 com 49 bits sorteados no lugar dos suspeitos, 18 listas, até 8 trocas | 177 milhões | nenhuma fecha |
| 2792 já com as 8, mexendo em 1 ou 2 bits quaisquer do trecho | 22.958 | nenhuma fecha |
| **765**, até 10 trocas | 1,67 bilhão | nenhuma fecha |

- **Limites:** só acha o que está todo em bit suspeito, e o preço cresce umas 4 vezes por troca nessa altura. Com 49 suspeitos, o esperado é 10,7 trocas. Os casos com troca fora dos
  suspeitos ou acima do teto foram pulados no controle; não contam como acerto.
- **Fechar não é imagem boa:** a sintaxe não depende das referências, mas a imagem sim.
- **Peça mexida:** o `leitor_pb.h` ganhou o `POR_FIO`, vazio para quem não o liga; o `leitor_pb.c` dá a mesma saída.

**A árvore com piso** (mesmo dia; fora do código, em `logs/lab/curto/`). Para trechos com mais suspeitos do que a busca completa alcança: desce por todas as leituras cuja nota nunca cai abaixo do piso. Nota = ganho do juiz de símbolos + log2 da
chance de cada troca. Quanto menos o caminho certo perde no meio, menor o piso de que se precisa.

| juiz de símbolos, 40 controles com ~50 suspeitos | perda mediana do certo | cabe em −24 | cabe em −30 |
|---|---|---|---|
| 6 B vizinhos | 23,1 | 20 | 26 |
| os mesmos, olhando também o mesmo MB no vizinho mais perto | 18,4 | 22 | 25 |
| 12 vizinhos, olhando o mesmo MB | 16,3 | 24 | 27 |
| **12 vizinhos, em duas voltas** | **14,8** | **24** | **30** |

- Em 4 controles com 7 a 12 erros, piso −24 (2340, 2345, 2356 e 3404), fecha **uma só leitura, e é a certa**, em 7 a 51 s. No 2340 e no 2345 a busca parou no teto de leituras, então ali "uma só" vale para o que foi visitado.
- **Não julgar os MBs da tarja:** o juiz cobrava ~0,06 bit por MB pulado, e o caminho certo chegava à cena devendo 66 bits. Nos 960 primeiros MBs a nota dele fica em zero.
- Ensinar com vizinhos parecidos vale mais que o peso: pôr o mais perto por último, sem olhar o mesmo MB, piora (24,4).
- O que ela deu nos quadros do filme está no `RASTREIO.md`, "Quadros de dano curto".

## 17. O juiz de símbolos em IDR (2026-12-31)

O `simbolos mede` passou a ler IDR (`FATIA_I=1`), a aprender antes em outros quadros (`ANTES`) e a consultar a imagem de um quadro parecido (`GUIA`); o uso está no topo do `simbolos.c`.
Os 5 IDRs bons medidos se leem inteiros, os 7.200 MBs pedidos.

**Quanto é preciso.** Com a chave, a dúvida de um bloco ruim é de **0,135 bit por bit lido** (16% de suspeitos, 22% deles trocados, 0,15% fora). Sem ela, a 3,5%, é 0,219.

| ganho por bit lido, fileiras 20 a 59 | sozinho |
|---|---|
| 2333 (QP 13) | 0,084 |
| 3426 (QP 15) | 0,090 |
| 3397 (QP 18) | 0,095 |
| 3348 (QP 22) | 0,098 |
| 3319 (QP 23) | 0,081 |
| 2333 com valores sorteados | -0,004 |

- **Não olha a resposta:** no 2333, 8.839 alterações e nenhuma previsão anterior muda; no 3426 com guia, 6.106 e nenhuma.
- **Muito acima do juiz da §7** (0,0076), que resumia cada MB em 22 números; este prevê símbolo por símbolo. Ainda é só 60% a 72% do que falta.
- **No começo da cena é pior,** porque o modelo ainda não aprendeu (MBs 960 a 1.959, em 4 deles): 0,057 a 0,074. Ensinado antes nos outros 5 IDRs, sobe para 0,070 a 0,093.
- **Quadro vizinho como guia: quase nada em cena com movimento.** O IDR com o último quadro do GOP anterior, codificado à parte: 0,0835 → 0,0853 (3426), 0,0925 → 0,0937 (3397), 0,0953 →
  0,0965 (3348). O controle mostra que o caminho funciona: com a própria imagem como guia vai a 0,46, 0,52 e 0,62.
- **Não medido:** o guia em cena de câmera parada com quadro independente. O 2333 com o 2336 dá 0,295, mas não vale: o 2336 foi codificado a partir dele.

**Ensinado com os IDRs de começo limpo (`tools/lab/juiz_idr.py`).** 81 dos 131 IDRs têm o começo fora de bloco ruim: 122.709 MBs de cena que servem de aula. Cada um ensina só até o último MB
antes do bloco ruim; os que morrem antes disso ficam de fora. O quadro medido nunca ensina a si mesmo. Ganho por bit nas fileiras 8 a 10, as três primeiras da cena:

| IDR | sozinho | 2 professores | 8 | 20 | 80 | 80, só a fileira 8 |
|---|---|---|---|---|---|---|
| 2217 (QP 11) | 0,058 | 0,114 | 0,119 | 0,121 | 0,122 | 0,149 |
| 2159 (QP 13) | 0,056 | 0,088 | 0,106 | 0,110 | 0,112 | 0,132 |
| 2583 (QP 12) | 0,055 | 0,104 | 0,111 | 0,112 | 0,113 | 0,124 |
| 2641 (QP 12) | 0,064 | 0,110 | 0,125 | 0,125 | 0,125 | 0,141 |

- **O começo da cena deixou de ser o ponto fraco:** o ganho dobra. Com 20 professores já se tem quase tudo; mais quadros não resolvem o resto.
- **Quanto um guia informaria:** a própria imagem do 2217 borrada em 3, 5 e 9 pontos dá 0,181, 0,152 e 0,134 na fileira 8, contra 0,120 sem guia. O que ajuda é o grão, que nenhum outro quadro tem.

**A busca caberia?** `juiz_idr.py largura` responde sem rodar busca: a maior subida da dívida (preço das trocas menos ganho do juiz) no caminho certo é, em log2, um teto médio de quantas hipóteses
falsas passam na frente. Uma busca daqui sustenta uns 2^17 a 2^20. **Chegar a 0,135 por bit só empata;** para não perder a certa em milhares de bits é preciso folga, e isso não estava dito aqui.
A conta não foi conferida contra uma busca de verdade em IDR, que não existe. Resultado para o 2304 no `RASTREIO.md`, "IDR 2304 com a chave".

## 18. O juiz forte: uma rede sobre o de símbolos (2026-12-31)

`tools/lab/juiz_forte.py mede` (~15 s) treina no quadro 13, fileiras 8 a 48, e mede nas 49 a 53. **0,128 → 0,167 bit por bit, 30% a mais.**

| símbolo | bits no CABAC | juiz | com a rede |
|---|---|---|---|
| sinal, luma | 4.407 | 31,6% | 34,7% |
| **sinal, cor** | 670 | 3,8% | **28,1%** |
| nível > 1 | 2.907 | 32,8% | 39,4% |
| nível | 1.172 | 10,6% | 13,6% |
| mapa | 6.787 | 5,1% | 7,2% |
| **último** | 3.175 | 8,9% | **14,8%** |
| **tem resíduo** | 6.554 | 10,4% | **16,3%** |
| tipo, vetor, cbp | 8.174 | 6,2% | 7,4% |

- **O ganho veio da informação nova, não do tamanho da rede** (`campos_rede.h`): quanto a borda do bloco ainda pede de cada coeficiente, **descontados os já lidos**, em luma e em cor. O `simbolos.h` não olhava imagem nenhuma na cor.
- **Outros quadros não ajudam o 13:** com mais 8 P das ilhas boas, 0,162 contra 0,164. Ele se ensina melhor sozinho.
- **Aprender no caminho** (prevê o bloco, depois aprende com ele): 0,165 → 0,167. Nas colunas 0 a 14, onde entra um objeto de textura nova, 0,081 → 0,097; ali a rede sozinha errava com confiança.
- **Teto à vista:** as três últimas ideias pararam entre 0,162 e 0,167.
- **Vazamento, de novo:** a 1ª medida deu 1,40 vez, e parte era falsa. Dois campos diziam se o MB é intra, na hora de prever o tipo. O `mede causal` não pegava, porque só mexe em coeficientes. Hoje ele confere os campos um a um, na luma e na
  cor (6.273 alterações, 0 mudam); os campos de tipo se conferem lendo o código.

**Na busca** (`busca_chave.py --rede`, mesmo dia). O juiz rápido ordena todas as leituras, e a rede (`rede_juiz.h`, em C) julga as melhores de cada hipótese (1.500 nesta medida, 400 hoje). Nas colunas 44 a 55 das fileiras 49 a 53, a dúvida por bloco cai de 3,46 para 2,79
bits e de 2,72 para 2,18 (sorteios 3 e 4, 54 e 55 de 60 blocos; os pesos saíram dos sorteios 1 e 2: imagem 0,4, rede 0,6). O C e o Python dão a mesma nota (diferença média de 0,0004 bit por bloco).

```bash
python tools/lab/juiz_forte.py mede && python tools/lab/juiz_forte.py rede 49 && python tools/lab/juiz_forte.py rede 54    # os pesos (~45 s)
python tools/lab/treina_juiz.py moldes44                                                                                  # os moldes desde a coluna 43
python tools/lab/busca_chave.py controle 53 44 5 4 --rede --fora --vagas 100 --leituras 60000                             # contra a resposta
python tools/lab/busca_chave.py fileira54 13 --rede --fora --vagas 200 --leituras 60000 --processos 14                    # a fileira 54 (~5 min)
```

**Uma passada só** (mesmo dia): o `simbolos busca` enumera e julga as leituras de uma vez, e só as 400 melhores passam pela rede e pelo juiz de imagem (`LISTA` no `feixe_bloco.c`). Com 60 mil leituras, uma hipótese cai de ~2,7 s para 1,2 s; com 20 mil,
fica em ~0,6 s. Nas mesmas leituras, a nota rápida e a de imagem saem idênticas às de antes, em 8 hipóteses. Quando o limite de leituras corta uma faixa de custo no meio, o que entra pode mudar (num dos 8, 14 mil de 20 mil em comum).

O `feixe_bloco.c` ganhou um teto de 40 tentativas por leitura pedida: em hipótese errada quase tudo morre, e ele ficava minutos preso. O que se achou está no `RASTREIO.md`, "Fileira 54 do quadro 13".

**A lista guiada** (mesmo dia). A busca perdia a certa de repente, do 1º lugar para fora, porque ela nem era tentada: a lista ia por número de trocas. Uma leitura e a mesma com mais uma troca no bit t são iguais até t, e a nota de um símbolo só depende
dos anteriores; então a nota até t é exata (o `confere` prova: diferença abaixo de 0,001), e o `simbolos.c` abre primeiro os começos de melhor nota parcial (`guiada`; `CEGA=1` volta à antiga).
- Bloco de 91 bits com 8 trocas (52/85, sorteio 1): fora da lista cega de 20 mil e dentro da de 100 mil; na guiada, aparece com 3 mil.
- Busca inteira, 3 mil leituras e 120 a 133 vagas, 11 trechos das fileiras 49 a 53 (4 deles com a estampa): a certa segue viva no fim em **7 com a guiada e 3 com a cega**. Em nenhum a cega ganhou.
- Na fileira 54, 5 mil guiadas acham o caminho nos blocos 84 a 88 com as mesmas notas de 100 mil. Um bloco com 600 vagas leva 17 s; antes, 1.000 vagas levavam ~50 s.
- ~~O que ainda se perde é por nota ruim da certa num bloco, não por falta dela na lista.~~ **Errado** (2027-01-01): em 12 de 17 perdas é por falta dela na triagem, logo abaixo.

**A triagem larga** (2027-01-01, `--fundo 40`). Cada hipótese lia ~3.000 combinações, e só as 400 melhores da nota rápida iam à rede e ao juiz de imagem. Medida a nota do caminho verdadeiro em 21 controles longos, com 17 perdas: em 12 a leitura certa
**não chegou aos juízes**; nas outras 5 ela chegou, e a nota é que caiu.
- Em 5 das 12 ela estava entre as 3.000, do 503º ao 2.307º lugar da nota rápida; em 4 só aparece com 30 mil leituras; em 3 nem assim. Nessas 9, os juízes a poriam entre as 40 primeiras em 6.
- Depois da perda o caminho verdadeiro costuma subir muito acima do que venceu (61 contra 21 num caso).
- Com as 30 primeiras hipóteses lendo 30 mil e mandando 2.000 aos juízes, 6 de 11 perdas são atravessadas (antes, nenhuma), e em 4 a certa seguia viva quando o tempo (110 s) acabou. Na fileira 54, 40 fundas dão o mesmo que 400.
- As buscas fundas de 2026-12-31 (200 mil e 2 milhões de leituras) não viram isso porque quase não mexeram nas 400.
- ~~**Falta:** a nota rápida ordena mal a certa.~~ **Não era a nota** (mesmo dia): era a fila, logo abaixo.

**A fila matava a certa de fome** (2027-01-01, pedido do usuário). Quase toda leitura com erro morre antes do fim do bloco. Nesse caso o começo dela, que estava certo, recebia um chute de −0,15 por bit no lugar da nota, e toda troca que só vinha adiante ia para o fim da fila.
- O caso: bloco de 169 bits, 1ª troca no bit 104. A certa vale 24 pontos, 14 acima da melhor achada, e não aparecia em 30 mil leituras. Com a nota de verdade do começo (`metade`, no `simbolos.c`), é a 10ª a ser lida.
- **Outro erro, da mesma semana:** os símbolos sem bloco usavam o resto da última leitura tentada, não o do MB anterior; a nota da rede mudava com a ordem das leituras (2,9 contra 2,3 bits). Consertado com `resta` e `volta`.

600 blocos com erros plantados por célula, com o começo certo (sementes 51 a 55), em quantos a certa não chega aos juízes:

| busca | leituras | perdidos |
|---|---|---|
| como era | 3.000 | 35 |
| chance de cada célula (`--celula`) | 3.000 | 26 |
| e a rede guiando a fila (`--guia`) | 3.000 | 18 |
| **e a nota do começo de quem morre** | 3.000 | **11** |
| a mesma | 400 | 24 |

Das 11, quase todas são blocos em que o juiz dá nota ruim à certa (fileira 52, colunas 48 e 49): isso a fila não conserta.

**Ler enquanto der para alcançar a primeira** (`--folga 12`). Cada hipótese para quando o melhor começo da fila dela cai 12 pontos abaixo da 1ª: as boas leem milhares, as ruins nenhuma. Com 3.000 vagas, um bloco leva de 2 a 30 s e a busca fica quase completa dentro da folga.
- Fileira 51, semente 71: antes a certa sumia no bloco 51. Agora cai ao 1.768º lugar no 52, volta ao 1º no 53 e segue até o 95.
- **Cinco corridas inteiras desde a coluna 44:** três chegaram aonde o tempo deixou (blocos 90, 93 e 95) com a certa viva, entre 86 e 98 erros plantados. Duas a perderam, nos blocos 49 e 48, em que a nota da certa despenca. Na 52, são 40 pontos em 4 blocos.
- **Memória:** com 8.000 vagas e folga 18 o computador chegou a 0,3 GB livres, porque as filhas abaixo do corte ficavam guardadas. Hoje saem na hora; com 6.000 e folga 15, nunca menos de 5,3 GB livres.

```bash
python tools/lab/busca_chave.py fileira54 46 --rede --fora --celula --guia --folga 12 --corte 12 --vagas 3000 --processos 20      # até o bloco 88 (~10 min)
```

**Descartado no caminho:** fila dividida por pedaços do bloco (13 perdas contra 11 com uma só); cobrar na fila os suspeitos sem troca (18 → 19 a 22); 2ª passada com as trocas de fora dos suspeitos mais baratas (nada, na semente 55); pesos maiores para os juízes (bons no bloco isolado, 1,89 → 1,74 bit de dúvida, e ruins na corrente).

**Quanto crer em cada troca** (2027-01-01, `busca_chave.py confianca`): a subida da nota depois do bloco separa o certo do errado. Com 20 pontos ou mais, 1.707 de 1.709 blocos dos controles estão exatos; com menos de 2, 8%. Serve para qualquer saída
da busca com `--rede --fora`. Controles novos entram na conta sozinhos; rodar com `--desiste 12` para não gastar tempo depois que a certa some. Tabela no `RASTREIO.md`, "quanto crer em cada troca".

**Ensinar o juiz com a parede: ganho pequeno, fora do código** (mesmo dia; fileiras 49 a 53, colunas 55 em diante, por bit; roteiros em `logs/lab/estampa/`).

| rede | sem estampa | com estampa |
|---|---|---|
| geral, como hoje | 0,172 | 0,177 |
| treinada só na parede | 0,169 | 0,172 |
| geral, afinada na parede | 0,173 | 0,177 |
| geral, aprendendo no caminho | 0,174 | 0,177 |

- **A estampa** é a continuação dos 8 lugares cuja faixa de cima mais parece com a do bloco, no próprio 13 e em 6 quadros com a mesma parede. Só usa o que está acima, então é igual para todas as hipóteses. Parece com a certa 0,58 (mediana); repetir a linha de cima, 0,40.
- Controles, sem a rede: 0,1321 sem estampa, 0,1367 com ela, 0,1325 com ela fora do lugar. Um guia perfeito borrado em 9 pontos daria 0,169, e em 3 pontos, 0,408: falta o grão, que nenhum outro lugar tem.
- Na busca, em 6 trechos com a lista cega, os dois juízes quase empatam. Como testemunha da imagem ela é fraca: até as fileiras certas variam de −0,6 a 0,8.

A conta da busca com ela está no `RASTREIO.md`, "Quadro 13 com a chave".

## 19. A busca em IDR: rede própria, atividade e regras (2027-01-01)

`tools/lab/busca_idr.py` faz a busca da §15 num IDR de começo ruim, e `tools/lab/treina_idr.py` refaz a rede dela (os pesos ficam na máquina). Resultado no 2304: `RASTREIO.md`, "IDR 2304 com a rede de IDR".

**Por que passou a caber.** Ganho por bit no começo da cena, nos 4 IDRs de teste: 0,14 só com o juiz de símbolos ensinado, 0,214 com a rede, 0,219 com a atividade. E a chance de troca é a de cada célula
(`Chave.chance`; no 2304, de 11% a 17% nas suspeitas), não a média de 21% que o `juiz_idr.py largura` ainda usa. A largura do 2304 cai de 2^69–2^192 para 2^11–2^22.

**Atividade (`atividade.c`).** Os P e B que vêm depois do IDR se leem inteiros e só gastam bits onde há desenho. A média de até 12 deles diz onde a cena é lisa, sem olhar o IDR.

**O que se mediu em IDRs bons, e virou regra da busca:**

| regra | medida |
|---|---|
| as 2 primeiras linhas da fileira 8 são tarja | desvio de até 9 em luma e 7 em cor em 9.360 MBs; até 4 e 4 com QP até 12 (2.640 MBs) |
| o salto para o MB da esquerda tem teto | 34.784 MBs: 10, 14, 19, 28 e 58 em luma com até 20, 40, 80, 200 e mais símbolos |
| bloco liso repete a sintaxe do vizinho | 97% com atividade abaixo de 0,3; 67% até 1; 21% acima |
| ou alterna, com todos os sinais trocados | quem já alterna segue em 95% |

- **Sem a repetição a certa some no branco:** com ela, fica em 1º com 5 a 25 leituras vivas em 4 controles.
- **Em bloco liso a folga tem de ser larga (48):** uma troca fora dos suspeitos custa de 5,4 a 8,8 nats e o bloco rende uns 4. Com desenho, 18 a 30 bastam.
- **Aprender no caminho rende:** cada lote ensina o modelo enquanto as leituras dele concordam. No 2304 valeu +9 e +11 pontos nos blocos 1.077 e 1.078.
- **Quando travar num ponto fixo, medir a taxa de troca ali** (`TAXA`), antes de alargar a busca: no 2304 ela era de 33%, não 17%, e com o preço certo o sinal voltou.
- **Quando parar: embaralhar os suspeitos do ponto atual em diante** (`EMBARALHA=1`). Se a busca acha quase a mesma nota, dali para a frente ela acha acaso. Vale para qualquer busca com a chave.
- **Memória:** ~70 MB por processo, mais o do Python. Quatro buscas ao mesmo tempo deixaram a máquina com 1 GB livre: uma de cada vez.

## O que falta

- **Quadros B:** este vídeo não tem. O caminho é a cópia da §4, em
  x264 imitando o filme. Os P de
  câmera daqui servem de comparação para ver quanto os hábitos do x264 se
  afastam.
- **O teto da borda (2c):** procurar uma referência que aguente
  movimento, como compensar o movimento antes de subtrair, ou um limiar por
  fileira. Validar aqui e no banco do filme.
- **Dois erros perto (2f):** a busca de 2 bits separa a verdade quando o
  quadro só tem os dois. Aplicada no 2359 em 2026-12-22: nenhum dos 5,3 milhões
  de pares fecha (`RASTREIO.md`). Falta medir com três erros, em que nem o
  par certo fecha o quadro.
- **Dano denso:** encerrado **sem a chave da memória** (§15), que o reabre. A cópia estragada existe (§4); nem a busca (§5) nem o
  juiz (§6 em P e B, §7 em IDR, §11 com referências quebradas, §12 em cena parada) alcançam os 3,5% dos blocos ruins.
