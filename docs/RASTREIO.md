# Rastreio das varreduras

Registro de toda varredura de força bruta já feita, por alvo. Serve para não
refazer trabalho e, principalmente, para não tirar conclusão de corrida
**inválida** — várias já rodaram sob condição que impedia qualquer resultado.

**Antes de disparar qualquer varredura, conferir três coisas:**

1. A cadeia até o alvo está limpa? Se qualquer frame entre a âncora e o alvo
   estiver quebrado, nenhum candidato passa — armadilha 13 do `ARMADILHAS.md`.
2. O ponto de corte é medição ou artefato? Só vale se o frame produzir imagem com
   blocagem acima de ~0,05 — armadilha 14.
3. Vai varrer a faixa certa? `[5, corte+1024]`, e não `[corte-1024, corte+1024]`.

**Como ler o veredito:** `reparado` entrou no `patches.txt`; `reprovado` tem
candidato mas nenhum passou nos juízes; `sem solução` não tem candidato nenhum;
`INVÁLIDA` foi medida sob condição impossível e não conta.

## Triagem dos 121 IDRs quebrados por listra

Refeita com **linhas idênticas** em vez de blocagem, depois que o IDR 1712
mostrou que a blocagem não separa listra de cena (armadilha 18). Uma
decodificação por IDR, **11 s** no total — não é varredura.

| estado do quadro | IDRs |
|---|---|
| não produz imagem nenhuma | 17 |
| 100% listra | 20 |
| 75–100% | 3 |
| 50–75% | **74** |
| 25–50% | 6 |
| abaixo de 25% | **1** |

**O filtro antigo aprovou 84 e apenas 1 sobrevive.** Dos 84 "com corte
confiável" pela blocagem, 77 têm mais de 50% de listra e 83 têm mais de 25%.
Nenhum tem 0%. As 5,1 h estimadas para varrer os 84 iriam quase inteiras para
quadros que morrem no primeiro quarto do slice.

Os 17 sem imagem saem com `-1` na coluna, e não devem ser lidos como "pouca
listra": são os de corte no byte ~10, o perfil do IDR 2525, que varreu 505.912
candidatos de NAL inteiro e deu zero.

### IDR 1773 — o melhor alvo do filme inteiro

Único com imagem praticamente íntegra, e a blocagem jamais o apontaria: 1,151,
no meio do bolo junto com os de 70% de listra.

| medida | 1773 | genuínos |
|---|---|---|
| bytes do NAL | 34.317 | — |
| ponto de corte | **33.489 (97,6% do slice)** | — |
| linhas idênticas | **11 de 813 (1,4%)** | 0 |
| onde estão | **933 a 949** — a última fileira de macrobloco | — |
| tarja de topo | **16,000 / desvio 0,000** | 16,00 / ≤ 0,41 |
| tarja inferior | 190,66 / desvio 38,47 | 16,00 / ≤ 0,41 |

Inspecionado em resolução cheia: a cena está nítida e completa até a linha 932.
O defeito é que **a tarja inferior não existe** — o conteúdo da última fileira
vaza para baixo e preenche onde deveria haver preto.

Isso reúne as três coisas que faltaram no IDR 1683:

1. **O dano é pequeno** — 17 linhas e a tarja, contra 368 linhas do 1683.
2. **Existe gabarito que não se burla.** A tarja inferior tem valor conhecido a
   priori (16,00, desvio ~0). Não é proxy de imagem, é conteúdo sabido.
3. **É IDR**, então o conserto destrava o GOP inteiro.

Varredura de NAL inteiro: 274.496 candidatos, **~6,5 min**. Pela armadilha 9 o
bit errado fica ~2600 bytes antes do corte, então `[30800,34317)` são 28.136
candidatos e ~40 s — mas o NAL inteiro é barato o bastante para não valer o
recorte.

### IDR 1773 varrido: 26.865 soluções, nenhuma devolve a tarja

NAL inteiro `[5,34317)`, 274.496 candidatos, **211 s**. Deu **26.865 soluções**
— 9,8% de todas as inversões, o critério trivializado outra vez.

Mas aqui existe gabarito, e ele decide sem conversa. Medidas de todas as 26.865
com o modo `campo`, em 32 s:

| tarja inferior | candidatos |
|---|---|
| média abaixo de 80 | **0** |
| média 80–150 | 12 |
| média 150–300 | 26.853 |
| genuínos | 16,00 |

O **menor desvio entre as 26.865 é 13,308**, contra ≤ 0,41 dos genuínos e 38,47
do próprio original quebrado. A melhor média é 126,27 — e essa tem desvio
74,78, ou seja, baixou a média espalhando mais. Nenhuma se aproxima de uma
tarja plana.

Restringindo à janela da armadilha 9 (rel ≥ 30389, ~2600 bytes antes do corte),
sobram 4.618 soluções e o melhor desvio é **22,80**. Não melhora.

**Conclusão: nenhuma inversão de 1 bit em lugar nenhum do NAL conserta o IDR
1773.** Como a varredura cobriu o NAL inteiro, isto é definitivo para 1 bit —
o dano precisa de 2 ou mais.

Todos os 26.865 mantêm a tarja de topo em 16,006, o que confirma que o defeito
é só na parte final do slice.

**Dois bits na janela cirúrgica** é a continuação natural, e é a única do
projeto hoje com gabarito não burlável: ±500 B do corte são 8.000 bits, 32 M
pares, **~6,8 h** à taxa medida de 1.301 cand/s. Alargar para ±2 KB já vira
3,5 dias.

Medidas guardadas em `medidas1773.txt` no scratchpad (26.865 linhas, 20
colunas) — dá para refiltrar por qualquer critério sem revarrer.

### IDR 1773 revarrido com o critério de ocultação — 2026-09-22

Eleito de novo como melhor IDR para "decodificar até o fim": pelo `mapa` de
hoje é o único dos 124 IDRs não inteiros que passa de 45% dos macroblocos (para
no **MB 6.960**, byte 33.501 de 34.317 — faltam 816 bytes, e o que falta é uma
fileira de cena e a tarja).

**1 bit, NAL inteiro, critério de hoje (zero ocultados): 0 de 274.496**, 238 s.
As 26.865 "soluções" de antes eram todas slice encerrado cedo com o resto
ocultado — confirma a leitura pela tarja, agora pelo critério.

**Avanço de 1 bit** (`avanco 1773 1`): o melhor chega ao **MB 7.470**
(`59363268 6`, rel 32.680); nenhum a 8.160. Dos 3.000 que passam da base, 1.862
estão em rel 32.500–33.000 e 550 em 33.250+; **nenhum em 33.000–33.249**. Foi
isso que posicionou a janela de 2 bits em `[32500, 33501)`.

**2 bits em `[32500, 33501)`: NÃO FEITO.** São 8.008 bits, ~32 M pares, ~7,7 h
a 1.150 cand/s (taxa medida no passo de 1 bit). Disparado e interrompido a
pedido do usuário antes de terminar, sem resultado parcial — não conta como
varrido. Se for retomado, dá para partir ao meio (`[32500,33000)` e
`[33250,33501)`, os dois grupos que avançam) e rodar em partes.

**Onde está o primeiro bit errado — três medidas independentes, mesmo lugar:**

| medida | o que mostra |
|---|---|
| curva de truncamento (`corta 1773`) | ~2 B/MB até o byte **32.640** (MB 6.936); depois 20–40 B/MB, e em 33.000–33.380 **um único MB engole 380 bytes** |
| imagem, fileiras 54–59 à direita | as bordas diagonais das fileiras 54–56 viram **listra vertical exatamente na fronteira da fileira 57**, a partir da coluna ~97 (MB ~6.937) |
| avanço de 1 bit | os três melhores (MB 7.470, 7.466, 7.454) estão nos bytes **32.657–32.680** |

Logo o primeiro bit fica em ~`[32560, 32720)` (MB 6.886–6.940, ~50 MB de
margem antes do primeiro MB ruim): **1.280 bits**. O segundo bit, se houver,
fica depois dele — em qualquer lugar até o fim do NAL. Obs.: os últimos bytes
do NAL têm um `00 00 02` (byte 34.311), classe da armadilha 27 — irrelevante
enquanto o primeiro bit não for achado.

**2 bits, os dois em `[32560,32720)` (opção "rajada curta"): 0 fecham.**
818.560 pares, 877 s. Nenhum chega a 8.160; o melhor chega ao **MB 7.652**,
contra 7.470 do melhor bit sozinho. 305.175 passam da base (37%) — avançar um
pouco é o que qualquer perturbação faz aqui, não é sinal. Conclusão: se o dano
são dois bits, **não são dois bits juntos nesses 160 bytes**. Ficam abertas as
opções com o segundo bit depois da janela (até o byte 33.501, ~8,8 M pares, ou
até o fim do NAL, ~17 M), que pedem janela separada por bit no `avanco`.

**2 bits, 1º em `[32560,32720)`, 2º em `[32720,33501)` (opção b,
`JANELA2`): 0 fecham.** 7.997.440 pares, 7.081 s (os pares com os dois bits na
janela de 160 bytes já estavam na opção a e ficaram de fora). Nenhum chega a
8.160; o melhor chega ao **MB 7.854**. 3.511.424 passam da base (44%). As 5
melhores não convergem — 1º bit em rel 32.617–32.717, 2º espalhado de 32.897 a
33.375:

| 1º bit (rel) | 2º bit (rel) | MB |
|---|---|---|
| 32.717 b7 | 32.897 b0 | 7.854 |
| 32.657 b2 | 33.373 b0 | 7.795 |
| 32.647 b3 | 33.033 b5 | 7.738 |
| 32.629 b3 | 33.190 b4 | 7.705 |
| 32.666 b7 | 33.375 b5 | 7.688 |

Do melhor bit sozinho (7.470) para o melhor par (7.854) são 384 MB, sem que
nenhum par se destaque — o padrão de "qualquer perturbação avança um pouco",
não de conserto. Resta a opção c (2º bit até o fim do NAL, ~9 M pares a mais,
~2 h); o custo de 3 bits na mesma lógica passa de dias.

**Onde o melhor par age e onde volta a quebrar** (decodificado sozinho com
`-ec 0 -skip_loop_filter all`, armadilha 60):

| | age no MB | o que a imagem mostra |
|---|---|---|
| sem nada | — | fileira 57 boa até a coluna ~100; dali barras horizontais e ruído |
| 1º bit `59363305 b7` (rel 32.717) | **6.939** (fil. 57, col. 99) | a moldura diagonal segue coerente até o fim da fileira 57; volta a quebrar na fileira 58, colunas ~89–95 |
| + 2º bit `59363485 b0` (rel 32.897) | **7.046** (fil. 58, col. 86) | segue boa até a fileira 58, colunas ~100–103 (barras brancas); fileiras 59–60 viram mosaico pastel |

Os bits consertam **na ordem de varredura** — da esquerda para a direita na
fileira, depois a de baixo — até o próximo bit errado, como o CABAC exige. O
2º bit do par cai logo antes de onde o 1º sozinho volta a quebrar, que é o
padrão de conserto em cadeia; mas é também o padrão de disfarce, e só a tarja
num candidato que feche decide.

Curva do `corta` com o par aplicado: ~10 B/MB nos bytes 32.940–32.980 (MB
7.060–7.064, justamente as barras brancas), ~1 B/MB até o 33.540 (MB 7.542) e
então **380 bytes num MB só** (33.540–33.920) — o mesmo sintoma que a base tinha
em 33.000–33.380. Se o par for real, o 3º bit está em ~`[32897, 32990)` (~90
bytes, ~720 candidatos, segundos de busca).

**3º bit em `[32897, 32990)` com o par aplicado: nenhum.** 744 candidatos, 6 s.
Nenhum leva o decodificador além do MB 7.854 do par; 740 param antes (picos em
7.080, 7.200 e 7.320 — início de fileira). Os 4 que empatam (rel 32.908 b1,
32.940 b7, 32.975 b1, 32.978 b7) mudam só valores de coeficiente — diferença
máxima de 5 a 12 níveis em 3 a 31 MBs, a partir das colunas 89–103 da fileira
58 — e **nenhum tira as barras brancas** das colunas 100–102. Vistos a 4x, os
cinco quadros (par e os 4) são praticamente iguais.

Conclusão: dado o par, não há um 3º bit isolado onde o quadro volta a quebrar.
Ou o 2º bit do par é disfarce, ou o dano ali é mais denso que um bit por
quebra. Observação a 4x que enfraquece o 1º bit: mesmo com ele, a fileira 57
nas colunas 101–105 tem blocos chapados com um traço vertical fino — pode ser o
canto real da moldura (as bordas diagonais viram verticais ali) ou artefato; a
imagem não decide.

**2 bits, 1º em `[32560,32720)`, 2º em `[33501,34317)` (opção c): 0 fecham.**
8.355.840 pares, 9.650 s. Nenhum chega a 8.160; o melhor chega ao **MB 7.768**
— abaixo dos 7.854 da opção b. 3.667.197 passam da base (44%). As 5 melhores
repetem só dois 1ºs bits (rel 32.629 b3 e 32.660 b1) com o 2º espalhado de
33.660 a 33.808.

**Com isto, 2 bits no 1773 estão esgotados** para o 1º bit na janela de 160
bytes: as três opções somam 17,2 M pares (a, b, c) e nenhum par fecha. O dano
tem 3 bits ou mais, ou o 1º bit está fora de `[32560,32720)`. Busca exaustiva
de 3 bits na mesma lógica passa de um dia de máquina.

**O QP de cada MB refuta o melhor par — e a minha leitura da imagem.**
(`ffmpeg -debug qp+mb_type`, modo limpo.) Nos IDRs íntegros 2333 e 3319 os
8.160 MBs têm o mesmo QP; no 1773 as fileiras 0–56 são todas QP 20. Na fileira
57, colunas 96–119:

| estado | o que o QP mostra |
|---|---|
| base | QP 20 até a coluna 109; **I_PCM na coluna 110** (lixo certo); da fileira 58 em diante nada decodificado |
| 1º bit `59363305 b7` | QP 20 até a col. 100, **19 na 101**, 18 dali até o fim da fileira; fileira 58 toda em **23**, 59 em 27–39 |
| melhor par (opção b) | a fileira 57 igual à do 1º bit (QP 18); fileira 58 em 20–23, 59 em 28–33, 60 em 38–46, 61 em 2 |

As diagonais "plausíveis" da fileira 57 com o par, que eu apresentei como
melhora, são **lixo com QP 18** — o olho errou onde a sintaxe não erra. Com o
1º bit o lixo começa no **MB 6.941**, dois depois do MB onde o bit age.

Juiz de imagem por MB medido no mesmo modo (degrau na borda de cima/esquerda
relativo à variação interna): bons 0,56–1,15 de mediana e 0,7–1,9% acima de 3;
lixo 1,3–2,5 de mediana e 27–47% acima de 3. Separa trechos, não um MB
isolado. Plano de encadeamento por fronteira no MELHORIAS.md.

### IDR 1773 no JM 19.1 com trace — 2026-09-23

`ldecod` compilado com `ENABLE_TRACING` (scratchpad `JM/`), quadro sozinho em
Annex B. O `@` do trace em CABAC é contador de elementos de sintaxe, não
posição em bits; o que ele dá é a sintaxe inteira de cada MB (tipo, modos
intra, CBP, `mb_qp_delta`, cada coeficiente). Leitor em `jmtrace.py` no
scratchpad.

**O JM recusa o NAL** (`Invalid startcode emulation prevention found`): há
`00 00 03` seguido de byte > 3 em rel **34.257** e **34.285** e o `00 00 02` em
**34.312**, os três nos últimos 60 bytes. Para a análise o NAL foi cortado
antes do 34.257 — a região estudada é 32.500–33.500.

| | JM | ffmpeg |
|---|---|---|
| base | aborta no MB 6.960 (fil. 58, col. 0): `unexpected HOR_PRED_8 chroma intra prediction mode` | `left block unavailable` no mesmo MB |
| 1º bit | decodifica os 8.160 **sem reclamar** | erro no MB 7.341, lê 6 bytes além do fim |
| par | decodifica os 8.160 **sem reclamar** | erro no MB 7.854, idem |

O JM é mais permissivo que o ffmpeg: "decodifica até o fim" nele não prova nada.

**A sintaxe diverge exatamente onde a imagem diz:** base × 1º bit no MB
**6.939**, 1º bit × par no **7.046** — terceira régua concordando com a imagem
em modo limpo e com a curva do `corta`.

**Gabarito de QP confirmado na sintaxe:** nos 18.360 MBs limpos (2333, 3319 e o
1773 até a fileira 56) o `mb_qp_delta` é **0 em todos** (19 MBs I4x4 com CBP 0
não o codificam). Com o 1º bit, os MBs **6.941 e 6.944 têm `mb_qp_delta = −1`**:
o fluxo do 1º bit (e do par) está errado no 6.941 ou antes — certo, não
provável. Na base o I_PCM do 6.950 é o limite certo.

**Na base, os coeficientes denunciam antes do I_PCM.** Fileira 57, colunas
96–119, contra as fileiras 54–56 nas mesmas colunas (limpas):

| | nível máximo por MB |
|---|---|
| fileiras 54–56 | até 13, um único 26 |
| fileira 57, col. 96–100 | 9, 6, 2, 6, 7 |
| fileira 57, col. 101–117 | **13, 21, 7, 22, 4, 15, 11, 12, 3, PCM, 15, 14, 1, 1, 17, 20, 2** |

A inflação começa na coluna 101 (MB 6.941), a mesma onde a imagem quebra e onde
o QP do 1º bit desvia. O bit errado da base está nos dados dos MBs
~6.939–6.941.

**Por que o lixo parece sintaxe normal:** o decodificador aritmético alimentado
com bits errados *amostra do próprio modelo de contextos* — devolve símbolos
com a probabilidade que o modelo adaptado lhes dá. É por isso que o lixo segue
com `mb_qp_delta = 0` por dezenas de MBs e tipos plausíveis. Detector de lixo
tem que usar o que o modelo **não** codifica: a política do encoder (QP
constante, sem I_PCM), as regras semânticas (vizinho indisponível para o modo
intra — foi o que matou a base), a coerência de pixels (o CABAC não sabe nada de
imagem) e o fim do slice casando com o fim do dado.

**Os 60 bytes finais têm três violações de escape.** Pela armadilha 27 a classe
é caso a caso; nos quadros bons a regra `00 00 03` + byte > 3 só dispara nos
últimos 4–7 bytes (3444 no 262 de 266; o 2360, que nem é bom), onde o slice já
pode ter acabado. As do 1773 estão a 32 e 60 bytes do fim. **Se forem dano,
são mais 3 bits** além do da frente — e nenhuma busca de 2 bits fecharia o
quadro, o que explica as opções a, b e c. Indício forte, não prova: não se sabe
onde o slice do 1773 acaba de verdade.

### Censo do GOP 1773 — consertar o IDR não destrava 29 frames

Decodificados os 29 frames (1773 a 1801) com a âncora no estado atual:

| frames | estado |
|---|---|
| 1773 | imagem real, 97,6% íntegra |
| 1774 | **cinza liso, todos os pixels em 128** — quadro de ocultação do decoder |
| 1798 | tem conteúdo, mas as tarjas estão em 128 em vez de 16 |
| os outros 26 | não produzem imagem nenhuma |

Corrige a conta de payoff usada até aqui: "consertar um IDR rende ~29 frames"
não vale para o 1773. O ganho **garantido** é 1 quadro; os 28 restantes ficam
apenas *tentáveis*.

E não dá para saber quanto dos 26 é dano próprio e quanto é consequência da
âncora quebrada — essa indistinguibilidade é a razão de ser da regra de ordem
de cadeia (armadilha 13).

### IDR 1143 varrido: 10 soluções, todas reprovadas

NAL inteiro `[5,50635)`, 405.040 candidatos, **304 s**. **10 soluções**, todas
agrupadas em rel 16.936–18.612, ou seja de 275 a 1.951 bytes antes do corte
(18.887) — coerente com a armadilha 9.

| | tarja média | tarja desvio |
|---|---|---|
| as 10 | 144 a 192 | 43 a 71 |
| genuínos | 16,00 | ≤ 0,41 |

Reprovadas pela tarja. E também pela imagem, que é o juiz que manda: as 10
decodificam **mais longe** que o original (1ª linha propagada 557–621 contra
485), e a melhor (`rel 17322 bit 1`) chega à 621. Inspecionada em resolução
cheia, as 136 linhas que ela ganha são **faixa de macrobloco de cor pura
seguida de listra arco-íris**. O original mostra cena real — noivo de colete,
cortina, papel de parede — até a 485.

É o padrão do 1683 e do 1712: "descer mais" não é decodificar mais.

**Contraste que importa para calibrar expectativa:** o 1143 deu 10 soluções em
405 mil candidatos (0,0025%); o 1773 deu 26.865 em 274 mil (9,8%). Quatro
ordens de grandeza. O critério **não** é trivial em toda parte — ele trivializa
quando a quebra está perto do fim do slice, porque aí quase qualquer
perturbação ainda termina o quadro sem o decoder reclamar. Número alto de
soluções é sintoma de quebra tardia, não de frame fácil.

### IDR 2801: 10 soluções, e o ranking por GOP que o elegeu

Escolhido depois de medir **o que há atrás do IDR**, coisa que eu não tinha
feito: o GOP dele tem **28 de 29 frames que decodificam**, contra 3 do GOP 1773
que eu vinha chamando de melhor alvo do filme. Rankear IDR pela imagem do
próprio IDR ignora o prêmio.

| GOP | frames que decodificam | IDR, bytes |
|---|---|---|
| **2801** | **28 de 29** | 86.667 |
| 1802 | 27 de 29 | 78.007 |
| 1949 | 25 de 29 | 165.389 |
| 1143 | 24 de 29 | 50.635 |
| 2583 | 20 de 29 | 112.373 |
| 3076 | 15 de 21 | 198.642 |
| *1773* | *3 de 29* | *34.317* |

Varredura do NAL inteiro: 693.296 candidatos, **471 s**, **10 soluções**.

| cand | rel | listra | V/H | tarja |
|---|---|---|---|---|
| **original** | — | 48,5% | 0,264 | 204,11 |
| 1,2,3,4,5,10 | — | **58 a 64%** | 0,08–0,18 | 145–166 |
| 6, 7 | — | 49% | 0,15–0,22 | 139–155 |
| 8 | 20720 | 36,7% | 0,471 | 197,93 |
| 9 | 20827 | 35,2% | 0,471 | 200,37 |
| genuínos | | 0,0% | 0,78–1,44 | 16,00 |

**Seis dos dez são piores que não fazer nada.** Inspecionados em resolução
cheia, os dois melhores decodificam um pouco mais da cabeça do noivo e enchem o
resto de **campo magenta saturado**. O original mostra a mesma cabeça com o
corpo esticado em tons naturais. Descer mais não é decodificar mais.

**Todos reprovados.**

### Cinco IDRs do meio do filme — 61 soluções, todas ocultação

Escolhidos por ter imagem (listra < 60%), corte confiável e nunca terem sido
varridos. Janela `[5, corte+1024]`.

| IDR | janela | candidatos | soluções | tempo |
|---|---|---|---|---|
| 2641 | `[5,14881)` | 119.008 | 2 | 181 s |
| 1833 | `[5,16317)` | 130.496 | 27 | 213 s |
| 1802 | `[5,20370)` | 162.920 | 19 | 250 s |
| 3076 | `[5,24055)` | 192.400 | 8 | 299 s |
| 2583 | `[5,26699)` | 213.552 | 5 | 318 s |
| | | **818.376** | **61** | **21 min** |

**Nenhuma passa.** A melhor tarja de cada um: 19,26 nos IDRs 2641 e 2583, e de
111 a 123 nos outros, contra 16,000 dos genuínos.

E os dois de 19,26 se denunciam por um detalhe: **produzem saída idêntica** —
99,6% de listra, gradiente vertical e horizontal **0,000**, campo 17,48 ± 1,03 —
sendo IDRs diferentes, com bits diferentes, em partes distintas do filme. Saída
idêntica a partir de entradas diferentes é **quadro de ocultação**, não
decodificação. O mesmo `19,26 / 0,44` já tinha aparecido num candidato do frame
3441.

**Gradiente horizontal zero é o detector mais barato de ocultação que apareceu
até agora:** quadro com cena tem entre 0,7 e 5,2.

A taxa também confirmou o efeito colateral da correção de cabeçalhos: **657
cand/s** onde a estimativa era 1.750, porque os candidatos agora decodificam
fundo em vez de morrer cedo.

### Sonda de dano isolado nos IDRs quebrados — 2026-09-23

Pergunta: em algum IDR o dano logo depois da fronteira é **um bit isolado**
(o próximo a milhares de bytes)? É o regime em que encadear funciona (MELHORIAS,
item 5). Sonda: `avanco` de 1 bit nos 2.500 bytes antes da fronteira, e os 40
melhores de cada IDR verificados em modo limpo — onde agem, fronteira certa
(QP / I_PCM / parada) e **sequência limpa pelo degrau de borda**.

Régua, do banco sintético (mesmo juiz): com o 2º bit a ~3.300 bytes, o
candidato certo ganha **152 MBs limpos** (mediana; p90 459) e o melhor rival
entre 256–512 candidatos **44** (p90 99); em rajada (~245 bytes) o certo ganha
24 e o rival 55.

**36 IDRs sondados** (os que têm ponto de consumo conhecido e decodificam além
do cabeçalho). Dois defeitos da primeira passada, corrigidos: em 4 (87, 1891,
3027, 3249) a janela ficou depois da fronteira certa — posicioná-la pela parada
do ffmpeg está errado, o certo é pelo byte da fronteira certa (busca binária
com o NAL truncado); em 7 (248, 485, 647, 1524, 1712, 1831, 2391) a fronteira
fica nas primeiras fileiras de cena e o limiar do juiz saía da tarja preta —
com menos de 3 fileiras de cena acima, usar o limiar dos IDRs bons (5,84).

| melhor sequência limpa | IDRs |
|---|---|
| 99–113 MBs | 1524, 1712, 1831, 2641 |
| 60–91 MBs | 157, 248, 2391, 1069, 3027, 3076, 647 |
| até 58 MBs | os outros 25, incluindo o 1773 (17) |

**Nenhum IDR mostra a assinatura de bit isolado.** Os melhores ficam no p90 do
melhor rival do banco sintético — e aqui cada IDR teve ~20 mil candidatos
contra 256–512 lá, então a cauda do lixo é ainda mais alta. Em todos os 36 o
dano logo depois da fronteira é denso, coerente com o mapa de dano (IDR
quebrado é IDR atingido por zona). Ficam de fora os 17 que morrem no cabeçalho
e ~20 que acabam em silêncio (sem ponto de consumo); esses se sondam pela
fronteira certa, que agora se acha por busca binária.

**Os que acabam em silêncio, sondados em seguida (2026-09-23).** Não eram ~20:
eram 71 sem sonda, dos quais 22 morrem nos primeiros MBs (cabeçalho). Os **49**
com fronteira dentro da cena, mesmo método (janela terminando no byte da
fronteira certa, limiar dos IDRs bons quando falta cena acima), 26 min:

| melhor sequência limpa | IDRs |
|---|---|
| 129 | 1297 (rel 29.053 b5, age no MB 2.368) |
| 90–106 | 814, 29, 2036 |
| 60–83 | 3126, 2072, 2420, 439, 734, 2801, 2217, 323, 3047, 2362 |
| até 58 | os outros 35 |

**De novo nenhum com a assinatura de bit isolado.** O 1297 é o único acima de
110, mas com ~20 mil candidatos por IDR a cauda do lixo passa de 100 — é
limítrofe, não sinal. Somando as duas sondas: **85 IDRs quebrados com fronteira
na cena, nenhum com dano isolado depois dela.**

**O 1297 conferido a fundo — descartado.** O candidato (rel 29.053 b5) age no MB
2.368 (fil. 19, col. 88) e mantém o QP 11 do slice até o 2.496; a base desvia
para 14 já no 2.408. Mas na imagem em modo limpo a **fileira 20, colunas 0–96,
é lixo igual ao da base**: listras verticais finas e blocos pastel (rosa,
amarelo, verde) numa parede branca lisa. Os 129 MBs "limpos" eram lixo de
baixo contraste que passou pelos dois juízes — o QP porque os contextos
seguram o delta em zero, o degrau de borda porque em área lisa o lixo pastel
não cria degrau. **Ponto cego do juiz de borda: lixo de baixo contraste em
região lisa.**

### Quadros P e B: censo e o que dá para consertar — 2026-09-23

Pelo `mapa` de hoje (um decoder só, ocultação conta como defeito) e o
`alvos.txt`:

| | P/B | quebrados |
|---|---|---|
| total | 3.313 | 2.336 |
| em GOP de IDR **bom** (0, 2333, 3319, 3348, 3368, 3397, 3426) | 177 | **19** |
| em GOP de IDR com ≥ 50% limpo | 56 | 41 |
| IDR 20–50% limpo | 1.176 | 868 |
| IDR < 20% limpo | 880 | 664 |
| IDR sem imagem | 1.024 | 744 |

(918 P/B são de referência, `nal_ref_idc > 0`; 2.395 não são.)

**Os 19 verificáveis já estavam na mesa:** 16 no GOP 0 atrás do quadro 11 (P de
referência, dentro da zona de 3–4% — o 11 quebra a cadeia de tudo depois dele)
e 2359, 2360, 2361 (B sem referência, já atacados). Os GOPs 3319, 3348, 3368,
3397 e 3426 estão inteiros.

**Os outros 99% não têm conserto verificável por bits.** Quadro P/B monta a
imagem copiando das referências; com o IDR quebrado a imagem dele herda o lixo,
por mais certos que estejam os próprios bits — e não há gabarito, porque até a
tarja dele é cópia da tarja da referência. Medido: 819 P/B dentro de GOP de IDR
quebrado **leem os 8.160 MBs sem erro nem ocultação** — o dado deles está bom,
só a referência está errada —, mas espalhados: nenhum GOP (salvo um) tem 20
desses, porque os P de referência no meio do GOP também quebram.

**Conclusão:** "P/B fora das zonas de dano" não é um alvo novo para busca de
bits. O que é verificável são 19 quadros, todos em zona densa ou atrás do 11.
Com os juízes e as medidas desta sessão, a busca de bits está esgotada para os
IDRs quebrados (sondas acima) e para os P/B. O que sobra para assistir é
reconstrução visual, do lado do `remontar.py` — que não afirma nada sobre bits.

### Nenhuma varredura de 1 bit em IDR jamais consertou um

*Depois (2026-12-23):* 1 bit testado nos 124 quebrados, nenhum fecha; ver "Os
124 IDRs quebrados".

Contagem acumulada: **18 IDRs varridos, zero reparos** — 0, 734, 1143, 1524,
1712, 1773, 1802, 1831, 1833, 2072, 2217, 2362, 2525, 2583, 2641, 2801,
3076 e 3126.

Não é azar acumulado, é o que a armadilha 20 prevê: IDR quebrado está dentro da
rajada, e dentro da rajada o dano é de muitos bits. **Varredura de 1 bit em IDR
deixou de ser linha de ataque plausível** — só vale onde o corte é tardio, que
é o caso dos frames comuns cercados de bons.

### Os 6 da faixa de 25–50%

Segunda fila, todos com corte confiável e metade do quadro real:

| IDR | bytes | corte | candidatos | listra |
|---|---|---|---|---|
| 1143 | 50.635 | 18.887 | 159.248 | 42,7% |
| 1802 | 78.007 | 19.346 | 162.920 | 43,2% |
| 1949 | 165.389 | 60.787 | 494.448 | 44,5% |
| 3076 | 198.642 | 23.031 | 192.400 | 44,5% |
| 2583 | 112.373 | 25.675 | 213.552 | 48,1% |
| 2801 | 86.667 | 22.280 | 186.392 | 49,0% |

Somados com o 1773: 1,82 M candidatos, **43 min**. É a lista que substitui as
5,1 h dos 84.

### GOP 0 — o IDR está INTACTO, e as varreduens foram desperdício

**Retratação.** Esta seção dizia que o IDR 0 errava no macrobloco (119,64) e
poluía a cadeia do GOP. **Ele não tem defeito nenhum:** decodifica limpo pelo
critério sintático e produz campo 16,00 com tarja **16,000 / desvio 0,000**.

O `error while decoding MB 119 64` vinha do `acha_consumo`, que trunca o NAL de
propósito para localizar o ponto de consumo — não é o decode natural. E a
presença dele na lista de quebrados é o juiz de imagem reprovando campo
uniforme (armadilha 22).

**O que se gastou nele, tudo sobre um quadro certo:**

| corrida | custo |
|---|---|
| 1 bit, NAL inteiro (duas vezes) | 15 s |
| 2 bits, `[700,1000)` | 26 min |
| 2 bits, `[600,1100)` | **2h09** |
| três varreduras nos frames 10, 11 e 13, invalidadas por um patch meu | 40 min |

As 16.786 "soluções de 1 bit" eram o original já decodificando: a partir do
byte 500 **todo** bit resolve, inclusive nos bytes 1.500, 2.200 e 2.290, que o
decoder nem consome. Ver armadilha 25 para a conferência de um segundo que
evitaria tudo.

**O que vale do GOP 0**, revarrido depois com o `patches.txt` puro:

| frames | estado |
|---|---|
| 0–9 | decodificam limpo; reprovados só pelo juiz de imagem, e a imagem está certa |
| 10, 11, 13 | **zero soluções de 1 bit** nos dois critérios — 2.056, 22.616 e 292.216 candidatos |
| 14, 15, 17, 19, 21–28 | não produzem imagem nem na passada completa |

### GOP 0, frames 10 a 12 — um conserto e duas vias fechadas

O único reparo real do GOP saiu do **frame 10**, e por previsão em vez de busca:
a rampa do fade fixa o valor **antes** de varrer, e um único candidato em 2.056
o produz. Ver `CRITERIOS.md` seção 0.5.

**Frame 11 — cabeçalho correto, corpo danificado.** Ele já produz o campo certo
(**43**, e a progressão dos quadros P do GOP — 21, 25, 29, 34, 38, 43, passos de
4 e 5 — confirma). O que está errado é a tarja, **15,000 nas duas pontas** onde
deve ser 16,000, mais o erro `Reference 3 >= 3` num macrobloco.

Três vias tentadas e as três fechadas:

| via | resultado |
|---|---|
| 2 bits em `[5,60)`, 96.580 pares | 4.957 decodificam limpo, **nenhum** acerta campo e tarja |
| `slice_qp_delta` para a faixa dos P (−13 a −17) | as 5 variantes produzem **nenhuma imagem** |
| `num_ref_idx_override` com 2 a 5 referências | as 4 variantes produzem **nenhuma imagem** |

| comparar bits com quadros bons | **sem sinal** — ver abaixo |
| `pred_weight_table`, referência 1 | anômala, mas corrigi-la **não muda nada** |

As duas do meio falham pelo mesmo motivo estrutural: esses campos são de
**comprimento variável**, então mudá-los desloca todo o resto do cabeçalho — a
tabela de pesos, o `cabac_init`, o `qp_delta` — e nada mais parseia. **Só dá
para consertar campo de cabeçalho por bit flip quando o comprimento não muda.**

**Comparar bits entre quadros não funciona, e o controle prova.** Dois quadros
**bons** do mesmo GOP diferem em **43%** dos bits entre si — saída de CABAC é
praticamente aleatória. O frame 11 contra o 9 dá 42%, indistinguível da linha de
base. A comparação só serve um nível acima: **decodificar os campos e comparar
valores**, que é o que os moldes fazem.

**A tabela de pesos do frame 11 é anômala e mesmo assim não é o defeito.** Ela
existe para que qualquer referência produza o nível certo, e nos quadros bons as
três convergem:

| frame | alvo | ref 0 | ref 1 | ref 2 |
|---|---|---|---|---|
| 7 | 34 | 33,4 | 34,0 | 33,0 |
| 9 | 38 | 38,7 | 38,2 | 38,4 |
| **11** | **43** | 42,5 | **82,3** | 42,0 |

O peso `(84, −7)` da referência 1 produz 82 onde deveria produzir 43. Mas
corrigi-lo para `(48, −8)` — mesmo comprimento, sem deslocamento — deixa a saída
**idêntica**: o quadro falha no macrobloco 15 da primeira fileira, antes de a
referência 1 ser usada. Testados também `(47, −7)` e `(32, 9)`, mesmo resultado.

### Frame 11 — por que nenhum par de bits pode funcionar

A janela foi ampliada para `[5,200)`: **1,2 M pares, 69 min, 22.243 soluções**.
Medidas 4.096 delas, o padrão de `[5,60)` se repete exato:

| | candidatos | campo | tarja |
|---|---|---|---|
| maioria | 3.591 | **43** (certo) | **15** (errado) |
| minoria | 224 | 38, 44 ou 45 | **16** (certo) |
| **os dois** | **0** | | |

E isto **não é estatística, é aritmética**. A predição ponderada do H.264 é
`(referência × peso)/32 + offset`, uma função linear aplicada ao quadro inteiro.
Com o peso `(40, −5)` que o frame 11 tem para a referência 0:

