# Os IDRs deste arquivo

Tudo o que se sabe sobre os quadros-chave: quantos são, onde estão, como é o
cabeçalho deles e o que já foi tentado. Um IDR é o único quadro que decodifica
sozinho, sem referência — por isso ele governa o que é reparável, e um GOP com
IDR quebrado está bloqueado por dependência, não por dano próprio.

## 1. Quantos são — e o `stss` erra dos dois lados

**O filme tem 131 IDRs, não os 128 que o `stss` marca.** O índice diz 132
porque conta o 1595, que não é IDR (seção 3).

**O próprio `stss` confirma, desde 2026-12-30:** remontado com os 131, difere
do arquivo em 91 de 4.320 bits (2,1%), no máximo 2 por byte — é dano, não outra
lista. O `sdtp` (byte 1.228 + quadro) dá a segunda prova: 0 no quadro de que outro
depende, 8 no B, e concorda com o `ctts` em 577 de 577 na parte limpa.

**Qual número os documentos usam:** 132 é o que o `index.txt` marca, com o
1595, que não é IDR (armadilha 57); 131 são os verdadeiros. Os "121 IDRs
quebrados" de 2026-09-14 vêm do índice antigo, o de 128 do `stss`, menos os 7
que decodificam; contando os verdadeiros, são **124** (131 − 7, medido em
2026-12-03, §8). As medidas antigas ficam com o número da época.

Descoberto varrendo os 3445 frames contra o molde do cabeçalho (seção 4). O
teste separa sem ambiguidade:

| | distância ao molde |
|---|---|
| IDR verdadeiro | **0 a 3 bits** |
| quadro comum | **8 a 14 bits** |

| | quadros |
|---|---|
| marcados no `stss` | 128 |
| **marcados que NÃO são IDR** | 1452 |
| **IDRs sem marcação** | 1437, 1466, 2441, 2554, 2913 |
| em disputa até 2026-09-18 | 1595: é P (§3) |

O `stss` mora no `moov`, que é justamente o átomo corrompido por bit-rot. O
`README.md` só garante `stsz`, `stco`, `stsc` e `ctts` — nunca houve motivo
para confiar nele.

Os cinco recuperados casam por **quatro sinais independentes**: distância 1–3
ao molde, tamanho de quadro intra (67–229 KB contra 8–70 KB dos comuns ao
redor), cadência de exatos 29 frames, e o `idr_pic_id` previsto pela sequência.

O 1452 falha pelos mesmos quatro: 14.766 B entre IDRs de 67–190 KB, fora da
cadência, distância **9**.

### Por que nem todo GOP tem 29 quadros (2026-12-03)

**Medido**, nos 131 GOPs verdadeiros (do IDR até o quadro antes do próximo; o
1595 não abre GOP):

- **104 têm 29 quadros.** Os outros 27 têm de 2 a 27: 87 (12), 215 (4),
  306 (17), 439 (17), 543 (21), 622 (25), 763 (22), 930 (23), 1069 (8),
  1135 (8), 1230 (9), 1297 (24), 1611 (14), 1770 (3), 1831 (2), 2065 (7),
  2420 (21), 2499 (26), 2786 (15), 2859 (25), 2971 (27), 3027 (20),
  3076 (21), 3184 (7), 3278 (12), 3348 (20) e 3426 (19).
- **Nenhum passa de 29, e todo GOP curto é seguido de um GOP de 29**: o IDR
  seguinte vem antes do prazo, e a contagem recomeça dele. É a cadência do §1
  com um teto: o codificador põe IDR a cada 29 quadros (~1 s a 29,97 fps), a
  não ser que antecipe um.
- **No único trecho em que se vê a imagem dos dois lados de cada IDR**
  (3319–3444), o único IDR antecipado é o 3368 (o GOP do 3348 tem 20), e é o
  único com corte de cena. A diferença média por MB contra o quadro exibido
  logo antes (busca de ±12 px, `MELHORIAS.md`, 2026-09-23) dá p50 **36** no
  3368 ← 3365, contra 1,0 no 3397, 2,2 no 3426 e 5,1 no 3348 (movimento), os
  três que vieram no prazo.

**Inferido, não medido:** os outros 26 GOPs curtos também acabam num corte de
cena. É o comportamento comum dos codificadores H.264 (IDR forçado quando a
imagem muda de repente), e é o que o 3368 mostra, mas nos outros IDRs
antecipados a imagem de um dos lados está quebrada e não dá para conferir.

**Os dois que não são corte:** o 3426 tem 19 quadros porque o filme acaba no
3444; e o 1595, que o índice marca como IDR (§3), partiria o GOP do 1582 em
13 + 16 — contado certo, o 1582 tem os 29 normais.

**Consequência para o plano:** consertar um IDR não rende 29 quadros nos GOPs
curtos — o do 215 tem 4, o do 1831 tem 2. O painel (`tools/medidas/painel.py`)
conta pelo tamanho real de cada GOP.

## 2. A causa: um desempate por ordem de lista

O `ferramentas.py base` encaixa o byte de cabeçalho do NAL no valor mais
próximo de `PREF = [0x01, 0x41, 0x65, 0x21, 0x61]` por distância de Hamming.
Quando dava empate, **desempatava pela posição na lista**.

O byte `0x45` fica a exatamente 1 bit de `0x41` (comum) e de `0x65` (IDR). A
ordem dava `0x41` — e foi assim que 1437, 1466, 2554 e 2913 viraram quadro
comum. Pior: isso também explica por que varrer o arquivo procurando NAL tipo 5
não os encontrava. **A evidência tinha sido apagada pela nossa própria
ferramenta antes de qualquer busca.**

No sentido inverso, `0x25` empata entre `0x65` e `0x21`, e o 1452 era promovido
a IDR sem ter cabeçalho de IDR.

**Corrigido:** o empate agora se resolve pelos 17 bits fixos que seguem o byte
NAL num IDR, que são evidência e estão no arquivo, e o critério é simétrico —
decide para os dois lados. Regerar o base muda exatamente 5 bits em 5 quadros.

## 3. O caso 1595

**RESOLVIDO em 2026-09-18: o 1595 NÃO é IDR.** A terceira fonte que a tabela
abaixo dizia não existir existe: os cabeçalhos dos quadros seguintes. Dos 9
cabeçalhos legíveis de 1596 a 1610, **9 continuam a sequência do IDR 1582**
(`frame_num` 5–8, POC 26–54) e **nenhum reinicia** a partir do 1595. Ele é o P
daquela posição (`frame_num` 4, POC 32), com o byte NAL corrompido de `0x41`
para `0x65` (2 bits). Consertá-lo não fecha: com o byte certo o cabeçalho segue
inválido e não há solução em até 2 bits a mais — fica como está, mas nenhuma
ferramenta deve mais contá-lo como IDR (o `cabecalho_slice.py` já não conta).

Tratá-lo como IDR custou caro uma vez: o lote de cabeçalhos de 2026-09-18
"consertou" `frame_num`/POC certos em 6 quadros contando a partir dele, e os 6
perderam a imagem. Revertido no mesmo dia (`data/lotes/patches_cabecalho.txt`).

O registro anterior, mantido como estava:

Único em disputa, e fica **como o arquivo o tem**:

| a favor de ser IDR | contra |
|---|---|
| byte NAL cru é `0x65`, tipo 5, sem patch nenhum | 62.953 B, abaixo da faixa dos IDRs vizinhos |
| — | está 13 frames depois do 1582, que por sua vez está a 29 do 1611 |
| — | a cadeia `1582=60 → 1611=61` não deixa vaga de `idr_pic_id` para ele |

A norma permite repetir `idr_pic_id` quando os IDRs não são unidades de acesso
consecutivas, então a sequência não é prova absoluta. Diante de evidência que
se contradiz, **a decisão é não fabricar em nenhuma direção**: o byte cru fica
intocado e nenhum cabeçalho de IDR é forçado nele.

Houve dano nosso aqui, já desfeito: seis bits forçando o prefixo canônico de
IDR foram anexados e depois revertidos.

## 4. O molde do cabeçalho de slice

Medidos os 12 campos nos IDRs que decodificam, **dez são constantes**:

```
first_mb=0   slice_type=7   pps_id=0   frame_num=0   poc_lsb=0
no_output_prior=0   long_term_ref=0   deblk_idc=0   alpha_div2=-1   beta_div2=-1
```

Livres só `idr_pic_id` e `slice_qp_delta`. Logo o cabeçalho inteiro se gera de
dois números — e o gerador do `molde_idr.py` **reproduz bit a bit** os
cabeçalhos íntegros, inclusive os comprimentos, que variam de 60 a 66 bits
porque os dois livres são de tamanho variável.

Isso transforma conserto de cabeçalho em aritmética de bitstream. O decoder não
entra.

As flags que governam o formato vêm do PPS `68eb7352`, decodificado:
`entropy_coding_mode=1` (CABAC), `bottom_field_poc_present=0`,
`deblocking_control_present=1` (por isso os campos de deblocking existem no
cabeçalho), `redundant_pic_cnt_present=0`, `pic_init_qp=26`.

### `idr_pic_id` é o ordinal do IDR

Incrementa de 1 a cada IDR, **sem exceção**. Valia em 126 dos 131 na primeira
medição, e as cinco exceções eram quadros onde nós mesmos tínhamos escrito
valor degenerado — corrigidos, a regra fecha.

Levou tempo a enxergar porque a medição estava contaminada: incluir cabeçalhos
danificados no ajuste fazia a regra parecer uma função degrau não monotônica de
quatro parâmetros. **Ajustar regra com dado danificado faz a regra parecer mais
complicada do que é** — é a armadilha 15 numa forma nova.

### `slice_qp_delta` não é previsível

Varia por quadro, entre **−17 e −2** nos 97 cabeçalhos nunca danificados
(QP 9 a 24), concentrado em −14/−12. Dá para limitar a faixa, não para prever o
valor.

## 5. Estado dos cabeçalhos

**130 dos 131 estão fechados.** Sobra um:

| IDR | situação |
|---|---|
| 3290 | dois cabeçalhos empatados em 5 bits: `qp_delta` −6 (QP 20) ou −3 (QP 23) |

Não é problema de tempo. São dois valores igualmente distantes do que está no
arquivo, e o `qp_delta` é o único campo sem aritmética que o preveja. Deixar o
decoder desempatar não funciona: o 3290 morre no byte 10 e produz campo
uniforme com qualquer cabeçalho.

Fica como está. Cabeçalho ambíguo não custa nada, e se o corpo dele algum dia
for atacado, testar os dois candidatos é trivial — e aí haverá com que comparar.

## 6. O que os IDRs quebrados mostram na tela

Triagem feita com **linhas idênticas**, não com blocagem — blocagem não separa
listra de cena, e foi por isso que o IDR 1712 entrou uma vez na lista dos
promissores sendo 71% propagação (armadilha 18).

| estado do quadro | IDRs |
|---|---|
| não produz imagem nenhuma | 17 |
| 100% listra | 20 |
| 75–100% | 3 |
| 50–75% | 74 |
| 25–50% | 6 |
| **abaixo de 25%** | **1** — o IDR 1773 |

**Um único IDR quebrado tem imagem quase íntegra.** O 1773 decodifica 97,6% do
slice — dos bytes; em macroblocos, o `mapa` dá 6.960 de 8.160, com erro de MB
na fileira 58 (2026-12-03) — e tem 11 linhas de listra, concentradas em 933–949; o defeito é que a
tarja inferior não existe, porque o conteúdo da última fileira vaza para baixo.

Os 17 sem imagem morrem todos entre o byte **10 e o 12**, ou seja dentro do
cabeçalho de slice. Com `LOG=1` o decoder nomeia o campo: `slice_qp_delta` no
3290, `disable_deblocking_filter_idc` no 1452, `slice_alpha_c0_offset_div2` no
2786.

## 7. O que já foi tentado e não funciona

| tentativa | resultado |
|---|---|
| 1 bit no NAL inteiro do 1773 (274.496 candidatos) | 26.865 "soluções", **todas** com tarja entre 126 e 221 contra 16,00 |
| 1 bit no NAL inteiro do 1143 (405.040 candidatos) | 10 soluções, todas reprovadas por tarja e por imagem |
| 1, 2 e 3 bits na janela do cabeçalho dos 17 sem imagem | **zero**, com aceite de imagem correto |
| as 45 "soluções" antigas do `idr_full.txt` | **44 de 45 não fazem mais nada** — são de antes do juiz de imagem |