```
campo:  38 × 40/32 − 5 = 42,5   -> 43, o valor medido
tarja:  16 × 40/32 − 5 = 15,0   -> 15, o valor medido
```

**Os dois saem da mesma fórmula.** Não são dois defeitos, é um. E para acertar
campo 43 e tarja 16 ao mesmo tempo seria preciso `22w/32 = 27`, ou seja
`w = 39,27` — **não inteiro**. Nenhuma combinação de bits satisfaz os dois
enquanto os macroblocos da tarja estiverem sendo inter-preditos.

**Nos quadros bons a tarja não passa por essa fórmula.** O peso do frame 9 daria
`16 × 43/32 − 7 = 14,5` para a tarja, e a tarja dele mede **16,000** exata. Ou
seja: no quadro correto os macroblocos da tarja são **intra** — preto codificado
direto —, e no frame 11 estão decodificando como skip/inter.

**Diagnóstico final:** o defeito não é valor errado em campo nenhum. É **tipo de
macrobloco errado**, por dessincronização do CABAC — e isso explica de uma vez a
tarja em 15, o `Reference 3 >= 3` e a anticorrelação. Consertar exige
ressincronizar o decodificador aritmético, não corrigir um número.

Sete vias fechadas neste frame: 2 bits em duas janelas, `slice_qp_delta`,
`num_ref_idx_override`, `pred_weight_table`, comparação de bits com quadros bons,
e a leitura de que 44 ou 45 seriam o campo certo.

E o `Reference 3 >= 3` não é defeito de cabeçalho: os campos dele batem com os
quadros P bons. É dado de macrobloco pedindo referência que a lista não tem.

**Frame 12 — não avaliável enquanto o 11 estiver quebrado.** O `qp_delta` dele
é **+1** onde os B ficam entre −8 e −11, e −8 está a 1 bit. Mas testá-lo com o
frame 11 quebrado devolve a cópia do frame 9: é a armadilha 13, e eu cai nela
outra vez. Fica como hipótese aberta, para quando o 11 ceder.

Também fica registrado que a janela `[5,200)` que eu ia varrer no frame 12
estava errada: aquele `MB 15 0, bytestream 2778` é do frame **11**
(2828 − 2778 = 50), não do 12. O dano do 12 está no byte **1.820**.

## Frames comuns

| frame | GOP | bytes | faixa | candidatos | tempo | soluções | veredito |
|---|---|---|---|---|---|---|---|
| **2360** | 2333 | 32.501 | NAL inteiro | 259.968 | 64 min | **1** | **reparado** — `77496463 2`, os três juízes aprovam |
| 2361 | 2333 | 30.449 | NAL inteiro | 243.552 | 62 min | 0 | **INVÁLIDA** — rodou com o 2360 quebrado na cadeia |
| **2361** | 2333 | 30.449 | NAL inteiro | 243.552 | 75 min | **1** | **reparado** — `77528961 0` + `77528965 2`, ver abaixo |
| 3428 | 3426 | 5.211 | NAL inteiro | 41.648 | 70 s | 25.537 | **reprovado** — o melhor tem quebra de macrobloco visível |
| 3430 | 3426 | 7.223 | NAL inteiro | 57.744 | 148 s | 17.448 | reprovado — blocagem 2,199 contra 1,40 dos vizinhos |
| 3432 | 3426 | 1.626 | NAL inteiro | 12.968 | 40 s | 6.266 | reprovado — retângulos de macrobloco no mapa de diferença |
| ~~3435~~ | 3426 | 963 | NAL inteiro | 7.664 | 28 s | 14 | **DESFEITO** — `114237506 4` estragava a tarja; ver o fim deste arquivo |
| ~~3439~~ | 3426 | 988 | NAL inteiro | 7.864 | 36 s | 349 | **DESFEITO** — `114244542 6` estragava a tarja; ver o fim deste arquivo |
| 3441 | 3426 | 940 | NAL inteiro | 7.480 | 38 s | 1 | reprovado — campo 16–19, devia ser 21 |
| **3442** | 3426 | 2.939 | NAL inteiro | 23.472 | 125 s | 959 | ~~reparado — `114260576 3`, erra 6 linhas na borda~~ **REMOVIDO em 2026-09-18**: com esse bit o slice acabava cedo e 1.037 MBs eram ocultados (as "6 linhas na borda"). Sem ele o quadro decodifica inteiro, zero ocultados, usando todo o dado (`data/medidas/alvos_ocultos.txt`) |
| 3443 | 3426 | 261 | NAL inteiro | 2.048 | 12 s | **0** | sem solução |
| 3444 | 3426 | 266 | NAL inteiro | 2.088 | 12 s | 2 | reprovado — campo 19–21, não uniforme |

### Revarredura do GOP 3426 com a cadeia de hoje

Os 6 frames reprovados foram revarridos depois da correção dos cabeçalhos e da
troca do índice para 132 IDRs. **Os números batem exatamente com os antigos** —
a mudança de cadeia não afetou este GOP, o que é confirmação de que a correção
não mexeu onde não devia.

| frame | bytes | candidatos | soluções | tempo |
|---|---|---|---|---|
| 3428 | 5.211 | 41.648 | 25.537 | — |
| 3430 | 7.223 | 57.744 | 17.448 | — |
| 3432 | 1.626 | 12.968 | 6.266 | — |
| 3441 | 940 | 7.480 | **1** | 42 s |
| 3443 | 261 | 2.048 | **0** | 12 s |
| 3444 | 266 | 2.088 | **2** | 12 s |
| | | | | **320 s no total** |

Os três candidatos de 3441 e 3444 foram inspecionados em resolução cheia, com
amplificação de 12x em torno do preto (são quadros de fade, quase pretos):

| | campo | desvio | esperado | tarja |
|---|---|---|---|---|
| 3442, referência boa | 23,01 | **0,11** | — | 16,00 |
| 3441 `114258749 bit 1` | **17,47** | 1,03 | ~21 | **19,26** |
| 3444 `114262699 bit 5` | 19,69 | 0,95 | < 23 | 16,00 |
| 3444 `114262707 bit 5` | 19,34 | 0,75 | < 23 | 16,00 |

Os frames bons da cauda têm desvio **0,00 a 0,11** — campo liso. Visualmente o
candidato do 3441 mostra quatro ou cinco **bandas horizontais** onde deveria
haver campo uniforme, e os dois do 3444 têm uma faixa mais clara embaixo com um
**degrau vertical no meio da largura**, que é fronteira de macrobloco e não
existe em fade genuíno.

**Os três reprovados.** O 3443, com zero soluções em varredura completa do NAL,
é prova de que precisa de 2 bits — e é o alvo mais forte do projeto hoje.

### Frame 1684: 75.909 soluções, e o GOP está bloqueado pelo próprio IDR

Varrido o NAL inteiro, 480.168 candidatos em 928 s: **75.909 soluções**, ou seja
**16% de todas as inversões de 1 bit** fazem o frame passar no critério. Isso não
é ambiguidade, é o critério ter virado trivial ali.

A causa: **o IDR 1683 está listrado**. Ele decodifica e passa no critério, mas
34,3% das linhas dele são idênticas à anterior — os dois terços de baixo são
propagação vertical. Amostrando candidatos do 1684, todos herdam o defeito:

| candidato | linhas idênticas |
|---|---|
| `55858726 bit 3` | 38,4% |
| `55858750 bit 3` | 32,8% |
| `55858770 bit 7` | 23,7% |
| `55858791 bit 1` | 17,7% |
| **o próprio IDR 1683** | **34,3%** |

Nenhum reparo do 1684 pode sair limpo enquanto a referência dele for listrada.
**O GOP 1683 não é atacável por baixo** — o IDR tem que cair primeiro.

Conferidos os 7 IDRs que decodificam: **só o 1683 está listrado**, os outros seis
(2333, 3319, 3348, 3368, 3397, 3426) dão 0,0%. Então são **6 IDRs utilizáveis**,
não 7, e o GOP 1683 contribui **zero** quadros — os 4 que a classificação contava
como bons são listra.

### IDR 1683: três tentativas de otimização, três burlas

Ele passa no critério e mostra metade da imagem — consome 49% do NAL e
decodifica até a linha 581 de 949, com 277 linhas propagadas de 813.

| tentativa | faixa | nota | veredito |
|---|---|---|---|
| `cresce` sem guardas | `[5,81752)` 654 mil | 277 → **153** | lixo colorido saturado, croma `U 56-171` |
| `cresce` com guarda de faixa de croma | idem | 277 → **227** | lixo pastel, croma `U 105-144`, dentro da guarda |
| `cresce` com guarda de média e desvio, calibrada pela metade íntegra do próprio quadro | idem | 277 → **235** | lixo dessaturado, `U 122,8±7,0` contra `121,4±5,5` do íntegro |

**Descartado depois de três tentativas.** Cada guarda que se aperta, a busca
acha lixo que a satisfaz: sem guarda, saturado; com faixa de valores, pastel;
com média e desvio, dessaturado. **Estatística de imagem não determina imagem** —
milhões de quadros diferentes têm a mesma média e o mesmo desvio, e com 654 mil
candidatos sempre existe um que imita o que se escolheu medir.

A região danificada não tem gabarito — sem vizinho temporal (o
GOP e o anterior estão quebrados) e sem aritmética que fale de conteúdo. Todo
objetivo vira proxy, e proxy contra 654 mil candidatos acha o patológico. Ver
armadilha 17.

### Frame 2361: reparado — a rejeição anterior está superada

> **REVISTO em 2026-09-18: era falsa completude.** Com o par abaixo o cabeçalho
> fica INVÁLIDO (alinhamento CABAC em 0; o deblocking sai 1 e o cabeçalho termina
> cedo) e o B decodifica "tudo skip" em 8 bytes, ignorando 30 KB: a imagem que
> "passa em tudo" é interpolação das referências. Com aprovação do usuário saiu
> `77528965 2` e entrou `77528966 4` — cabeçalho válido e igual ao esperado; o
> `77528961 0` é o `frame_num` e ficou. O dado real decodifica até o MB 989; o
> resto é ocultação. Ver `data/lotes/patches_cabecalho.txt`.
>
> **Candidato `77529030 2` (achado pelo `repair`), REJEITADO em 2026-09-18.** Com
> ele o 2361 "decodifica limpo", mas o ffmpeg oculta 7.108 macroblocos: o bit
> fabrica um `end_of_slice` perto do MB 1.052. A imagem só muda nas linhas
> 128–147, e fica pior que sem ele (0,49 contra 0,11 de diferença para o 2360).
> Armadilha 59.

A revarredura com a cadeia limpa devolveu **1 solução** onde a anterior dera 0 —
confirmação direta da armadilha 13. O par `77528961 bit 0` + `77528965 bit 2`
está aplicado, e **medido hoje o quadro passa em tudo**:

| | 2361 hoje | genuínos |
|---|---|---|
| decodificação | limpa | limpa |
| tarja inferior (962–1079) | **16,000 / desvio 0,000** | 16,00 / ≤ 0,41 |
| transição 950–956 | **0,441** | ≤ 1,36 |

Inspecionado em resolução cheia: o noivo diante do espelho, nítido, sem o
borrão horizontal que motivou a rejeição. **O GOP 2333 está em 29 de 29.**

Esta entrada dizia o contrário e ficou desatualizada por algum tempo — o texto
antigo descrevia um par de bits em `77528961` que não é o par aplicado. Lição:
**registrar o offset exato do que entrou**, não a descrição do candidato.

### Busca de segundo bit

| alvo | método | pares | soluções | veredito |
|---|---|---|---|---|
| 3435 | 14 âncoras × NAL inteiro | 35.291 | 0 | derruba a decomposição "um bit a imagem, outro a tarja" |
| 3443 | pares exaustivos | 2,1 M | — | interrompida por decisão de prioridade |

## As 45 "soluções de 1 bit" do `idr_full.txt` estão obsoletas

O `idr_full.txt`, de uma corrida antiga do modo `idr`, registra **45 IDRs com
solução de 1 bit**. Testados os 45 bits contra o critério de hoje, um por um,
aplicando cada um num `patches.txt` temporário:

> **1 de 45 ainda faz o frame decodificar limpo** — e é o do IDR 1773, já
> reprovado pela tarja junto com os outros 26.864.

Os outros 44 não mudam nada: o frame decodifica com erro igual a sem o patch.
Foram achados antes do juiz de imagem existir e antes dos 31 bits
determinísticos entrarem no `patches.txt`.

**Não aplicar aquela lista.** Seriam 44 bits errados num arquivo append-only.
O `idr64.txt` tem a mesma origem e o mesmo problema — os dois servem só como
referência histórica de determinismo da paralelização, que é para o que o
`PARALELIZACAO.md` os cita.

Consequência: **hoje não existe nenhum IDR com solução de 1 bit conhecida.**
Só varrendo.

## IDRs

| IDR | bytes | faixa | candidatos | soluções | veredito |
|---|---|---|---|---|---|
| 2362 | 220.891 | `[10514,12562)` — janela antiga | 16.384 | 0 | a janela erra o alvo |
| 2362 | 220.891 | `[5,261)` | 2.048 | 1 | reprovado — tarja 19,2 e quadro preto |
| 2362 | 220.891 | `[5,12562)` | 100.456 | **24** | todos reprovados — tarja 90 a 158 |
| 1524 | 138.088 | `[5,1816)` | 14.488 | 0 | sem solução na faixa |
| 1831 | 103.514 | `[5,1864)` | 14.872 | 0 | sem solução na faixa |
| 2072 | 88.572 | `[5,2395)` | 19.120 | 2 | reprovados — tarja 103 e 104 |
| 3126 | 136.529 | `[5,4492)` | 35.896 | 8 | reprovados — tarja 97 a 127 |
| 734 | 236.848 | `[5,4686)` | 37.448 | 4 | reprovados — tarja 19 a 147 |
| 2217 | 121.750 | `[5,5290)` | 42.280 | 5 | reprovados — tarja 19 a 180 |
| 2525 | 63.244 | NAL inteiro, âncora `frame_num` | 505.912 | **0** | descartado — precisa de 3+ bits |
| 705 | 232.555 | NAL inteiro, âncora `poc_lsb` | 1.860.400 | — | rodando |
| 3278 | 244.901 | NAL inteiro, âncora `poc_lsb` | 1.959.168 | — | na fila |
| 1712 | 185.831 | `[5,8336)` | 66.648 | **4** | reprovados — o quadro é listra, ver abaixo |

### IDR 1712: 4 soluções, e a triagem dos 84 está errada

Escolhido por ser o vizinho seguinte do GOP 1683 com corte confiável (7312,
blocagem 1,040). Varredura em `[5,8336)`: 66.648 candidatos em **45 s**,
**4 soluções** — `56851303 1`, `56851498 6`, `56851952 7`, `56852100 3`.

As quatro são reprovadas pela tarja sem margem para discussão:

| candidato | tarja média | tarja desvio | tarja min/max |
|---|---|---|---|
| `56851303 1` | 113,66 | 62,14 | 0 / 255 |
| `56851498 6` | 107,16 | 77,98 | 0 / 255 |
| `56851952 7` | 108,89 | 67,75 | 0 / 254 |
| `56852100 3` | **120,05** | **48,44** | 9 / 251 |
| genuínos | 16,00 | ≤ 0,41 | — |

A tarja inferior não é tarja: é conteúdo de faixa cheia. O melhor dos quatro
está 7x acima da média e 118x acima do desvio.

**Mas o achado que importa é outro.** Inspecionando o quadro em resolução
cheia, o original do 1712 **já não tem imagem**: tarja de topo correta e, a
partir da linha 181, listra vertical até embaixo. O candidato troca a listra
apagada por listra arco-íris saturada.

| | linhas idênticas | primeira propagada |
|---|---|---|
| 1712 original | **71,2%** | 181 |
| 1712 + `56852100 3` | 69,1% | 205 |
| 1683, o listrado conhecido | 34,3% | 581 |

O 1712 é **mais listrado que o 1683**, e ainda assim entrou na lista dos "84
com corte confiável". A causa está na armadilha 18: a triagem usou blocagem, e
listra bloca igual a cena. **O número 84 não vale** — refazer com linhas
idênticas antes de gastar as 5,1 h estimadas.

Confirmado de passagem que `par705.txt` e `par3278.txt` estão **com 0 bytes**:
aquelas duas corridas nunca terminaram. Onde este arquivo dizia "rodando" e "na
fila", leia-se **não feita**.

### Os 17 sem imagem: fechados para 1, 2 e 3 bits no cabeçalho

Janela `[5,17)` (96 bits), exaustivo de **exatamente 3 bits**, 142.880
combinações por IDR, **311 s** nos 17. **Zero soluções.**

**Não concluir daí que o cabeçalho precisa de mais de 3 bits.** O critério
exige decodificação perfeita de NALs de 14 KB a 252 KB; se o corpo também
estiver danificado — provável, estando dentro da rajada (armadilha 20) —
nenhum conserto de cabeçalho passa. O que ficou provado é só que ≤3 bits não
deixam o NAL **inteiro** perfeito.

Duas coisas de valor saíram da corrida:

**1. O decoder nomeia o campo quebrado.** Com `LOG=1`:

| IDR | mensagem | campo |
|---|---|---|
| 3290 | `QP 4294966444 out of range` | `slice_qp_delta` (= −852) |
| 1452 | `deblocking_filter_idc 3 out of range` | `disable_deblocking_filter_idc` |
| 2786 | `deblocking filter parameters -118 0 out of range` | `slice_alpha_c0_offset_div2` |

São os **últimos** campos do cabeçalho de slice, ou seja os anteriores
parseiam. Isso é diagnóstico exato, não busca.

**2. Comparar bytes com um IDR bom não mede dano ali.** Os seis bons diferem
muito entre si na mesma região (`01 fc 00 3d…` contra `00 80 00 04…`) porque
`idr_pic_id`, `poc_lsb` e `slice_qp_delta` mudam a cada quadro. Contar bits
diferentes mede variação legítima, não corrupção — é a armadilha 15 outra vez.

**Experimento feito, e fechou a questão.** Trocado o aceite para "produz
imagem", k=1, 2 e 3 na janela `[5,17)` dos 17 IDRs: **zero soluções**, 315 s.

O caminho até esse zero custou duas versões erradas do aceite, e as duas valem
registro porque são fáceis de repetir:

| aceite | o que aprovou | por que é falso |
|---|---|---|
| `cap_w > 0` | 71 candidatos de 1 bit, 2 a 8 por IDR | campo constante 128 — é o quadro de ocultação, **armadilha 1** |
| campo constante por amostra esparsa | 3 candidatos de 2 bits | quadro de ocultação com meia dúzia de macroblocos passa: 98,9%, 100% e 99,5% de listra |
| `linhas_identicas > 400` | **nada** | é o detector que o projeto já confia (armadilha 16) |

**Conclusão: consertar o cabeçalho de slice desses 17 não recupera imagem
nenhuma.** O dano não está confinado ao cabeçalho, continua pelo corpo do
slice — coerente com eles estarem dentro da rajada (armadilha 20).

### E o cabeçalho, dá para garantir mesmo sem imagem?

Dá, mas **por prova, nunca por busca**. A varredura não distingue "cabeçalho
correto" de "cabeçalho diferente que também parseia", então ela é o instrumento
errado para essa pergunta. Foi assim que entraram os 31 bits determinísticos, e
o ganho deles nunca foi decodificar: é toda varredura futura partir de um
cabeçalho correto.

Vale mesmo que o corpo seja irrecuperável, porque cabeçalho provado é verdade
append-only que nunca precisa ser refeita — ao contrário da reconstrução de
pixels, que se descarta a cada mudança a montante.

| campo | provável? | por quê |
|---|---|---|
| `first_mb`, `slice_type`, `pps_id`, `frame_num` | **já feito** | fixos em todo IDR — os 31 bits |
| `poc_lsb` | sim | vale 0 em IDR por definição |
| `idr_pic_id` | provavelmente | parece incrementar de 1 entre os IDRs bons |
| `deblocking_idc`, offsets alpha/beta | sim, se constantes | escolha de encoder; conferir nos 6 bons resolve |
| `slice_qp_delta` | **não** | varia por quadro; só dá para limitar a faixa |

Dos três campos que o decoder acusou, dois são prováveis e um não. O
instrumento é o `cabecalhos.py` estendido, não o `varrek`.

### INVÁLIDA: os 39 IDRs de corte precoce

Varridos em `[5, corte+1024]` com corte menor que 1.000. **Em 37 dos 39 o corte
era artefato** do `acha_consumo` colapsando (armadilha 14), então a faixa foi
escolhida por um número sem significado. Resultado retirado.

O que sobra de válido: o **IDR 0** (2.302 B, `[5,1443)`, 11.504 candidatos) tem
**1 solução** em `rel 154`, reprovada pela tarja — quadro 16–18 com tarja 18,248.

## Patches determinísticos — provados por invariante, não por busca

`deterministicos.txt` lista patches que entram por **prova**, não por
decodificação: o cabeçalho de um IDR só pode começar com `65 88 80`, porque é a
única codificação de `first_mb=0, slice_type=7, pps_id=0, frame_num=0` — quatro
campos que um IDR não pode ter diferentes. Medido nos 7 IDRs que decodificam:
os três bytes são idênticos em todos.

Dos 121 IDRs quebrados, **104 já têm o prefixo canônico** e 17 divergem:

| bits fora do canônico | IDRs |
|---|---|
| 1 | 11 |
| 2 | 3 |
| 4 | 2 |
| 6 | 1 |

**31 bits anexados** ao `patches.txt` (linhas 1348–1378). **Nenhum dos 17 passa a
decodificar** — o dano vai além do prefixo. O ganho é outro: toda varredura
futura nesses 17 parte de um cabeçalho correto, em vez de procurar bit num NAL
que já tem bits provadamente errados.

O `verify` pula esses patches, senão eles apareceriam como falsos e afogariam o
sinal. Saída esperada na época (a de hoje está no `AGENTS.md` §3):

```
[+] patches validos: 5 | falsos: 4 | deterministicos pulados: 31
```

Os 4 falsos são os antigos dos frames 2362–2366, **insuficientes e não errados**
— ver `INVESTIGACOES.md`.

## Molde do cabeçalho de IDR — 43 bits anexados por prova

O `molde_idr.py` lê os 12 campos do cabeçalho de slice nos 7 IDRs que
decodificam e encontra **dez constantes**:

```
first_mb=0  slice_type=7  pps_id=0  frame_num=0  poc_lsb=0
no_output_prior=0  long_term_ref=0  deblk_idc=0  alpha_div2=-1  beta_div2=-1
```

Livres só `idr_pic_id` e `slice_qp_delta`. Logo o cabeçalho inteiro se gera de
dois números, e o gerador **reproduz bit a bit os 7 íntegros**, inclusive os
comprimentos, que variam de 60 a 66 bits porque os dois livres são de tamanho
variável. Conserto vira aritmética de bitstream; o decoder não entra.

| | |
|---|---|
| IDRs com cabeçalho já correto | **100 de 128** |
| danificados | 28 |
| ambíguos, pulados por empate (armadilha 19) | 3 |
| bits anexados | **43** |

`patches.txt` foi de 1380 para 1423 linhas, e os 43 entraram também no
`deterministicos.txt` — sem isso o `verify` acusa **47 falsos, exatamente
4 + 43**, porque nenhum deles faz frame decodificar.

Conferido antes de anexar: zero colisão, `verify` mantém 7 válidos e 4 falsos,
os 121 IDRs quebrados continuam 121 e os 7 bons continuam decodificando.

### Censo dos IDRs: são 131, e o `stss` erra dos dois lados

Varridos os 3445 frames pelo prefixo fixo do cabeçalho de IDR (17 bits após o
byte NAL) e depois pelo molde completo. O teste separa sem ambiguidade: IDR
verdadeiro dá distância **0 a 3**, frame comum dá **8 a 14**.

| | |
|---|---|
| IDRs reais | **131** |
| marcados no `stss` | 128 |
| **marcados e que NÃO são IDR** | **2** — 1452 e 1595 |
| **IDRs sem marcação no `stss`** | **5** — 1437, 1466, 2441, 2554, 2913 |

128 − 2 + 5 = 131, e os `idr_pic_id` cobrem 0 a 130: exatamente 131 valores.

**`idr_pic_id == ordinal` vale em 126 dos 131.** As cinco exceções (1379, 2246,
2275, 2499, 2525) são justamente frames onde eu escrevi valor degenerado — ou
seja, a regra é exata e o que sobra de desvio é dano meu, não do arquivo.

O `stss` mora no `moov`, que é o átomo corrompido. Nada garantia que ele
estivesse íntegro; o `README.md` só vouchsafe `stsz`, `stco`, `stsc` e `ctts`.

Os cinco não marcados casam por quatro sinais independentes: distância 1–3,
tamanho de quadro intra (67–229 KB contra 8–70 KB dos comuns ao redor),
cadência de exatos 29 frames, e o `idr_pic_id` previsto pela sequência.

Os dois falsos falham pelos mesmos quatro: 1452 tem 14.766 B entre IDRs de
67–190 KB e distância **9**; 1595 tem 62.953 B, está 13 frames depois do 1582 —
que por sua vez está a 29 do 1611 — e não sobra vaga de `idr_pic_id` para ele.

**Dano já causado, a corrigir:** o patch base assume o `stss` e forçou o byte
NAL desses dois para `0x65`; depois eu anexei 6 bits em cada um forçando o
prefixo canônico de IDR. São bits escritos em frames que não são IDR.

### O que falta fazer

1. Desfazer os bits indevidos em 1452 e 1595 (anexar os mesmos bits inverte).
2. Corrigir os 5 com `idr_pic_id` degenerado: 1379, 2246, 2275, 2499, 2525.
3. Anexar o cabeçalho dos 5 IDRs recém-identificados.
4. Consertar o `ferramentas.py`, que deriva o byte NAL do `stss` e por isso
   apaga a evidência — foi o que escondeu 2554 e 2913 da varredura por tipo 5.

### Auditoria: 9 dos 25 cabeçalhos anexados têm valor implausível

Com o `idr_pic_id == ordinal` estabelecido, dá para conferir o que foi
anexado. Critério: `idr_pic_id` igual ao ordinal **e** `qp_delta` negativo (os
7 íntegros ficam entre −13 e −2).

**16 dos 25 passam. Nove não:** 1239, 1379, 1553, 1595, 1654, 2246, 2275, 2499,
2525.

O pior é o **1595**: recebeu `idr_pic_id=16` quando a sequência diz 60, e
`qp_delta=22`, ou seja QP 48 quando os íntegros ficam entre 13 e 24. A
minimização de Hamming achou um mínimo degenerado. Conferido que o 1595 é IDR
de verdade — byte NAL `0x65` no arquivo cru, 62.953 B contra 15–27 KB dos
vizinhos — então o erro é do reparo, não da identificação.

**Isto é corrigível.** Append-only não impede: anexar o mesmo bit de novo o
inverte de volta. A correção é rerodar o molde com `idr_pic_id` fixado no
ordinal e `qp_delta` restrito à faixa plausível, e anexar a diferença.

### O `idr_pic_id` incrementa de 1 — e a não-monotonicidade era artefato meu

Primeiro concluí que a regra não estava entendida. Errado, e a causa do erro
vale mais que a conclusão: eu incluía **cabeçalhos danificados** no ajuste, e
neles o `idr_pic_id` recuperado é lixo, porque a minimização de Hamming ajusta
a bits corrompidos.

Olhando a sequência crua, **117 dos 127 passos são exatamente +1**. As 16
anomalias se decompõem:

| origem | quantas |
|---|---|
| cai sobre IDR de cabeçalho danificado | 9 |
| é o IDR seguinte a um danificado — a sequência voltando ao valor certo | 6 |
| **sobra de verdade** | **4** |

As quatro caem em IDRs de espaçamento anômalo (o filme tem 95 vãos de 29):

| transição | vão | efeito |
|---|---|---|
| 2884 → 2942 | **58** = 2×29 | pula 1 |
| 2525 → 2583 | **58** = 2×29 | pula 1 |
| 1452 → 1495 | 43 | pula 1 |
| 1595 → 1611 | 16 | **volta 1** |

Os dois vãos de 58 têm assinatura física: espaçamento dobrado e exatamente um
valor pulado. É um IDR que o encoder emitiu e não está no arquivo, perto dos
frames 2913 e 2554. Não adianta procurar por NAL tipo 5: se existissem como
amostra, o `stsz` os contaria.

**A quarta continua em aberto** — desvio que diminui não se explica por IDR
faltando, e o vão dela é curto.

**Consequência para os 43 bits já anexados:** eles escolheram `idr_pic_id` por
mínima distância, e em alguns dos 25 esse valor quebra a sequência. É
inofensivo e dá para provar: a norma só exige `idr_pic_id` distinto quando
**duas unidades de acesso consecutivas** são ambas IDR, e o menor vão entre
IDRs neste filme é 2 frames. A restrição nunca se aplica aqui. O reparo teria
sido mais fiel fixando o campo em ordinal + desvio, mas como o ganho funcional
é nulo e o `patches.txt` é append-only, fica registrado em vez de corrigido.

**O ganho não é imagem.** Nenhum dos 43 faz IDR decodificar, pelo mesmo motivo
do experimento do `varrek`: o dano continua pelo corpo do slice. O ganho é que
toda varredura futura nesses 25 parte de cabeçalho correto.

## Varredura de cabeçalho

Não é força bruta: o `cabecalhos.py` deduz o valor certo por aritmética.

| corrida | alvos | achados | veredito |
|---|---|---|---|
| `frame_num` e `poc_lsb` em todos os frames | 3.445 | 536 candidatos de 1 bit | **0 fazem o frame decodificar** |
| molde do cabeçalho de IDR | 121 IDRs quebrados | 89 com cabeçalho perfeito, 32 com algum campo fora | ver `INVESTIGACOES.md` |

## O que falta varrer

**84 IDRs têm corte confiável** e ainda não foram varridos na faixa certa. São
13,1 milhões de candidatos no total, 1,5 a 2,4 h. Cortes de 792 a 60.787,
mediana 17.698.

Os quatro IDRs que erram **um único campo do molde** são a fila prioritária,
porque o valor correto é conhecido — não é candidato a testar, é erro provado:

| IDR | bytes | campo errado | lido | molde |
|---|---|---|---|---|
| 901 | 92.082 | `frame_num` | 192 | 0 |
| 1654 | 160.866 | `alpha` | 0 | −1 |
| 705 | 232.555 | `poc_lsb` | 8 | 0 |
| 99 | 155.407 | `slice_type` | 8 | 7 |

## Frame 12 — os frames 8 e 12 são gêmeos de bitstream

Medido antes de varrer qualquer coisa, e muda o plano:

| par | tamanho | bytes diferentes | bits | 1 bit | ≥4 bits | última diferença |
|---|---|---|---|---|---|---|
| **8 × 12** | 2935 / 2935 | **288 (9,8%)** | 329 | **250** | **0** | byte **1024** |
| **6 × 10** | 258 / 258 | 71 (27,5%) | 91 | 57 | 1 | byte 255 |
| 2 × 4 | 4474 / 3196 | 3180 (99,5%) | 13978 | 45 | 2602 | byte 3195 |
| 4 × 8 | 3196 / 2935 | 1194 (40,7%) | 4758 | 38 | 747 | byte 1215 |
| 2 × 8 | 4474 / 2935 | 2930 (99,8%) | 12745 | 31 | 2377 | byte 2934 |

Dois fluxos CABAC independentes discordam em ~99% dos bytes e a discordância
típica é de 4 bits ou mais — é o que os controles mostram. Os pares 8 × 12 e
6 × 10 são de outra natureza: concordam em 90% dos bytes e, onde discordam,
**nenhum byte sequer difere em 4 bits**.

Isso não é corrupção nem duplicação de bloco no arquivo. É o codificador
emitindo a **mesma sequência de símbolos** — mesmos tipos de macrobloco, mesmos
vetores, mesmo padrão de resíduo, porque o campo do fade é liso — com um modelo
de probabilidade ligeiramente diferente. Codificação aritmética é contínua nos
parâmetros: modelo parecido, saída parecida, divergindo em um bit aqui e ali e
voltando a casar na renormalização.

### Carga útil real, medida

| frame | NAL | dados | enchimento `00 00 03` | bits varreveis |
|---|---|---|---|---|
| 8 | 2935 | **1135** | 1800 | 9080 |
| 12 | 2935 | **1135** | 1800 | 9080 |
| 4 | 3196 | 1216 | 1980 | 9728 |

O erro do frame 12 é `Reference 4 >= 2` em `MB 35 0, bytestream 1115` — 1820
bytes consumidos. **Os dados reais acabam no byte 1135**, então quando o erro
aparece o decodificador já está lendo o enchimento há 685 bytes. O ponto do erro
não é o ponto do dano: é onde a dessincronização finalmente estourou.

### Duas vias testadas e fechadas

1. **Enxerto integral.** Preservar os 25 primeiros bits do 12 (cabeçalho NAL,
   `first_mb`, `slice_type`, `pps_id`, `frame_num`, `poc_lsb`) e copiar os 328
   bits restantes do frame 8. Resultado: campo 0,00 — preto — e o frame 13
   quebra junto (`left block unavailable, MB 0 55`). Os gêmeos não são o mesmo
   fluxo, são fluxos paralelos.

2. **`num_ref_idx_active_override_flag`.** O frame 12 lê 1 onde o 8, o 6, o 4 e
   o 2 leem 0, e ele é o bit 26 — um flip só. Testado com 1 bit (byte 3 → 0x0d)
   e com 2 bits (byte 3 → 0x1d, igual ao frame 8): **os dois dão preto**. Não é
   defeito de cabeçalho.

### Varredura de 1 bit do frame 12 — fechada, 21 candidatos reprovados

`VISUAL=0 ERROS_BASE=2`, faixa `[5,1145)` = os 9.120 bits de dados reais,
36 s, 12 threads. **21 candidatos decodificam sem erro próprio.**

Todos os 21 caem nos bytes 5 a 18 do NAL — o cabeçalho do slice — e **todos dão
campo 38,00**, que é o valor do frame 9. A rampa manda 40 ou 41. Nenhum deles
produz conteúdo: eles calam o erro transformando o slice em algo que o
decodificador consegue ler como tudo-skip, e tudo-skip num B é exatamente a
cópia da referência.

| candidato | campo | veredito |
|---|---|---|
| `150526 2` | — | frame 12 nem decodifica |
| `150530 0`, `150530 2`, `150530 5`, `150535 7` | 38,00 | hash idêntico ao do frame 9 — cópia declarada |
| os outros 16 | 38,00 | hash próprio, valor errado — cópia com ruído |

O frame 13 quebra em todos os 21 — mas quebra também na linha de base, sem flip
nenhum, então esse juiz não separou nada aqui e não conta contra os candidatos.

**1 bit está fechado para o frame 12.** O próximo passo é a varredura de 2 bits
restrita aos 288 bytes onde os gêmeos 8 e 12 discordam.

### Frame 11 — revarredura sem teto: a população inteira, 22.243 medidas

A corrida anterior guardou 4.096 das 22.243 soluções, e as guardadas foram as que
as threads acharam primeiro — amostra arbitrária, não as primeiras por posição.
Com o teto removido do `worker_varrek` e do modo `campo`, a varredura foi refeita
inteira: `[5,200)`, 1.216.020 pares, **4.356 s**, **22.243 soluções** — mesmo
número, o que confirma que a busca sempre foi reprodutível; só a gravação é que
truncava.

As 22.243 foram medidas com `VISUAL=0` (com o filtro de imagem ligado só 68
passam — é a armadilha 30 de novo, campo liso de fade tem propagação 1,0):

| | candidatos | campo | tarja |
|---|---|---|---|
| maioria | **20.720** | **43** (certo) | 15 (errado) |
| tarja certa | 170 | 38 | **16** (certo) |
| tarja certa | 26 | 44 | **16** (certo) |
| tarja certa | 13 | 45 | **16** (certo) |
| tarja certa, campo sujo | 15 | não-uniforme | **16** |
| **os dois certos** | **0** | | |

**Agora é a população inteira, não uma amostra.** E os campos que aparecem com
tarja 16 — 38, 44, 45 — são exatamente os que a aritmética prevê alcançáveis:

Enumerando todo par `(w, o)` inteiro que faz a tarja sair 16 com denominador
2^5, os campos possíveis entre 38 e 48 são `38 39 40 41 42 __ 44 45 46 __ 48`.
**43 e 47 são os dois únicos buracos.** Não é que a busca não achou 43 com tarja
16: é que esse ponto não existe.

O mais barato deles está a um bit: `o = −5` → `o = −4` dá tarja 16 e campo 44,
e `se(−4) = 0001001` contra `se(−5) = 0001011` têm o mesmo comprimento e
diferem num bit — não desloca nada. São 26 dos 22.243.

Com denominador 2^6 o ponto (43, 16) existe, em `(w=77, o=−3)` e `(w=79, o=−4)`.
Mas `luma_log2_weight_denom` de 5 para 6 é 1 bit (`00110`→`00111`, mesmo
comprimento) **e** o peso teria que ir de 40 para 77 ou 79, cujos `se()` têm
comprimento diferente e deslocam o resto do cabeçalho. Fora do alcance de 2 bits.

### A rampa decide entre 43 e 44

Incrementos do fade-in na parte verificada, em ordem de exibição:

```
16  18  21  23  25  27  29  32  34  36  38
  +2  +3  +2  +2  +2  +2  +3  +2  +2  +2
  |___ 2,3,2,2,2 ___|  |___ 2,3,2,2,2 ___|
```

**Dois blocos completos e idênticos**, 11 níveis a cada 5 passos — que é a
inclinação 2,2091 do ajuste por mínimos quadrados, quantizada. O terceiro bloco
começa `+2, +3`, então **frame 12 = 40 e frame 11 = 43**.

Campo 44 exigiria um `+4`, que não aparece na rampa inteira. Campo 41 seguido de
44 exigiria dois `+3` seguidos, que também não aparece.

Isso fixa o alvo do frame 12 em **40** — antes eu vinha escrevendo "40 ou 41".

**Conclusão:** os 18.147 que faltavam não escondiam a solução, e agora está
medido e não argumentado. A tarja em 16 custa campo 44; a rampa custa campo 43;
os dois não coexistem com peso inteiro. Reforça o diagnóstico de tipo de
macrobloco: num quadro são a tarja é intra e nem passa pela tabela de pesos.

### Os gêmeos são um par único no filme inteiro

Testados os **140 pares de NAL com tamanho idêntico** acima de 400 bytes em todo
o arquivo, pelo mesmo critério que revelou o par 8 × 12 (menos de 50% dos bytes
diferentes e **nenhum** byte discordante com 4 bits ou mais):

| pares de mesmo tamanho | gêmeos |
|---|---|
| 140 | **1** — só o 8 × 12 |

Os outros 139 são coincidência de tamanho, com o perfil normal de dois fluxos
CABAC independentes. Então o plano do traço contra o gêmeo **não generaliza**:
serve ao frame 12 e a mais nenhum quadro do filme.

### Encadeamento do `avanco` no frame 12 — 8 etapas, sem solução, e uma correção minha

| etapa | bits fixos | base | melhor alcançado |
|---|---|---|---|
| 1 | 0 | 35 | 1023 |
| 2 | 1 | 1023 | 1286 |
| 3 | 2 | 1286 | 1798 |
| 4 | 3 | 1798 | 2965 |
| 5 | 4 | 2965 | 3277 |
| 6 | 5 | 3277 | 3622 |
| 7 | 6 | 3622 | 3847 |
| 8 | 7 | 3847 | **3973** |

Oito bits acumulados para chegar ao macrobloco 3973 de 8160 — metade do quadro.
Nenhuma etapa produziu candidato com o campo da rampa.

**O ramo está falsificado, e a prova é a posição dos bits.** Em coordenada de
payload, os oito caem nos bytes 4, 25, 117, 757, 1132, 1134, **1136** e
**1140** — e os dados reais do frame 12 **acabam no byte 1135**. Os dois últimos
estão dentro do `cabac_zero_word`, que pela norma é zero. Trocar bit de
enchimento para o decodificador andar mais não é conserto, é fabricar dado.

**A porta que faltava:** rejeitar qualquer flip em `payload >= 1135`. Teria
matado este ramo na etapa 7.

### Mas o prefixo decodificado não é lixo — e ele me contradiz

Medindo o quadro parcial do ramo de 8 bits, fileira de macrobloco por fileira:

| fileira | linhas | média | desvio | |
|---|---|---|---|---|
| 17 | 272–287 | **41,00** | **0,00** | antes do erro |
| 20 | 320–335 | 41,00 | 0,02 | antes do erro |
| 23 | 368–383 | **41,00** | **0,00** | antes do erro |
| 26 | 416–431 | 41,00 | 0,02 | antes do erro |
| 29 | 464–479 | **41,00** | **0,00** | antes do erro |
| 35 | 560–575 | 38,00 | 0,00 | depois — ocultação, cópia do frame 9 |

Campo uniforme e limpo, e **41**, não 38. Lixo de CABAC não produz desvio zero
em fileira nenhuma.

**Onde eu errei.** Registrei que a rampa "fixa o alvo do frame 12 em 40". Não
fixa. Reajustando com os 12 pontos confirmados, inclusive o 43 do frame 11:

```
y = 2,2238x + 16,0839      passo 11 -> 40,545      residuos ate +-0,47
```

**40,545 é exatamente o meio.** E as duas continuações fecham a soma igual: os
incrementos confirmados somam 22, faltam 5 para os 27 de 16 até 43, e tanto
`i10=2, i11=3` (campo 40) quanto `i10=3, i11=2` (campo 41) dão 5. O que separa é
só o espaçamento do `+3`, visto duas vezes em `i1` e `i6` — indício, não prova.

**O alvo certo é 40 ou 41**, e o `encadeia.py` rodou com `CAMPO_ALVO = 40`
exato. Se a resposta for 41, ele a teria descartado.

### Efeito da correção da armadilha 32

Com o `cap_w > 0` exigido, a etapa 1 vai de 35 para **24** candidatos — onze
eram quadros que não existiam. Dos 21 que fecham de verdade: **20 dão campo 38**
(cópia do frame 9) e **1 dá 43** (cópia do frame 11). Nenhum dá 40 nem 41.

### Frame 12 REPARADO — 2 bits, na segunda rodada do encadeamento (REVISTO em 2026-09-29: o 2º bit era truque, armadilha 62)

`150530 bit 4` + `150538 bit 0`, payload bytes **5 e 13**, os dois bem dentro
dos dados reais.

Achado na **etapa 2**, ramo 2 — o ramo que partia justamente do `150530 4`, o
candidato que decodifica os 960 macroblocos da tarja e morre no primeiro da
imagem, e que o critério binário tinha descartado por ainda errar.

| juiz | medida |
|---|---|
| decodificação | frame 12 não emite erro nenhum |
| campo | **41,000**, desvio **0,000**, min = max = 41 |
| tarja topo | **16,000**, desvio 0,000, min = max = 16 |
| tarja base | **16,000**, desvio 0,000, min = max = 16 |
| hash | próprio — nenhum quadro repetido no GOP |
| armadilha 24 | GOP inteiro antes e depois: **13 de 29**, mesmos 16 quebrados |

**A tarja é o juiz independente que fecha o caso.** O frame 12 bi-prediz do 9 e
do 11, e a tarja do 11 no DPB está em 15 — mesmo assim a tarja do 12 sai
16,000 com desvio zero. Isso não era objetivo da busca, que só pontuava
macrobloco alcançado e depois exigia campo 40 ou 41. Sair certo de graça é o que
separa conserto de coincidência.

### A rampa: meu padrão de período 5 estava errado

Com o frame 12 medido em 41, a sequência do fade-in fica:

```
16  18  21  23  25  27  29  32  34  36  38  41  43
  +2  +3  +2  +2  +2  +2  +3  +2  +2  +2  +3  +2
```

Os `+3` caem em `i1`, `i6` e **`i10`** — espaçamentos 5 e **4**, não 5 e 5. Eu
tinha lido dois blocos idênticos de `2,3,2,2,2` e concluído que o terceiro
repetiria, fixando o campo em 40. **Era extrapolação de duas observações, e
estava errada.**

O ajuste linear sempre soube: 40,545 no passo 11, resíduos até 0,47, os dois
valores dentro do erro do modelo. Se a rodada tivesse insistido em 40 exato,
como a primeira, **este reparo teria sido descartado**.

A lição já está na armadilha 19 em outra forma: gabarito responde sim ou não, e
quando o modelo não separa dois valores, o alvo são os dois — não o que o padrão
mais bonito sugere.

### Frame 13 — 1 bit fechado, com o piso da tarja

`VISUAL=0 PISO_TARJA=1 PORTA=960`, faixa `[5,36532)` = os 292.216 bits do
payload inteiro (o frame 13 não tem enchimento), 1.280 s.

```
histograma: reprovadas 292216 | ... | sem erro: 0
base sem flip: macrobloco 6600
melhor macrobloco alcancado: -1   (0 passam da base)
```

**Zero em 292.216.** E desta vez o zero é resposta, não artefato — o piso é
satisfazível, conferido no frame 12 já reparado, onde 9.032 candidatos passam
por ele.

A primeira corrida, sem o piso, tinha devolvido **150.794 candidatos "passam da
base"**, 51,6% de tudo. Eram todos lixo: ver armadilha 33.

### O que o frame 13 realmente é

| quadro | campo | tarja | listra | V/H |
|---|---|---|---|---|
| 13 | 49,710 / 2,538 | **49,1773 / 1,4509** | 6,5% | 0,8633 |
| 16 | 49,572 / 2,380 | **49,1773 / 1,4509** | 6,5% | 0,8556 |
| 18 | 49,525 / 2,360 | **49,1773 / 1,4509** | 6,5% | 0,8650 |

A tarja em **49,18** em vez de 16 é a assinatura de quadro inteiro deslocado em
brilho — a mesma dos 329 candidatos de cabeçalho, que mexiam na tabela de pesos.
E os frames 13, 16 e 18 têm a tarja **idêntica até a quarta casa**: são o mesmo
conteúdo de ocultação, não três quadros.

**Correção de leitura minha:** eu li o `MB 0 55` como "80,9% do quadro já
decodificado". O endereço do macrobloco diz onde o decodificador parou de
avançar, e não que os 6.600 anteriores viraram pixel bom — aqui não viraram.
Progresso no metro do `avanco` não é progresso na imagem, e só a tarja separa os
dois.

## GOP 0, frames 13 a 28 — o mapa de quebras

Os 16 quadros restantes do GOP 0. **Todos produzem imagem** — a primeira medição
minha dizia "não produziu quadro" para doze deles e estava errada: era o critério
padrão do `dumpyuv` recusando gravar, não ausência de quadro.

| para no macrobloco | quadros | bytes do primeiro |
|---|---|---|
| 6600 | **13, 14, 15** | 36.528 |
| 3947 | 23, 24 | 129.546 |
| 3456 | 18 | 13.919 |
| 2156 | 16, 17 | 18.004 |
| 1680 | 25, 26 | 156.376 |
| 1155 | 27, 28 | 45.235 |
| **1** | **19, 20, 21, 22** | 143.866 |

**Os quadros se agrupam pelo ponto de parada**, e agrupamento assim não é
coincidência: o segundo de cada par para exatamente onde o primeiro parou porque
herda a referência quebrada dele. É a armadilha 13 visível no mapa — 14 e 15
param onde o 13 para.

Os quatro que param no macrobloco **1** são outra coisa: falham antes de
qualquer conteúdo, o que tem cara de dano de cabeçalho e não de dessincronização
tardia. Sonda de 1 bit em `[5,300)` com piso do topo: frames 19 e 21 têm 2
candidatos que avançam, 20 e 22 nenhum.

### Frame 17: `slice_type = 3` é ilegal no perfil Main — e o ffmpeg não liga

O frame 17 lê `slice_type = 3`, que é **SP**. Pelo Anexo A da norma, SI e SP só
existem no perfil **Extended**; este arquivo é **Main (77)**, medido no SPS
(dizia "High (100)" aqui; o `profile_idc` é 77).
Então o valor é erro provado, não suspeita.

Só que **não dá para arbitrar qual é o certo, nem verificar o conserto**:

- `slice_type 3 -> 5` (P) é **1 bit**, mesmo comprimento; `3 -> 6` (B) são 2 bits.
- A norma não escolhe entre P e B; nada no arquivo escolhe.
- Aplicado o bit `297419 3`, o cabeçalho relido passa de `slice_type=3` para
  `slice_type=5` — o patch funciona. **E a decodificação não muda em nada:** os
  16 quadros param exatamente nos mesmos macroblocos. O h264 do ffmpeg trata SP
  como P, então é cego para a diferença.

**Não anexado.** Um patch que o único juiz disponível não consegue confirmar, e
cujo valor certo é uma escolha entre dois, não tem como entrar.

### Frame 15: o molde acusaria, e o molde estaria errado

O frame 15 tem `ref_idc = 3` e `slice_type = 6` (B). A regra do
`molde_slice.py` — `ref_idc != 0` implica `slice_type = 5` — diria que falta
1 bit ali. Mas essa regra foi validada em 160 quadros com `ref_idc` **0 ou 2**, e
**B de referência é perfeitamente legal** em H.264. O `molde_slice.py` já pula
`ref_idc` fora de 0 e 2 exatamente por isso, e continua certo em pular.

### Ataque aos quatro que param no macrobloco 1 — frame 19 é a raiz

O erro `MB 1 0, bytestream 143806` aparece no log dos frames 19, 20, 21 **e**
22 — mas `143806` de `143870` é o tamanho do frame **19**. É o erro dele
vazando na cadeia dos outros. **Só 64 bytes de 143.870 são consumidos** antes de
o quadro morrer no macrobloco 1.

| | frame 19 |
|---|---|
| 1 bit, `[5,2000)`, 15.960 candidatos, 84 s | **2** candidatos, nos bytes **2 e 3** do payload, os dois chegando só ao mb 1 |
| encadeando a partir de qualquer um dos dois | 5 candidatos fecham o quadro |
| julgamento dos 5 | **todos reprovados** |

Julgados pela textura, medindo o YUV por fora (o `campo` não serve aqui — ver
armadilha 35):

| | desvio da imagem | listra |
|---|---|---|
| os 5 candidatos | **3,54** | 6,5% |
| quadro bom do filme (2341–2345) | **63,4** | 0,0% |

Desvio 3,5 num quadro de 143 KB é ocultação chapada, não decodificação. Os cinco
fecham o quadro sem produzir imagem.

**Conclusão: os quatro não são atacáveis hoje.** O 19 precisa de mais que 2 bits
na janela testada, e os outros três dependem dele. E mesmo que houvesse
candidato, a cadeia envenenada tira todo juiz forte: sem rampa, com referência
quebrada e com a tarja herdando lixo, sobra só a textura — que separa ocultação
de imagem, mas não separa imagem certa de imagem errada.

**O caminho de volta é o frame 13**, que é raiz de 14 e 15 e está com a janela
localizada pelo traço.

### Frame 13 — a borda medida, e o dano fica em 2 bytes

Modo novo `corta <alvo> <ini> <fim> <passo>`: trunca o NAL em k bytes e lê no log
até onde o decodificador chegou, que é **quantos macroblocos cabem em k bytes**.

Truncar patchando só o prefixo AVCC **não funciona** — o ffmpeg confere o tamanho
contra o buffer e descarta o NAL inteiro; o único erro que sobra é de outro
quadro da cadeia, o que parece resposta e não é. Tem que truncar por dentro,
ajustando o prefixo e o tamanho do pacote juntos.

| corte | macrobloco | fileira |
|---|---|---|
| 30.400 | 6471 | 53 |
| 30.500 | 6483 | **54 começa** |
| 31.000 | 6543 | 54 |
| 31.400 | 6593 | 54 |
| 31.470 | 6599 | 54 — **último da fileira** |
| **31.478** | **6599** | 54 |
| **31.480** | **6600** | 55 — e **nunca mais sai daí** |
| 36.000 | 6600 | 55 |

**A fileira 54 decodifica inteira e sem defeito**, macrobloco por macrobloco até
o 6599. O travamento é no 6600, o primeiro da fileira 55, e byte adicional
nenhum depois do 31.480 muda a situação.

**O dano está entre os bytes 31.478 e 31.480.** A janela caiu de 572 bytes
(a fileira, ~14h30 a 2 bits) para **2 bytes**. E a minha estimativa anterior
estava errada: eu supus 4,77 bytes por macrobloco e a fileira 54 começando em
30.908; o real é ~8 bytes por macrobloco e ela começa em **30.480**.

### A varredura de 16 bytes em cima do travamento

`[31472,31488)`, 8.128 pares, **36 s**:

| piso | resultado |
|---|---|
| `PISO_TOPO` (tarja de cima) | 3.667 passam da base, **2.677 fecham o quadro sem erro** |
| `PISO_TARJA` (tarja de baixo) | **0 de 8.128** |

Os 2.677 fecham o quadro e nenhum entrega a tarja de baixo. **2 bits está
fechado nesses 16 bytes.**

**Lição de custo:** julgar os 3.667 gerando um processo por candidato levaria
~2 h. Julgar **dentro** da varredura, trocando o piso, custa os mesmos 36 s. Em
varredura com rendimento alto, o juiz tem que morar no critério, não numa
passada depois.

### 3 bits nos 16 bytes do travamento — zero, e o zero é resposta

`[31472,31488)`, **341.376 combinações**, 1.480 s, juiz dentro da varredura
(`PISO_TARJA`): **0 sobreviventes**.

**Controle de satisfazibilidade, e ele era necessário.** A tarja de cima do
frame 13 decodifica em **15,000 com desvio zero**, e todo quadro verificado do
filme tem 16. Se a tarja verdadeira dele for 15 — herdada do frame 11, cuja
tarja só foi repintada depois da decodificação e continua 15 no DPB — então
exigir 16 reprovaria até o conserto certo, e o zero não valeria nada.

Entrou o `PISO_BASE`: tarja de baixo **uniforme, valor livre**. Nos mesmos 8.128
pares de 2 bits:

| piso | sobreviventes |
|---|---|
| `PISO_TARJA` (uniforme **e** igual a 16) | 0 de 8.128 |
| `PISO_BASE` (uniforme, valor livre) | **0 de 8.128** |

Nenhum candidato produz tarja de baixo uniforme **em valor nenhum**. A exigência
do 16 não é o que reprova, então o zero é genuíno e não artefato de critério.

Amostrados 12 dos que fecham o quadro: tarja de baixo entre 47,8 e 53,0 com
desvio de 2,0 a 16,1. É lixo, não é tarja fora de tom.

### Fica aberto: a tarja de cima do frame 13 é 15, e devia ser 16

Não é o que trava a varredura, mas é anomalia por si só. O traço mostra as
fileiras 0 a 7 do frame 13 como **`I` — intra**, e macrobloco intra não herda
nada da referência: o valor vem do próprio frame 13. Então ou a tarja dele já
está danificada antes da fileira 55, ou há algo na reconstrução intra que ainda
não entendi. Os 161 quadros verificados do filme têm 16,000.

## GOP 3426 — dois reparos aceitos estavam ERRADOS, e desfazê-los conserta seis quadros

O grupo (a) do `docs/ALVOS.md` eram seis quadros que decodificam **sem erro
nenhum** e erram a tarja por 0,07 a 0,21. Varredura de 1 bit com `PISO_TARJA`
(tarja de baixo igual a 16 exato) em cada um:

| frame | bytes | candidatos |
|---|---|---|
| 3435 | 963 | **1** |
| 3439 | 988 | **1** |
| 3438 | 2.887 | 7 |
| 3442 | 2.939 | 10 |
| 3436 | 261 | 307 |
| 3440 | 261 | 310 |

Controle: o frame 3437, bom, tem 56 candidatos — o juiz é satisfazível.

**E os dois candidatos únicos já estavam no `patches.txt`:** `114237506 4` e
`114244542 6`, registrados aqui mesmo como os reparos dos frames 3435 e 3439. A
varredura aplica o flip **por cima**, então o que ela achou foi que **desfazê-los**
é que acerta.

| frame | com o patch | sem o patch |
|---|---|---|
| 3435 | base **16,197 / 0,419** | base **16,000 / 0,000** |
| 3439 | base **16,111 / 0,464** | base **16,000 / 0,000** |

O campo é o mesmo nos dois casos — 34 e 25, em cima da rampa. **Os patches não
mudavam a imagem; só estragavam a tarja.**

### O efeito é do GOP inteiro, não de dois quadros

| | quadros do filme com tarja 16,000 / 0,000 |
|---|---|
| com os dois patches | 161 |
| **sem os dois patches** | **167** |

O fade-out inteiro fecha:

```
3434 40,994   3433 37,999   3436 36,000   3435 33,997   3438 31,997
3437 29,001   3440 27,001   3439 25,000   3442 23,009   3441 21,000   3443 16,000
```

Todos com tarja **16,0000 / 0,0000** e campo em cima da rampa. Os frames 3436,
3438, 3440 e 3442 estavam envenenados pela cadeia, não por defeito próprio.

### Por que passaram na época

O registro diz `3435 — reparado, campo uniforme 34` e `3439 — reparado, imagem
perfeita`. **O campo era 34 e 25 com ou sem o patch**, então o juiz da época
aprovou uma mudança que não melhorava o que ele media, e a tarja — que teria
reprovado — não foi conferida depois. É a armadilha 19 na forma inversa: lá o
gabarito foi usado como ranking; aqui ele não foi usado como veto.

### Desfeito, e medido depois

Anexados `114237506 4` e `114244542 6` de novo ao `patches.txt` — XOR duas vezes
se cancela, então a fonte de verdade continua append-only e a operação é
reversível do mesmo jeito. O arquivo foi de 1.830 para 1.832 linhas, e o sha256
do MP4 continua conferindo.

| medida | antes | depois |
|---|---|---|
| quadros do filme com tarja 16,000 / 0,000 | 161 | **167** |
| alvos restantes nas ilhas | 23 | **17** |
| pixels da tarja fora de 16, nos seis quadros | 3.405 a 11.300 | **0 em todos** |

Os 17 que sobram são todos do GOP 0: `11, 13, 14, 15, 16, 17, 18, 19, 20, 21,
22, 23, 24, 25, 26, 27, 28`. **As ilhas 2333–2361 e 3319–3444 estão fechadas.**

## Frame 19 — janela cravada em 2 bytes, 28 candidatos, nenhum julgável

### O `corta` precisou ser consertado antes de servir

Ele exigia `cap_w > 0` para pontuar, e o frame 19 **não emite quadro nenhum** —
devolvia −1 em todo corte, cego justamente no caso que mais interessa. Agora
mede o **parse** e registra à parte se o quadro saiu. Controle no frame 13:
continua 6593 / 6598 / 6600.

| corte | parse chega ao macrobloco |
|---|---|
| 36 a 56 | 0 |
| **58** | **1** |
| 60 em diante, até 143.870 | **1**, e nunca mais avança |

**O dano está entre os bytes 56 e 58** de um payload de 143.870. O decodificador
lê 58 bytes e morre.

### A varredura

2 bits em `[5,80)` — 600 bits, **179.700 pares**, 952 s. A janela cobre todo o
trecho consumido com 22 bytes de folga.

**28 candidatos fazem o quadro analisar por inteiro e emitir.** Eles têm
estrutura: **duas famílias** — primeiro bit no byte 4 (`439003 b0`) ou no byte 5
(`439004 b6`) — cada uma com **o mesmo conjunto de 14 segundos bits**, nos bytes
20, 21, 22, 32, 39, 40, 43, 44 e 53. Os dois primeiros bits são equivalentes: os
hashes de saída coincidem entre as famílias.

| medida | valor |
|---|---|
| tarja topo | ~12 (deveria ser 16) |
| tarja base | 58,64 nos 28 |
| campo | 59,36 nos 28 |

**Nenhum é confirmável, e a razão é estrutural:** as referências do frame 19 são
os frames 11, 13, 15 e 17, todos quebrados. A tarja dele herda o lixo deles, e
por isso não serve de gabarito. É a armadilha 13.

### Correção: o frame 19 NÃO é raiz de oito quadros

Eu havia recomendado esse alvo dizendo que ele era raiz de oito dos dezessete,
porque o erro `MB 1 0, bytestream 143806` aparecia no log dos frames 20, 21 e 22.
**Medido com o `mapa`, antes e depois do conserto:**

| frame | sem | com |
|---|---|---|
| 19 | 1 | **8160** |
| 13 a 18, 20 a 28 | inalterados | **inalterados** |

**Muda um quadro só.** O erro aparecia no log dos outros porque a cadeia era
decodificada até eles e o erro do 19 vinha junto. Eu li vizinhança de log como
dependência causal.

### O que isso ensina sobre os 17 que faltam

**O parse de cada quadro é independente dos outros** — é o que o CABAC manda, já
que a decodificação aritmética não lê pixel de referência. Os agrupamentos por
macrobloco de parada que eu tinha anotado eram dano parecido, não cadeia.

**Mas o julgamento por pixel não é independente.** Para julgar qualquer um dos 13
a 28 pela tarja, a cadeia desde o IDR precisa estar limpa. Isso recoloca o frame
13 como porteiro — não pelo parse, pela julgabilidade.

## IDR 29 — dessincronização silenciosa, janela em 10 bytes

Analisa os 8.160 macroblocos sem erro, mas consome **4.719 de 289.388 bytes
(1,6%)** e tem 71,6% de listra. Ver a armadilha 38.

| corte | macrobloco |
|---|---|
| 4.700 | 1.101 |
| **4.710** | **1.101** |
| **4.720** | **8.160** — dispara |

**O dano está entre os bytes 4.710 e 4.720.**

| varredura | janela | combinações | tempo | resultado |
|---|---|---|---|---|
| 1 bit | `[4650,4780)` | 1.040 | **1,6 s** | 0 passam; **200** deixam de disparar |
| 2 bits | `[4600,4800)` | 1.279.200 | 28 min | 0 passam; **361.434** deixam de disparar, melhor chega ao mb **2.400** |

Juiz: `CONSUMO=245983` (85% do payload) — candidato que ainda completa truncado
está disparando. Controle: no IDR 3426, bom, 35 candidatos passam o mesmo juiz.

Varredura de IDR é **barata**: a cadeia é ele mesmo, 650 pares/s contra os ~200
de um quadro no meio de um GOP.

### IDR 29 — 3 bits na janela estreita, e o encadeamento

Resposta à pergunta "3 bits em `[4710,4720)` faz sentido?": **como primeiro tiro
sim, custa 2 min — e o resultado mostra que a janela é tardia demais.**

| varredura | janela | combinações | melhor macrobloco |
|---|---|---|---|
| 2 bits | `[4600,4800)` | 1.279.200 | **2.400** |
| **3 bits** | `[4710,4720)` | 82.160 | **2.280** — *pior* |

Três bits na janela estreita chega **menos longe** que dois na janela larga. O
`corta` marca onde o decodificador para de precisar de dado, e o leitor CABAC
consome adiantado: o bit danificado está antes do ponto de parada. É o mesmo
erro que me custou tempo no frame 13, onde varri 6 bytes antes do travamento.

### Encadeamento, com o `BASE` novo

O `avanco` calcula a base **sem** passar pelos pisos, e no IDR 29 ela vale 8160 —
o quadro "completa" disparando. Com isso nada abaixo dela era gravado, nem os
361.434 candidatos que **param de disparar** e decodificam de verdade. Entrou
`BASE=n` para substituir a base medida.

| etapa | base | melhor | ganho | bit fixado |
|---|---|---|---|---|
| 1 | 1.101 | **1.680** | +579 | `1168608 4` |
| 2 | 1.680 | **2.400** | +720 | `1168528 2` |
| 3 | 2.400 | 2.400 | 0 | **trava** |

**1.101 → 2.400 macroblocos com 2 bits, e para.** 29% do quadro. Cada etapa
custa 8 s, porque a cadeia de um IDR é ele mesmo — 650 candidatos/s contra os
~200 de um quadro no meio de GOP.

Os dois bits **não são reparo** e não foram anexados: o quadro segue borrado dos
macroblocos 2.400 em diante, e a razão de consumo segue muito abaixo dos 100%
que um IDR bom mostra.

### IDR 3047 — a cadeia, e três reescritas do juiz na mesma sessão

| corrida | janela | combinações | juiz | sobreviventes |
|---|---|---|---|---|
| etapa 1 | `[4450,8000)` | 28.400 | v1 (trinca original) | **1** |
| etapa 2 | `[4450,20000)` | 124.400 | v1 | 119 — **82 delas dessincronização silenciosa** |
| etapa 2 | `[4450,20000)` | 124.400 | v2 (densidade) | 920 |
| **etapa 1** | `[4450,8000)` | 28.400 | **v3 (tolerância + respingo)** | **7** |
| **etapa 2** | `[4450,20000)` | 124.400 | **v3** | **734**, 30 com croma de intacto |

Cada linha custou 20 a 95 s com 12 threads. O caro não foi rodar: foi descobrir
que as três primeiras mediam a coisa errada.

**O que cada reescrita corrigiu** está em `CRITERIOS.md`; o porquê de cada uma
ter enganado está nas armadilhas 40 a 43. O resumo é que o juiz v1 acertou o
candidato por coincidência — dois dos seus três critérios não mediam nada, e o
terceiro, a blocagem, fazia o trabalho sozinho.

**O resultado da cadeia:** fronteira do borrão em 264 sem nada, 296 com o bit da
etapa 1, **316** com o da etapa 2. Cinquenta e duas linhas de imagem a mais, com
a faixa liberada entrando na faixa de croma dos quadros intactos. Não é reparo —
764 linhas seguem borradas.

### Frame 11 — 3 bits na janela dos macroblocos: zero em 893.200

`[18,40)`, 176 bits, **893.200 combinações, 3.301 s** (55 min, 12 threads), juiz
`PISO_TOPO=2` — tarja de cima uniforme **e** igual a 16.

| | |
|---|---|
| reprovadas | **893.200** |
| melhor macrobloco | **−1** |
| sobreviventes | **0** |

**O zero é resposta.** Controle de satisfazibilidade rodado antes: o mesmo piso
aceita os 5 candidatos da janela A (bytes 8 a 11), então ele não é vazio.

Somado ao que já estava fechado, **1, 2 e 3 bits estão esgotados** na janela dos
primeiros macroblocos do frame 11.


### Frame 11 — o molde dos irmãos no trace do JM (2026-09-25)

Passo 1 do `docs/planos/fechados/PLANO_RECODIFICA_F11.md`. Nos quadros P do fade com o tamanho
do 11 (1, 7, 9), **7.919 dos 8.160 MBs são o mesmo MB**: I16x16 DC, croma DC,
sem resíduo — na tarja e no campo. Fogem só o MB 0 (inter com resíduo) e as
fileiras 8 e 59 (coluna 0 inter com resíduo, o resto I16x16 horizontal). Os
quadros P pequenos (3 e 5, ~950 bytes) têm o campo em skip; o 11 (2.832 bytes)
não. Esse MB repetido é o padrão `11000` do fluxo: 74–76% das janelas de 40
bits dos irmãos batem exato, contra **16%** no 11, que tem 658 bits fora do
padrão nas janelas próximas dele (99–140 nos irmãos). O 11 tem ainda **4
violações de escape** (bytes 2.682–2.778) e o 10 tem 6 — é por isso que o JM
recusava o GOP 0 depois do 9.

**Passo 2: o codificador reproduz os irmãos bit a bit.** `tools/anchor/cabac_p.py`
(CABAC de slice P espelhando as funções de leitura do JM) recodifica os quadros
3, 7 e 9 a partir do trace com **0 diferenças** em 6.322, 21.578 e 21.172 bits
— o slice inteiro, até o stop bit.

**Frame 11 recodificado inteiro (2026-09-28).** Com o croma do fade medido nos
irmãos, as bordas deixaram de ser livres e fecharam pela física (MB 960 e 7080
inter com resíduo calculado; 961 e 7081 horizontais com resíduo de croma). O
slice recodificado difere do arquivo em 873 bits (3,87%, uniforme) e o NAL
corrigido fecha no tamanho exato; o JM o decodifica sem erro, a imagem sai
16/43 exata, e pelo critério rigoroso o GOP 0 passa de 11 para 13 quadros bons.
Aplicado em 2026-09-28, aprovado pelo usuário: 873 linhas no `patches.txt`
(3.122–3.994; 3.120–3.992 desde 2026-09-29), registradas em `data/lotes/patches_f11.txt`.
### E a corrida revelou por que o ataque estava mal posto

Os 14 bits de 1 flip que fazem o frame 11 "decodificar inteiro" não consomem o
quadro. Medido com `corta` sobre um deles:

| corte | macrobloco |
|---|---|
| 20 bytes | 8160 |
| **220 bytes** | **8160, e daí para frente não muda** |

**Ele lê ~216 dos 2.832 bytes, declara os 8.160 macroblocos prontos e nunca olha
os outros 92%.** Não é conserto: é engolir o quadro como todo-skip.

E o mesmo vale para o critério `PISO_TOPO=2` usado nesta varredura. Como o
ffmpeg descarta o quadro inteiro quando erra em qualquer macrobloco — medido:
os MB 0 a 14 do frame 11, que são decodificados de verdade, saem 15 igual ao
resto ocultado — **exigir tarja 16 é exigir decodificação completa e sem erro**.
Não há gradiente: é tudo ou nada, e 3 bits não chegam lá de um salto.

### O consumo não serve como critério, e a medida mostra por quê

A ideia natural seria exigir que o candidato **consuma** o payload. Medido nos
vizinhos legítimos do fade:

| frame | payload | bytes até fechar | consumo |
|---|---|---|---|
| 9 | 2.834 | ~2.820 | **~100%** |
| 8 | 2.939 | ~1.220 | ~41% |
| 12 (reparado) | 2.939 | **~20** | **<1%** |
| 11 com o bit que "completa" | 2.832 | ~216 | <8% |

O frame 12 é quadro **verificado** — campo 41,000/0,000 na rampa, as duas tarjas
16,000/0,000 — e fecha com 20 bytes. Cheguei a suspeitar que o reparo dele fosse
da mesma classe falsa, e **a aritmética desfez a suspeita**: existe peso inteiro
consistente, `w = 1,25` e `o = −4`, que leva a tarja 16 → 16 e o campo 36 do
frame 10 → 41 ao mesmo tempo. O frame 12 é legitimamente todo-skip, e o resto do
payload dele é `cabac_zero_word` — a cauda `00 00 03` repetida está lá, visível.

O contraste com o frame 11 é só o offset: **−4 no frame 12, −5 no 11**.

Então consumo baixo não prova nada sozinho — é a armadilha 36 outra vez. O que
separa os dois casos não é quanto se consome, é se o resultado bate com a rampa
**e** com a tarja ao mesmo tempo, que é o que o frame 12 faz e os 14 bits do
frame 11 não fazem.

## Censo da cabeça — a tarja de cima recodificada (2026-09-28)

Todos os 3.445 quadros: os MBs 0–959 recodificados com CABAC a partir do estado
exato do começo do slice (`tools/anchor/cabeca.py`, `cabac_p.py` estendido para
slices I e B) e comparados com o arquivo byte a byte no NAL. Resultado em
`data/censos/censo_cabeca.txt`; distância 0 passa da tarja, distância ≥ 1 para nela,
quase sem exceção. Aplicados os níveis A (197 P/B) e I (35 IDRs): 943 bits em
232 quadros; o B (362 P/B, folga curta) ficou de fora. Fora do censo: 184 com
cabeçalho inválido, 4 IDRs divergentes (901, 1011, 1437, 2130), P/B com
distância 4+, B com MB não pulado na cabeça. Detalhe em `docs/CENSO_CABECA.md`.

## Frames 10 e 12 — recodificados pelos gêmeos (2026-09-29)

O "12 reparado" e o 10 limpo eram interpolação: as linhas `147444 0` e
`150538 0` trocavam o escape `03` do byte 13 do NAL por `02`, e o ffmpeg cortava
o NAL ali (armadilha 62). Desfeito só o `150538 0`, o 12 lê a tarja e morre no
primeiro MB da fileira 8 (campo 38, cópia do 9).

O conserto honesto usa os gêmeos. O 10 é todo pulado como o 6 (o 6 recodificado
bate com o arquivo em 0 bits); o 12 tem a sintaxe do 8 — skip na tarja,
B_Direct_16x16 com DC de croma (`cabac_p.py` ganhou o B_Direct; o 4, o 6 e o 8
recodificam bit a bit do trace). Com o mesmo QP (18, pelo `150530 4`) e o mesmo
modelo, o CABAC gera os mesmos bits; diferença isolada de 1 bit com o fluxo
voltando a casar só pode ser troca. **A leitura antiga dos "gêmeos de
bitstream" (mesmos símbolos, modelo de probabilidade diferente) estava errada:
eram o mesmo fluxo, e as 329 diferenças eram dano.**

| quadro | trocas | densidade | onde |
|---|---|---|---|
| 10 | 81 | 3,9% do NAL | uniforme nos 258 bytes |
| 12 | 325 | 3,6% dos 1.135 bytes de dados | nenhuma no enchimento (a zona acaba em 151.660) |

Os dois NALs fecham no tamanho exato; o JM decodifica o GOP 0 do 0 ao 12 sem
erro nem aviso (antes parava no 10); a imagem sai 36 e 41 com tarjas 16 — a
mesma da interpolação, agora lida dos dados. `mapa`, `panorama` e `serie`
idênticos. Aplicado com aprovação do usuário: `data/lotes/patches_gemeos.txt`.

## Frame 13 — com o 11 consertado, os três candidatos caem (2026-09-29)

- A tarja de cima já sai 16 sem nada: ela vinha 15 porque o MB 0 (inter da
  ref0 com resíduo +1) herdava a tarja 15 do 11 quebrado.