**Consertar o cabeçalho não recupera imagem.** Os cinco IDRs recuperados do
`stss` decodificam cinza liso, igual aos 17 — o dano continua pelo corpo do
slice. Coerente com o dano deste arquivo ser em rajada e não espalhado
(armadilha 20): onde a rajada pega, pega o NAL inteiro.

O ganho dos cabeçalhos é outro, e vale por si: **cabeçalho provado é verdade
que nunca precisa ser refeita**, ao contrário de reconstrução de
pixels, que se descarta a cada mudança a montante. Toda varredura futura nesses
quadros parte de cabeçalho correto em vez de procurar bit num NAL que já tem
bits sabidamente errados.

## 8. Números de hoje — IDRs medidos em 2026-12-03; patches em 2026-10-01

Medido com o `mapa`, o `serie` (`TARJA=1`) e cada IDR sozinho no ffmpeg
(`-threads 1`, log de erro e de ocultação); o estado de cada um está no painel
(`tools/medidas/painel.py`).

| | |
|---|---|
| IDRs no índice | **132** — 131 verdadeiros (o 1595 não é IDR, §3) |
| bons: chegam aos 8.160 MBs **e** passam no critério rigoroso | **7** — **0**, 2333, 3319, 3348, 3368, 3397, 3426. São os únicos que chegam ao fim no `mapa`, e os mesmos 7 já chegavam sem patch nenhum |
| quebrados | **124**: |
| — o slice acaba cedo, **sem erro de MB**, e o resto é ocultação (armadilha 59) | **72** — em todos, o `mapa` dá exatamente 8.160 − ocultados |
| — erro de MB | **48** |
| — sem imagem | **4** — 901, 1011, 1437, 2130 |
| onde os quebrados param (fileira, de 0 a 67) | mínima 7, mediana 12, máxima 58; 41 antes da 10, 57 de 10 a 19, 18 de 20 a 29, 4 a partir da 30 (1143, 1683, 1773 e 1802) |
| cabeçalhos válidos e no esperado pelo `ctts` | **131 de 131** (no arquivo cru: 96) |
| IDRs com algum bit do `patches.txt` | 57; 36 andam no `mapa` contra o arquivo sem patch, nenhum passou a bom |
| `patches.txt` | **10.673** linhas (1.830 + 781 de cabeçalho de slice, 2026-09-18, + 33 de cauda de IDR e 475 de cauda de P/B, 2026-09-24/25, + 873 do frame 11 e 943 da tarja de cima, 2026-09-28, + 406 dos B 10 e 12, 2026-09-29, que tiraram 2 linhas, + 7 escapes, + 325 do nível B da cabeça e 51 escapes, + 6 de cabeçalho do 14 e do 15, + 48 da tarja do 15, + 129 do QP e da tarja do 17 e do 19, + 22 do GOP 29, + 27 do GOP 58 e −1, a determinística do 63, + 675 dos irmãos de GOP e −25 determinísticas da armadilha 63, + 2 da tarja do 137, + 1 do fim do 1773, + 1 do 336, + 2 do fim do 1295, + 11 e −6 dos cabeçalhos do 2777, 3207, 3208 e 3213, + 3.980 das tabelas do áudio, + 203 e −20 do começo do cabeçalho pelo `ctts`, 2026-12-30, + 8 do 2792 e −167 das caudas de P/B, 2026-12-31, + 53 do resto do cabeçalho pela chave da memória, 2027-01-01) |
| `deterministicos.txt` | **502** (a `147444 0` saiu e entraram 7 + 51 escapes em 2026-09-29, armadilha 62; a `2993169 2` saiu em 2026-09-30, o 63; mais 25 do mesmo erro em 2026-10-01; entrou o `59364903 5`, o fim do 1773; e em 2026-12-23 os 2 do fim do 1295, e saíram a `92620186 2` e a `107893999 2`, e em 2026-12-30 mais 10, armadilha 63) |
| `verify` com `BASE_N=1338` | **0 válidos, 11 falsos, 9.324 pulados** (502 linhas lidas de determinísticos + 812 de cabeçalho + 33 de cauda de IDR + 308 de cauda de P/B + 873 do frame 11 + 943 da tarja de cima + 406 dos gêmeos + 325 do nível B da cabeça + 48 da tarja do 15 + 127 da tarja do 17 e do 19 + 13 da tarja do GOP 29 + 15 da do GOP 58 + 674 dos irmãos de GOP + 9 do 336 e do 2792 + 3.980 das tabelas do áudio + 203 do `ctts` + 53 do cabeçalho pela chave) — os 11 falsos estão explicados no `AGENTS.md` |