- O par `153470 5` + `153471 6` muda o peso da ref0 de (42,−6) para (40,−4) e
  leva a tarja de cima a 17: era compensação do 11 quebrado. O resíduo +1 do
  MB 0 é o que o peso original pede.
- O `184311 6` "destrava" o quadro, mas depois dele as fileiras degeneram em
  skip (15 → 55 → 87 → 104 → 103 → 118 por fileira, contra 2–8 nas fileiras
  44–53, que têm ~35% de I4x4); a tarja de baixo sai 15 (peso da ref0 sem
  resíduo) e o JM para no MB 7.293. Destravador, não conserto.
- O dano dali em diante é denso: na tarja de baixo (padrão de período 7 bits,
  os últimos ~280 bytes) a autocorrelação dá **4,2–4,6%** — que é régua, não
  densidade: nas tarjas íntegras de mesmo padrão (3417–3433) ela dá 1,5–2,3%
  (o padrão desvia no começo de cada fileira). Acima do fundo: ~2–3% de trocas
  (corrigido em 2026-09-29, ver "GOP 0: a régua da tarja de período 7").
  Entre a fileira 54 (~byte 30.850) e a tarja há ~5.400 bytes de cena
  desconhecida — da ordem de mil trocas. Fora do alcance de busca; o método do
  frame 11 exige conteúdo conhecido.

## Censo de gêmeos — fechado, sem pares novos (2026-09-29)

Depois do 10/12, procurei no filme inteiro pares com o mesmo slice data a menos
de bits trocados (`python tools/anchor/gemeos.py censo`, 30 s). Primeira
tentativa, por (tipo, QP, `cabac_init`, tamanho ±2%): só 6/10 e 8/12. Relaxada
(só o tipo, janela nos bytes 16–272): 21 pares, todos falsos — a janela caía
na tarja de cima, igual em todo P de fade (668 × 687 discorda 0 bits na
janela e 49,8% no NAL inteiro; idem 660/995/943 e 806/860/850).

Com a janela depois da cabeça (bytes 2.048 e 600 do slice data), o que casa é:

| par | discordância na janela | leitura |
|---|---|---|
| 8 × 12 | 0 | o gêmeo já consertado |
| 5 × 9, 7 × 11, 1/5/9 × 3441 | 2,8–16% | P de fade com o mesmo template, não o mesmo fluxo — e todos já bons |
| janelas de enchimento, B todo pulados (6, 10, 3434, 3436, 3440, 3444) | 0 | triviais, já bons |

E não sobra quadro quebrado pequeno o bastante para ser todo pulado: os 7 NALs
abaixo de 700 bytes são todos bons. **Os gêmeos eram um caso do fade liso do
GOP 0; não reabrir a busca.**

## Censo de conteúdo conhecido — fechado, nada a recodificar (2026-09-29)

O método do frame 11 (sintaxe pela física, recodificação, o que difere é dano)
exige imagem inteira conhecida. Procurado no `panorama` de hoje:

- **39 quadros de campo liso** (desvio < 1). Os 27 bons são os dois únicos
  fades do filme — o do começo (GOP 0, quadros 0–12, todos já inteiros) e o do
  fim (3431–3444, intacto). Os 12 fora do `serie` não são fade: 128,0 é o
  cinza de decodificação que falhou (entre eles os IDRs 901, 1011, 1437 e
  2130), o 850 e o 857 dão 23,2 com tarja 25 (ocultação), o 2777 dá 1,0.
- **Quase lisos quebrados** (desvio < 4, 224 quadros, campo ~17 e tarja ~19):
  IDRs com a imagem destruída depois da tarja e seus dependentes, não fade.
- **Quadros quebrados ou sem imagem entre vizinhos de exibição lisos e bons**
  (ordem por POC dentro do GOP): nenhum.

O 13 é o único vizinho de fade quebrado, e é fusão com a cena — conteúdo
desconhecido. **Não há outro quadro de conteúdo inteiro conhecido para
recodificar.** Tarjas continuam cobertas pela cabeça e pelas caudas.

## Nível B da cabeça e as sequências proibidas restantes (2026-09-29)

- **Nível B:** calibração com os 26 eventos reais do controle — com folga ≥ 10
  bits nenhuma rajada passa como troca. 163 quadros, 325 bits, todos andam no
  `mapa`. Detalhe em `docs/CENSO_CABECA.md`.
- **Sequências proibidas:** das 64, 2 saíram com o nível B (escape dentro da
  cabeça). Das 62: 51 `00 00 02` restaurados para `03` pela estatística dos
  quadros bons (705 escapes contra 2 casos da alternativa de 1 bit); 10
  `00 00 00` fora (2 bits para o escape, 1 para a alternativa, ~3× mais
  provável); o 3444 é legítimo. O `mapa` não julga — o corte dava avanço
  falso: 37, 800, 1212, 1570 e 3260 recuam para o dano real. Restam 11.

## Frame 13 — o dano denso: a textura não ancora, e as trocas se repelem (2026-09-29)

**Estrutura do dano, medida nas 1.279 trocas provadas em zona densa** (frame
11, 10 e 12): bit dentro do byte e posição mod 2/4/8/16/512/4096 uniformes
(qui² 7,5 com 7 g.l.) — **não há bloco nem alinhamento** —, mas as trocas se
**repelem a curta distância**: espaçamento de 0–7 bits 109 vezes contra 348 se
fossem independentes, duas no mesmo byte 163 contra 348; de 8 bits em diante,
geométrico (densidade 3,9%). Prior útil para busca (corta ~2–3×), não atalho.

**Caminho 2 (ancorar a faixa perdida na textura do papel de parede): fechado.**
No 13 a cena mal começou a fundir: o papel de parede tem desvio de **1,04
nível** (média 49,2). O melhor período vertical (~138–140 linhas, sem
deslocamento) erra 0,83 nível por pixel, contra 0,94 de um deslocamento
qualquer. Na sintaxe (trace do JM, fileiras 20–53, colunas 57–119, 2.142
pares): sintaxe idêntica ao vizinho de cima em 2,1%, a um período acima em
0,9%; mesmo tipo de MB em ~40%. Cada MB leva 4–12 coeficientes quase todos ±1
— o ruído de quantização, não o desenho. Nem pixel nem bit da faixa perdida se
prevê pelos vizinhos.

O 13 fica, nos bits, onde está: fileiras 0–53 certas, 54–59 perdidas (da ordem
de mil trocas sobre cena desconhecida — a estimativa de 1.700 usava a régua
sem calibrar). Gabarito emprestado não há (nenhuma cópia
íntegra do plano); busca em feixe sem física já se mostrou enganosa no 11.

## Frames 14 e 15 — cabeçalhos consertados, corpos na zona densa (2026-09-29)

- **14** (B não-referência, 4 KB, 0,190 MB): o censo de cabeçalhos buscava 1–2
  bits e deu "0 soluções". Pelo molde dos B do GOP 0 — 4, 6, 8, 10, 12 e 16 têm
  cabeçalhos idênticos bit a bit fora `frame_num` e POC —, o do 14 difere em
  **4 bits** (POC, dois na lista de referências — a origem do
  `modification_of_pic_nums_idc=16` —, e um na região do QP). Consertado: QP
  18 como os irmãos, a tarja de cima recodificada bate em 0 bits; o `mapa` vai
  de sem imagem ao MB 896 (o dano começa logo depois da tarja).
- **15** (P de referência, 85 KB): as duas soluções de 2 bits de 2026-09-18
  empatavam; os pesos decidem — a A dá (44,−5) (58,−14) (72,−23), na progressão
  do fade (o 13 tem (42,−6) (52,−13) (69,−24)); a B dava deslocamento +125 na
  ref2 com o croma desligado. Com a A o `mapa` vai ao MB 1: o MB 0 especial da
  tarja não se lê, e o censo da cabeça não consegue testar o quadro. A tarja de
  baixo, no fim do NAL, está no fundo da régua (1,9–2,0%, igual às tarjas
  íntegras): sem dano detectável — a zona densa acaba dentro do 15.

Aplicado com aprovação do usuário (linhas 5.725–5.730, também em
`data/lotes/patches_cabecalho.txt`). Aberto: o MB 0 do 15 pela física, como no 11,
para a tarja de cima virar gabarito de ~2.500 bits.

### Frame 15 — o MB 0 pela física destrava a tarja de cima (2026-09-29)

Nos P ponderados do fade o MB 0 da tarja é inter com vetor zero, da referência
cujo peso dá o resíduo mais barato (9: ref0, luma +1; 13: ref0, luma +1 e U +3;
11: ref2, que já dá 16, com U +3 e V −3); os MBs 1–959 são I16x16 DC. No 15,
com os pesos do cabeçalho consertado, a ref0 (o 13, peso (44,−5)) leva a tarja
16 a 17 e o Cr a 129: MB 0 com luma −1 (nível −2 nos 16 blocos) e V −1 (DC
−3). Das 45 variantes testadas (três referências, vários níveis), essa bate
com o arquivo em **48 de 2.696 bits (1,8%)**, no máximo 4 por janela de 64 bits;
a segunda melhor fica em 18%. É a assinatura do frame 11: a hipótese vale do
começo ao fim. (A tarja de baixo do 15 não tem dano detectável: a régua dela
está no fundo — a zona densa acaba dentro do quadro.)

Aplicado com aprovação do usuário (linhas 5.731–5.778,
`data/lotes/patches_cabeca_f15.txt`): o 15 vai do MB 1 ao 965 — passa a tarja e para
na cena, onde a zona densa segue. Depois, o MB 0 pela física entrou no
`cabeca.py` (validado em 11 P do GOP 0, 0 bits cada); o censo refeito não
achou candidato novo no filme. (O 17 e o 19 pareciam sem conserto de cabeçalho;
era o critério de escolha do censo — ver "Frames 17 e 19 — o QP".)

## GOP 0: a régua da tarja de período 7 e onde a zona densa acaba (2026-09-29)

A tarja de baixo dos P de cena ponderados é um padrão de período 7 bits; a
régua usada até aqui — (1 − fração de bits iguais ao de 7 atrás) / 2 — **tem
fundo**: nas tarjas íntegras do fade final (3417, 3421, 3423, 3425, 3427,
3429, 3433) ela dá 1,5–2,3%, porque o padrão muda de fase no começo de cada
fileira. Relidos com o fundo:

| quadro | régua | leitura |
|---|---|---|
| 13 | 4,2–4,6% | ~2–3% de trocas acima do fundo |
| 15, 17, 21, 23 | 1,6–2,1% | **no fundo — sem dano detectável no fim** |
| 19 | 4,4–5,1% | dano acima do fundo |

A zona densa que começa na fileira 54 do 13 acaba dentro do 15 (cabeça com
1,8% medido exato, fim limpo). O 21, o 23 e o 25 têm cabeça (0 bits em ~2.580,
~2.580 e 72) e cauda limpas e param no meio (MB 2.083, 3.947 e 1.680): dano
localizado, não zona densa.

## Frames 17 e 19 — o QP estava errado no cabeçalho (2026-09-29)

A varredura de 1 bit no cabeçalho, julgada pela tarja de cima com o MB 0 pela
física, parecia não achar nada: ela ordenava pela distância absoluta, e uma
hipótese curta (skip, 40–72 bits) passava na frente da certa (~2.700 bits).
Refeita pela taxa (e estendida a 2 bits, ~14 mil combinações por quadro):

- **17**: o bit 164 muda o `slice_qp_delta` e leva o QP de 15 a **11** (os P
  1, 3 e 5 do fade têm 11). A tarja bate em 59 de 2.760 bits (2,1%, no máximo 4
  por janela de 64); a segunda melhor fica em 18%. Os pesos da ref2 seguem
  estranhos (deslocamento −4, peso de croma 12) — não entram na tarja, só nos
  pixels dos MBs que usam a ref2.
- **19**: o bit 159 leva o QP de 14 a **12**; a tarja bate em 68 de 2.704 bits
  (2,5%) desde que a predição da ref0 dê 14 e não 13 — o peso da ref0 tem 1 bit
  errado, mas três bits fazem isso (luma 44 → 45 ou 46, deslocamento −9 → −8), e
  a tarja não decide qual. As 68 trocas da cabeça são as mesmas nos três.

Com o QP e as trocas da cabeça (60 bits no 17, 69 no 19, sem o bit ambíguo do
peso, que não muda o parse): `mapa` do 17 de 9 a 1.151 e do 19 de 1 a 1.080;
`serie` igual; nenhuma sequência proibida. **Aplicado com aprovação do usuário**
(linhas 5.779–5.907: o QP em `data/lotes/patches_cabecalho.txt`, as 127 trocas da
cabeça em `data/lotes/patches_cabeca_fis.txt`). O bit ambíguo do peso do 19 não entrou.

## B 16 e 18 — nenhum bit sozinho; o `avanco` ganhou a guarda do escape (2026-09-29)

Os dois têm a tarja de cima intacta e param por dessincronização
(`Reference 2 >= 2`): o 16 no MB 2.156 (~3.300 bytes lidos de 18.008), o 18 no
3.456 (~6.050 de 13.923). Busca de 1 bit do começo do slice até a parada:
26.520 posições no 16, 48.520 no 18. O melhor leva o 16 a 2.588 e o 18 a
4.594 — ruído (mais de mil empurram o erro). **Nenhum bit sozinho**: são 2 ou
mais.

O único candidato que "fechava" o 16 (8.160 sem erro) era o escape `03` do
byte 13 virando `02` — o NAL cortado da armadilha 62 (fecha mesmo truncado em
1.000 bytes). O `avanco` agora reprova, sem decodificar, toda combinação que
cria `00 00 0x` no NAL; refeita a busca, o 16 não tem mais nenhum "fechamento".
Próximo passo possível: 2 bits perto da dessincronização (horas por quadro).

## GOP 0: busca de 1 bit no 17, 19, 21, 23, 27 e 28 — nenhum bit sozinho (2026-09-30)

`avanco` k = 1 (com a guarda do escape), faixa do começo do slice — ou da
queda de consumo, no 21 e no 23 — até o byte em que o `corta` atinge a parada:

| quadro | faixa (bytes do NAL) | parada | melhor | passam da base |
|---|---|---|---|---|
| 28 (B) | 5–200 | 933 | 1.139 | 38 |
| 19 (P) | 5–700 | 1.080 | 1.557 | 916 |
| 27 (B) | 5–1.250 | 1.155 | 1.935 | 3.941 |
| 17 (P) | 5–1.550 | 1.151 | 1.746 | 1.530 |
| 21 (P) | 14.000–19.700 | 2.083 | 3.415 | 7.115 |
| 23 (P) | 50.000–55.400 | 3.947 | 5.083 | 12.144 |

Nenhum fecha, e milhares empurram o erro: ruído. A faixa do 21 veio da curva
de consumo (bytes por MB oscilam 11–45 pela fileira e caem para 7–12 a partir
do byte ~17.000); a do 23, do fim (~18 B/MB estáveis até a parada, sem queda
anterior). **Conferência dos melhores pela curva:** com o 1º, 2º e 3º do 21 e
o 1º e 2º do 23 aplicados, o consumo cai logo depois do ponto antigo (~10 B/MB
no 23, contra ~18 na parte íntegra; 4–11 no 21) e o quadro para em seguida —
o decodificador anda lendo lixo, não dado. São 2 bits ou mais em cada.

Custo medido: 90–150 combinações por segundo nesses quadros (o `avanco`
decodifica o GOP desde o IDR 0 a cada uma). Busca de 2 bits só com `JANELA2`
estreita: a faixa inteira do 21 daria ~10⁹ pares.

## GOP 29 — cabeçalhos e tarja de cima: 22 bits (2026-09-30)

O IDR 29 (289 KB) para no MB 1.102 com a tarja limpa (0 em 616 bits); 1–3
bits e o encadeamento de 2 já tinham falhado (seção "IDR 29"). O GOP inteiro
depende dele: nenhuma imagem sai certa. Mas os P e B têm cabeçalho e tarja de
conteúdo conhecido, e o censo refeito com o buffer do dia, o molde dos irmãos e
a comparação com os P irmãos acharam:

| quadro | bits | o quê | prova | `mapa` |
|---|---|---|---|---|
| 30 (P) | 2 | `qp_delta` +8 → −8 (QP 34 → 18) e 1 da tarja | com o QP dos irmãos a tarja pulada bate em 56 de 56 bits (1 bit fora, folga 21); só o QP leva a 435 | 1 → 1.184 |
| 54 (P) | 3 | tarja | os P 38, 42, 46 e 50 têm `fa 58 00 00 03 00 00 03 00`; o 54, `7a 48 00 00 03 00 20 03 00` | 1 → 990 (com 2 bits, 622) |
| 47 (B) | 3 | POC 48 → 34, `n1` 2 → 3 | molde dos B do GOP (os campos são `frame_num` 8 bits e POC 8 bits; 0 bit de diferença em 12 pares de irmãos íntegros); 48 é o POC do P 50 | 988 → 988 |
| 49 (B) | 6 | cabeçalho inválido (`modification_of_pic_nums_idc=42`) + 1 da tarja | molde com QP −5: 5 trocas (−6: 7). Os grupos de B alternam −5 e −6, e a tarja de 40 bits não decide | sem imagem → 985 (−6: 979) |
| 35, 37, 48, 55, 57 (B) | 2, 2, 2, 1, 1 | tarja | nível C do censo (folga < 10), mas paravam **dentro** da tarja pulada — um MB verdadeiro não faria isso | 276 → 1.003, 542 → 891, sem imagem → 862, 792 → 997, 600 → 987 |

O 48 e o 49 só voltam a sair com o POC do 47 consertado: com o 47 em 48, o
ffmpeg os descartava como atrasados na reordenação. **Efeito colateral no
`mapa`:** o 437 e o 438 (quebrados, 159 e 980) deixam de sair — o `mapa` usa um
decodificador para o filme inteiro, como o ffprobe, e sem o POC errado do 47 o
h264 aprende a profundidade de reordenação dos B mais tarde, justamente ali.
Isolado: só o 47 causa isso.

**Fora:** o QP do B 39 (+6 contra −6 dos irmãos 40 e 41, 1 bit): a tarja bate
nos dois, mas com o −6 o quadro para **antes** (1.038 → 982).

Aplicado com aprovação do usuário (linhas 5.908–5.929; o cabeçalho em
`data/lotes/patches_cabecalho.txt`, a tarja em `data/lotes/patches_cabeca_gop29.txt`, que
o `verify` pula). `serie` igual; nenhuma sequência proibida criada; `verify`
0 / 11 / 4.580.

## GOP 58 — cabeçalhos, tarja e escapes: 27 bits e uma determinística errada (2026-09-30)

O IDR 58 (223 KB) para no MB 1.440 com a tarja limpa; o GOP depende dele. A
estrutura é a do GOP 29 (P a cada 4, B com `frame_num` do P anterior + 1). Os
cabeçalhos quebrados saíram por um montador de cabeçalho de P (conferido bit a
bit contra os P 34, 38, 59, 67, 71 e 75) e pelo molde dos B:

| quadro | bits | o quê | `mapa` |
|---|---|---|---|
| 63 (P) | 4, **−1** | o `nal_ref_idc` 0 → 2 e o QP −6 (o único, entre QP −20…11 e 1–3 referências, que casa com a tarja: 2 em 56 bits; o −7 deixa 8) + 2 da tarja. **Saiu a linha 1.474** (`2993169 2`), que fazia o 63 virar B — armadilha 63 | sem imagem → 991 |
| 79 (P) | 4 | 2 do cabeçalho (molde, igual por qualquer P irmão) + 2 da tarja: `fa 58 00 20 03 04 00 03 00` contra `fa 58 00 00 03 00 00 03 00` no 67, 71, 75 e 83 | 17 → 992 |
| 83 (P) | 4 | `nal_ref_idc` 3 → 2, `frame_num` 68 → 7 | 989 → 989 |
| 80 (B) | 4 | `frame_num` 2 → 7, POC 42, `n0` | sem imagem → 1.024 |
| 62, 76, 84 (B) | 1, 2, 3 | tarja pulada | ver abaixo |
| 72, 76, 84 (B) | 1, 2, 1 | o escape `03` antes da cena: `07`, `41`, `43`. Nos irmãos é sempre `00 00 03 00 00 03 xx` | 72 935 → 988; 76 82 → 1.102; 84 79 → 990 |
| 74 (B) | 1 | o 1º byte depois do escape, `41` → `01`: todos os B do grupo de QP (68–73) têm `01` ali. A prova mais fraca do lote — o byte já é dado de cena — mas o quadro parava dentro da tarja | 848 → 1.107 |

(62: 731 → 996.) O 76 e o 84 só passam da tarja com o escape: sem ele, 848 e
846. O byte do escape fica depois da janela que o censo testa, por isso o
censo não o via — a guarda do `cabeca.py` só olha escape que vira `00 00 0x`
proibido, e `41`/`43`/`07` não são proibidos.

`mapa`: só os oito quadros mudam, todos para a frente; `serie` igual; nenhuma
sequência proibida criada; `verify` 0 / 11 / 4.606. Aplicado com aprovação do
usuário (linhas 5.929–5.955; como a 1.474 saiu, as linhas depois dela subiram
uma — a tabela do README está renumerada, os comentários "linha N" dos lotes
antigos em `data/` ficam na numeração da época).

## IDR 1773 — plano 4 retomado: o QP engana, a posição da tarja não (2026-09-30)

Ranking dos 125 IDRs quebrados pelo MB de parada, dano na cabeça e GOP: o 1773
segue o mais saudável com folga (MB 6.960, 85%; o seguinte, 1683, 4.305). O
juiz de sincronia no JM deixa passar lixo (0–14% de falsos em IDRs íntegros com
bit plantado), mas o 1773 tem uma âncora de posição: nos íntegros a fileira 60
é tarja pura, começa 77–95 bytes antes do fim e o ffmpeg, com a amostra cortada
100 bytes antes do fim, para no MB 7.188–7.198. O único par de setembro que
sincronizava no lugar da tarja (`59363224 5` + `59363619 6`) cai por ela: lê a
fileira 60 como cena. As listas de setembro não eram as melhores (gravadas
antes da correção do `TETO`), então a busca de 2 bits foi preparada de novo
com `CORTE_ALVO` e interrompida a pedido do usuário. Detalhes, números e os
comandos para retomar: `docs/planos/fechados/PLANO_ESCAPES_1773.md`, "Andamento".

### IDR 1773 — 2 bits próximos na frente: zero (2026-10-01)

Com a âncora validada no 3368 (de 1,84 M pares sobram 2, e o plantado é um
deles), o teste reduzido no 1773 — 1º bit nos 160 bytes da frente, 2º até
32.800 — dá **0** em 1,64 M: quase todos perdem a sincronia já nas fileiras
57–58. Fica excluído o cenário de 2 bits próximos; o de 2 bits distantes
(busca de ~5,5 h) tem pouca chance pela geometria do dano. Detalhes em
`docs/planos/fechados/PLANO_ESCAPES_1773.md`, "Andamento".

## Os irmãos de GOP no filme inteiro: 675 bits em 305 quadros (2026-10-01)

`tools/cabecalho/varre_irmaos.py` generaliza o que fechou os GOPs 29 e 58:

- **Cabeçalho:** um montador de cabeçalho de P e B (sem pesos, sem
  modificação de lista) reproduz bit a bit 3.076 dos cabeçalhos do filme; 58
  ficam fora do modelo (fades com pesos, listas modificadas), 2 diferem (1153 e
  3207, a olhar), 177 são inválidos. Inválidos e incoerentes (`frame_num` fora
  da cadência, POC repetido, `nal_ref_idc` 3 num P, QP fora do grupo) são
  remontados com o `frame_num` da cadência, um POC livre e os parâmetros dos
  irmãos (nos P, todo QP de −20 a 15 e 1–3 referências); fica a montagem com
  menos trocas (até 7).
- **Gêmeos:** irmãos do mesmo grupo (tipo, tamanho de cabeçalho, QP, n0/n1)
  que passam da fileira 8 têm o começo do slice idêntico até a cena; quadro que
  para antes do MB 1.300 com 1–3 bits fora dessa janela é candidato.
- Cada troca cruzada com o `patches.txt` (igual a uma linha existente:
  DESFARIA_PATCH) e com as linhas retiradas.

**O 3207, olhado em 2026-12-23: é um B lido como P, e dois vizinhos também destoam.** Aplicado no mesmo dia, com
aprovação do usuário, junto com o 2777.
- *3207:* fica no lugar de um B (3208 e 3209 são os irmãos), o POC 22 repete o do 3203 e o 30 está vago. No arquivo
  cru o `slice_type` já é B; a linha `107893999 2`, determinística, o virou P para concordar com o `nal_ref_idc`
  corrompido. É a armadilha 63 mais uma vez. O molde dos irmãos (`frame_num` 6, POC 30) difere do cru em 5 bits.
- *3208:* o `frame_num` 6 do cru bate com o do 3209, e a linha `107898497 1` o mudou para 7.
- *3213:* o molde (`frame_num` 7, como 3211 e 3212) difere do cru em 1 bit no `frame_num`; as linhas
  `107991568 3`, `2` e `1` o levaram a 8.
- *A causa é uma só:* como P, o 3207 contava como referência e adiantava em 1 a cadência de `frame_num` do GOP. A
  varredura usou essa cadência e "consertou" o 3208 e o 3213 para o número errado.
- *2777:* o mesmo erro (`92620186 2`). É um B de `frame_num` 6 e POC 38, com 26.184 bytes, como os B vizinhos (os P
  passam de 89 KB). O cabeçalho difere do cru em 6 de 64 bits; o outro POC vago, o 52, fica a 8.
- *Medido:* 6 linhas saíram e 11 entraram. No `mapa`, o 3207 vai de 100 a 855 e o 2777 de 350 a 394, e nada mais muda;
  o 3208 e o 3213 não andam, e a prova deles é só a cadência. As 11 incoerências do GOP 3191 caem a 1, o 3216.
- *Ganho:* só o cabeçalho. Os corpos seguem quebrados, e não há imagem nova.
- *De fora:* o 3216 (3 bits, o `mapa` não muda) e o 1613, o 2434 e o 3158, que recuam (212 → 150, 1.174 → 1.029 e
  969 → 961). *Em 2026-12-26:* recuar é motivo fraco em dano denso (`LABORATORIO.md` §13), e os três seguem em aberto.
  Pelo mesmo motivo, os 44 MBs do 2777 não contam como prova; ele se apoia no tamanho, no tipo e na posição no GOP.

520 candidatos em 509 quadros; aplicados juntos e julgados pelo `mapa` do
filme, iterando até nenhum recuar: 348 andam, 147 não mudam (28 deles quadros
inteiros — a cadência suposta não vale ali; fora), 14 recuam (fora). Dos 348,
41 têm empate no cabeçalho (nível C, fora). **Aplicados A (gêmeos) e B
(cabeçalho sem empate) com aprovação do usuário**; sozinhos, o 436 e o 437 não
andavam (andavam com o C) e saíram. Resultado: 675 linhas, 305 quadros, todos
para a frente (186 passam a tarja, 102 ganham imagem), nenhum outro muda;
`serie` 165 igual; nenhuma sequência proibida; 25 determinísticas retiradas
(armadilha 63, em série). Quase tudo em GOP de IDR quebrado: prova bits, não
traz imagem boa nova.

### GOP 128: a tarja do P 137 pelo gêmeo 141 (2026-10-01)

O P 137 parava no MB 97, dentro da tarja. O irmão 141 (mesmo QP −5, n0 3) tem
`ed ff 87 00 00 03 00 00 03 00 1f e4`; o 137, `ed ff 87 00 20 03 00 00 03 02
1f e4` — iguais até nos bytes da cena, fora 2 bits, os mesmos que o censo da
cabeça aponta. Com eles: MB 97 → 970, nada mais muda no `mapa`, `serie`
igual. A varredura dos irmãos não o pegou: o grupo tem só um irmão são (ela
exige dois). Aplicado com aprovação do usuário (linhas 6.606–6.607).

### IDR 1773 — a tarja de baixo: 1 bit provado no fim (2026-10-01)

A tarja recodificada pelo fim (`ancora2.c`, pura) fecha a fileira 67 em 0 só
com o `21` → `01` do byte 34.315, o único das 23 consertos de 1 bit da
violação final que faz isso; aplicado com aprovação do usuário. Acima da 67 o
modelo puro não encaixa (3, 9, 22, 26 diferenças nas entradas 66–63, na coluna
0) e não separa dano de variante. Detalhes em `docs/planos/fechados/PLANO_ESCAPES_1773.md`.

### IDR 1773 — a tarja com uma coluna variante (colunas 0–3): nenhuma explica (2026-10-01)

`ancora4.c` (todas as variantes de uma coluna, validado no 3348: o padrão real
dá 0) nas colunas 0–3, desde a fileira 63: o melhor deixa 21 diferenças em
191 bits (a pura, 26). Pesa para dano denso nos últimos ~21 bytes, não para
sintaxe variante. Colunas 4–119 (~15 h) não rodadas. Ver
`docs/planos/fechados/PLANO_ESCAPES_1773.md`.

### IDR 1773 — a frente no MB 6.940, e a amostra reconstruída (2026-10-02)

O usuário achou o primeiro MB errado pelo olho: coluna 100 da fileira 57, byte
~32.721 (as posições do JM são do RBSP — armadilha 64). Buscas locais de 1, 2
e 3 bits ali: o byte 32.723 limpa a coluna 100 em parte, mas sempre sobra
defeito e o dano segue; com 3 bits, centenas de variantes plausíveis — nada
provado. A imagem: amostra do quadro completo até a tarja pela direção local
da estrutura (`tools/reconstrucao/reconstroi_faixa.py`, plano 3); não estendida ao filme.
Detalhes em `docs/planos/fechados/PLANO_ESCAPES_1773.md` e `docs/planos/fechados/PLANO_SUBSTITUICAO_REFERENCIA.md`.

## Frame 13 — o juiz de borda na zona densa: não escolhe, e mostra por quê (2026-12-04)

Primeiro uso do modo `borda` (corrida limpa) num quadro real. `avanco 13 1`,
`patches.txt` de hoje, juiz sobre a saída. Referência 11 (íntegra), limiar
0,75 de 323 blocos genuínos.

| faixa (bytes do NAL) | candidatos | veredito | corrida da melhor / seguinte |
|---|---|---|---|
| 31.300–31.600 (o travamento) | 790 | todos REPROVADO, aviso de piso | 0 / — |
| 30.700–31.100 (início da fileira 54) | 1.363 | MELHOR `184470 4` (rel 31.010) | 15 / 14 |

- **O dano começa antes do travamento.** No base, nenhum MB das fileiras
  11–53 passa de 1,27 de excesso; na fileira 54, da coluna ~56 em diante,
  quase todos passam (até 3,7). O erro começa perto do MB 6.536, uns 60 MBs
  antes do 6.600 onde o decodificador para (armadilha 44). Confirma a leitura
  de 2026-09-29: fileiras 0–53 certas, 54 em diante perdidas. Na janela do
  travamento, nenhum candidato fica limpo nem um bloco, e o piso avisa que a
  verdade não está ali.
- **Na janela certa, o MELHOR não vale.** 15 blocos contra 14 é folga de
  1,07×; no banco, todo MELHOR teve folga de ao menos 1,38×. E a distribuição
  é plana: dezenas de candidatos com 10 a 15 blocos, todos parando entre os
  MBs 6.640 e 6.930. É a zona densa: com ~2–3% de bits trocados, todo bit
  isolado esbarra no erro seguinte em poucos MBs, e a corrida mede a
  distância até ele, não se o bit é o certo. Não é candidato a lote.
- **Limite do juiz:** ele precisa de um trecho limpo entre um erro e o
  seguinte maior que a corrida dos falsos. No banco, o segundo erro ficava
  20–30% do NAL adiante; aqui, a menos de um MB. E o papel de parede do 13 é
  o ponto cego de baixo contraste (`CRITERIOS.md` §"Juiz de borda").

**Limite de tamanho por bloco (2026-12-26, ideia do usuário): não separa nada no 13.** Nas fileiras 40–52, que estão
certas, 1.560 blocos têm de 0 a 250 bits (mediana 44); o lixo de 1 troca, 178 mil blocos, tem mediana 35. O limite que
guarda todos os certos deixa passar todo o lixo, e a curva inteira vale 0,05 bit por bloco contra os 10 precisos. O
bloco ruim vai do byte 30.856 ao fim, 36.527: ~1.600 trocas a 3,5%.

**Teste cego a olho no 13 (2026-12-28): o olho vê algo, e não basta.** Dez pontos da parede em fileiras certas (44–53),
estragados a 3,5%; em cada um, a leitura verdadeira de 3 blocos entre as 7 falsas mais limpas de 260 conjuntos de 5
trocas que passam na sintaxe. Quem olhou foi o agente, com as letras gravadas antes de abrir a chave: **7 de 10**, contra
1,25 no chute (chance de 4 em 100 mil). A conta automática de borda, textura e brilho: 5 de 10. Nas três erradas (rodadas
3, 4 e 10) a verdadeira não era a mais limpa: 8ª, 3ª e 3ª das 8 pela conta. Limite: 260 falsas por ponto, e uma janela
real (155 a 340 bits, 5 trocas) tem de centenas de milhões a dezenas de bilhões de conjuntos. Não foi medido contra mais falsas.

**O mesmo teste, mais difícil: 10 de 10 (2026-12-28).** Dez pontos novos, 8.000 falsas em cada um, e as 7 mostradas
escolhidas para ter a mesma nota automática de trechos verdadeiros da parede; assim a limpeza não entrega a resposta.
Letras gravadas antes da chave: **10 de 10** (chute: 1 em 1 bilhão). O olho usa a continuidade do desenho, que a conta
de borda, textura e brilho não vê: nela, de 0,1% a 81% das falsas ficam mais limpas que a verdadeira (mediana 9%).

- **O que prova:** há na imagem uma pista que as nossas notas não captam. Ao menos 3 bits por ponto (1 em 8).
- **O que não prova:** que ela baste. Separar a verdadeira numa janela real de 3 blocos pede uns 30 bits, e o olho só
  viu 7 falsas por ponto, escolhidas por uma nota fraca, não as mais convincentes das 8.000.
- **O juiz automático:** medido no mesmo dia, logo abaixo.

**Juiz de continuidade no 13 (2026-12-28): o melhor até aqui, e faltam 2,5 vezes.** A rede de `pixels_pb.py` (só brilho,
40x40 por MB, com 24 linhas acima e 12 colunas antes), ajustada em 1.227 pontos das fileiras 8–43 do próprio 13 e medida
em 23 pontos das fileiras 44–53, 4.000 falsas em cada um (um 24º saiu: ali todas as falsas dão a mesma imagem):

| nota | falsas acima da verdadeira (mediana) | verdadeira em 1º |
|---|---|---|
| borda (conta antiga) | ~148 de 4.000 | 0 ou 1 |
| **média de 3 redes** | **2 de 4.000** | **10 de 23** |
| controle, rótulos embaralhados | ~1.530 de 4.000 | 0 ou 1 |

- **Quanto vale:** 11,8 bits por ponto em média (mediana 10,1), com a cauda das falsas prolongada por uma exponencial
  acima do teto de 12: é estimativa. Dá 0,054 por bit lido, como em B (`LABORATORIO.md` §9).
- **Quanto precisa:** 29,9 bits em média para separar a verdadeira de todos os conjuntos de 5 trocas da janela que
  passam na sintaxe. Chega em 1 de 23 pontos. Num ponto típico sobrariam da ordem de um milhão de falsas acima dela.
- **Conferência:** 143 de 144 falsas iguais na decodificação de um quadro por vez; gradiente da rede com erro de 2e-6.
- **Conclusão:** a continuidade é pista de verdade, e sozinha não abre a fileira 54. Não medido: somar os resumos de
  sintaxe (em B o piso subiu uns 30%) e a cor. Roteiro em `logs/lab/juiz13/`, fora do git.

**Molde da parede em outros quadros, e a sintaxe (2026-12-28, ideia do usuário): melhora, e faltam 2,3 vezes.** A
parede do 13 aparece nítida nas fileiras de cima dos IDRs 87, 128, 352, 381, 564 e 982 (o 87 encaixa com correlação
0,90, escala 0,98). O molde: procurar as 96 linhas acima do alvo nessas fontes e no próprio 13, em várias escalas, e
continuar para baixo. Nos 24 pontos de prova ele acerta o trecho com correlação mediana de **0,75**, sem olhar o alvo.
Mesma prova do juiz de continuidade, 23 pontos e 4.000 falsas em cada um:

| juiz | verdadeira em 1º | vale (bits por ponto; precisa de 30,9) |
|---|---|---|
| rede anterior, média de 3 | 10 de 23 | 11,8 |
| com molde, média de 3 | 13 de 23 | 12,4 |
| com sintaxe, 1 rede | 16 de 23 | 12,6 |
| **com molde e sintaxe, média de 3** | **20 de 23** | **13,7** (0,062 por bit) |
| controle: molde de outro lugar, com sintaxe, 1 rede | 12 de 23 | 11,9 |

- **A sintaxe ajuda:** +1,1 bit, rede contra rede (95%: +0,3 a +1,9). **O molde não se distingue de zero:** +0,2 com a
  sintaxe (-0,8 a +1,2). Ele acerta o desenho, mas a continuidade com o que está acima já dizia quase o mesmo.
- **Acima de 12 bits é estimativa** (cauda exponencial das 80 melhores falsas): 4.000 falsas não medem mais que isso.
- **A fileira 54 continua fechada:** nenhum ponto chega ao que a janela pede. Num ponto típico sobrariam da ordem de
  cem mil falsas acima da verdadeira.
- **Lixo antes da parada:** nos IDRs do molde, a última fileira lida já vem estragada. O corte ficou uma fileira acima.
- A cor e o lado do homem: medidos no mesmo dia, logo abaixo. Roteiro em `logs/lab/juiz13/`.

**A cor e o lado do homem (2026-12-28, pedido do usuário): a cor ajuda, e faltam 2 vezes.** Mesma prova, com a cor (U e V,
20x20 por MB) e mais 24 pontos sobre o homem e a cortina (fileiras 44–53, colunas 2–53). Média de 3 redes, salvo onde diz:

| juiz | parede: em 1º, de 23 | parede: vale (precisa 30,9) | homem: em 1º, de 24 | homem: vale (precisa 29,7) |
|---|---|---|---|---|
| molde e sintaxe | 16 | 12,8 | 5 | 8,3 |
| **molde, sintaxe e cor** | **19** | **15,1** | **10** | **10,0** |
| sintaxe e cor, sem molde (1 rede) | 18 | 14,7 | 10 | 11,4 |
| controle: cor sorteada (1 rede) | 13 | 12,4 | 3 | 7,8 |

- **A cor vale +2,1 bits nos dois lados** (95%: +1,0 a +3,3 na parede; +0,9 a +3,5 no homem). É o contrário do medido
  em B (`LABORATORIO.md` §9), onde não somava.
- **O molde não ajuda em lado nenhum** (-0,6 na parede e -1,4 no homem, uma semente, intervalos que incluem o zero). Do lado
  do homem ele acerta o trecho com correlação de só 0,46: nos IDRs nítidos ele aparece do queixo para cima, e o que
  falta no 13 é braço, mão e cortina.
- **O homem é mais difícil que a parede,** e cada fileira nova começa por ele. É por ali que a leitura teria de passar.
- **Repetir o ajuste muda ~1 bit:** molde e sintaxe deram 13,7 na tabela de cima e 12,8 aqui. 14 pontos de treino da
  beirada esquerda (1%) tinham o recorte deslocado na primeira vez; aqui estão certos.
- **A fileira 54 continua fechada:** no ponto típico sobram dezenas de milhares de falsas acima da verdadeira na
  parede, e centenas de milhares no homem.

**Cortar por continuidade de cor, com referência que troca (2026-12-30, ideia do usuário): corta pouco, e o que corta o juiz já descartava.** Brilho,
U, V e saturação de cada quarto de bloco contra uma referência; corte calibrado nos 1.227 pontos de treino e medido nas mesmas
47 provas de 5 trocas (4.000 falsas em cada). Corte que guarda 99% das certas do treino:

| referência | parede: certas guardadas | parede: falsas fora | homem: certas guardadas | homem: falsas fora |
|---|---|---|---|---|
| fixa (a média do que está acima) | 23 de 23 | 6% | 22 de 24 | 13% |
| **troca (o vizinho mais parecido)** | 23 de 23 | **19%** | 22 de 24 | **30%** |
| qualquer quarto do contexto | 23 de 23 | 21% | 22 de 24 | 26% |

- **Trocar a referência é melhor que a fixa:** corta 2 a 3 vezes mais, guardando as mesmas certas. São 0,4 bit na parede e 0,9 no homem; a prova pede uns 30.
- **Não chega às rivais:** das 80 falsas de que o juiz mais gosta, ela corta 1% na parede e 11% no homem. Elas também são contínuas.
- **Somada ao juiz não muda nada** (peso escolhido num grupo e medido no outro: 0 ou 0,01; 15,1 e 10,0 bits, os mesmos). O juiz já vê brilho e cor do contexto.
- **Como corte antes do juiz, é risco sem ganho (2026-12-30):** com o corte de 99%, das 18 provas em que a certa não estava em 1º (4 na parede e 14 no
  homem), nenhuma passa a estar; na parede a posição não muda em nenhuma. E no homem o corte joga fora 2 certas, uma delas a que o juiz tinha em 1º.
- **As rivais, vistas:** na parede, as 4 falsas preferidas diferem da certa em 0,8 nível de brilho (de 255) ou menos, na média dos 3 blocos. No homem, o
  juiz erra mais onde a certa traz um elemento novo e claro (fileira 52, coluna 38: 1.291º), e as rivais ficam escuras e contínuas.
- **Não repetir** como nota nem como corte. Roteiros: `refer.py`, `rivais.py` e `risco.py`, em `logs/lab/juiz13/`.

**Cada falsa contra a certa, bit a bit e valor a valor (2026-12-30, pedido do usuário): nenhum sinal estranho que aponte.** As mesmas 47 provas
de 5 trocas, 4.000 falsas em cada, refeitas e conferidas com as gravadas (sintaxe idêntica):

| | parede: falsas | parede: 80 preferidas | homem: falsas | homem: 80 preferidas |
|---|---|---|---|---|
| nenhuma das 5 trocas é erro de verdade | 86% | 78% | 80% | 74% |
| bits diferentes da certa (de 0 a 10), média | 9,7 | 9,5 | 9,5 | 9,3 |
| nível além de todo bloco certo do quadro (−14 a 12) | menos de 1% | 0% | menos de 1% | 0% |
| nível fora da faixa de 98% dos blocos certos (−5 a 5) | 11,1% | 0,8% | 10,1% (certas: 12,5%) | 1,9% |
| vetor diferente de zero (os certos são todos zero) | 0,7% | 0,3% | 0,6% | 0,2% |
| termina em sincronia com a certa (mesmo bit e mesmo estado) | 0,0% | 0,0% | 0,0% | 0,0% |

- **O estranho já é barrado antes:** de cada 100 sorteios de 5 trocas, 68 (parede) e 70 (homem) morrem pelas regras do leitor, quase todos por bloco
  anunciado e vazio ou mudança de QP. A falsa é o que passou, e por isso sai com números normais.
- **Todas estão fora de sincronia, e isso só aparece com o resto limpo:** sem erros depois do trecho, a falsa morre em 2 ou 3 blocos (mediana) e a
  certa segue. Com o resto a 3,5%, a certa também morre: vive 208 a 237 bits contra 151 a 152, mas mais que só 59% a 63% das falsas.
- **Somados ao juiz, nada:** valores estranhos -0,02 bit, tamanho dos níveis 0, vida depois do trecho -0,23 (95%: -0,9 a +0,2).
- **O único padrão: as preferidas são curtas.** Gastam 122 bits nos 3 blocos contra 176 da certa na parede, e 98 contra 128 no homem (medianas); 86% e
  67% terminam antes dela. É o gosto do juiz por bloco liso. Premiar quem gasta mais bits, com o peso escolhido no outro grupo: +0,6 bit na parede
  (95%: -0,1 a +1,2) e +0,7 no homem (0,0 a +1,7), não confirmado. Parte é da prova, que só aceita falsa que caiba no trecho. O juiz iria a
  15,7 dos 30,9.
- **Não repetir** os valores estranhos. Roteiros `comp*.c` e `comp*.py` em `logs/lab/juiz13/`; tabela em `logs/hipoteses_q13/falsas_contra_certa.md`.

**Prêmio por bit gasto na busca da fileira 54 (2026-12-30, pedido do usuário): reprovado.** O +0,6 bit visto com falsas sorteadas não se mantém na busca.

- **Fileiras boas,** 3 blocos, 3,5% de erros plantados (até 2 por bloco), 24 pontos de parede e 23 do homem, 6 hipóteses vivas: a certa em 1º no 3º bloco em 8 e 2
  sem prêmio, 8 e 2 com 0,025 ou 0,05 por bit, 7 e 2 com 0,1. A posição dela não melhora em nenhum peso, e piora na parede com 0,1.
- **Fileira 54,** a mesma partida (15, 32, 33, 111, 188) e 20 vivas: com 0,05 a busca dispara para blocos compridos, 112 bits por bloco (certas: 57 a 65), e enche a
  fileira de pontos coloridos; parada no bloco 96. Sem prêmio chega ao 119 com 63 bits por bloco, textura 0,51 e 6 manchas.
- **De brinde, uma medida do juiz:** essa leitura sem prêmio tem nota 53,2, contra 28,7 da final 2, e só 6 trocas em comum com ela (67 e 66). Duas leituras
  quase sem nada em comum, as duas bonitas: a nota não aponta a certa. Guardadas como hipóteses em `logs/hipoteses_q13/` (`premio0`, `premio5`).
- **Não repetir.** Roteiros `curto_feixe.py`, `feixe_premio.py` e `premio_img.py`, em `logs/lab/juiz13/`.

**Somar os juízes de borda e de ritmo não muda o quadro (2026-12-28, pedido do usuário).** Mesma prova de 5 trocas, nos
mesmos 47 pontos. A borda é o excesso do `borda_excesso` (`juizes.c`) por MB. O ritmo original não se aplica, porque o
13 não tem irmão que sirva; no lugar, os bits do MB contra os vizinhos já lidos, em cima e à esquerda, no próprio 13.

| juiz | parede: em 1º, de 23 | parede: vale (precisa 30,9) | homem: em 1º, de 24 | homem: vale (precisa 29,7) |
|---|---|---|---|---|
| só borda | 0 | 4,7 | 1 | 5,3 |
| só ritmo | 0 | 1,3 | 0 | 1,8 |
| molde, sintaxe e cor (3 redes) | 19 | 15,1 | 10 | 10,0 |
| o mesmo, com borda e ritmo somados por fora | 19 | 15,1 | 10 | 11,2 |
| o mesmo, com borda e ritmo dentro da rede (3 redes) | 19 | 14,4 | 9 | 11,4 |
| controle: borda e ritmo embaralhados (1 rede) | 19 | 13,7 | 10 | 8,9 |

- **Na parede, nada:** -0,1 por fora (95%: -0,3 a +0,1) e -0,5 na rede (-1,3 a +0,2).
- **No homem, no máximo ~1 bit:** +1,2 por fora (+0,2 a +2,6); na rede, +0,4 na média das redes (-1,1 a +2,3). A certa não
  sai em primeiro mais vezes. Por fora, o peso escolhido é quase todo do ritmo.
- **A soma por fora** usa peso escolhido sem o ponto medido; o centro do ritmo foi olhado nos próprios pontos.
- **O filtro de blocos está desligado no 13** (QP 10): com e sem ele a imagem é a mesma, fora de pixels na parte
  estragada. O juiz novo já via as emendas sem suavização.
- Roteiro em `logs/lab/juiz13/` (`br.py`, `juiz5.py`, `resumo5.py`).

**Fileira 54: o dano começa no MB 44, e o primeiro trecho não abre com até 4 trocas, todas julgadas (2026-12-28, pedido do usuário).**

- **Onde começa:** o juiz passado MB a MB na leitura de hoje dá nota média de 4,9 nas colunas 37–40 e 6,1 nas 41–43, e cai para -12,9 na 44; as
  12 seguintes ficam todas negativas (média de 1,6 nas fileiras 48–53). O mapa de 48 KB põe o começo do bloco ruim no bit 246.848 do RBSP, no fim
  do MB 43: os dois batem. O "perto do MB 56" dos registros antigos é onde o estrago fica visível. São 76 MBs ruins na fileira.
- **A busca:** MBs 43 a 45 (o braço do homem), todos os conjuntos de até 3 trocas do bit 246.848 em diante (260 bits), que leem os 3 MBs. Com até
  2 passam 4.372; com 3, 171.716. Os 176.088 foram julgados: primeiro os 90.000 de melhor sintaxe, depois o resto, a pedido.
- **Resultado:** a melhor nota é 1,4 com até 2 trocas e 4,3 com 3 (bits 5, 20 e 63 do trecho); a leitura de hoje tem -16,9. A segunda
  metade não passou disso (3,9, bits 15, 32 e 33). As cinco
  melhores famílias têm manchas ou pontos à vista nos 3 blocos.
- **Controle, 14 trechos vizinhos com 3 erros ou mais, em que a certa não está na lista de até 2:** a melhor falsa tira 7,4 na
  mediana, e em 11 dos 14 passa de 1,4. O que apareceu na 54 é o que o acaso dá. **Nada é candidato a lote.**
- **Controle com 1 ou 2 erros no trecho:** a certa sai em primeiro em 7 de 14. Mesmo com poucos erros ali, metade se perderia.
- **A continuação não desempata:** de cada uma das 8 melhores famílias, a melhor leitura dos MBs 46 a 48 com até 2 trocas
  (3.000 conjuntos cada). Três se destacam: 4,7 (15, 32, 33), 4,6 (11, 22, 78, a que o usuário escolheu a olho) e 2,6 (7, 21,
  102); as outras cinco, de -9,1 a -5,1; oito tiradas do meio da lista, de -23,7 a -5,2. No máximo uma pode ser a certa, e um começo liso já
  favorece a continuação.
- **Trechos certos também tiram nota baixa:** nos 14 vizinhos, sem erro nenhum, 7 somam menos de zero. A nota sozinha não reprova.
- **4 trocas, todas (2026-12-28, pedido do usuário):** 7.953.206 conjuntos, em 3 min (os que não
  chegariam a 1 nem com nota 6 em cada bloco que falta foram cortados antes do fim). A melhor nota sobe de 4,3 para 6,4 (bits 7, 21, 116 e
  118); 101 passam de 4, em 32 famílias, e nenhuma se destaca. São 13 acima de 4 por milhão de conjuntos. Nos 14 vizinhos com 5 erros ou mais,
  só com falsas, a mediana é 237 por milhão, e 11 dos 14 passam de 13; numa amostra de 1 em 200, 6 já têm falsa acima de 6,4.
- **Controle com exatamente 4 erros:** a certa tira de -30,1 a 16,5, abaixo de zero em 7 dos 14 e abaixo de 6,4 em 9. Só em 4 a amostra de 1 em 200 não
  tem falsa acima dela (em 2 desses, por 0,1 ou menos); em 2 dos de nota negativa não dá para saber, porque só se guardou de 0 para cima. Mesmo com a certa na
  lista, na maioria das vezes a nota não a aponta.
- **Continuação nos MBs 46–48, até 2 trocas:** nas 24 melhores famílias, a melhor é 4,9 (5, 14, 35, 70); em 24 ao acaso, -0,5. A de 3
  trocas do usuário (11, 22, 78) tem 5,1, agora com a lista inteira. Não desempata. **Nada é candidato a lote.**
- **Como ficou rápido:** `q4.c` congela o FFmpeg no fim da fileira 53 (fibra, pilha e heap guardados) e só lê dali em diante; a nota de cada
  bloco é guardada por prefixo de trocas. As 171.716 notas de 3 trocas saem iguais (diferença até 0,0005) em 14 s; 600 das de 4, refeitas pelo
  caminho antigo, também (0,0003). O ponto de volta (`k=4`) vale só para a avcodec-62.dll desta máquina.
- **Não coberto:** 5 trocas ou mais (o esperado são uns 5 erros no trecho).
- Roteiro em `logs/lab/juiz13/` (`linha54.py`, `trecho.py`, `t54.py`, `controle54.py`, `q4.c`, `q4_54.py`, `q4_ctl.py`). **Não repetir até 4 trocas.**

**Um bloco por vez, até 5 trocas: rápido, e aponta a certa em poucos casos (2026-12-28, pergunta do usuário).** Cada conjunto pesa pela
nota do bloco e pelo número de trocas (3,5% por bit), somando os que dão a mesma imagem.

- **Controle, 25 blocos vizinhos (28 a 138 bits), erros sorteados a 3,5%, 1 ou mais no bloco:** a certa sai em primeiro em 3, todos com 1 erro só
  (3 de 6), com chance de 47%, 53% e 79%. Com 2 erros, 0 de 5; com 3 ou mais, 0 de 14. Conjuntos de 3 e 4 trocas em amostra; 3 completas em
  parte dos casos de até 2 erros.
- **Bloco 43:** 258.701 conjuntos de 0 a 5 trocas (as de 5, amostra de 1 em 5), 55 s. A leitura de hoje fica com 81%; a segunda, com 3%.
- **Mas o 44 não aceita essa leitura:** com o 43 como está, ele gasta 6 bits, tem nota -10,5, e nenhuma troca nesses 6 bits muda a
  imagem. Se o 44 está errado, o erro está em bits que a leitura já consumiu no 43. Aceitar o melhor de cada bloco e seguir trava ali.
- **43 e 44 juntos, até 3 trocas:** 46.092 conjuntos. O primeiro (bits 5 e 20) tem 33% da chance, contra 5% do segundo; as chances valem só
  entre os testados. Não prova. Partindo dele, a melhor nota do 45 com 4 trocas ao todo foi -1,3. **Nada é candidato a lote.**
- **7 e 32, vistos com o usuário:** a olho, os blocos 43 e 44 ficam mais limpos que com 5 e 20 (4% da chance contra 33%). A melhor extensão com 4
  trocas, 7, 32, 37 e 43, tem nota 4,4 e aparência plausível até o MB 48; a leitura para no 53. Mas os MBs 46 a 48 tiram -4,4, -6,4 e -8,0,
  e com até 2 trocas a mais chegam só a -5,2 (as outras finalistas, 4,7 a 5,1). Não é candidato a lote.
- **Seguir até o MB 51 não desempata:** das 6 melhores continuações de cada finalista em 46–48, a melhor em 49–51 (até 2 trocas em cada
  trecho). Soma dos 9 MBs: 15/32/33 e 5/14/35/70 com 11,6, 11/22/78 com 11,2, 7/32/37/43 com 3,8. De 12 começos ao acaso, um tira 8,1 nos
  MBs 49–51, mais que qualquer finalista. A de 15/32/33 com mais os bits 111 e 188 é a mais limpa a olho do 43 ao 48. Nada provado.
- **A fileira 54 inteira, a olho e medida (pedido do usuário):** destoa o bloco cujo degrau de brilho, de cor ou de textura com o de cima passa do que
  98% dos certos têm. Dos 76 MBs, destoam 53 hoje, 23 com 15/32/33/111/188 (o 1º só no MB 55) e 19 com
  7/32/37/43/147/160/205/244; nos certos são 4,5%. Mas 6 trocas ao acaso também dão isso: das 195 de 300 que leem a fileira toda, 10% têm 26 ou menos, e a melhor,
  13. Fileira mais lisa ou leitura mais longe não prova.
- **Bloco a bloco até a parede, com 60 hipóteses vivas (pedido do usuário, 2026-12-28):** `feixe.py` avança 1 MB por vez, com até 2 trocas
  por MB (3 em parte dos primeiros), e soma a nota do juiz menos 3,3 por troca. Do MB 49 ao 57 (a parede começa no 55), a partir de
  15/32/33/111/188: 10 trocas novas, soma −14,7, nenhum MB destoa até o 57 (na fileira inteira, 23 de 76, igual à partida). A partir de
  11/22/78/145/205: 8 trocas novas, soma +1,5, 26 de 76. 5/14/35/70/186/201 foi só até o 54, com −12,4.
  **Não prova nada:** em 4 fileiras boas com 3,5% de erros plantados e começo certo, a leitura certa saiu das 60 em todas (em 3 já no 1º MB, na
  outra no 3º), porque a certa tira nota pior que as falsas: −14,5 contra −0,4, −36,3 contra 3,8, −41,4 contra −5,6 e −54,7 contra 3,3.
  Chegar à parede com imagem lisa é o que a busca faz também quando erra. As 10 melhores de cada MB ficam em `logs/hipoteses_q13/`
  (fora do git), como hipóteses. Roteiros: `feixe.py`, `q1b.c`, `feixe_verdade.py`, `guarda.py`, `chegada.py`.
- **Blocos 58 a 60, para o usuário escolher a olho (2026-12-29):** a partir da melhor até o 57 (15/32/33/111/188 mais 10 trocas), 60 hipóteses e
  8 opções bem diferentes lado a lado. Guia novo: a estampa da parede achada mais acima no próprio 13, com a continuação para baixo. Em 60
  janelas de 3 blocos certos (fileiras 48–53) ele parece com a leitura certa 0,45 na mediana (na coluna 58, de 0,43 a 0,79); com um pedaço de
  outro lugar da parede, 0,04. Das 60 hipóteses, a mediana é 0,61 e só uma passa de 0,70: a opção 4 (mais 621, 628 e 653), com 0,86. Mas
  só repetir a linha de cima já dá 0,71: é indício fraco, e vale só se as 15 trocas anteriores estiverem certas. Nada é candidato a lote.
  Roteiros: `guia.py`, `guia_ctl.py`, `opcoes.py`; opções em `logs/hipoteses_q13/opcoes_58_60.txt`.
- **Blocos 61 a 63, a partir da opção 4, escolhida pelo usuário (2026-12-29):** 60 hipóteses, 15 sem mancha nos 3 blocos. A opção 1 (mais 726, 738,
  831 e 842; 22 trocas ao todo) é a mais limpa a olho e na estampa, com 0,34; a leitura certa tira de 0,31 a 0,71 nessa coluna, e repetir a linha de
  cima, 0,11. Na fileira inteira destoam 18 de 76 (53 no original, 23 na partida), mas 6 trocas ao acaso já chegaram a 13. Nada provado, nada
  é candidato a lote. Roteiros: `opcoes2.py`, `largura.py`, `moldeh61.py`; opções em `logs/hipoteses_q13/opcoes_61_63.txt`.
- **Blocos 64 a 69, a partir da opção 1 de 61–63, escolhida pelo usuário (2026-12-29):** as 60 hipóteses saem lisas (nenhuma destoa no trecho; na
  fileira, 14 a 16 de 76 nas 4 opções que a leem inteira), mas **a estampa deixa de apoiar o caminho**. Guia em 64–69: a melhor das 60 tira 0,20 e a mediana 0,10;
  fileiras certas, de 0,18 a 0,63; 10% de 89 leituras com 6 trocas ao acaso passam de 0,28. **Corrige o item de 58–60:** a fileira 54 de hoje,
  sem troca nenhuma, já tira 0,78 ali, então o 0,86 da opção 4 quase não vale como indício. No caminho todo (55–69) a opção 1 tira 0,32, as
  certas de 0,36 a 0,50 e a melhor ao acaso 0,29, mas ela foi escolhida entre muitas olhando esse mesmo guia. O guia agora vai até o fim da
  parede (`guia2.py`: em 6 blocos, certa 0,44 a 0,66 na mediana, outro lugar da parede até 0,08). Roteiros: `opcoes3.py`, `guia_caminho.py`.
- **Blocos 70 a 75 com o contorno das flores como indício, não prova (pedido do usuário, 2026-12-29):** nota nova (`contorno.py`: estampa, bordas e
  textura em 3 blocos), que separa fileira certa de leitura errada mas lisa com 0,76 fora do treino (0,5 é sorte; 0,67 a 0,81 por fileira). A borda
  que atravessa a divisa, sozinha, não separa (0,40 e 0,45). Na busca (`feixe_c.py`), 30 das 60 vagas ficam só pelo juiz e 30 por juiz mais
  contorno, com peso limitado. A partir da opção 2 de 64–69: 60 hipóteses sem mancha no trecho; a opção 3 (mais 1074, 1105, 1154, 1210 e 1297; 32
  trocas ao todo) deixa 8 de 76 blocos destoando. Mas a estampa segue sem apoiar: a melhor das 60 tira 0,16, as certas de 0,07 a 0,74, e 10% das
  leituras ao acaso passam de 0,21. O contorno das hipóteses (0,40 na mediana; certas de −0,63 a 1,59) não conta como confirmação, porque a
  busca escolheu por ele. Controles na parede (fileiras 51 e 53): a certa dura até o 2º bloco e se perde no 3º. Nada é candidato a lote.
- **Blocos 76 a 81 com as opções 3 e 5 juntas (pedido do usuário, 2026-12-29):** metade das 60 vagas para cada família (`feixe_f.py`), todas sem
  mancha no trecho. O juiz prefere a família da 3 (−17,2 contra −23,3; na partida, −18,4 contra −21,1). A estampa subiu (0,69 na mediana da
  família 3, 0,61 na da 5; certas de 0,15 a 0,70; 10% das leituras ao acaso acima de 0,48), **mas só repetir a linha de cima já dá 0,64 na 54**,
  e a busca escolhe olhando o contorno. Teste limpo, com o contorno desligado (`PESO=0`): 0,48 na família 3 e 0,62 na 5. Ou seja, o
  juiz aponta a 3, a estampa sem viés aponta a 5, e nada prova nenhuma. São 35 trocas na opção 1 (família 3) e 37 na 5 (família 5).
  Roteiros: `opcoes_f.py`, `flores2.py`, `limpo.py`; opções em `logs/hipoteses_q13/opcoes_76_81.txt`. Nada é candidato a lote.
- **Blocos 82 a 87 com as famílias A e B (a 1 e a 5 de 76–81; pedido do usuário, 2026-12-29):** o juiz abre distância para a A (−16,7 contra −25,9),
  mas as 30 da A têm mancha no MB 84 e as 30 da B, nenhuma. A estampa inverteu: com o contorno desligado, 0,49 na A e 0,36 na B (em 76–81 era 0,48 e
  0,62); repetir a linha de cima dá 0,43. **Sinal novo contra o caminho, a textura** (desvio do brilho em janelas de 3 MBs, `textura.py`): em
  82–87 as fileiras certas têm de 0,60 a 0,82, a A de 0,27 a 0,35 e a B de 0,44 a 0,54; em 61–69, certas de 0,42 a 0,50 e o nosso caminho 0,23. A
  busca escolhe blocos lisos demais, e as folhas escuras somem. De 37 a 44 trocas ao todo. Opções em
  `logs/hipoteses_q13/opcoes_82_87.txt`. Nada é candidato a lote.
- **Blocos 88 a 93, da A1 e da B2 de 82–87 (pedido do usuário, 2026-12-29):** o juiz agora empata as famílias (A −24,1, B −23,6): a A levou −9,2 num
  bloco só, o 88, em todas as opções mostradas. Sem mancha no trecho em 27 de 30 na A e 27 de 30 na B. A estampa não decide: opções de 0,53 a 0,70,
  e repetir a linha de cima já dá 0,61. **O desconto de bloco liso** (até 1 ponto, só nas vagas do contorno) **quase não mudou nada:** textura
  mediana 0,63 na A com e sem ele, 0,71 contra 0,68 na B; as certas têm de 0,56 a 0,82, então este trecho já sairia menos liso. De 41 a 47 trocas
  ao todo. Opções em `logs/hipoteses_q13/opcoes_88_93.txt`. Nada é candidato a lote.
- **Vagas repetidas na busca (2026-12-29, `repetidas.py`):** das 60 hipóteses do bloco 93, 47 são diferentes em imagem e ponto de leitura; 13 vagas
  (22%) repetem outra, e o maior grupo tem 8. Não foi conferido se o estado do CABAC também coincide, condição para poder juntá-las.
- **Falha corrigida no `feixe_f.py`:** arquivo temporário de uma corrida interrompida podia ser lido pela seguinte. Agora cada corrida tem os seus, com
  limite de tempo por hipótese. As 8 opções de 88–93 foram refeitas bloco a bloco (`integra_op.py`): notas e tamanhos iguais aos guardados.
- **A fileira 54 clareia nos blocos 82 a 87 (visto pelo usuário, medido em 2026-12-29):** degrau = brilho médio do bloco menos o das 8 linhas de
  cima. Em 82–87 a A1 e a B2 sobem 0,35 e 0,34 níveis; só 5% das janelas de 6 blocos das fileiras 30 a 53 sobem tanto. Onde o desenho de cima
  é escuro, 0% das colunas segue escuro nas duas (certas: mediana 85%, 5% ficam em 38% ou menos). A cor também sai um pouco em 55–60 (U −0,19; 3% das
  janelas certas caem tanto).
- **Como indício, o brilho é fraco:** nos 6 controles, a certa tem degrau menor que quase todas as falsas em 3 (0, 1 e 0 de 60 ganham dela), fica no meio
  em 2 (28 e 24) e perde em 1 (59). "Escuro continua escuro" não separou em trechos de 3 blocos. Entra só com desconto de até 1 ponto cada, na metade das
  vagas que já olha o contorno (`BRILHO=1` no `feixe_f.py`), no lugar do desconto de bloco liso.
- **82 a 87 refeitos com esse desconto:** a mediana do degrau das 60 cai de 0,34 para 0,09, e a do escuro que continua sobe de 6% para 67%. A nova A1 (mais
  1682, 1717, 1763, 1813, 1883, 1910 e 1977) tem degrau −0,07, textura 0,71 (certas 0,60 a 0,82), nenhuma mancha no trecho e 6 de 76 na fileira; juiz −18,7,
  contra −16,7 da antiga. **Contra ela:** estampa 0,02 (a antiga tinha 0,49; ao acaso, mediana 0,17). As 4 opções da B são as mesmas de antes. Melhorar no
  brilho era esperado, já que a busca passou a pedir isso; não é prova. Opções em `logs/hipoteses_q13/opcoes_82_87b.txt`. Nada é candidato a lote.
- **Busca bloco a bloco 2,1 vezes mais rápida, com a mesma resposta (`feixe_r.py` e `q1c.c`, 2026-12-29, etapas 1 a 3 do plano aprovado):** os blocos 82 a 93
  foram refeitos e as 60 hipóteses saíram iguais, na mesma ordem e com as mesmas notas, nos 12 blocos: 420 s antes, 198 s agora.
  - **O maior ganho não estava no plano:** a imagem para a nota de contorno decodificava e devolvia os 14 quadros inteiros por hipótese, uns 17 s por bloco.
    Agora só sai a tira das 7 fileiras do último quadro (`tira.py`), uns 3 s. Com 6 a 8 juntos, 0 erradas em 576. O jeito antigo errava 1 ou 2 em 100 em
    paralelo; nos 6 casos em que se olhou onde, só depois de a leitura parar, em blocos que a busca não usa.
  - **Repetidas:** cada processo calcula uma impressão do estado (CABAC, contextos, vizinhos e pontos já lidos); quem repete copia a resposta. No bloco 86,
    10 de 60, todas com filhos idênticos, e nenhuma repetida escapou. Descartá-las para abrir vagas (`JUNTA=1`) não mudou nada no controle testado
    (`ctl4`): a certa se perde no 3º bloco, antes de haver repetidas. Fica desligado.
  - **Cortar pares sem chance: não serve.** Mesmo supondo no máximo 8 de nota por bloco (já se viu 9,1), nenhuma das 60 pode ser poupada no bloco 86: as
    somas ficam a menos de 6 pontos umas das outras em cada família.
  - **Processos juntos:** 6, 8 e 10 levam 15,2, 12,8 e 13,0 s no bloco 86. Fica em 8 (57 MB cada).
  - **O código está em `tools/lab/feixe.py` e `feixe_bloco.c`** (`LABORATORIO.md` §14), com a mesma resposta nos 12 blocos.
- **Blocos 88 a 93 refeitos pela nova A1 (2026-12-29, busca `olho87b`, com desconto de brilho):** 53 das 60 não têm mancha no trecho. Juiz da melhor −14,3
  (−18,7 no fim do 87; −23,6 pelo caminho antigo). Medianas das 60, entre parênteses as fileiras certas 48 a 53: estampa 0,61 (0,28 a 0,62; só repetir a linha
  de cima já dá 0,61, então não decide), textura 0,59 (0,56 a 0,82), degrau de brilho +0,08 (−0,10 a +0,11), escuro que continua 68% (65 a 88%). O clareamento não voltou.
  - **Preferida, a opção 2:** trocas novas 2118, 2192, 2236 e 2304 (46 ao todo), juiz −15,2, degrau +0,04, textura 0,71, a pétala segue escura até embaixo.
    Depois a 4: 2150, 2168, 2207, 2240, 2328, 2384 e 2469 (49 ao todo), juiz −18,1, degrau +0,01, 86% do escuro continua.
  - A 1, a primeira do juiz, clareia mais que as certas (+0,23): de novo o juiz sozinho não escolhe bem. As 8 estão em `logs/hipoteses_q13/opcoes_88_93b.txt`.
  - **3 trocas no bloco 88** (132.759 leituras, contra 4.233 com 2) não mudaram nenhuma das 60, nem no 88 nem até o 93. Tudo hipótese: nada é candidato a lote.
- **Blocos 94 a 99, com as opções 2 (família A) e 4 (família B) juntas (2026-12-29, busca `olho93b`):** 30 vagas para cada. No juiz empatam: melhor −6,7 na A
  e −6,9 na B. A B sai mais limpa: 29 de 30 sem mancha no trecho, contra 14 de 30 na A; contorno mediano 1,72 contra 0,38 (certas de −0,43 a 1,25).
  A estampa não decide: 0,56 e 0,58, e só repetir a linha de cima dá 0,57. O brilho está dentro das certas nas duas (degrau 0,00 e −0,07; certas de −0,29 a +0,42).
  - **Preferida, a B2:** só duas trocas novas, 2513 e 2548 (51 ao todo), juiz −7,2, estampa 0,60, degrau −0,05. Depois a A1: 2455, 2485, 2625, 2685, 2709 e 2751
    (52 ao todo), juiz −7,6. As 8 estão em `logs/hipoteses_q13/opcoes_94_99b.txt`. Tudo hipótese: nada é candidato a lote.
- **Blocos 100 a 105 pela B2 (2026-12-29, busca `olho99b`):** as 60 vêm de dois caminhos que se separam no bloco 100. O das trocas 2746 e 2831 tem 45 vagas,
  todas com desvio de cor no bloco 100 (1,25 na melhor; limite 1,00); o das trocas 2748 e 2893 tem 15, nenhuma com mancha, e a melhor nota do juiz (−2,3 contra −3,7).
  O contorno prefere o caminho manchado (1,73 contra 0,71): ele só olha brilho, e o indício não vê cor.
  - **Atenção, está liso:** textura mediana 0,48 nas duas, abaixo de todas as fileiras certas (0,55 a 0,78); repetir a linha de cima dá 0,58.
    A estampa não decide: 0,87 e 0,81, contra 0,87 só repetindo a linha de cima.
  - **Preferida, a B3:** 2748, 2893 e 2985 (54 ao todo), juiz −5,2, textura 0,52, degrau −0,19 (certas de −0,18 a +0,45). Depois a B2: 2748, 2893 e 2981, juiz −4,8,
    degrau −0,23. As 8 estão em `logs/hipoteses_q13/opcoes_100_105b.txt`. Tudo hipótese: nada é candidato a lote.
- **Blocos 106 a 111 pela B3 (família A) e B2 (família B) juntas (2026-12-29, busca `olho105b`):** 59 das 60 sem mancha; melhor juiz 11,6 na A e 8,4 na B.
  - **O juiz sobe e a imagem fica lisa:** a soma foi de −5 a +11 em seis blocos, com textura mediana 0,32; as certas têm de 0,64 a 0,85. A estampa equivalente
    em outros lugares da parede explica só parte (`liso_guia.py`): prevê para a 54 0,35, e para as certas de 0,39 a 0,46, que na verdade têm 1,5 a 2 vezes isso;
    pela mesma conta, a 54 deveria ter uns 0,5 a 0,7. Nota alta aqui não é sinal de acerto.
  - **Descontar o liso não resolve:** a mesma busca com `--indicio liso` (`olho105l`) dá mediana 0,31 e quase as mesmas hipóteses. Nenhuma com textura normal
    sobrevive às 60 vagas. **Não repetir com esse desconto.**
  - **Preferida, a A1:** trocas novas 3057, 3148, 3216 e 3331 (58 ao todo), juiz 11,6, textura 0,46 (a maior), degrau +0,32 (certas de −0,26 a +0,53).
    Depois a A2: 3074, 3105, 3224, 3247 e 3431 (59 ao todo), juiz 10,3, textura 0,30. As 8 estão em `logs/hipoteses_q13/opcoes_106_111b.txt`.
    Tudo hipótese: nada é candidato a lote.