**A tabela de 2026-09-17 dizia outra coisa, e estava errada:** 59 IDRs que
"analisam" os 8.160 MBs, 7 que decodificam com imagem (1683, 2333, 3319, 3348,
3368, 3397, 3426) e a diferença, 52, atribuída a dessincronização silenciosa
(armadilha 38). A medida é de um dia antes da armadilha 59 (2026-09-18): o
callback de log ainda descartava o `concealing N DC`, e slice que acaba cedo
sem erro de MB contava como inteiro. Remedido em 2026-12-03, nenhum IDR
quebrado chega ao fim — os que pareciam chegar terminam o slice cedo, e a
ocultação preenche o resto. Os números não se casam um a um (vários lotes
mexeram em IDRs depois), mas a causa da divergência é essa.

**O 1683** é um deles: o slice acaba no MB 4.305 (fileira 35) sem erro, e
3.855 MBs são ocultação — é a "listra da metade para baixo" (armadilha 56).
Não é IDR bom e não passa no `serie`. **O 0** faltava na lista antiga, mas é
bom e intacto: decodifica inteiro sem nenhum bit do `patches.txt`.

> A tabela anterior desta seção dizia `patches.txt` 1467 linhas,
> `deterministicos.txt` 118 e `verify` 7/4/118. Eram os números de uma medida
> antiga apresentados como atuais.

## 9. Frentes conferidas que não abriram nada

Registradas porque fechar uma frente vale tanto quanto abrir, e sem isso alguém
refaz.

**O censo está completo.** A distância ao prefixo fixo do cabeçalho, medida nos
3445 frames, tem um vão limpo: **131 quadros em 0, nenhum em 1 nem em 2**, e o
grupo seguinte só aparece em 3. Os 21 desse degrau, testados contra o molde
completo, ficam entre **7 e 12** — território de quadro comum. Não há IDR
escondido.

**Não existem SPS/PPS embutidos no fluxo.** Nenhuma amostra de tipo 7, e a
única de tipo 8 é o frame 859 com **14.640 bytes** — um PPS de verdade tem ~4,
e o byte dele está a 3 bits de `0x41`. É corrupção, não parâmetro. Confirma que
o SPS e o PPS do `avcC` valem para o filme inteiro, e que nenhum IDR usa
parâmetros próprios.

**O byte NAL sozinho engana muito.** 157 amostras leem tipo 5 no arquivo cru,
mas só 131 são IDR: as outras 26 são bytes corrompidos que caem em 5 por acaso.
É a medida do ruído, e justifica o desempate por cabeçalho da seção 2.

## 10. As variáveis que não podem ser medidas

Quatro, e cada uma é imensurável por um motivo diferente. Distinguir os motivos
importa: dois se resolveriam com mais dados, e dois não.

**`slice_qp_delta` de um IDR danificado — não há invariante.** É o único campo
do cabeçalho que o encoder escolhe pelo controle de taxa, a partir do conteúdo
da cena, que é justamente o que se perdeu. Não há aritmética, vizinho, nem
norma que o fixe. É o caso do 3290 (seção 5), e nenhuma quantidade de tempo de
máquina resolve.

**O conteúdo de um macrobloco destruído — não há gabarito.** Sem vizinho
temporal e sem aritmética que fale de conteúdo, todo objetivo vira proxy, e
proxy contra centenas de milhares de candidatos sempre acha o patológico. Foi o
IDR 1683, três vezes seguidas.