- **Fileira 54 lida até o fim, blocos 112 a 119 pela A1 (2026-12-29, busca `olho111b`): bonita, e quase com certeza errada.** 57 das 60 sem mancha do 112 ao 119;
  as 4 finais não têm nenhum bloco destoando do 44 ao 119 (o original tem 53 de 76; as fileiras certas, de 1 a 7). Estão em `logs/hipoteses_q13/final_54.txt`.
  - **Faltam trocas:** as finais têm 66 ou 67 em uns 4.050 a 4.100 bits, 1,6%. O trecho todo está no bloco ruim de 16 KB, onde o dano medido é ~3,5%: seriam umas 143, com desvio de 12.
  - **A busca nem podia achar a certa:** ela testa até 2 trocas por bloco (3 só no começo de cada etapa), e a 3,5% uns 30% dos blocos de 54 bits têm 3 erros ou mais.
  - **Mais vagas não resolvem (2026-12-30, pedido do usuário):** os 6 controles com 60, 300 e 1.000 hipóteses por bloco, até 2 trocas, e a posição que a certa
    teria mesmo quando a busca não a alcança.
    - Ajuda por um bloco e a certa foge no seguinte: no controle 4 ela é a 21ª no 1º bloco e a 738ª no 2º; no 5, a 1ª e depois a 927ª. No controle 1 já
      começa em 312ª. Com 300 vagas só um caso a mais se salva, o 1º bloco do controle 3 (65ª), e ela cai no 2º. Com 1.000, um bloco leva 20 a 30 s.
    - **O limite maior é outro:** com ~60 bits por bloco (fileiras 51 a 53) e 3,5% de dano, 34% a 36% dos blocos têm mais de 2 erros e 18% a 21% têm mais de 3.
      A chance de 64 blocos seguidos terem no máximo 3 é de 1 em 1 milhão ou menos. Nos controles há blocos com 5, 6, 8 e 9 erros. Então a
      busca bloco a bloco com até 3 trocas não chega ao fim da fileira 54 pela leitura certa, com qualquer número de vagas ou velocidade.
    - Roteiros em `logs/lab/perf/` (`vagas.py`, `erros.py`). **Não repetir.**
  - **Lisa demais:** textura 0,51 do 55 ao 119; certas de 0,62 a 0,68. Usa 54 bits por bloco; certas de 57 a 65. A nota do juiz (soma 26,9 a 29,7) e a falta
    de manchas não provam nada: a busca escolheu por elas.
  - **Final preferida, a 2:** 66 trocas, juiz 28,6, textura do fim 0,79 (certas 0,61 a 0,91), degrau +0,11. As quatro só diferem do bloco 112 em diante.
  - **Notas erradas no bloco 118, corrigidas em 2026-12-30 (`MELHORIAS.md` item 11): as finais continuam as mesmas.** Refeitos os blocos 118 e 119 com o conserto:
    na `olho111b` ficam 48 das 60, com as mesmas notas, as quatro finais inclusive, e a preferida passa do 2º para o 1º lugar; na `olho99f` ficam as 60. O fim
    liso demais não vinha desse erro. A `premio0` também passou por ele (6 de 20 hipóteses no 118) e não foi refeita: só os dois últimos blocos podem mudar.
  - **O juiz na borda direita foi conferido:** nas fileiras 51 e 53, blocos 106 a 119, a leitura certa sem dano fica em 1º entre as de até 2 trocas em 19 de 19 (`borda_teste.py`).
  - Tudo hipótese: nada é candidato a lote. O quadro 13 segue certo só até a fileira 53.
- **Fim da fileira 54 refeito com peso 3 no contorno e na textura: pior (2026-12-29, busca `olho99f`, do bloco 100 ao 119).** O usuário notou o fim
  liso e fora do contorno, e a medida confirma: nos blocos 106 a 108 a textura é 0,10 (certas, 0,61 ou mais) e o contorno -3,2 (mínimo das certas, -2,3).
  Com o peso, a textura do 100 ao 119 cai de 0,59 para 0,49 (certas, 0,67 a 0,80) e as 60 têm mancha. A final 2 continua a preferida. **Não repetir.**
- **Três ideias para trocas maiores, testadas nas fileiras boas 44 a 53 (2026-12-29, pedido do usuário). Nenhuma melhora a busca: o limite é o juiz.**
  - **Ensinar o juiz com os erros dele:** 199 trechos das fileiras 10 a 43, com erros a 3,5% e as 24 falsas do topo de cada um; as 3 redes seguiram o
    treino com metade dos falsos vindo daí. Controle: o mesmo treino a mais, só com os falsos antigos. Cada juiz fez a própria busca nos mesmos 46 trechos:

    | juiz | certa em 1º, no 1º, 2º e 3º bloco | vale (precisa 30,9) |
    |---|---|---|
    | atual | 20, 20, 12 | 15,1 |
    | com os erros dele | 26, 19, 13 | 16,1 |
    | controle | 22, 20, 14 | 15,8 |

    Ele passa a recusar as falsas que enganavam o atual (de 70% para 84%; controle 72%), mas outras tomam o lugar delas. O ganho de 1 bit não se separa do
    acaso (95%: -0,8 a +3,1). O juiz atual fica. As falsas do topo não são mais lisas que as certas nessas fileiras (44% são).
  - **Pré-filtro pela sintaxe:** prevê a nota do juiz (correlação 0,65) antes de montar a imagem. Com 1 ou 2 erros, guardando 1000 leituras, perde a certa em
    13% dos blocos. Com erros ao natural, em 67 blocos, a certa fica entre as 8 melhores em 30 com todas as leituras de 2 trocas, e em 26 com as 1500
    melhores de até 3. Nenhum bloco de 3 erros a mais.
  - **Cortar no meio do bloco:** não foi programado, porque o teto já reprova. Em 24 blocos com 3 erros, julgando todas as leituras de até 3 trocas, a certa
    fica entre as 8 melhores em 2 e entre as 60 em 6; posição mediana, 139. Nenhum corte passa disso.
  - **Ganho que ficou:** reler menos o heap (150 leituras seguidas e depois a cada 500, em vez de 400 e 4000) deixa a busca 25% a 34% mais rápida, com as
    mesmas notas e imagens em 3 blocos. Com 60, uma saída mudou.
  - **Onde os erros caem, refeito sem querer:** o resultado de 2026-12-23 ("Os vizinhos não ajudam a adivinhar") se repete em 6.491 trocas.
    Retratado em 2026-12-31: vale para os bits crus, não para os desembaralhados ("A chave da memória").
- Roteiro em `logs/lab/juiz13/` (`q1.c`, `q1.py`, `q1_ctl.py`, `q1_ctl2.py`, `q1_54.py`). **Não repetir.**

**Entrar direto na parede da fileira 54 não funciona (2026-12-28, pergunta do usuário).** A parede começa na coluna 55, 11 MBs
depois do dano (MB 44). Nas fileiras íntegras esses 11 MBs gastam 431 bits na média das 44–53 e 927 na das 51–53: a 3,5%, uns 15 a 32
erros a acertar antes de chegar nela. Pular exige o estado do CABAC. Caso favorável, em 110 entradas nas fileiras 44–53, colunas 55–105,
sem dano: posição, motor e vizinhos certos, e só os contextos trocados.

| contextos | diferem do certo (mediana) | entradas sem nem o 1º MB certo | com 3 MBs certos ou mais |
|---|---|---|---|
| certos (controle) | 0 | 0 de 110 | 110 |
| de 1 MB antes | 20 | 107 | 0 |
| de 11 MBs antes (o que se tem na 54) | 82 | 109 | 0 |
| da fileira de cima | 136 | 109 | 0 |
| certos, 1 errado por 1 estado | 1 | 89 | 10 |
| certos, 3 errados por 1 estado | 3 | 108 | 1 |

Igual ao 2333 e ao 3397 ("Retomar a leitura no trecho limpo"), agora num P e com distância curta. E na 54 a parede também está no bloco
ruim: mesmo entrando certo, sobrariam ~5 erros a cada 3 MBs. Roteiro em `logs/lab/juiz13/pula.c`. **Não repetir.**

**Com poucos erros o juiz funciona (2026-12-28, pedido do usuário), mas não há quadro real para ele.** Nos mesmos 47
pontos, 1, 2 ou 3 erros plantados em 3 MBs (176 bits na parede, 128 no homem, medianas). Candidatos: todos os
conjuntos de até esse número de trocas que passam na sintaxe. Juiz com molde, sintaxe e cor, 3 redes, sem ajuste novo:

| erros no trecho | candidatas (parede / homem) | parede: falsas acima da certa | homem: falsas acima da certa | menos de 10 acima |
|---|---|---|---|---|
| 1 | 76 / 60 | 0 (1ª em 22 de 23) | 0,5 (1ª em 12 de 24) | 22 de 23 / 22 de 24 |
| 2 | 8.330 / 2.832 | 5,6 | 11,8 | 16 de 23 / 12 de 24 |
| 3 | 461.768 / 185.446 | 139 | 97 | 4 de 23 / 4 de 24 |

- **Medianas.** Com 1 erro todas foram julgadas; com 2 e 3, uma amostra de 1.200 por ponto, e o número é a
  estimativa pela cauda das 40 melhores falsas. "Primeira na amostra" enganaria: com 3 erros daria 19 de 23.
- **Onde serve:** 1 erro a cada ~130 a 180 bits (0,6% a 0,8%), guardando umas 10 candidatas por passo. Os blocos
  ruins têm 2% a 5%, uns 5 erros por trecho.
- **É o caso favorável:** as redes foram ajustadas neste mesmo quadro, com todas as referências íntegras.
- **Não há alvo:** só 13, 2359, 2360 e 2361 têm as referências íntegras, e os quatro estão em bloco ruim denso.
  Com referência quebrada a evidência cai a um terço (`LABORATORIO.md` §11).
- Roteiro em `logs/lab/juiz13/` (`esparso.py`, `esparso_resumo.py`).

## Frame 2359 — o juiz de borda: dois erros perto, sem escolha (2026-12-04)

O único alvo novo do `alvos_borda.py` (B, GOP 2333, referências 2358 e 2354
íntegras). O `mapa` dá 4.821, que é 8.160 menos os ocultados: o slice acaba
cedo sem erro (armadilha 59). O `corta` põe o travamento entre os bytes 19.000
e 20.000, a ~18 bytes por MB.

`avanco 2359 1 18800 20300`: 12.000 combinações em 177 s, 2.204 passam da
base. `borda`: limiar 0,50 de 210 blocos genuínos.

| | |
|---|---|
| MELHOR | `77467445 0`: 29 blocos limpos de 30, para no MB 5.152 |
| seguinte | `77467539 5`: 25 de 25 (folga 1,16×, contra no mínimo 1,38× no banco) |
| depois | 24, 24, 22, 21, 19, 18, 17, 17, 16, 16... |

- **Onde o dano começa:** no base, nenhum MB das fileiras 11–38 passa de
  3,44; o primeiro acima é o 4.765 (fileira 39, coluna 85), e a fileira 41 tem
  um de 30,4. Os candidatos mudam a imagem a partir dos MBs 4.688–4.753.
- **Por que não escolhe:** os melhores ficam limpos **até onde param**
  (29/30, 25/25, 24/24, 22/22...). A corrida bate no alcance, e o que os
  separa é só até onde cada um anda, não a imagem. 19 candidatos param entre
  os MBs 5.140 e 5.160: um segundo erro perto do 5.150, a ~400 MBs do
  primeiro. Ali dentro, vários bits deixam a imagem igualmente limpa.
- **Não é candidato a lote.** O que pode separar é o estágio seguinte:
  aplicar cada um dos melhores numa cópia e buscar o bit do segundo erro. A
  verdade deve seguir limpa; um falso costuma deixar dano latente que
  aparece adiante.

### Estágio 2 a partir do MELHOR (2026-12-04)

Só a partir do `77467445 0` (pedido do usuário), aplicado numa cópia do
`patches.txt`. Com ele o `corta` põe o travamento entre os bytes 19.700 e
19.800 (MB 5.152). `avanco 2359 1 19200 20700`, sem `PISO_TARJA`
(armadilha 68): 12.000 combinações em 175 s, 2.052 passam da base (5.152),
a que vai mais longe chega ao 6.573. `borda`: m_lo 4.848, limiar 0,50 de 218
blocos genuínos.

| | |
|---|---|
| MELHOR | `77468017 0`: 81 blocos limpos de 81, para no MB 6.133 |
| seguinte | `77467986 0`: 78 de 78 (folga 1,04×) |
| depois | 67, 66, 61, 60, 59, 58, 57, 55... |

- **O juiz pega os falsos que andam longe:** o `77467924 0` chega ao 6.573
  e fica limpo só em 11 de 108 blocos; o `77468209 4` (6.181) em 25 de 84.
  Na imagem, o primeiro tem pontilhado e um bloco escuro visíveis.
- **Mas não escolhe entre os de cima:** de novo, todos limpos até onde
  param (81/81, 78/78, 67/67, 66/66...). Mesmo padrão do estágio 1: erros a
  algumas centenas de MBs um do outro, e a corrida mede alcance. No olho, os
  dois de cima estão limpos; a base também parece limpa abaixo do MB 5.152,
  porque a ocultação de B copia da referência (armadilha 59).
- **Não é candidato a lote.** A cadeia `77467445 0` → `77468017 0` tem folga
  1,16× e 1,04×, abaixo de tudo o que o banco validou. Um terceiro erro perto
  do MB ~6.100 (onde os de cima param) faria um estágio 3, com a mesma
  incerteza multiplicada.

### Estágio 3 a partir do MELHOR do estágio 2 (2026-12-04)

Com `77467445 0` e `77468017 0` numa cópia, o `corta` trava entre os bytes
19.800 e 19.900 (MB 6.133). `avanco 2359 1 19500 21000`, sem `PISO_TARJA`:
12.000 combinações em 177 s, só 338 passam da base, a mais longe chega ao
7.603. `borda`: m_lo 5.128, limiar 0,55 de 233 blocos genuínos.

| | |
|---|---|
| MELHOR | `77468340 3`: 102 de 102, para no MB 6.751 |
| seguinte | `77468348 2`: 101 de 101 (folga 1,01×) |
| depois | 101 (de 155), 100, 99, 98, 98, 97... |

- Os de cima ficam todos entre os bytes 77.468.309 e 77.468.349 (40
  bytes, logo antes do travamento) e param perto do MB 6.750: um quarto
  erro ali. As corridas contam desde o m_lo, então ~60 blocos são comuns a
  todos; depois do bit, 42 contra 41.
- O `77468345 3` passa do 6.751 e chega ao 7.603, mas suja a partir dali
  (101 de 155): na imagem, lixo na última fileira da cena e pontos na tarja
  preta de baixo. O juiz acerta em reprová-lo.
- **Sem escolha.** Três estágios com folga 1,16×, 1,04× e 1,01×. O MB 6.751
  é a fileira 56; a cena acaba perto da fileira 59, e dali para baixo é a
  tarja preta, conteúdo conhecido. Uma cadeia que chegue à tarja pode ser
  provada pela recodificação dela (`fm-cabac`, `cauda_pb.py`), o que o juiz
  de borda não consegue fazer.

### Estágio 4, e a cadeia cai pelo ritmo de bytes (2026-12-04)

Com os três bits numa cópia, o `corta` trava entre os bytes 19.900 e 20.000
(MB 6.751). `avanco 2359 1 19800 21300`, sem `PISO_TARJA`: 12.000 em 175 s,
122 passam da base, a mais longe chega ao 7.402. `borda`: m_lo 6.012,
limiar 0,56 de 293 genuínos. MELHOR `77468460 7` (87/87, para no 7.402)
contra `77468444 4` (77/77), folga 1,13×.

**A cadeia inteira é falsa** (armadilha 69). O NAL do 2359 é um só, de
34.398 bytes, e a cauda já está provada por recodificação (`77482910 0/1`,
lote da cauda de P/B). A curva `corta` (MB alcançado a cada 1.000 bytes):

| byte | 2355 íntegro | 2357 íntegro | 2359 base | 2359 + 4 bits |
|---|---|---|---|---|
| 18.000 | 4.518 | 3.999 | 4.517 | 4.517 |
| 19.000 | 4.710 | 4.206 | 4.710 | 4.729 |
| 20.000 | 4.874 | 4.388 | 4.821 (para) | **7.225** |
| 21.000 | 5.044 | 4.567 | | 7.402 (para) |
| 33.000 | 6.999 | 6.274 | | |

- O 2359 segue o 2355 quase MB a MB até o byte 19.000; o dano real está
  perto de onde a base para (byte ~19.700–20.000), não centenas de MBs
  antes.
- Os B íntegros andam ~170 MBs por 1.000 bytes nessas fileiras; o estágio 1
  já andava ~650 (do byte 18.933 ao 19.700, MB 4.703 → 5.142), e a cadeia
  de quatro, 2.500. Ela chega ao 7.402 com ~20.000 bytes e deixa ~14.000
  sem uso. A verdade gasta o NAL até o fim.
- Por que o juiz e o olho aprovaram: o caminho errado decodifica corridas de
  skip/direct, que copiam a referência íntegra (2354/2358) e saem limpas por
  construção. Cada estágio achou o bit que fazia o estado errado andar mais.
- **Descartados os quatro bits.** O que fica para o 2359: o bit verdadeiro é
  o que mantém a curva do irmão; o `avanco` ordena por MB alcançado e premia
  justamente o rápido demais. Um juiz de ritmo (MB por byte contra o irmão)
  é a próxima ferramenta, antes de qualquer outro estágio.

### Rejulgado pelo juiz de ritmo: nenhum bit sobra (2026-12-04)

Fase 2 do `docs/planos/fechados/PLANO_JUIZ_RITMO.md`. O `av.txt` do estágio 1 (2.204
candidatos, sem pisos) foi rejulgado no `borda` com o ritmo, sem rodar o
`avanco` de novo. Os irmãos íntegros foram 2351–2357, e o que acompanha foi
sempre o 2355. A corrida levou 87 s, 53 deles no ritmo.

| | |
|---|---|
| reprovados pelo ritmo (r < 0,4) | 112, entre eles os 7 primeiros da corrida antiga |
| entre 0,4 e 0,6 | 97 |
| ok | 117 |
| sem medida | 1.878: 1.862 curtos, 16 sem irmão |
| primeiro | `77467500 2`: limpo 18/18, r 0,41, **DÚVIDA**; o seguinte tem 17 |

- **A lista está completa para um bit só** (errado: ver a correção de
  2026-12-10 no fim desta seção). Os candidatos vão do byte
  18.800 ao 19.436 do NAL. Nenhum bit depois do 19.436 passa da base, porque
  a base encerra o slice ali (MB 4.821, armadilha 59) e não lê o resto.
- **A curva da base mostra onde o erro começa.** MB alcançado por corte,
  bytes do NAL:

  | byte | 18.800 | 19.000 | 19.100 | 19.200 | 19.300 | 19.400 | 19.500 | 19.700 | 20.000 | 20.400 |
  |---|---|---|---|---|---|---|---|---|---|---|
  | 2355 íntegro | 4.685 | 4.710 | 4.740 | 4.748 | 4.756 | 4.766 | 4.802 | 4.822 | 4.874 | 4.939 |
  | 2359 base | 4.688 | 4.710 | 4.743 | 4.757 | 4.772 | 4.803 | 4.821 | (para) | | |
  | `77467500 2` | 4.688 | 4.716 | 4.744 | 4.754 | 4.801 | 4.842 | 4.872 | 4.961 (para) | | |
  | `77467682 6` | 4.688 | 4.710 | 4.743 | 4.754 | 4.766 | 4.802 | 4.823 | 4.875 | 4.956 | 5.028 |

  A base segue o 2355 MB a MB até o byte 19.100 e passa a andar na frente
  entre o 19.100 e o 19.200: o rápido demais da armadilha 69, agora na
  própria base. O erro está perto do byte ~19.150, e não perto do 19.700,
  como o estágio 4 tinha estimado.
- **O primeiro não vale.** O `77467500 2` (byte 18.988) anda 160 MBs do
  byte 19.300 ao 19.700, enquanto o 2355 anda 66. Ele para ali. O r 0,41
  fica fora da banda natural dos B do GOP 2333 (0% abaixo de 0,6 na fase 0),
  e a folga é 1,06×. É o mesmo tipo de falso da cadeia, só que mais devagar.
  Na imagem de reprodução ele parece limpo, mas a ocultação de B copia da
  referência e o olho não decide aqui (`output/2359_fase2_faixa.png`, fora
  do git).
- **Os que andam no ritmo sujam.** Na zona do erro (bytes 19.050–19.250)
  há 692 candidatos. Os 35 com ritmo ok têm corrida de 3 a 16 e sujam depois
  dela (16/22, 16/21, 9/46...). O `77467682 6` (byte 19.170) passa no ritmo
  (anda ~1,4× o 2355, acima do 0,6) e fica limpo só até o MB ~4.943. Os 10 que ficam limpos até
  onde param são todos rápidos demais (19.151 e 19.061, r < 0,4) ou curtos
  (8 que param antes de 240 MBs, entre os MBs 4.900 e 4.948).
- **Veredito: o 2359 não se abre com um bit nessa faixa.** Nenhum
  candidato fica limpo no ritmo do irmão por mais de 240 MBs. Duas leituras
  continuam possíveis, e nenhuma ferramenta de hoje as separa:
  - o erro precisa de mais de um bit;
  - a verdade esbarra num segundo erro a menos de 240 MBs e fica entre os
    590 curtos da zona, indistinguível dos falsos que param no mesmo lugar.
- **Nada entra no `patches.txt`.** O 2359 continua sintetizado no vídeo
  assistível (`data/reconstrucao/remontados.txt`).
- **Correção (2026-12-10, armadilha 70).** A lista só tem quem passa do MB
  4.821 da base. Se o bit do ~19.150 for a verdade e houver um segundo erro
  antes do MB ~4.821, a verdade para antes da base e nunca entrou na lista.
  No laboratório (`LABORATORIO.md`), com o segundo erro a 300 ou 1.000 bytes,
  isso aconteceu em 7 de 16 casos. O veredito fica "nenhum candidato **da
  lista** abre o 2359"; a segunda leitura acima ganha um terceiro caminho:
  a verdade nem está entre os 2.204. O `BASE=0` grava abaixo da base; no
  laboratório, a 300 bytes do segundo erro a verdade volta à lista mas se
  perde entre centenas com a mesma corrida, e a 1.000 bytes fica entre os
  primeiros (`LABORATORIO.md` §2e).

### Com `BASE=0`: a lista inteira, e o veredito não muda (2026-12-10)

`BASE=0 avanco 2359 1 18800 20300` (a faixa do estágio 1): 12.000
candidatos gravados em 167 s; a base medida continua no MB 4.821. `borda`
com o prefixo do GOP (`prefixo.py 2361`, 27 quadros) só nos cortes do
ritmo: 162 s. m_lo 4.687, limiar 0,50, igual ao rejulgamento.

| | |
|---|---|
| candidatos | 12.000: os 2.204 de antes, 2.885 novos com efeito e 6.911 SEM EFEITO |
| SEM EFEITO | bits que a base não lê (do byte 19.436 em diante) ou que não mudam a nota |
| novos | bytes 18.800–19.434, param entre os MBs 4.689 e 4.821 |
| corrida dos novos | no máximo 9; 2.139 param antes do MB 4.800 e correm no máximo 7 |
| primeiro | `77467500 2`, 18/18, r 0,41, **DÚVIDA**: o mesmo de antes |

- **Nenhum novo chega perto do topo.** Dos 211 candidatos com corrida 9 ou
  mais, 187 são os da lista antiga. Os novos limpos até onde param (corrida
  8 ou 9) são 138, 104 deles na zona do erro (bytes 19.050–19.250), todos
  com ritmo curto. É o quadro do laboratório com o segundo erro a 300 bytes:
  se a verdade está entre eles, a corrida não a separa de uma centena de
  falsos que param no mesmo lugar.
- **O olho não decide aqui.** Os novos param antes do MB 4.821 da base, e
  abaixo deles a ocultação de B copia a referência íntegra (armadilha 59): a
  imagem fica igual à da base.
- **Veredito: o 2359 não se abre com um bit nem com a lista inteira.** O que
  resta é a busca de 2 bits, um na zona do erro e outro logo depois de onde
  cada um para, ou um ritmo para trechos curtos validado antes no
  laboratório (`LABORATORIO.md` §2e).
- **Nada entra no `patches.txt`.**
- **Correção (2026-12-21).** A lista para o 1º bit da busca de 2 bits não
  são os 104 limpos até onde param: no laboratório esse filtro perde a
  verdade em 7 de 8 casos (`LABORATORIO.md` §2f). O 1º bit tem que ser
  qualquer um da zona (bytes 19.050–19.250, 1.600 bits). O `avanco` aceita o
  prefixo do 2359 (`prefixo.py 2359`, 25 quadros): 4.000 candidatos em 13 s,
  contra 56 s sem ele, com o arquivo idêntico. A zona inteira com o 2º bit
  nos 500 bytes seguintes dá 6,4 milhões de pares, ~6 h. Rodou em
  2026-12-22, sem o teto de 500 bytes: abaixo.

### A busca de 2 bits: 5,3 milhões de pares, nenhum fecha o quadro (2026-12-22)

`python tools/buscas/busca_2bits.py 2359 19050 19250 5500 logs/busca_2bits/2359`:
o 1º bit é qualquer um dos 1.600 da zona; o 2º, qualquer um dali até o byte em
que aquele caminho para (mediana de 296 bytes, no máximo 4.704). ~5h20 de
máquina, em duas partes. Controle antes: no 2355 íntegro com dois erros
plantados a 1.000 bytes, 48.640 pares, só o plantado fecha.

| o par chega ao MB | pares |
|---|---|
| 5.500 ou mais | 39.072 |
| 6.000 ou mais | 3.843 |
| 6.500 ou mais | 55 |
| 7.000 ou mais | 4 |
| 7.500 ou mais | 0 |
| 8.160 (fecha) | **0** |

- **Os que vão mais longe são ruído.** O recorde, `77467653 1` + `77468286 4`,
  para no MB 7.406 e ganha 2.310 MBs com o 2º bit; no laboratório um par falso
  já ganhou 2.450 (`LABORATORIO.md` §2f). 24.506 dos 39.072 saem de um único
  1º bit, `77467574 2`, que sozinho já chega ao MB 5.943.
- **O `borda` não elege nenhum.** Os 8 melhores 1ºs bits, cada um com os até
  1.500 melhores 2ºs bits da sua lista: nenhum MELHOR. O par mais longe de
  cada um sai REPROVADO, com corrida limpa de 0 a 5 blocos em mais de 100; o
  recorde tem 5 em 167 e ritmo rápido demais.
- **Veredito: o 2359 não se abre com dois bits, com o 1º nessa zona.** No
  laboratório o par certo fechou o quadro em 8 de 8. O que resta é um
  terceiro erro (nem o par certo fecha, e ele some no ruído) ou o 1º erro
  fora dos bytes 19.050–19.250.
- **Nada entra no `patches.txt`.** O 2359 continua sintetizado no vídeo
  assistível, com o 2360 e o 2361.
- **Não repetir:** a zona inteira está coberta. Três bits às cegas seriam
  bilhões de triplas.

## O dano tem período de 48 KB (2026-12-23)

As zonas de dano não caem ao acaso. O arquivo se divide em faixas de **49.152 bytes**, e em
cada faixa o mesmo bloco de **16 KB** está danificado; os outros 32 KB estão limpos.
Mapa e provas: `python tools/medidas/blocos_ruins.py` (`confere`, `quadro`, `lista`).

| trecho do MP4 | bloco ruim, em bytes dentro da faixa |
|---|---|
| 0 a 75.501.568 | 36.864 a 53.248 (passa para o começo da faixa seguinte) |
| 75.501.568 a 77.463.552 | nenhum (a ilha do 2333) |
| 77.463.552 a 81.641.472 | 4.096 a 36.864: dois blocos seguidos. Poucos dados, bordas menos certas |
| 81.641.472 a 111.230.976 | 4.096 a 20.480 |
| 111.230.976 ao fim | nenhum (a ilha do 3319 ao 3444) |

**Provas:**
- *Período:* força 579 em 49.152, contra 1,4 com os mesmos dados embaralhados.
- *Bordas exatas em 1.536 faixas:* nenhuma troca provada nos 256 bytes antes da entrada,
  11 nos 64 primeiros depois dela; na saída, 37 nos 64 últimos e nenhuma nos 192 seguintes.
- *Previsão:* os 7 IDRs íntegros são os 7 que não encostam em bloco ruim; os 124 que
  encostam estão quebrados. Em P e B, 951 de 968 fora de bloco ruim se leem inteiros, e 30
  de 2.346 dentro.
- *A leitura morre logo depois da entrada:* 2359, bloco no byte 19.132 e morte no 19.162;
  1773, 32.736 e 32.760; 21, 16.188 e 16.198; 215, 22.510 e 22.562.

**Exceções:** 30 blocos fora do padrão têm troca provada (84 bytes de 5.832), e alguns
blocos que deviam ser ruins estão limpos (o 253 se lê inteiro por cima de um).

**Causa provável:** memória flash que guarda três páginas de 16 KB por linha
de células, com uma das três degradada. Desde 2026-12-31 há prova forte disso: ver "A chave da memória", logo abaixo. O período escapou em setembro porque se testou o
resto da posição por potências de 2, e 48 KB não é uma.

**O que isso encerra.** Cada bloco ruim tem 131.072 bits, uns 2.600 a 6.500 trocados.
- *Bytes ruins por quadro quebrado:* 2.282 dos 2.390 têm mais de 1.000. O IDR mediano tem
  49.152. **Busca de poucas trocas não tem onde funcionar**, e isto explica todos os zeros.
- *Os quatro de cadeia íntegra:* 13 com 5.672 bytes ruins, 2359 com 15.266, 2360 com
  16.117, 2361 com 20.612. **Não repetir busca de bits neles.**
- *Por que tantos quadros morrem no começo:* o começo caiu num bloco ruim. Com troca
  provada nos 60 primeiros bytes, 872 de 946 morrem antes de 600 bits; sem nenhuma, 106
  de 2.301.
- **RETRATADOS em 2026-12-31 os dois itens seguintes** (os vizinhos e a física da flash). As contas estavam certas, mas
  olhavam os bits crus: a memória embaralha os dados antes de gravar, e o padrão só aparece depois de desfazer isso. Ver
  "A chave da memória".
- *Os vizinhos não ajudam a adivinhar:* em 4.818 trocas provadas, a chance não depende do
  bit certo, nem dos bits na mesma posição dos dois blocos limpos (razões de 0,88 a 1,10).
- *Nem da física de uma flash* (2026-12-23, script avulso, só leitura). Nos quadros 10, 11 e 12, recodificados
  inteiros (1.279 trocas em 32.616 bits): a taxa é 3,84% nos uns e 3,98% nos zeros, e de 0,26 a 0,38 troca por byte
  em todo trecho de 256 bytes, sem trecho limpo de correção de erro. O bit no byte e a posição módulo 3 e 6 não
  pesam. No mesmo bit da página, em páginas diferentes, o certo coincide em 62,7% de 166 pares, contra 57% do
  acaso. (O 69% de trocas com o certo 1 no `patches.txt` inteiro vem do conteúdo das tarjas, não do dano.)

**IDR 2304: a zona acaba no byte 2.088 do NAL**, de 124.400. O resto está limpo, e os 28
quadros seguintes também. Mas são ~2.000 bytes de dano desconhecido depois da tarja, uns
300 a 800 erros, e sem lê-los o CABAC não se acha no trecho limpo.

**Outros vereditos do mesmo dia:**
- *2 trocas nos IDRs 1831, 1770, 215, 1069 e 87*, 1ª nos últimos 1.000 bytes: 34,5 milhões
  de pares, nenhuma fecha. O 1135, o 2065 e o 1230 não foram rodados, e pelo mapa não vale.
- *67 cabeçalhos inválidos*, corpo lido com todo começo do byte 4 ao 28, QP 8 a 40,
  `cabac_init_idc` e n0/n1: nenhum fecha. Controle: 12 de 12 íntegros se acham.
- *1295:* só os 3 últimos bytes estão em bloco ruim. Das combinações de até 5 trocas nesses
  24 bits, só uma fecha: `43634690 0` e `43634690 1` (o último byte é `83` e a norma pede
  zeros depois do bit de parada: `80`). **Aplicado** no mesmo dia, aprovado pelo
  usuário. Prova bits, não muda a imagem: ficam depois do fim dos dados, e o IDR 1268
  está quebrado.

### A chave da memória: só 16% dos bits podem estar trocados (2026-12-31)

**O achado que mais muda a busca.** As trocas não caem ao acaso dentro do bloco ruim. Sabendo a regra, cada bit do bloco é
suspeito ou não, sem olhar o conteúdo. Medido no começo dos cabeçalhos de P e B, cujo valor certo vem do `ctts` (27.342 bits, 945 trocados):

| bits do bloco ruim | parte dos bits | parte das trocas | chance de cada um estar trocado |
|---|---|---|---|
| suspeitos | 16,0% | 96,3% | 20,9% |
| os outros | 84,0% | 3,7% | 0,15% |

**A regra.** A flash guarda 3 bits por célula: um da página do bloco ruim (p) e um de cada uma das duas seguintes (p+1 e p+2, que estão
limpas e portanto se conhecem). A célula tem 8 estados e **só um falha**. Antes de gravar, a memória embaralha os dados somando uma
sequência fixa; por isso o padrão não aparece nos bits crus. Desfeito o embaralhador (S0, S1 e S2 nas três páginas), a troca só acontece onde
o bit certo é S0, o de p+1 é o contrário de S1 e o de p+2 é S2.

- **O embaralhador:** registrador de 15 bits, `x^15 + x + 1` (cada bit é a soma do 15º e do 14º anteriores), período 32.767, reiniciado a cada 1.024 bytes.
- **Páginas:** a página 0 começa no byte 4.096 do MP4 e cada uma tem 16.384. Onde a sequência começa depende da página módulo **258** (86 linhas
  de 3 páginas). Depois do byte 81.641.472 vale a mesma tabela, com 34 páginas a menos.
- **A escada:** no 1º KB da página a posição na sequência anda deslocada, de 24 a 232 bits, subindo aos degraus (colunas puladas); do byte
  1.881 ao 2.046, 16. Sem isso a regra erra no 1º KB, e a fileira 54 do quadro 13 cai toda nele.
- **Tabela:** [`data/medidas/chave_flash.txt`](../data/medidas/chave_flash.txt). Das 86 linhas, **85 têm fase segura** desde 2027-01-01 (eram 69; ver "A taxa de troca medida no filme todo", abaixo).

**As provas** (`python tools/medidas/chave_flash.py confere`):
- Das 10.286 trocas provadas em linha segura, 9.924 estão no estado que falha: **96,5%** (2027-01-01; com 69 linhas eram 95,2% de 9.909). O acaso daria 12,5%.
- Descoberta só com metade das páginas e testada na outra metade: 2.012 de 2.130, **94,5%**.
- Uma das três fases errada por 1 bit: cai para 46,5%.
- `refaz` descobre fases e escada do zero, **sem o `patches.txt`**, só com o que se lê, e dá a mesma tabela.

**Como se chegou nela,** para quem precisar refazer: (1) nos bits de valor conhecido, a chance de troca de uma coluna não se repetia de uma página para
outra, mas a *combinação* dos três bits sim, entre páginas a 258 de distância; (2) para cada coluna, o estado que falha dá um bit da sequência em cada página;
(3) somando a sequência com ela mesma deslocada, sobrou uma relação fixa, que é a do registrador; (4) com a sequência inteira, a fase de cada
página sai por correlação; (5) as trocas fora do padrão se juntavam no 1º KB, e daí saiu a escada.

**A célula da linha seguinte pesa (2026-12-31, `chave_flash.py vizinha`).** No estado que falha, a chance de troca é de **39,1%** (350 células) quando a célula da mesma coluna, três páginas adiante, está
no estado 0 (os três bits iguais aos da sequência), e de 24,8% (2.469) nos outros: 5,7 desvios, só nos cabeçalhos. Onde a fase da vizinha é incerta o efeito some (22,8% e 23,5%), como tem de ser. As
linhas também diferem entre si; as colunas ao lado e o bit no byte, não. Juntos baixam a dúvida em uns 2%: serve para desempatar, não para abrir um quadro.

**Limites.** É indício forte, não prova de bit nenhum. Uns 5% das trocas caem fora. O `olha` não cobre o trecho de 77.463.552 a 81.641.472, onde a regra é outra (logo abaixo),
nem a linha 47, a única sem fase segura. Que a causa seja a célula de 3 bits é dedução; o que se mediu é a regra.

**O que ela já mostrou:**
- *A fileira 54 do quadro 13 montada à mão está quase certamente errada:* 19% das trocas das hipóteses finais caem em bit suspeito. O acaso dá 16%; trocas de verdade, 96%.
- *`patches_cauda_pb.txt` precisa de revisão:* 155 das 382 trocas testáveis (**40,6%**) caem fora do estado que falha, e em `patches_cauda.txt`, 4 de 31. Nas outras listas são 2%
  a 6% (`chave_flash.py listas`). A primeira foi revista, abaixo; a segunda segue como está.
- *Revisão de `patches_cauda_pb.txt` (2026-12-31, pedido do usuário): a regra antiga errou em cerca de 1 quadro em 3.* A tarja pura continua valendo: fora dos blocos ruins, 2.160 de 2.226 caudas fecham sem troca nenhuma. O erro era escolher
  sempre a leitura com menos trocas, com ~30 bits de prova e uns 3 suspeitos trocados por acaso; e o `cauda_pb.py` só desfaz o `03` de proteção quando há violação, então `00 00 43` virava `00 00 40` (2 trocas) em vez de `00 00 03` (1 troca).
  - Regra nova: todas as leituras da tarja, pesadas pela frequência delas nas caudas limpas e pela chave.
  - Controle: 600 caudas limpas postas em lugares danificados e estragadas pela regra da memória. O programa antigo aceitou 205, com 38% das trocas fora do estado (na lista real, 40,6%). Das trocas que a regra nova dá abaixo de 1%, 111 de 113
    eram falsas; das que dá acima de 99%, 165 de 165 eram certas.
  - Na lista real: 174 quadros confirmados (216 bits), 33 em dúvida (51) e 118 acusados. Dos acusados, 102 quadros (167 bits) têm chave ou estão fora de bloco ruim; 16 (28 bits falsos) não têm chave, e o controle não os cobre.
  - **Os 167 saíram em 2026-12-31**, aprovado pelo usuário: `mapa` e `serie` idênticos, nenhuma sequência proibida nova. A lista cai de 40,6% para 5,5% fora do estado (12 de 220), como as outras. Pela conta do controle, umas 3 das 167 podiam estar certas.
  - *Não pôr as substitutas no lugar:* no controle, das que passam de 99%, só 16 de 19 eram inteiras certas.

**O que ela reabre.** As buscas encerradas nesta página foram feitas sem a chave. Com ela, k trocas em n bits custam perto de k em 0,16 n: 4 trocas ficam ~1.500 vezes mais baratas.
- *Quadros com poucos bytes ruins* são os primeiros candidatos, porque o fim limpo do quadro serve de prova: **765** (416 bits em bloco ruim, 68 suspeitos) e **2792** (416 e 64); depois 1526,
  1347 e 2726. **O 2792 fechou com 8 trocas; o 765, não, até 10** (logo abaixo). Os outros três não foram rodados.
- *A fileira 54 do quadro 13*, com a busca nova (`LABORATORIO.md` §15). A conta diz que não vai longe ("Quadro 13 com a chave").

**No trecho dos dois blocos ruins seguidos (77.463.552 a 81.641.472) a mesma tabela vale** (`chave_flash.py segundo`), com 34 páginas a menos, como no trecho seguinte. Dos 86 deslocamentos possíveis, só esse
junta as trocas da primeira página num estado: 89% de 104; o segundo colocado junta 23%. A regra lá é outra (estado = bits certos de p, p+1 e p+2, desembaralhados):

| página ruim | estados que falham | taxa, só nos cabeçalhos | fora deles |
|---|---|---|---|
| a primeira (p) | 010, o mesmo do resto do filme | **47%** (34 de 72) | 1 em 486 |
| a segunda (p+1) | 101 e 110 | 7% (14 de 199) | 2 em 483 |

O dano ali é mais forte: o estado de sempre erra quase metade das vezes, contra 26% no resto, e a segunda página começa a errar. Combina com uma célula cuja carga parou em cima do limite de leitura, mas isso é dedução.
O `olha` ainda não usa essa regra; quem for buscar nos quadros 2359 a 2452 precisa dela.

### Por que os bits trocaram: a célula perdeu carga (2026-12-31, pergunta do usuário)

**A explicação que junta tudo o que se mediu.** Uma célula de 3 bits guarda um de 8 níveis de carga, e a leitura compara a carga com limites. Pondo os 8 estados na ordem `000 100 110 010 011 111 101 001`, da célula vazia à
mais cheia, as trocas viram passagens entre níveis vizinhos, e as três famílias conhecidas ficam no mesmo sentido, **um degrau para baixo**:

| onde | troca | degrau | trocas num sentido e no outro |
|---|---|---|---|
| filme quase todo, página p | 010 → 110 | 3 → 2 | **9.192 e 15** |
| trecho dos dois blocos ruins, página p+1 | 110 → 100 | 2 → 1 | 49 e 0 |
| trecho dos dois blocos ruins, página p+1 | 101 → 111 | 6 → 5 | 33 e 0 |

`python tools/medidas/chave_flash.py niveis` refaz a primeira linha; `segundo`, as outras.

- **Por que essa ordem.** Das 144 ordens em que níveis vizinhos diferem num bit só, 11 põem as três famílias descendo, e só 2 dessas têm a forma 4-2-1 descrita para memórias de 3 bits (uma página lida com 4 limites, outra
  com 2, outra com 1). Nesta, a célula vazia é 000, o que combina com o efeito da vizinha, abaixo. A outra não está excluída por prova.
- **Por que só um bloco de 16 KB em cada 48.** A página ruim é a que depende de 4 limites, a mais frágil das três. Os dois limites da p+1 são exatamente os dois que falham no trecho pior.
- **As trocas "fora da regra" não são acaso.** Tirando as listas da cauda, 267 das 312 estão no limite entre os níveis 4 e 5, e nele descem 147 e sobem 120: ruído comum dos dois lados. A previsão era de que só descessem; **errou**.
  Com isso há dois defeitos: um limite de leitura fora do lugar (3 → 2, mão única) e um pouco de ruído noutro.