**Se o 1595 é IDR — a evidência se contradiz.** Diferente das duas anteriores:
aqui não falta medida, as medidas discordam entre si (seção 3). Não existe
terceira fonte no arquivo, e a norma permite os dois casos.

**Se um IDR que decodifica limpo está byte a byte correto — não há
verificação.** Os 7 bons passam no critério, mas um bit errado que não dispare
erro no decoder é indetectável: a imagem pareceria certa e nada acusaria. A
tarja cobre parte disso, com 227 mil pixels de valor conhecido, e o molde cobre
o cabeçalho — mas o **corpo do slice** não tem conferência independente.

Na prática não muda nada: quadro que decodifica com tarja perfeita serve para
assistir e para ancorar. Mas **"decodifica limpo" é ausência de evidência de
erro, não prova de integridade**, e a diferença importa no dia em que um reparo
parecer bom e não for.

## 10b. O QP é constante dentro do IDR — gabarito por macrobloco (2026-09-23)

Medido com `ffmpeg -debug qp+mb_type -ec 0 -skip_loop_filter all` nos 131
IDRs, cada um decodificado sozinho com o `patches.txt` de hoje:

| | IDRs | QP |
|---|---|---|
| decodificam os 8.160 MBs sem ocultar | 7 (0, 2333, 3319, 3348, 3368, 3397, 3426) | **constante nos 8.160**; só I16x16 e I4x4 |
| quebrados, o QP muda antes de parar | 60 | a mudança fica nos últimos **3 a 388 MBs** antes do fim da leitura (mediana 49) |
| quebrados, o QP não muda antes de parar | 47 | a maioria para **no início de uma fileira** (1320, 1680, 2760...): modo intra pedindo o vizinho da esquerda na coluna 0 |
| nada decodificado | 17 | morrem no cabeçalho |

Nenhum IDR tem o QP mudando e a leitura seguindo por mais de 388 MBs; os 13
I_PCM do filme estão todos em IDRs quebrados. O QP do slice varia de IDR para
IDR (9 a 24), mas dentro de cada um o encoder não o mexe.

Uso: todo MB com QP diferente do MB 0, ou I_PCM, é lixo certo. É detector
**tardio** — o lixo amostra o modelo de contextos, que aprendeu "delta zero",
e só desvia depois de dezenas de MBs; a regra semântica do vizinho na coluna 0
pega o resto no começo da fileira seguinte. Nenhum dos dois diz onde o lixo
começa: isso é da imagem em modo limpo (armadilha 60).

## 10c. O brilho impossível — âncora por bloco (2026-12-23)

Antes do corte em 0–255, predição + resíduo de um bloco certo quase nunca sai da
faixa. No lixo sai. Medido com o leitor do `tools/lab/guia_idr.c`:

| | luma | croma |
|---|---|---|
| 7 IDRs íntegros, quanto passa de 0–255 antes do corte | no máximo 2 níveis (3319) | 0 |
| 53 IDRs quebrados com cena, 600 MBs ou mais antes de a leitura morrer | 9 a 236 | 43 a 192 |

**A regra:** a leitura morre com luma fora de −10 a 250 ou croma fora de 20 a 220.
Em 600 pares de bits plantados em 5 IDRs íntegros, nunca parou antes do erro, e a
leitura passou a morrer 180 bytes depois dele na mediana, contra 410. Nos 124
quebrados, adianta a parada em 35, por 977 bytes no máximo (o 87). Quem pega é a
luma; o croma não adiantou nenhum. Usada no `idr_pares.c`; o `reparador.c` não tem.

**Limite:** é necessária, não suficiente. O lixo pastel de baixo contraste (o ponto
cego do 1297) passa por ela.

## 11. Ferramentas

| arquivo | papel |
|---|---|
| `molde_idr.py` | gera e confere o cabeçalho de IDR; acha e conserta dano por aritmética |
| `reparador.c` modo `cortes` | ponto de corte e percentual de listra de todo IDR quebrado |
| `reparador.c` modo `varrek` | varredura exaustiva de k bits numa faixa, com aceite por imagem (`IMAGEM=1`) |
| `reparador.c` modo `campo` | mede tarja e imagem de uma lista de candidatos |