- **A vizinha vazia piora.** Com a célula da linha seguinte no nível 0, a chance vai de ~27% a 43% (7.673 células); na linha anterior, de 28% a 32%. Nos outros sete níveis não há degrau. Trabalhos sobre retenção em memória 3D
  descrevem o mesmo sentido: a célula perde mais carga quando a vizinha está num nível baixo ([Luo e outros, 2018](https://arxiv.org/pdf/1807.05140)).
- **Linhas pares falham mais que ímpares:** 30,1% de 1.626 contra 22,4% de 1.880, só nos cabeçalhos (5,2 desvios). O desenho interno da memória explicaria; qual, não se sabe.
- **O que não pesa:** as colunas ao lado, a duas colunas, o bit no byte e a posição na página, fora diferenças pequenas.

**Quanto vale na busca: pouco.** Vizinhas e linha, em validação cruzada por página, baixam a dúvida de cada célula de 0,829 para 0,815 bit (2%). Não abre o 13, o 2304 nem o 2359. Serve para ordenar candidatos, e para procurar as trocas
fora dos suspeitos só nos níveis 4 e 5 (um quarto dos bits, 30 das 35 que os cabeçalhos mostram).

**Quanto vale no pendrive: mais.** Como o erro é de mão única, basta **uma** releitura trazer um bit suspeito diferente para ele estar quase certo; não é preciso maioria. No ensaio do `rele_pendrive.py`, com 60% de acerto por leitura, três
passadas dão 94% das trocas conhecidas assim, e 65% por maioria. O outro lado: se foi perda de carga, ela continua com o tempo, e o pendrive pode estar pior do que quando se copiou o filme.

**Limites.** "Perdeu carga" é dedução: o que se mediu é o sentido, a ordem e a vizinhança. Um limite de leitura mal ajustado pelo próprio pendrive dá o mesmo desenho, e as duas coisas costumam andar juntas.

### A taxa de troca medida no filme todo, sem saber o valor certo (2027-01-01)

**A ideia.** Até aqui a taxa saía dos bits de valor conhecido, uns 5 mil suspeitos. Mas onde p+1 e p+2 estão no estado que falha, o bit certo de p, desembaralhado, é 0 em metade das células. Se a taxa é x, lê-se 0 em (1 − x)/2 delas. Basta contar. São
**69 milhões de células em 2.112 páginas**, com erro de 0,0001. `chave_flash.py taxa` mede, guarda em [`data/medidas/chave_taxa.txt`](../data/medidas/chave_taxa.txt) e confere nos cabeçalhos.

| o que muda a chance | quanto |
|---|---|
| **a metade da página** (8 KB) | de 0,03 a 0,54; 90% entre 0,11 e 0,42. As duas metades se alternam: a que falha mais troca de lado a cada linha |
| a célula da linha seguinte | vazia, ×1,46; no nível 3, ×0,78; nos outros, 0,90 a 0,98 |
| a célula da linha anterior | ±0,04 |
| as células ao lado, até 3 colunas | vizinha no nível 3, −0,047; no nível 0 ou 7, +0,018. Efeito novo, mas prever com ele não melhora nos cabeçalhos (0,7116 e 0,7114): ficou fora |
| a mesma coluna noutras linhas do bloco | há colunas mais fracas (covariância 0,006, igual a 2 e a 4 linhas); pouco para usar |
| o lugar na página, fora a metade | quase nada |

"Linhas pares falham mais que ímpares" era isto: a primeira metade numa, a segunda na outra.

**As trocas fora dos suspeitos têm lugar.** Nos cabeçalhos, 36 das 37 caem onde p+1 e p+2 estão nos níveis 4 e 5 (36 em 8.074 bits, 0,45%); nos outros 18.820 bits há uma. Antes se dava 0,15% a todos.

**A chance de cada bit** (`Chave.chance`) está calibrada: nos cabeçalhos, prevista de 8%, 13%, 17%, 22%, 27% e 34%, achada de 10%, 14%, 18%, 24%, 25% e 34%. A dúvida por suspeito cai só de 0,7285 para 0,7101. Na parte firme da fileira 54 (43 a 77), que não
entrou na conta, a surpresa cai de 199 para 191 bits: 14 de 46 suspeitos trocados com a vizinha vazia, contra 34 de 265 nos outros.

**As fases pela leitura crua.** O mesmo desequilíbrio aparece no bit de p sozinho, então cada fase sai por correlação, sem conserto nenhum do `patches.txt`. Refez as 81 que estavam certas, com 36 a 110 desvios, e corrigiu quatro (53, 59, 95 e 239). A linha 47 não dá
sinal: ou a taxa dela é quase zero, ou a regra lá é outra. Com as 16 linhas a mais, `cabecalho_chave.py lista` julga 1.030 quadros e **não aponta nenhum conserto novo**.

**Para escolher alvos:** um trecho ruim numa metade de taxa 0,05 tem 5% dos suspeitos trocados, não 20%. Ninguém ainda procurou quadros curtos por esse lado.

### 765 e 2792 com a chave: o 2792 fecha (2026-12-31)

Todas as combinações de trocas nos 49 bits suspeitos de cada um (bits 93 a 400 do RBSP), com `tools/lab/zona.py`. Provas e controles: `LABORATORIO.md` §16.

| quadro | trocas testadas | leituras | resultado |
|---|---|---|---|
| **2792** | até 9 | 67,6 milhões | **uma fecha**: bits 101, 144, 173, 179, 218, 298, 344 e 357 |
| 765 | até 10 | 1,67 bilhão | nenhuma |

- **2792:** lê os 8.160 MBs e o bit de parada cai no lugar. O FFmpeg, que não entrou na busca, vai do MB 965 ao 8.160, e nenhum outro quadro muda no `mapa`. Nenhum escape
  proibido aparece. Com listas sorteadas de 49 bits, nada fecha. São 8 trocas em 49 suspeitos (16%; o esperado era 22%, 10,7 com desvio de 2,9).
- **Não melhora a imagem hoje:** o IDR 2786, de que ele depende, para no MB 976. É conserto de bits, não de cena.
- **Entrou no `patches.txt`** em 2026-12-31, aprovado pelo usuário (`data/lotes/patches_fecho.txt`).
- **765, não repetir até 10.** A chance de o caso caber em 10 trocas, todas em suspeito, era de uns 33%. Com 11 trocas são uns 4 bilhões de leituras a mais, ~20 min.
- **Isto confirma a chave por um caminho novo:** ela saiu das trocas já conhecidas, e aqui apontou 8 que ninguém conhecia.

**Que outros cabem?** Dos 2.455 quebrados, 1.842 têm a chave em todo o trecho ruim. Os de menos suspeitos: 2792 (64), 2726 (67, no fim do quadro), 765 (68), 1526 (114), 1347 (148), 3013 (159, no
fim), 183 (180), 2834 (226). Do 1526 em diante a busca completa não alcança: seriam 20 trocas ou mais, e só com um juiz podando no caminho.

### Quadros de dano curto, com a escada corrigida e busca em árvore: nenhum fecha (2026-12-31)

Em vez de todas as combinações, a busca desce por todas as leituras do trecho ruim cuja nota nunca cai abaixo de um piso. A nota junta o juiz de símbolos, ensinado com 12 B vizinhos limpos, e a chance de cada troca. A prova é a mesma: o resto
limpo do quadro. Como funciona e o que os controles deram: `LABORATORIO.md` §16. Roteiros em `logs/lab/curto/`.

| quadro | suspeitos no trecho | maior piso sem bater no teto | leituras | fecham |
|---|---|---|---|---|
| 765 | 55 | −30 (−28 com trocas fora dos suspeitos) | 28 milhões | 0 |
| 1526 | 104 | −24 (−28 com trocas fora) | 21 milhões | 0 |
| 1347, com QP 22 e com QP 20 | 136 | −24 e −26 | 13 e 19 milhões | 0 |
| 2834, com QP 19 e com QP 21 | 217 | −24 e −26 | 8 e 17 milhões | 0 |
| 120 | 221 | −24 | 60 milhões | 0 |
| 740 | 253 | −24 (−28 com trocas fora) | 17 milhões | 0 |
| 715 | 262 | −24 | 1,5 milhão | 0 |
| 1551 | 276 | −24 | 8 milhões | 0 |
| 183 e 252 | 168 e 298 | nem −16 (183) nem −20 (252) terminam | 15 e 5 milhões | 0 |

- **Isto não prova que não têm conserto.** Com ~50 suspeitos, o caminho certo só cabe no piso −24 em 24 de 40 controles, e no −30 em 30 de 40. Com 100 ou mais suspeitos não se mediu, e deve caber menos.
- **Não repetir** com o mesmo juiz e os mesmos pisos. Cada 4 bits de piso custam de 4 a 16 vezes mais leituras.
- **Dano só no fim do quadro (29 quadros, como 2726 e 3013): fora de alcance.** O caminho certo perde de 15 a 85 bits (mediana 48, em 28 controles), e não sobra resto limpo que prove.

### Cabeçalhos de P e B pela chave: 53 bits em 28 quadros (2026-12-31, aprovado pelo usuário em 2027-01-01)

O 1347 e o 2834 não fechavam, e o cabeçalho deles era suspeito. Daí o `tools/cabecalho/cabecalho_chave.py`: monta todo cabeçalho possível (o tipo, o `frame_num` e o POC já vêm do `ctts`) e soma o custo das trocas pela chave, a distância do QP
ao dos irmãos e o que falta para a tarja de cima sair pulada. Só vale se todas as trocas caem em suspeito e o segundo colocado custa 7 bits a mais.

| prova | resultado |
|---|---|
| 1.680 quadros sãos com erros plantados na proporção da chave | 377 acusados, **376 certos**; errou o 39; nenhum cabeçalho são acusado |
| 681 cabeçalhos já consertados por outras vias, a partir do arquivo cru | 178 passam, 175 iguais aos de hoje; os outros são o 657 e o 2869, que estão no lote, e o 2799, em dúvida |
| suspeitos embaralhados, 6 sorteios | passam 1 ou 2; com a chave certa, 21 |
| trechos dos quadros bons (0–13, 2333–2366 e 3319–3444) | imagens idênticas byte a byte |
| `serie` do filme inteiro, antes e depois | 165, os mesmos quadros |
| sequências proibidas | nenhuma nova |

- **Dos 28**, 10 tinham cabeçalho inválido e 18 tinham um válido e errado. Em 295, 353, 657 e 1946 só o sinal do QP estava trocado (5 no lugar de −5).
- **No `mapa`**, 11 avançam, 10 não mudam e 7 recuam (295, 353, 657, 1100, 1340, 1708 e 1946). Os que recuam liam com o QP errado: o MB mais longe era leitura sem sentido.
- **Não traz imagem:** o corpo desses quadros segue danificado.
- **Ficam de fora** 69 dos 90 P e B com cabeçalho inválido ou fora do padrão (16 sem a chave, 53 sem solução clara), entre eles o 2834 (pede troca fora dos suspeitos). O 1347 é válido, mas empata entre QP 20 e 22.
- **Aplicado em 2027-01-01** (`data/lotes/patches_cabecalho_chave.txt`). Com o lote, `cabecalho_chave.py lista` não aponta mais nada: a via está esgotada com a chave de hoje.

### IDR 2786: fora de alcance, com a chave e com o juiz de símbolos (2026-12-31, pedido do usuário)

São 251.530 bytes, QP 9; a tarja de cima está certa e a leitura morre no começo da cena.

| bytes do NAL | tamanho | chave | suspeitos |
|---|---|---|---|
| 0 a 9.094 | 9.094 | segura | 10.813 |
| 41.862 a 58.246, 91.014 a 107.398 e 140.166 a 156.550 | 3 × 16.384 | **sem fase** | não se sabe |
| 189.318 a 205.702 | 16.384 | segura | 20.268 |
| 238.470 a 251.526 | 13.056 | segura | 16.348 |

- **O tamanho:** 87.686 bytes ruins, 35% do quadro; ~24 mil trocas esperadas (10,4 mil nos suspeitos e ~13,8 mil, a 3,5%, onde não há chave).
- **A busca do `zona.py` não serve:** só o primeiro trecho pede ~2.400 trocas; ela alcança umas 10.
- **O juiz não basta:** são ~280 bits por MB, e com a chave a dúvida é de ~38 bits por MB. O juiz de símbolos cobre de 0,07 a 0,09 por bit (`LABORATORIO.md` §17), 20 a 25. Sobram 13 a 18 bits por MB; no quadro 13, 2,8.
- **Consertá-lo não bastaria para o 2792:** os quadros de referência entre eles (2787, 2791) e o 2795 também estão quebrados, com 21 mil, 32 mil e 42 mil suspeitos. Do GOP (2786 a 2800), só os B
  2789, 2792, 2793 e 2794 se leem inteiros.
- **Não repetir** sem um juiz que chegue a 0,135 bit por bit, nem antes de achar a fase dos três blocos do meio.

**O IDR a tentar é o 2304.** Dos 124 quebrados, é o de menos dano com chave em todo o trecho e no começo do quadro: 2.089 bytes ruins (0 a 2.088), 2.470 suspeitos, ~540 trocas, e 122 KB limpos depois, que
provam. O 1773 tem 1.577, mas no fim do quadro. **Os outros 28 quadros do GOP (2305 a 2332) se leem inteiros no `mapa`: só falta ele**, e com ele o trecho bom que começa no 2333 ganharia até 29 quadros. Estudado no mesmo dia: não cabe numa busca (logo abaixo). O descarte de
2026-12-23 (`INVESTIGACOES.md`) foi sem a chave e sem este juiz, e dizia que a informação do guia por bit não tinha sido medida. 

### IDR 2304 com a chave: não cabe numa busca (2026-12-31, pedido do usuário; CORRIGIDO em 2027-01-01, logo abaixo)

**O 2333 não serve de guia: é outra cena.** Há um corte no 2325 (99% dos MBs das fileiras 10 a 19 são intra, contra ~10% nos P vizinhos), e outro no 2247. O 2304 é da cena de 2247 a 2324, de que só há imagem
quebrada; o 2159 e o 2217 mostram o mesmo lugar de outro ângulo. As sondas que puseram o 2333 no lugar do 2304 e disseram "a mesma câmera" erraram, e os fantasmas que se viam eram a outra cena. A
propagação inversa a partir do 2333 também morre aí: depois do corte quase nada vem do 2304. A soma dos resíduos dos P não traz o grão do IDR (correlação até 0,010, medida no GOP 2333).

**Sem guia, o juiz ensinado** (`LABORATORIO.md` §17) chega a 0,13–0,15 por bit em 16 mil bits de quadros parecidos, contra 0,135 de dúvida. Quase empata, e empate não basta. Do bit 622 ao 16.616, com os
2.351 suspeitos verdadeiros, `juiz_idr.py largura 2304 2217 2159 2641` dá, em log2 das hipóteses que a busca teria de manter vivas (mediana de 100 sorteios):

| se o 2304 for previsível como o | juiz de hoje | 25% melhor | 50% melhor | 2 vezes melhor |
|---|---|---|---|---|
| 2217 | 108 | 62 | 36 | 21 |
| 2159 | 188 | 99 | 66 | 56 |
| 2641 | 216 | 110 | 48 | 26 |

- Uma busca daqui sustenta uns 2^17 a 2^20. **A busca não foi escrita nem rodada**, porque a conta já a reprova. Nada entra no `patches.txt`.
- A taxa de troca na tarja dele, de valor conhecido, é a de sempre: 19 de 89 células no estado (21,3%). Ele não é mais fácil que os outros.
- **Corrigido em 2027-01-01:** a conta acima usava a chance média de troca (21%) e o juiz sem rede. Com a chance de cada célula e a rede de IDR, a largura cai para 2^11 a 2^22, e a busca foi escrita e rodada. A frase "se o menor dos 124 não cabe, os outros também não" também cai: a conta tem de ser refeita quadro a quadro com a rede.
- **O 1526 e o 1347 cabem nisso, mas não trazem imagem.** São B que ninguém usa de referência, e os quadros de que dependem param cedo: 1524, 1525 e 1529 nos MBs 1.080, 2.887 e 3.023; do 1321 ao 1346, entre 188 e
  4.248. O 2792, já consertado, é igual: bits certos, imagem ainda ruim. Antes de sugerir um alvo, olhar a cadeia, não só o tamanho do dano.

### IDR 2304 com a rede de IDR: forte até o bloco 1.076, fraco até o 1.089 (2027-01-02, pedido do usuário)

**É hipótese, não conserto:** nada entrou no `patches.txt`. O original morre no 8º bloco da cena. A melhor leitura, em `data/hipoteses/idr2304.txt`, tem duas partes do trecho ruim (bits 633 a 16.616):

| parte | blocos | até o bit | trocas | nota (nats contra o acaso) |
|---|---|---|---|---|
| forte | 960 a 1.076 | 4.716 (26%) | 92, 90 em célula suspeita | 989,4 |
| fraca | 1.077 a 1.089 | 6.956 (40%) | mais 86 | 1.033,5 |

- **Forte:** a nota sobe sem parar até o 1.074. A tarja fica preta, a borda fecha, o branco volta com os mesmos números e o desenho cai onde os P e B seguintes gastam bits. São 960 a 970 rosados, branco, desenho de 982 a 987 e branco até o 1.076.
- **Por que travava no 1.077: o dano ali é mais denso.** Só com o que se lê, a fração trocada das células no estado que falha é de 33% ± 6 entre os bits 4.716 e 5.700, contra 9% ± 6 nos 1.216 anteriores. A busca cobrava caro demais por cada troca. A chave vale ali: 6,9 desvios no lugar certo, e nenhum deslocamento de coluna melhor.
- **Com a taxa local (`TAXA=4716:5700:.33`) há sinal,** contra o mesmo teste com os suspeitos embaralhados:

| bloco | taxa da página: verdadeiros / embaralhados (3 sortes) | taxa local: verdadeiros / embaralhados (1 sorte) |
|---|---|---|
| 1.077 | 987,6 / 985,8 a 988,4 | 988,9 / 988,8 |
| 1.078 | 992,0 / 988,9 a 989,1 (2 sortes) | 998,6 / 988,9 |
| 1.079 | 992,0 / 987,3 a 989,5 | 1.002,4 / 989,4 |
| 1.080 | 999,6 / não medido | 1.012,9 / não medido |

- **E a leitura exata não está ali.** A nota sobe ~0,02 por bit, e nos controles a certa rende de 0,13 a 0,17; o líder trocou de caminho duas vezes (no 1.083 e no 1.084); e a imagem sai pixelada e com manchas de cor (visto pelo usuário), quando em IDR bom, no mesmo tratamento, o desenho entra em degradê.
- **Nos controles a mesma entrada passa:** em 3 IDRs bons com erros plantados (2217, 2583 e 2641) a certa, ou uma leitura a 1 troca dela, fica entre as primeiras.
- **Tentado sem a taxa local, e não destravou:** partir do 1.071; 20 mil e 30 mil leituras na entrada; folga de 18 a 34; as regras da tarja e da emenda desligadas. Não há código de escape barato perto do 1.077.
- **Aberto, parado a pedido do usuário:** refazer a entrada com mais vagas no 1.078 ao 1.080, onde 4.000 leituras cobrem só 5 a 8 pontos. Foi começado com 16.000 vagas e folga 17: o 1.077 ao 1.079 levaram 34 s, com a mesma 1ª no 1.079. Lembrar dos escapes possíveis nos bytes 840 e 843 (bit ~6.720).
- **A densidade local não é regra:** em 2.113 páginas ruins do filme a taxa varia só 1% a 2% dentro da página, além do acaso. Os 33% são azar daquele trecho; vale medir onde uma busca trava, e não mudar as outras.

### IDR 1773 com a chave: também não cabe (2026-12-31)

Era o melhor caso no papel: IDR com 6.940 MBs certos, uns 190 de cena a ler e depois a tarja de baixo, de conteúdo conhecido, que provaria. O trecho ruim são os últimos 12.584 bits do quadro, com 1.960 suspeitos e chave
segura em 100%. A dúvida é de 0,129 bit por bit; o juiz ensinado dá **0,104** nas fileiras 50 a 56 dele. A largura, contada nos blocos anteriores dele mesmo:

| blocos | juiz de hoje, log2 (mediana / 10% melhores) | 1,5 vez melhor |
|---|---|---|
| 12 | 11 / 0 | 10 / 0 |
| 24 | 23 / 2 | 17 / 3 |
| 60 | 77 / 26 | 37 / 16 |
| 190 (toda a cena que falta) | 216 / 143 | 77 / 52 |

Roteiro em `logs/lab/largura/`, fora do git. A busca não foi rodada.

### Fileira 54 do quadro 13: refeita do zero com a busca consertada, o mesmo caminho até o 88 (2027-01-01, pedido do usuário)

**As 79 trocas estão em `data/hipoteses/fileira54_quadro13.txt`** (pedido do usuário), com o offset no MP4, o bloco e a chance de cada célula: 78 das 79 caem em bit suspeito.
Reaplicadas do arquivo, dão o mesmo quadro que a hipótese da busca. Seguem fora do `patches.txt`.

A fila de leituras tinha um erro que escondia a certa (`LABORATORIO.md` §18, "A fila matava a certa de fome"). Consertada, e lendo tudo o que fica a até 12 pontos da 1ª, com 3.000 vagas, a fileira foi refeita desde o bloco 43. **Nada foi ao `patches.txt`.**

- **Dá exatamente as mesmas trocas de antes:** iguais nos blocos 77, 82, 84, 88, 89, 92 e 96 (79 trocas até o 88). Duas buscas diferentes, uma nota diferente e o mesmo caminho.
- **O sinal vai até o 88 e acaba ali.** Nas mesmas vivas, com as chances dos bits seguintes embaralhadas, a nota cai ~1 ponto por bloco:

| partida | bloco | verdadeira | embaralhadas |
|---|---|---|---|
| 77 | 83 | **131,1** | 118,2, 119,1 e 119,0 |
| 77 | 86 | **127,5** | 113,6 e 114,2 |
| 83 | 88 | **131,4** | 123,3, 119,6 e 122,6 |
| 88 | 95 | 124,7 | 122,8 e 123,8 |

- **Quanto crer, com a nota nova** (5 controles, 3.852 blocos em todos os pontos de parada; `logs/lab/triagem/conf.py`):

| subida | blocos | exatos |
|---|---|---|
| abaixo de 2 | 204 | 52,5% |
| 2 a 5 | 188 | 87,2% |
| 5 a 8 | 159 | 95,6% |
| 8 a 12 | 183 | 97,8% |
| 12 a 20 | 330 | 99,4% |
| 20 ou mais | 2.788 | 100% |

- **Na 54:** do 43 ao 79 (56 trocas) a subida é de 10 ou mais; de 80 a 85, de 1 a 6; de 86 a 88, de 6 a 9. São só 5 controles, e os blocos de um mesmo andam juntos. O firme passa do 77 ao 79, não mais.
- **Depois do 88 a certa está a mais de 15 pontos da 1ª**, ou além do 6.000º lugar: do 88 ao 94 com 6.000 vagas e folga 15, e do 88 ao 91 com 8.000 e folga 18, a 1ª é a mesma. Não repetir com mais vagas; falta juiz no bloco 89, ou ele tem uma troca rara.
- **Não é a chave.** O degrau do byte 346 da página fica colado ao ponto da perda (byte 350), mas está certo: força de 14 a 18 em cada byte no filme todo, e nesta página a taxa do 346 ao 422 é 0,26 ± 0,08 com ele e zero com os vizinhos. Também não há byte de escape nem troca do `patches.txt` nas páginas em volta.
- As 10 melhores de cada bloco: `logs/hipoteses_q13/chave54_folga.txt`.

### Fileira 54 do quadro 13: o sinal vai até o bloco 88 com a triagem larga (2027-01-01, pedido do usuário)

`busca_chave.py fileira54 62 --rede --fora --vagas 400 --leituras 3000 --fundo 40`, retomada do 77 (~13 s por bloco). O porquê está no `LABORATORIO.md` §18, "A triagem larga". **Nada foi ao `patches.txt`.**

| bloco | verdadeira | 4 embaralhadas do 84 em diante | 4 embaralhadas do 89 em diante |
|---|---|---|---|
| 83 | 141,1 | 141,1 (a partida) | |
| 86 | 137,8 | 133,9 a 136,8 | |
| 88 | **142,7** | 131,0 a 134,3 | 142,7 (a partida) |
| 89 | 142,0 | 131,2 a 132,0 | 142,0 |
| 91 | 141,0 | | 138,1 a 143,0 |
| 94 | 138,3 | | 136,0 a 139,3 |

- **Avança de ~84 para 88.** Do 89 em diante não se distingue do acaso; levada até o 104, a nota cai a 129,2. Com 400 hipóteses fundas em vez de 40, o mesmo até o 93: não repetir com mais força.
- **O começo se confirma:** refeita do 52 com a triagem larga, a busca chega às mesmas trocas no 84 e no 88. A queda de 107 para 94 entre o 53 e o 63 não era erro de triagem.
- **Os blocos 83 e 84 mudam:** no lugar de 2411, 2437 e 2441 entram 2399, 2407, 2442 e 2466.
- **Como grupo, 84 a 88 é real; bloco a bloco, não é firme.** A subida ali é de 3 a 9 (60 a 93% exatos nos controles). Com ela o 78 vai a 15, e o 79 a 14. Firme continua sendo 43 a 77.
- As 10 melhores de cada bloco: `logs/hipoteses_q13/chave54_triagem.txt`.

### Fileira 54 do quadro 13: quanto crer em cada troca (2027-01-01, pedido do usuário)

`python tools/lab/busca_chave.py confianca logs/hipoteses_q13/chave54_refeita.pkl 84` (1 s, com os controles salvos). **Nada foi ao `patches.txt`.**

**A regra:** subida = quanto a nota ainda cresceu depois de um bloco, até o ponto de parada. Quando a busca perde o caminho, a nota para de crescer; só o caminho certo continua somando. Medida em 35 trechos com erros plantados (fileiras 49 a 53,
até 32 blocos seguidos), em todo ponto de parada:

| subida | blocos | exatos (nada a mais nem a menos) | trocas certas | trechos | com algum bloco errado |
|---|---|---|---|---|---|
| abaixo de 2 | 1.353 | 8,0% | 38,0% | 35 | 34 |
| 2 a 5 | 564 | 60,5% | 84,0% | 35 | 29 |
| 5 a 10 | 613 | 92,7% | 96,4% | 30 | 15 |
| 10 a 15 | 468 | 97,2% | 97,6% | 28 | 4 |
| 15 a 20 | 314 | 97,5% | 98,9% | 19 | 3 |
| 20 a 30 | 586 | 99,7% | 99,8% | 17 | 1 |
| 30 ou mais | 1.123 | 100% | 100% | 13 | 0 |

**Na fileira 54** (a 1ª do bloco 84, nota 139,4, 68 trocas):

| blocos | trocas | subida | leitura |
|---|---|---|---|
| 43 a 74 | 44 | 20 a 141 | firme |
| 75 a 77 | 8 | 16 a 19 | muito provável |
| 78 e 79 | 4 | 12 e 13 | provável |
| 80 a 83 | 9 | 2 a 6 | duvidosa |
| 84 | 3 | nenhuma | não usar (as três têm 20 a 33% do peso das vivas) |

- **Corrige "firme do 43 ao 82" e "sinal provado até o 84", abaixo:** o caminho pode ser real até lá, mas bloco a bloco só se pode confiar até o 77.
- **Os blocos de uma mesma busca andam juntos.** Conta mais o número de trechos: com 20 ou mais, 1 de 17 teve bloco errado, em 2 dos pontos de parada.
- **O número de trocas bate:** a página é de linha ímpar da memória, que falha menos (22,4%). Espera-se 72 ± 8 trocas em 394 suspeitos, e a busca usa 67. A única fora dos suspeitos (bit 1886, bloco 75) não pesa contra: com subida de 5 ou mais, as
  72 desse tipo nos controles estavam certas.
- **Os controles não são iguais à 54:** usaram de 120 a 1.000 vagas contra as 1.000 dela, e fileiras vizinhas do mesmo quadro. Trecho limpo depois do dano, que seria a prova, não há.

### Fileira 54 do quadro 13: a parede aparece até o bloco 82 (2026-12-31, pedido do usuário)

**Hipótese muito forte, não prova; nada foi ao `patches.txt`.** `busca_chave.py fileira54` com a chave corrigida (abaixo): 400 vagas e 60 mil leituras até o 53, depois 1.000 vagas e 20 mil leituras (~50 s por bloco).

| até o bloco | nota | vivas | embaralhados do 65 em diante (2 sorteios, 500 vagas) |
|---|---|---|---|
| 53 | 106,7 | 76 | |
| 63 | 94,2 | 1.000 | |
| 65 | 100,6 | 249 | 100,6 (a partida) |
| 70 | 115,2 | 282 | 92,3 e 102,6 |
| 75 | 121,1 | 1.000 | 88,8 e 101,0 |
| 82 | 137,4 | 1.000 | |
| 88 | 140,8 | 83 | |
| 101 | 133,7 | 1.000 | |
| 111 | 123,0 | 1.000 | |

- **A chave corrigida confirma o caminho sem saber dele:** a busca feita com a tabela velha tinha posto a troca do bit 20 fora do padrão; na nova ela é suspeita. Até o 88, 78 das 79 trocas estão no estado que falha. As 1.000 vivas do bloco 111 têm
  84 trocas em comum.
- **Por que antes se perdia no 54:** o caminho certo caiu ao 170º lugar no bloco 55 e só voltou ao 1º no 64. Precisa das vagas e da chave certa: com 1.200 vagas e a tabela velha, a nota só caía.
- **Onde é firme:** do 43 ao 82. Do 83 ao 88 é provável (há manchinhas na imagem). Do 89 em diante a nota oscila e desce: perdido, e não se deve usar.
- **O que falta para ser prova:** a leitura chegar a um lugar que a confirme, como a tarja de baixo.
- **Retomada do 79 (mesmo dia, pedido do usuário): não passa do 85.** Quatro buscas dão a mesma 1ª opção em todos os blocos comparados: 1.000 vagas rasas; as 250 e depois as 150 primeiras com 200 mil leituras (até o 100, notas iguais a menos de 0,3);
  e as 30 primeiras com 2 milhões (até o 86). **Não repetir com mais força** (o que faltava era a triagem larga, de 2027-01-01, acima).
  - Embaralhando os suspeitos do 79 em diante (3 sorteios, 400 vagas), a nota do bloco 84 é 125,1, 126,9 e 127,4; a verdadeira, 138,0. O caminho é real até perto do 84.
  - A chave está certa ali: nos bytes 292 a 351 e 416 a 441 da página, o deslocamento da tabela vence com 12,9 desvios ou mais.
  - A fila não está cheia de repetidas: de 1.000 opções, 780 a 915 têm estados diferentes. Limitar quantas ficam no mesmo ponto do CABAC não muda nada, e o código disso foi desfeito.
  - Nas fileiras 49 a 53, colunas 83 a 116, a nota da certa quase nunca cai mais de 8 (1 de 10 casos: 17,8), mas em uns 9% dos blocos ela não está entre as 20 mil leituras e 400 da triagem.
- **Refeita do 53 com a lista guiada e a estampa no juiz (mesmo dia, pedido do usuário; `LABORATORIO.md` §18): o mesmo caminho, e o mesmo fim.** 1.000 vagas, 3 mil leituras.
  - As 1ªs opções dos blocos 64, 70, 79, 82, 84 e 88 são iguais às da busca anterior (79 trocas no 88). Partida e chave são as mesmas, então isso confere a lista e o juiz, não prova a hipótese.
  - **O sinal provado acaba perto do 84.** Suspeitos embaralhados do 79 em diante (2 sorteios, 300 vagas): 127,0 e 124,3 no 84, contra 139,4. Do 84 em diante (3 sorteios, 400 vagas): 134,3 a 135,0 no 87,
    contra 136,7, e no 88 129,5 a 133,4 contra 133,6. Do 88 em diante: 130,2 a 136,4 no 94, contra 135,0. **Corrige o "provável até o 88" acima:** as trocas do 85 em diante não se distinguem do acaso.
  - Com 2.500 vagas do 82 em diante a nota também cai (137,3 no 88, 132,5 no 94).
  - **Levada até o bloco 119 a pedido do usuário, sabendo que a nota cairia:** 1.000 vagas, nota 139,8 no 88, 134,2 no 100 e 116,3 no 119, com 146 trocas (77 depois do 84). A imagem sai lisa, com mancha amarela perto do 108 e escura no fim.
    **Do 85 em diante não é conserto:** com 200 vagas, a verdadeira chega ao 119 com 99,5 e duas embaralhadas do 84 em diante com 97,0 e 110,8. Lisa é o que o juiz escolhe, também quando erra.
    O caminho final passa pela 1ª opção do 88 e difere da 1ª do 84 em 7 trocas do fim do trecho (bits 2399 a 2466). As 10 melhores de cada bloco estão em `logs/hipoteses_q13/chave54_inteira.txt`.
- **Larguras:** nas fileiras 49 a 53, 20 mil leituras contêm a certa em 98 a 99% dos blocos das colunas 54 a 75, e em 88 a 90% das 44 a 53.

### A escada da chave, medida byte a byte (2026-12-31)

A posição das colunas dá saltos no 1º KB e no 2º KB de cada página (colunas puladas). Os lugares dos saltos vinham das trocas provadas, 4 a 79 por degrau, e tinham folga. Agora saem **só do que se lê**, em todas as 1.716 páginas ruins de fase segura,
consertadas ou não: no estado que falha, o valor que cai aparece menos. O deslocamento certo dá uns 15 desvios em cada byte; o melhor dos errados, 2.
- **Eram 20 degraus, são 32,** cada um de 1 byte. Erravam, entre outros, os bytes 0 a 11, 149, 169 a 171, 204 a 209 e 421 a 437. Do byte 2.048 ao fim o deslocamento é 0, conferido em amostras.
- Fases seguras: 69 → 71 linhas. Prova de fora (cabeçalhos pelo `ctts`): 96,3% → 96,6% das trocas nos suspeitos.
- As 167 caudas retiradas foram julgadas de novo com ela: nenhuma muda.
- **O que isto abriu:** a mesma medida achou as fases das 15 linhas ainda sem segurança, menos uma (2027-01-01, "A taxa de troca medida no filme todo").

### Fileira 54 do quadro 13: os 10 primeiros blocos, pela primeira vez com um caminho que se sustenta (2026-12-31, com a chave antiga)

`python tools/lab/busca_chave.py fileira54 13 --rede --fora --vagas 200 --leituras 60000 --processos 14` (~5 min). **Hipótese forte, não prova; nada foi ao `patches.txt`.**

| até o bloco | nota, suspeitos verdadeiros | vivas | nota, suspeitos embaralhados (2 sorteios) |
|---|---|---|---|
| 44 | 11,0 | 26 | 3,7 e 5,7 |
| 45 | 30,9 | 9 | -1,1 e 1,4 |
| 46 | 35,4 | 115 | -3,0 e 0,1 |
| 49 | 61,7 | 5 | parado no 46 |
| 52 | 95,5 | 9 | |
| 53 | 101,4 | 36 | |

- **Por que se acredita:** a nota sobe quase todo bloco e a fila se afunila; com os suspeitos embaralhados (mesma quantidade), ela empaca com as 200 vagas cheias. As 200 vivas do bloco 55 têm as mesmas 24 trocas até o 52. O braço, os dedos e o
  pano emendam com a fileira 53, e o juiz não vê a imagem inteira. O contorno é indício (palavras do usuário).
- **O que falta para ser prova:** nada limpo depois do trecho confirma a leitura, e 24 trocas em 164 suspeitos (15%) são menos que os 21% esperados: pode haver alguma errada. No 52, 5 trocas que só algumas vivas têm somam até 22% do peso.
- **Do 54 em diante se perde:** a nota cai uns 2 por bloco, como nos embaralhados. Refeito do 52 com 600 vagas e 200 mil leituras: o 54 dá a mesma nota (99,3), e o 55 não coube em 9 min.
- **O dano começa no meio do bloco 43,** não no 44: o 43 vai do bit -37 ao 23, contados do 246.848. As buscas de antes partiam do 44 com a posição errada por esses 23 bits, ou com o 43 fixo; a hipótese antiga (15, 32, 33, 111, 188...) não tem
  nenhuma troca em comum com esta.
- **Controles** (fileiras 49 a 53, coluna 44, 2 sorteios, 100 vagas, cortados por tempo entre 3 e 10 blocos): em 6 de 10 a certa seguia viva no fim. Na fileira 53, a 1ª acertava 12 de 13 e 14 de 14 trocas em 5 blocos. Nos
  outros 4 ela se perdeu entre o 45 e o 49: perder-se é comum.
- **A conta da largura foi pessimista aqui:** ela dava 2^19 na mediana para 12 blocos e 2^6 nos 10% melhores; bastaram 2^8. Uma conta de média não decide sozinha se vale tentar um trecho curto.

As 10 melhores de cada bloco e as buscas estão em `logs/hipoteses_q13/chave54.txt` e `chave54_*.pkl`, só na máquina.

### Quadro 13 com a chave: a busca não vai além de uns 12 blocos (2026-12-31, pedido do usuário)

Com o 2359, o 2360 e o 2361, é um dos quatro quebrados de referências inteiras: conserto nele viraria imagem. Mas o trecho ruim vai do bit 246.848 (MB 44 da fileira 54) **até o fim do quadro**: 45.376 bits, 6.999 suspeitos,
e nenhuma parte limpa depois que sirva de prova. A dúvida é de 0,128 bit por bit e o juiz de símbolos dá 0,134 nas fileiras 44 a 53: outra vez, empate.

`python tools/lab/busca_chave.py largura` (só conta, sem busca), em log2 das hipóteses vivas no fim de cada bloco, mediana e 10% melhores de 300 sorteios:

| juiz | 6 blocos | 12 | 24 | 76 (resto da fileira 54) | 500 |
|---|---|---|---|---|---|
| símbolos | 2 / 0 | 14 / 5 | 26 / 12 | 60 / 33 | 161 / 91 |
| os dois | 1 / 0 | 14 / 6 | 21 / 10 | 40 / 24 | 74 / 55 |
| 2 vezes o de símbolos | 2 / 0 | 15 / 6 | 21 / 12 | 28 / 16 | 57 / 48 |

- A busca usou de 140 a 400 vivas, 2^7 a 2^9. A conta combina com o que se viu nela: de três corridas de até 12 blocos, algumas chegam e nenhuma é garantida.
- **Um juiz melhor quase não muda os trechos curtos:** ali o que pesa é o azar de um bloco com muitas trocas.
- **Ensinar com outros quadros não ajuda o 13.** Com 36 P das ilhas boas, o ganho nas fileiras 44 a 53 **cai** de 0,134 para 0,121; só com os 12 de QP até 17 e memória curta, vai a 0,136. O vídeo ainda está clareando no 5, 7, 9 e 11,
  quase pretos, e o 13 já se ensina sozinho nas 54 fileiras boas. A mudança no medidor foi desfeita.
- **Com uma rede no lugar (2026-12-31, pedido do usuário): melhor, e ainda não cabe.** O juiz forte (`LABORATORIO.md` §18) dá 0,167 bit por bit nas fileiras 49 a 53, contra 0,128 do de símbolos nas mesmas e 0,128 de dúvida. É a
  primeira vez que passa com folga. `juiz_forte.py largura`, em log2, mediana / 10% melhores:

  | juiz | 12 blocos | 24 | 76 (resto da fileira 54) | 560 |
  |---|---|---|---|---|
  | símbolos | 27 / 8 | 42 / 16 | 68 / 33 | 362 / 280 |
  | com a rede | 19 / 6 | 22 / 10 | 33 / 19 | 148 / 128 |
  | a rede, se fosse 2 vezes melhor | 16 / 0 | 16 / 4 | 24 / 13 | 104 / 85 |

  Mesmo com o dobro o resto da fileira pede 2^24: o que pesa são poucos blocos caros, em que muita coisa nova aparece de uma vez, e cada fileira começa por eles (colunas 0 a 14). A mesma rede, ligada à busca no mesmo dia, achou um caminho nos 10 primeiros blocos (acima).
- **Não rodar para consertar o 13.** Uns 12 blocos de ~1.600, sem prova, não são conserto.

### Quadro 2359 com a chave: também não cabe (2026-12-31, pergunta do usuário)

As referências dele estão inteiras (ilha 2333–2358), então conserto viraria imagem. O dano vai do byte 19.132, na fileira 39, **até o fim do quadro**: 122.128 bits, na primeira página dos dois blocos ruins seguidos, linha
50 (fase segura, folga 5).

- **Suspeitos: 20.628** (16,9%), e ali cada um tem ~32% de chance de estar trocado: umas 6.500 trocas. A dúvida é de **0,166 bit por bit** (0,154 a 0,174 pela margem da taxa), pior que os 0,135 do resto do filme.
- **O juiz não alcança, nem com as referências boas como gabarito** (pergunta do usuário). Medido nos três B vizinhos e inteiros de mesmo QP (2355, 2356 e 2357), fileiras 39 a 59, ensinado com os outros cinco B de 2351 a 2357:

  | o que o juiz consulta | 2355 | 2356 | 2357 |
  |---|---|---|---|
  | a previsão, que já sai das referências | 0,083 | 0,082 | 0,081 |
  | mais a imagem da referência seguinte | 0,088 | 0,086 | 0,087 |
  | mais a imagem do B anterior | 0,099 | 0,091 | 0,089 |
  | mais o desenho dos blocos (bits, tipo, cbp, onde há resíduo) na referência e no B | 0,089 | 0,087 | 0,086 |
  | tudo isso | 0,094 | 0,091 | 0,092 |
  | o B logo ao lado, que o 2359 não tem | 0,109 | 0,098 | 0,099 |
  | tudo isso, com valores sorteados (controle) | -0,006 | -0,005 | -0,006 |

  - É preciso 0,166. Faltam uns 3,4 bits por bloco, e 8,7 mil até o fim do quadro.
  - **Por quê:** o arquivo só guarda o que as referências *não* dizem. A parte que elas sabem o codificador já descontou; sobra o grão e o erro da previsão. Sinais e mapa de coeficientes são quase metade dos bits, e neles o
    gabarito quase não ajuda.
  - A previsão se obteve da imagem certa menos o resíduo lido: serve para medir, não para buscar. Vetor do vizinho não entrou (os vetores são 5% dos bits). Roteiros em `logs/lab/gabarito_b/`, fora do git.
  - A 1ª conta deu 0,24 a 0,26 e era vazamento: um contexto novo usava o histórico já com o símbolo a prever. O tipo com 99,8% de ganho o denunciou (armadilha 71).
- **Não há prova:** nenhuma parte limpa depois do dano. O 2360 tem 16 mil bytes ruins (começo e fim) e o 2361, 20 mil: não são mais fáceis.
- **Não repetir** sem reler a memória ou um juiz muito melhor em B.

### Retomar a leitura no trecho limpo: reprovado no 2333 (2026-12-23)

**A ideia:** no 2304 o dano acaba no byte 2.088 do NAL e há 122 KB limpos depois. Em vez de
consertar os bits, descobrir o estado do CABAC logo depois do dano e ler dali. Testado no
2333, que é íntegro, sem usar o que veio antes.

**1. Só a posição e o motor escondidos: funciona.** Com os contextos, o MB e os vizinhos
certos, todas as 97.665 combinações de intervalo e deslocamento em 49 posições de bit (4,8
milhões, 34 a 74 s) em três pontos do quadro. A certa chega ao fim nos três, com 47 a 510
outras quase iguais a ela (a no máximo 1 bit). Intervalo errado por pouco se reencontra com
o certo.

**2. Contextos estimados: não funciona.** Com posição, motor e vizinhos certos, 40 pontos
por IDR; macrobloco certo é o de sintaxe e pixels iguais.

| contextos | difere do certo, dos 195 / 166 em uso | MBs certos, mediana (2333 / 3397) | chegam ao fim |
|---|---|---|---|
| certos | 0 | todos | 40 / 40 |
| certos, 1 deles errado por 1 estado | 1 | 3 / 4 | 5 / 1 |
| certos, 3 errados por 1 estado | 3 | 0 / 1 | 0 / 0 |
| do mesmo quadro, 1 MB antes | 37 / 34 | 0 / 0 | 0 / 0 |
| do mesmo quadro, 100 MBs antes | 178 / 149 | 0 / 0 | 0 / 0 |
| de outro IDR, no mesmo MB | 189 / 159 | 0 / 0 | 0 / 0 |
| certos, mas vizinhos de cima e da esquerda zerados | 0 | 0 / 0 | 0 / 0 |

Errar três contextos por um estado já derruba a leitura, e a melhor estimativa disponível
erra mais de 150. **Não repetir** com contextos estimados nem com mais velocidade. Só reabrir
com um modo de saber os contextos exatos.

## O áudio (2026-12-23)

Tem documento próprio: [`AUDIO.md`](AUDIO.md). Busca de bits no áudio está encerrada; os
caminhos testados estão na seção 6 dele.

## Levantamento: onde a busca de 1–2 bits ainda tem chance (2026-12-23)

Medido com o `mapa` sobre o `patches.txt` de 6.608 linhas. Pergunta: que quadro
quebrado, se consertado, dá imagem certa?

- **Com toda a cadeia de referência íntegra há só quatro:** 13, 2359, 2360 e
  2361 (`alvos_borda.py`, igual a 2026-12-04). O 13 está em zona densa.
- **Consertar só o IDR não basta em 123 dos 124 GOPs de IDR quebrado:** o
  primeiro P também está quebrado, e nenhum quadro além do IDR sairia.
- **A exceção é o GOP 2304:** o IDR para no MB 1.320, e os outros 28 quadros
  leem os 8.160 MBs. É vizinho da ilha 2333–2361.

### 2360 e 2361: 2 bits, nenhum fecha

O 2360 para no MB 959, com o erro até o byte 24; o 2361 para no MB 989, com o
erro entre os bytes 19 e ~76.

| | 1 bit, bytes 5–2.000 | 2 bits, `busca_2bits.py` |
|---|---|---|
| 2360 | melhor MB 1.092 | 1º em 8–28, 91.064 pares, melhor MB 1.506 |
| 2361 | melhor MB 1.203 | 1º em 19–82, 499.136 pares, melhor MB 1.750 |

Nenhum chega aos 8.160. O 2360 já tem 4 bits corrigidos nos 15 primeiros bytes:
o começo dele é zona densa, com mais de dois erros. **Não repetir** nessas
faixas. Nada entra no `patches.txt`.

### IDR 1773: continuar a cena bloco a bloco, como no quadro 13 (2026-12-30, pergunta do usuário)

Faltam o fim da fileira 57 (colunas 100 a 119), a 58 e a 59. Medido nas fileiras 50 a 56 do próprio 1773, que são certas:

| colunas | bits por MB |
|---|---|
| 0 a 96 (parede e escova, liso) | 8 a 32 |
| 97 a 119 (moldura diagonal e canto escuro) | 126 a 156 |

- **A parte lisa é mais fácil que a do quadro 13.** 672 MBs das colunas 2 a 97 com erros a 3,5% plantados, até 3 trocas (2 acima de 50 bits), nota só pela
  continuidade com os vizinhos e o preço por troca: a certa sai em 1º em 63% e entre as 60 em 93%. Por erros no MB, entre as 60: 1 erro 98%, 2 erros 71%, 3 erros 0 de 8.
  O peso da nota foi escolhido nos mesmos casos, então é otimista; e mede um MB só, com tudo antes dele certo.
- **O muro vem antes dela.** O dano começa na coluna 100 da 57, e o CABAC só chega à 58 passando pelos 20 MBs da direita: ~3.000 bits e ~106 erros, com
  uns 10 MBs acima de 3 erros. A chance de nenhum passar é ~10^-18. O fim da 58 repete o muro antes da 59.
- **Pular o muro** exige a posição, o motor e os contextos do CABAC no começo da 58: já tentado ("Retomar a leitura").
- **A tarja** é conteúdo conhecido, mas só se compara com o arquivo sabendo o estado do CABAC na entrada dela; pelo fim, só 1 bit saiu provado.
- Roteiros em `logs/lab/perf/` (`fim1773.c`, `fim_le.py`). Nada entra no `patches.txt`.

### IDR 1773: os bits mais prováveis até a tarja (2026-12-30, pedido do usuário)

A busca guiada do `guia_idr.c`, sem limite de 3 trocas por bloco, com a continuação do `reconstroi_faixa.py` (só o que está acima) como guia.

- **A imagem fecha:** do MB 6.940 ao 7.199 ela segue o guia, a 0,2 nível na parte lisa e 2,4 na moldura, com manchas de cor na moldura.
- **Os bits não são os certos.** Três conferências:
  - Controle nas colunas 0 a 96 da fileira 57, que são certas, com 3,5% plantados (3 sorteios, 3 tolerâncias, 200 ramos): 28 das 820 trocas eleitas eram
    verdadeiras, 3,4%. É o acaso (3,5%).
  - A nota do caminho verdadeiro perde da do eleito nas 9 corridas (-3.409 contra -2.023 no B1, tolerância 3). Mais ramos não resolve: o juiz prefere o falso.
  - No 1773 a fileira 60 deveria começar entre os bits 273.256 e 273.400 do RBSP (77 a 95 bytes do fim). Os dois caminhos chegam nela em 270.884 e 271.865,
    170 a 315 bytes cedo, com 6,5% e 9,3% de trocas, contra ~3,5% do dano. Dali em diante a tarja não casa.
- Com trocas livres, a busca força o arquivo a desenhar o guia. O resultado é o guia redesenhado, não informação nova. **Não repetir** com mais ramos nem outra
  tolerância; é o mesmo limite do teste do 2304 no 2333.
- Roteiros e trocas em `logs/lab/prov1773/`. Nada entra no `patches.txt`.

### IDR 2304: zona densa no começo, sem conserto por busca

- **Conserto guiado por imagem: reprovado em 2026-12-23**, no teste com o IDR
  íntegro 2333, antes de chegar ao 2304. **Não repetir**; números e condição
  para reabrir no `INVESTIGACOES.md`. Nada entra no `patches.txt`.

- 21 bits já corrigidos entre os bytes 15 e 80 (a tarja de cima, conteúdo
  conhecido): ~3,5% dos bits. A imagem é lixo desde a primeira fileira de cena,
  e não há gabarito dali em diante. Até onde a zona vai não se sabe; a tarja de
  baixo bate com o arquivo.
- **Sonda de reconstrução, não reparo** (`logs/sonda_2304`, fora do git): com a
  imagem do IDR 2333 em I_PCM no lugar do 2304 (`idr_pcm.py`), os 29 quadros
  saem com zero erro do ffmpeg e as tarjas em 16,0. **Corrigido em 2026-12-31:** o
  2333 é de outra cena (corte no 2325); os fantasmas eram ela, não movimento.
- O 1773 parou aqui porque a cadeia de P dele é quebrada; a do 2304 é inteira.
  O passo que falta é o do plano 3 nunca feito: a propagação inversa, desfazendo
  o movimento e o resíduo a partir do 2333 para estimar o IDR 2304. Encerrado em
  2026-12-31: o corte impede ("IDR 2304 com a chave").

### Os 124 IDRs quebrados: 1 bit encerrado, e quanto custam 2 (2026-12-23)

`tools/lab/idr_pares.c`, o leitor de slice I do `guia_idr.c` retomando do estado
salvo no começo de cada MB. O juiz é só a sintaxe: ler os 8.160 MBs com o QP
do slice e acabar no fim dos dados.

**Controle:** os 7 IDRs íntegros leem os 8.160 MBs. No 2333 com dois bits
plantados a 100 bytes um do outro, 100 primeiros bits deram 291.742 pares, e só o
plantado fecha. A leitura morreu ~970 bytes depois do 1º erro.

**1 bit, do começo do slice até onde a leitura morre:** 12.654.473 trocas nos
124, em cerca de 3 min. **Nenhuma fecha**, e nenhuma passa do MB 7.175 (no 1773,
que morre no 6.950). O maior ganho é de 360 MBs (3097). **Não repetir 1 bit em
IDR**, com os cabeçalhos de hoje.

**2 bits: feito só no 1773 (abaixo); nos outros, estimado.** 1º bit na janela antes
de onde a leitura morre, 2º dali até onde aquele caminho morre. Com a âncora do
brilho (`IDRS.md` §10c):

| 1º bit nos últimos | quanto cobre, sem → com o brilho | pares nos 124, sem → com | tempo com 12 threads, sem → com |
|---|---|---|---|
| 1.000 bytes | 78% → **95%** | 3,1 → 2,3 × 10⁹ | ~8 h → **~5 h** |
| 2.000 bytes | 96% → 100% | 6,3 → 4,8 × 10⁹ | ~18 h → ~10 h |

"Quanto cobre" é a fração de 600 pares plantados em 5 IDRs íntegros (2º bit até
200 bytes depois do 1º) em que o 1º erro cai na janela.

**Para rodar:** `python tools/buscas/pares_idr.py logs/pares_idr` (1.000 bytes, os
300 mais perto da parada de todos os IDRs primeiro). Salva a cada bloco de
segundos e retoma com o mesmo comando; `--resumo` mostra o que já foi feito.

**A posição da tarja** não é ideia nova: é o juiz do 1773 de 2026-10-01
(`CORTE_ALVO` + `sincronia_tarja.py`), agora no leitor rápido e para todo IDR. A
fileira 60 começa 60 a 77 bytes antes do fim nos 6 íntegros com cena. Par que a
põe entre 52 e 86 bytes e lê tarja por 15 MBs ou mais sai como TARJA, mesmo sem
fechar: serve a IDR com mais dano no fim.

**Controles:** no 2333 só o par plantado fecha (3,8 milhões de pares), e a retomada
dá os mesmos blocos. No 3368 com dois erros na cena e três na cauda, só o plantado
sai como TARJA (1,6 milhão).

**Limites:** as trocas são no RBSP, sem os bytes `03` de escape. Cabeçalho errado
invalida o resultado do quadro (o 3290 tem dois QPs empatados). O IDR 0 mostra
que um slice pode acabar bem antes do fim do NAL (bit 2.418 de 12.456); no
1 bit isso não esconde nada, porque nenhum chegou aos 8.160.

**IDR 1773, 2 bits: nenhum.** 1º bit nos últimos 2.000 bytes, 2º até onde cada
caminho morre (o 2º distante, que em outubro ficou de fora por ~5,5 h): 17,5
milhões de pares em cerca de 1 min, **0 fecham e 0 chegam à tarja**. Que nenhum
fecharia já se sabia, porque o fim dele tem dano provado além da frente; o que
responde é o zero na tarja. Sem a regra do brilho, 6 de 6,1 milhões pareciam
chegar; em 3 deles a imagem é lixo (riscos e blocos na parede, fileiras 58–60).
**A frente do 1773 não são 2 bits. Não repetir.**

**Dano denso: velocidade não resolve.** A ~3,5%, 300 bytes têm ~80 bits errados,
e cada erro a mais multiplica a busca por milhares. Um ganho de dezenas de vezes
não paga um bit extra.

**O leitor rápido em P e B** (2359, 21, 23 e os outros): feito no mesmo dia, abaixo.

### Os 2.265 P e B quebrados: 1 e 2 trocas, e o 2359 com 3 (2026-12-23)

`tools/lab/leitor_pb.c`, o leitor rápido agora para P e B, só a sintaxe: no CABAC
o que se lê não depende da imagem nem da referência. Lê inteiros os 982 quadros
P e B que o FFmpeg lê; em 980 o bit de parada está no lugar (o 3444 tem
enchimento depois do fim, o 1295 tem erro no fim).

**Hábitos do codificador, 0 exceções nesses 982 quadros:** `mb_qp_delta` sempre 0;
bloco marcado com dados no CBP nunca vem vazio (4,38 milhões de casos, entre luma e
croma); direto sem resíduo é sempre escrito pulado (984 mil); em 8x8, nunca
sub-bloco menor nem direto. Só o lixo quebra essas regras. No 2359, o lixo passa a
viver ~235 bits em vez de ~1.540, e a leitura morre no byte ~19.160, onde o ritmo
já punha o erro (~19.150).

**Regras de vetor nos P: certas, e sem ganho.** Em P dá para calcular o vetor de cada
bloco só com o slice; os 389.396 de dois GOPs são iguais aos do FFmpeg. O
codificador tem dois limites, que batem exatos em vários quadros: vetor até 144
pixels e bloco até 32 pixels fora da imagem (valem também em 4,9 milhões de vetores
de B). Estão no leitor, mas o lixo raramente passa deles: em 660 erros plantados em
P a leitura para em 510 bits na mediana, contra 526, e o tempo da busca fica igual
(28,7 contra 28,4 s em 6 quadros). O lixo vive mais bits nos P porque cada MB gasta
mais: ~80 bits, contra ~33 nos B do mesmo GOP. **Testadas e descartadas:**
- 16x16 com o vetor do pulado e sem resíduo devia ser pulado: 6 exceções em 43.643
  (cinco no 3336, com o vetor no limite; uma no 3417, sem explicação). Ganharia 1%;
- bloco com um ±1 solitário jogado fora: o codificador não faz isso, há milhares;
- duas partições com o mesmo vetor: ele escreve (284 em 18.091).

**Controles, erros plantados em quadros íntegros:** 10 de 10 com dois erros e 4 de 4
com três, só a combinação plantada fecha. Um 11º caso de dois erros teve empate:
fechou também um par com o 2º bit 8 posições antes. Fechar com duas trocas aponta
o lugar; o bit exato pode empatar.

| busca | tentativas | resultado |
|---|---|---|
| 1 troca, do começo à parada, todos | 116,7 milhões | **só o 336**, com `11948030 2` |
| 2 trocas, 1ª nos últimos 3.000 bits, todos | 1,29 bilhão em 21 min | **só o 336** |
| 2359, 2 trocas, 1ª em qualquer lugar | 48,3 milhões em 22 s | nenhuma; melhor MB 5.335 |
| 2359, 3 trocas, 1ª nos últimos 3.000 bits | 217,4 milhões em 100 s | nenhuma; melhor MB 5.877 |
| 21 e 23, 2 trocas, 1ª nos últimos 8.000 bits | 11,6 milhões em 17 s | nenhuma |

- **336:** entrou no `patches.txt`, aprovado pelo usuário (`data/lotes/patches_fecho.txt`).
  Das 322 soluções de até duas trocas, 321 têm esse bit (ele com outro que não
  descarrila a leitura); a outra é `11948031 7` + `11948031 5`.
- **Quanto a janela de 3.000 bits cobre:** com um erro plantado em 1.200 lugares do
  GOP 2333, ele está nela em 99,5% dos casos em B e em 91% em P (mediana 154 e 643
  bits). O GOP 2333 é de cena; outros QPs não foram medidos.
- **2359:** ou são quatro erros ou mais, ou o primeiro está antes da janela, ou uma
  regra não vale nele. Três trocas no quadro todo: ~1,1 × 10¹⁰, ~1h30, não feito.
- **Não repetir:** 1 troca em P e B; 2 trocas com a 1ª nessa janela. Vale enquanto o
  cabeçalho e os patches do quadro forem os de hoje.
- **Fora da busca:** 67 NALs com cabeçalho inválido, e o 1295, que conta como inteiro.
- **Cabeçalho válido com valor errado, como única causa: não.** 979 dos 2.265 morrem
  antes de ler 600 bits. Nos 1.071 que morrem antes de 3.000, o corpo foi lido com
  todo QP (0–51), todo `cabac_init_idc` e n0/n1 de 1 a 3, mudando até dois dos três
  de cada vez: **nenhum fecha**. Controle: 4 de 4 íntegros com o QP trocado são
  achados. Não exclui cabeçalho errado somado a erro no corpo.

**Para rodar:** `python tools/buscas/pares_pb.py logs/pares_pb` (salva e retoma;
`--janela` maior só faz os blocos que faltam).

**765 e 2792, até 4 trocas no trecho ruim: nenhuma fecha (2026-12-26).** São B em que o bloco ruim só pega o começo
(até o byte 51 do NAL) e o resto está limpo: a combinação certa se provaria sozinha, lendo até o fim, mesmo que cada
troca do caminho fizesse o quadro recuar. A tarja de cima acaba no bit ~93 do RBSP e o trecho ruim no 400: sobram ~307
bits, com uns 11 erros esperados a 3,5%.

| quadro | 3 trocas | 4 trocas | tempo | melhor MB |
|---|---|---|---|---|
| 765 | 544.637 | 45,5 milhões | 38 s | 1.880 |
| 2792 | 233.513 | 21,6 milhões | 30 s | 1.578 |

- **Controle:** em 4 de 4 B íntegros com 3 ou 4 erros plantados num trecho igual, só a combinação plantada fecha.
- **A chance era pequena:** 4 erros ou menos em 307 bits é ~2% a 3,5% de dano, e ~26% a 2% de dano.
- **Reaberta com a chave em 2026-12-31:** o 2792 fecha com 8 trocas ("765 e 2792 com a chave").
- **Com 5 trocas** seriam ~5 bilhões de tentativas nos dois, uns 40 min. Não foi feito: nenhum dos dois daria imagem,
  porque a cadeia deles está quebrada. **Não repetir até 4.**
- **Para rodar:** `ZONA=400 ./leitor_pb.exe busca <rbsp> 56 <qp> 1 0 <n0> <n1> 4 0 0`, com o rbsp do `guia_pb.py lista`.

**765 e 2792, busca em feixe pelo trecho ruim com a prova no trecho limpo: reprovada no controle, não rodada neles (2026-12-29).** A
ideia: andar de 8 em 8 bits do fim da tarja ao bit 400, até 3 trocas por passo, guardar as melhores pela sintaxe e pelo número de
trocas, e ler o trecho limpo com cada sobrevivente. Erros plantados em B íntegros das ilhas:

| erros | hipóteses vivas | resultado |
|---|---|---|
| 1% (1 a 4 erros) | 20 mil, sem a sintaxe | achou 3 de 5; perdeu uma com 2 erros e a de 4 |
| 3,5% (5 a 15 erros) | 100 mil, sem a sintaxe | 0 de 6: a certa se perde entre os bits 40 e 152 dos ~307 |
| 3,5% | 20 mil, com a sintaxe | 0 de 14: entre os bits 32 e 168 |

- **A sintaxe não serve de guia ali:** ajustada na cópia (1.407 B, 214 mil MBs), a evidência por bit no filme sai -0,007 e -0,002; ajustada num grupo
  de GOPs do filme e medida no outro, também negativa. Sem guia, o feixe vira a busca por número de trocas.
- **O tamanho da conta:** em 307 bits a 3,5%, até 5 erros é 4% de chance (2 × 10¹⁰ combinações); até 8, 25% (2 × 10¹⁵).
- **Ler até o fim não aponta uma combinação só:** com 1 ou 2 erros plantados, 36 a 39 das 20 mil sobreviventes fecham. São a certa e outras com
  trocas a mais que não descarrilam a leitura. Os controles de 2026-12-26 só tinham testado o número exato de trocas.
- **Não repetir** sem uma pista nova que valha uns 0,2 bit por bit. Roteiros em `logs/lab/guiada/`.

**Os 17 quebrados sem nenhum byte em bloco ruim do mapa: até 3 trocas, nenhum fecha (2026-12-28).** São B: 628, 629,
641, 915, 934, 1083, 1084, 1305, 1354, 1361, 1636, 2027, 2393, 2521, 2632, 2676 e 3268. Todas as combinações de 3 trocas
até o bit 600 do RBSP: 344 mil a 9,5 milhões por quadro, 0,5 a 3 s cada; melhor MB entre 1.247 e 1.705 (4.648 no 2393).

- **O mapa marca zero, mas o dano ali não é pouco:** 16 dos 17 morrem entre os bits 97 e 1.129, e o 2393 no 36.958. No
  começo, onde o conteúdo é conhecido (cabeçalho e tarja, ~120 bits por quadro), já há 25 trocas em ~2.000
  bits, 1,2%. São blocos ruins fora do padrão de 48 KB, do mesmo tipo das exceções já registradas.
- **Tamanho dessas zonas: não medido.** Só no 1084 há quadro inteiro no mesmo bloco de 16 KB, a 4,6 KB da morte.
- **Todos em GOP de IDR quebrado:** mesmo fechando, não dariam imagem limpa.
- **4 trocas não foi feito:** 3268, 2521 e 2676 começaram e foram cortados aos 55 s, sem terminar.
- **Outros 10 com pouco dano o têm no fim** (60, 363, 942, 1010, 1242, 1836, 2214, 2580, 2726 e 3013): 70 a 244 bytes, e
  a leitura chega ao MB 7.092 ou além, na última fileira de cena ou na tarja de baixo.
- **Para rodar:** `ZONA=600 ./leitor_pb.exe busca <rbsp> 56 <qp> 1 0 <n0> <n1> 3 0 0`. **Não repetir até 3.**

**IDRs 2304, 3184, 3278 e 2786, 2 trocas do começo até a parada: nenhuma fecha**
(127.496, 88.982, 99.521 e 149.941 pares). Os quatro morrem no MB 960, o primeiro da
cena. No 2304 a tarja está certa e o primeiro erro que resta está entre os bits 633 e
850 do RBSP. O `mapa` dá MB 1.320 porque o FFmpeg demora mais a notar.

**Nos IDRs a regra do bloco vazio também vale**, e está no `idr_pares.c` (`HABITO=0`
desliga). Os 7 íntegros seguem inteiros; de 245 erros plantados em 5 deles, a leitura
nunca para antes do erro e para em 67 bytes na mediana (eram 221); os últimos 700 bytes
cobrem 99% (eram 87%). Em 6 de 6 IDRs com dois erros plantados, só o par certo sai. Em
11 quebrados, os pares caem de 218 para 77 milhões; o ritmo nos íntegros, com a máquina
livre, foi de 500 a 830 mil pares/s. Os 124 com 1.000 bytes: ~2 h medidas com a máquina
ocupada, menos com ela livre. **A busca nos 124 não foi feita:** começou e o usuário
pediu para parar; o pouco que rodou está salvo em `logs/pares_idr`.

## Frame 13 — rejulgado pelo juiz de ritmo: sem medida (2026-12-04)

As duas listas do registro anterior (790 candidatos no travamento, 1.363 no
início da fileira 54) foram rejulgadas no `borda` com o ritmo. Todos ficam
**sem irmão**, e o veredito não muda: `184470 4` continua MELHOR com 15
contra 14, e não é candidato a lote. Os irmãos íntegros do mesmo tipo no GOP
0 são os P 1–11, de 0,9 a 3 KB (o começo do fade), contra 36,5 KB do 13. Nas
960 MBs antes do bit, nenhum gasta os 0,5 B/MB que o juiz exige, e assim não
há irmão que sirva de régua. O ritmo não ajuda na zona densa do GOP 0.

## O começo do cabeçalho de todo P e B, pelo `ctts` (2026-12-30, aprovado pelo usuário)

O `sdtp` (byte 1.228 + quadro, 0 = outro quadro depende dele, 8 = ninguém) desmentia 12 cabeçalhos. Conferindo o filme
inteiro pelo `ctts`, que está em bytes limpos, eram 116 quadros com 221 bits errados entre os 31 primeiros do NAL.

| controle | resultado |
|---|---|
| P e B que se leem inteiros, contra o previsto | 981 de 981 |
| `sdtp` contra `ctts`, na parte limpa da tabela | 577 de 577 (na danificada, 2.817 de 2.868) |
| arquivo cru, cabeçalho em bytes limpos | 2.202 de 2.211; os outros 9 diferem em 1 ou 2 bits (641, 915, 934, 1083, 1084, 1355, 1446, 2485 e 2692), blocos ruins fora do padrão |
| arquivo cru, cabeçalho em bytes ruins | 3,30% dos bits trocados, a taxa do dano |

- **Saíram 20 linhas nossas:** 10 determinísticas do `slice_type` (436, 1319, 1498, 1609, 1613, 1615, 1628, 1817, 2691 e
  3223) e 10 do lote dos irmãos (1259, 1266, 1598, 1613, 2388, 2402 com 3, 2438 e 2675). **Entraram 203.** Nenhuma repete ou
  desfaz linha existente, lote, proposta ou retirada.
- **Fora dos 31 bits só o 1613:** a `53276505 5` fora posta supondo P; o irmão 1614 aponta o bit 6, com o segundo irmão a 9
  trocas ou mais. É prova mais fraca que a das outras.
- **`mapa`:** 22 andam, entre eles o 838 e o 839 até o fim. Recuam 359 (110 → 87), 1319 (118 → sem imagem), 1613 (212 → 150),
  2415 (22 → 1), 2434 (1.174 → 0) e 3158 (969 → 961), todos já quebrados: o tipo certo expõe o dano no resto do
  cabeçalho ou no corpo. Deixar os seis de fora tira a imagem do 3159, que depende do 3158.
- **O resto do cabeçalho (n0, n1, QP) não sai dos irmãos.** Com 3,3% de erros plantados em 962 quadros inteiros, 20 vezes
  cada: o valor certo nem está entre os irmãos em 55 dos 962, e num B com o melhor irmão a 0 trocas e folga 1 o palpite
  erra em 179 de 4.319. **Não repetir** sem outra testemunha.
- **Nenhuma imagem boa nova.** `serie` 165, saída idêntica byte a byte; nenhuma sequência proibida criada.
