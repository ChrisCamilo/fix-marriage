# Resultados medidos

## Estado de hoje — 2027-01-01 (último lote no `patches.txt`)

| | |
|---|---|
| `patches.txt` | **10.673** linhas (composição na tabela da seção 2 do `README.md`) |
| quadros bons de verdade | **168** de 3.445 — as três ilhas 0–12, 2333–2361 e 3319–3444: **5,61 s** de 114,95 s, em 3 trechos |
| `serie 0 3444` (`TARJA=1`) | **165** — os 168 menos 2359, 2360 e 2361 (slice encerrado cedo, a ocultação copia de vizinhos bons) |
| IDRs bons | **7** de 131 verdadeiros (0, 2333, 3319, 3348, 3368, 3397, 3426), todos já bons sem patch; dos 124 quebrados, 72 acabam o slice cedo sem erro de MB (armadilha 59), 48 têm erro de MB e 4 não têm imagem (medido em 2026-12-03, `IDRS.md` §8; a conta antiga de 2026-09-17, com o 1683, era anterior à armadilha 59) |
| `verify` com `BASE_N=1338` | **0 válidos, 11 falsos** explicados (`AGENTS.md` §3), **9.324** pulados |
| vídeo assistível (`serie` + `remontar.py`, 2026-12-03) | **168** quadros: 165 decodificados + 3 sintetizados (2359–2361, média dos vizinhos; `data/reconstrucao/remontados.txt`) |

**Consertado por reparo, de 2026-09-30 a 2026-10-01** (GOP 29, GOP 58, irmãos
de GOP, P 137, fim do 1773): **bits, nenhum quadro bom novo.** Os GOPs 29 e 58
seguem com o IDR quebrado; os irmãos fazem 305 quadros andarem no `mapa` (102
passam a ter imagem) e o 137 mais um, mas a imagem continua sobre dano; o fim do
1773 não muda imagem. **Já eram bons antes:** os 168. A amostra reconstruída do
1773 (2026-10-02, plano 3) não entrou no vídeo.

## 2026-09-29 a 2026-10-01: os B 10 e 12 pelos gêmeos e os lotes seguintes

| | antes | depois |
|---|---|---|
| `patches.txt` | 4.937 linhas | **5.341** (−2: as linhas 1.826 e 1.828, escape `03` → `02`; +406: `data/lotes/patches_gemeos.txt`); depois **5.348** (+7 escapes) |
| `serie 0 3444` (`TARJA=1`) | 165 | **165** — os mesmos quadros |
| `mapa` / `panorama` | — | idênticos |
| `verify` com `BASE_N=1338` | 0 válidos, 12 falsos, 3.587 pulados | 0 válidos, **11** falsos, **3.992** pulados |
| JM no GOP 0 | parava no frame 10 | decodifica do 0 ao 12 **sem erro nem aviso** |
| escapes restaurados (mesmo dia, 7 linhas) | `mapa` 993 inteiros | **987** — os 6 que eram o NAL cortado (59, 263, 407, 1610, 1638, 2459) passam a parar no dano real; `serie` 165 igual; `verify` 0 / 11 / **3.999** |
| nível B da cabeça + 51 escapes (mesmo dia, 376 linhas) | 5.348 linhas; parados na tarja de cima 605 | **5.724**; **484** — mudam 173 quadros, 168 para a frente e 5 recuam (escapes em cabeça onde o corte dava avanço falso); inteiros 987 igual; `serie` 165 igual; `verify` 0 / 11 / **4.375**; sequências proibidas 64 → **11** (as deixadas de fora de propósito) |
| cabeçalhos do 14 e do 15 (mesmo dia, 6 linhas) | 5.724 linhas | **5.730**; `mapa` muda só no 14 (sem imagem → MB 896) e no 15 (sem imagem → MB 1); `serie` 165 igual; `verify` 0 / 11 / **4.381** |
| tarja de cima do 15, MB 0 pela física (mesmo dia, 48 linhas) | 5.730 linhas | **5.778**; `mapa` muda só no 15 (MB 1 → 965); `serie` 165 igual; `verify` 0 / 11 / **4.429** |
| QP e tarja de cima do 17 e do 19 (mesmo dia, 129 linhas) | 5.778 linhas | **5.907**; `mapa` muda só no 17 (9 → 1.151) e no 19 (1 → 1.080); `serie` 165 igual; `verify` 0 / 11 / **4.558** |
| cabeçalhos e tarja de cima do GOP 29 (2026-09-30, 22 linhas) | 5.907 linhas | **5.929**; `mapa`: dez quadros do GOP 29 andam (30, 35, 37, 47, 48, 49, 54, 55, 57; o 47 só na saída), o 437 e o 438 (quebrados) deixam de sair; `serie` igual; `verify` 0 / 11 / **4.580** |
| cabeçalhos e tarja de cima do GOP 58 (mesmo dia, +27 −1 linhas) | 5.929 linhas | **5.955**; saiu a `2993169 2` (determinística errada do 63); `mapa`: oito quadros do GOP 58 andam (62, 63, 72, 74, 76, 79, 80, 84), nada muda fora dele; `serie` igual; `verify` 0 / 11 / **4.606** |
| o que os irmãos de GOP provam, filme inteiro (2026-10-01, +675 −25 linhas) | 5.955 linhas | **6.605**; `mapa`: 305 quadros andam (186 passam a tarja, 102 ganham imagem), nenhum recua; `serie` 165 igual; `verify` 0 / 11 / **5.256** |
| a tarja do P 137 (mesmo dia, 2 linhas) | 6.605 linhas | **6.607**; `mapa`: só o 137 (97 → 970); `serie` igual; `verify` 0 / 11 / **5.258** |
| o fim do IDR 1773 (mesmo dia, 1 linha) | 6.607 linhas | **6.608**; `mapa` idêntico; `serie` igual; `verify` 0 / 11 / **5.259** |
| o 336 lido até o fim (2026-12-23, 1 linha) | 6.608 linhas | **6.609**; `mapa`: só o 336 (1.033 → 8.160), inteiros 987 → **988**; `serie` 165 igual; `verify` 0 / 11 / **5.260**. Conserta bits, nenhum quadro bom novo: a cadeia dele está quebrada |
| o fim do 1295 (mesmo dia, 2 linhas) | 6.609 linhas | **6.611**; `mapa` idêntico; `serie` 165 igual; `verify` 0 / 11 / **5.262**. Conserta bits depois do fim dos dados: a imagem não muda |
| os cabeçalhos do 2777, 3207, 3208 e 3213 (mesmo dia, +11 −6 linhas) | 6.611 linhas | **6.616**; `mapa`: só o 3207 (100 → 855) e o 2777 (350 → 394), inteiros 988 igual; `serie` 165, saída idêntica; `verify` 0 / 11 / **5.267**. Conserta bits de cabeçalho: nenhum quadro bom novo, os corpos seguem quebrados |
| o som do `reparado.mp4` (mesmo dia, sem mudar o `patches.txt`) | o ffmpeg parava em 64 quadros de áudio | **5.389 quadros sem erro: 76,2 s com som** (já estavam intactos no arquivo; o `build` os cortava errado) e 38,8 s calados em 163 buracos, o maior de 0,77 s |
| os pacotes de áudio na borda do dano (mesmo dia) | 76,2 s com som, 38,8 s calados | **+1,3 s em parte** (63 pacotes, dos graves para os agudos) e 37,4 s calados. Reconstrução com dado do arquivo; nenhum quadro exato mudou |
| as tabelas do áudio (2026-12-30, 3.980 linhas) | 6.616 linhas | **10.596**; `mapa` idêntico; `serie` 165 igual; `verify` 0 / 11 / **9.247**; `reparado.mp4` idêntico byte a byte. Conserta bits das tabelas `stsc` e `stsz`: som e imagem não mudam |
| o começo do cabeçalho de 116 P e B pelo `ctts` (mesmo dia, +203 −20 linhas) | 10.596 linhas | **10.779**; `mapa`: 22 andam (21 que não tinham imagem passam a sair, o 838 e o 839 até o fim), 6 já quebrados recuam (359, 1319, 1613, 2415, 2434 e 3158); inteiros 988 → **990**; `serie` 165, saída idêntica; `verify` 0 / 11 / **9.430**. Conserta bits de cabeçalho: nenhum quadro bom novo |
| o 2792 lido até o fim (2026-12-31, 8 linhas) | 10.779 linhas | **10.787**; `mapa`: só o 2792 (965 → 8.160), inteiros 990 → **991**; `serie` 165 igual; `verify` 0 / 11 / **9.438**. Conserta bits, nenhum quadro bom novo: a cadeia dele está quebrada |
| saída de 167 trocas falsas das caudas de P/B (mesmo dia, −167 linhas) | 10.787 linhas | **10.620**; `mapa` e `serie` (165) idênticos; `verify` 0 / 11 / **9.271**. Não muda imagem: tira consertos errados nossos em 102 quadros que quebram antes da tarja |
| o resto do cabeçalho de 28 P e B pela chave da memória (2027-01-01, 53 linhas) | 10.620 linhas | **10.673**; `mapa`: 11 avançam (324, 781, 1109, 2951 e 3136 não tinham imagem e passam a sair), 10 não mudam, 7 já quebrados recuam (295, 353, 657, 1100, 1340, 1708 e 1946: eram lidos com o QP errado); inteiros 991 igual; `serie` 165, os mesmos quadros; `verify` 0 / 11 / **9.324**. Conserta bits de cabeçalho: nenhum quadro bom novo |

**Consertado por reparo: 2 quadros, o 10 e o 12** — que já contavam como bons,
mas por interpolação: o NAL cortado num `00 00 02` fazia os dois serem lidos
como todo pulados (armadilha 62). Agora a imagem (36 e 41, tarjas 16) vem dos
dados; a contagem não muda. **Já eram bons antes:** os outros 163.

## Estado de 2026-09-28: o frame 11 e a tarja de cima

**Depois do lote da cabeça (mesmo dia, `data/lotes/patches_cabeca.txt`):**

| | antes | depois |
|---|---|---|
| `patches.txt` | 3.994 linhas | **4.937** (+943 da tarja de cima: níveis A e I) |
| `serie 0 3444` (`TARJA=1`) | 165 | **165** — os mesmos quadros |
| `mapa`: sem imagem / inteiros / param na tarja de cima | 159 / 990 / 789 | 159 / **993** / **602** — mudam só os 232 do lote, todos para a frente (184 passam da tarja, 45 avançam, e 3 "inteiros" que eram o NAL cortado — revisto em 2026-09-29), +207.583 MBs |
| `verify` com `BASE_N=1338` | 0 válidos, 12 falsos, 2.644 pulados | 0 válidos, 12 falsos, **3.587** pulados |

**Consertado por reparo: bits, não imagem** — a cabeça de 232 quadros (197 P/B
e 35 IDRs) sai provada, mas nenhum quadro novo fica bom: o dano segue no meio
(ver `docs/CENSO_CABECA.md`). Os 165 bons seguem iguais.

### O frame 11

**Quadros bons de verdade: 168** de 3.445 — as três ilhas (0–12, 2333–2361,
3319–3444), agora contínua no GOP 0 do 0 ao 12. O `serie 0 3444` com `TARJA=1`
dá **165** (eram 163): os 168 menos 2359, 2360 e 2361, de slice encerrado cedo.

| | antes | depois |
|---|---|---|
| `patches.txt` | 3.121 linhas | **3.994** (+873 do frame 11, `data/lotes/patches_f11.txt`) |
| `serie 0 3444` (`TARJA=1`) | 163 | **165** — entram o 11 e o 12; nenhum outro muda |
| `mapa` do filme | frame 11 para no MB 1 | frame 11 **inteiro** (8.160 MBs); nenhum outro quadro muda |
| `panorama`, frame 11 | tarja 15, campo 43 | tarja **16,000**, campo **43,000** — o fade exato |
| `verify` com `BASE_N=1338` | 0 válidos, 12 falsos, 1.771 pulados | 0 válidos, 12 falsos, **2.644** pulados |

**Consertado por reparo: 1 quadro, o 11** — 818 bits trocados no slice e 55 no
enchimento, 3,87% uniforme (a densidade da zona de dano), achados
recodificando o quadro inteiro a partir do conteúdo conhecido
([`PLANO_RECODIFICA_F11.md`](planos/fechados/PLANO_RECODIFICA_F11.md)). **Destravado por
consequência: o 12**, cujos bits não mudaram — ele era bom e só caía pela
referência quebrada. **Já eram bons antes deste lote:** os outros 166.

## Estado de 2026-09-18

**Quadros bons de verdade: 167** de 3.445 — as três ilhas (0–10, 2333–2361,
3319–3444, somando 166) mais o frame 12. São **5,57 s** de 114,95 s, em 4
trechos.

**3442 consertado no mesmo dia**: o patch antigo `114260576 3` era o que
encerrava o slice cedo; removido, o quadro decodifica inteiro. Restam 3.

**Destes, 4 não eram o quadro inteiro** (armadilha 59): 2359, 2360, 2361 e 3442
têm o slice encerrado cedo e o resto ocultado — 3.339, 7.650, 7.220 e 1.037
macroblocos. Visualmente seguem bons, porque a ocultação copia de vizinhos bons.
**Decodificados por inteiro: 163.** Os 4 são alvos de reparo com critério
"zero ocultados", e têm as referências intactas.

Com o critério de ocultação implementado no `reparador.c`, o `serie 0 3444`
(`TARJA=1`) dá **162**: os 166 das ilhas menos 2359, 2360, 2361 e 3442 (slice
encerrado cedo), e sem o 1683, IDR listrado que só passava porque o slice
acabava cedo sem erro. Com o 3442 consertado no mesmo dia, **163**. É o primeiro número automático do projeto que é
subconjunto exato dos visualmente bons.

O critério rigoroso dava 209, e **42 deles são imagem listrada** (armadilha 56).
O `serie` julga cada quadro sozinho: um P ou B decodificado sem erro sobre uma
referência borrada herda o borrão, e o teste de propagação não o pega porque o
movimento desenha por cima das listras. Achados cruzando o `serie` com a cadeia
de referência do GOP (IDR e P decodificados antes): 43 dos 209 têm alguma
referência quebrada. Vistos um a um, 42 estão listrados; o único bom é o frame
12, fade escuro onde a ocultação da referência quase não erra. A folha com os
43 está em `output/suspeitos_43.png`.

Isso inclui **todos** os "trechos de 3 quadros" da tabela de 2026-09-17 abaixo
(1140–1142, 1583–1585, 1685–1687, 1979–1981, 2161–2163): nenhum é imagem boa.

### Depois do lote de cabeçalhos (mesmo dia)

| | |
|---|---|
| `patches.txt` | Hoje 10.673 (topo). Do mais novo ao mais antigo: 5.341 linhas em 2026-09-29 (−2 do escape, +406 dos B 10 e 12, `data/lotes/patches_gemeos.txt`). Antes: 4.937 desde 2026-09-28 (+943 da tarja de cima, `data/lotes/patches_cabeca.txt`; antes +873 do frame 11, `data/lotes/patches_f11.txt`, `mapa` muda só no 11). Antes: 3.121 linhas desde 2026-09-25 (−32 de cauda de IDR sem prova, `data/lotes/cauda_auditoria.txt`, `mapa` idêntico). Antes: 3.153 (+475 de cauda de P/B em 325 quadros, `data/lotes/patches_cauda_pb.txt`; `mapa` muda só no 2189, erro 2 MBs adiante; antes disso +65 de cauda de IDR, `data/lotes/patches_cauda.txt`, `mapa` idêntico). Antes: 2.613 (+781: cabeçalhos de slice de 569 quadros, `data/lotes/patches_cabecalho.txt`). Entraram 791; 12, de 6 quadros, estavam erradas e saíram no mesmo dia (armadilha 57); depois entraram 2 (1597 e 1610), achadas quando o 1595 deixou de contar como IDR |
| `serie 0 3444` com a cadeia de referência (`TARJA=1`) | **167** — idêntico antes e depois do lote. O conjunto é as três ilhas + o 1683 (listrado, falso positivo); o 12 fica de fora por depender do frame 11 |
| imagens dos 167 bons | **byte a byte iguais** antes e depois do lote |
| `mapa`: sem imagem / 8.160 MB / quebrados com imagem | antes **338 / 2.052 / 1.055** → depois **159 / 2.133 / 1.153** (com as 12 linhas erradas eram 165: elas tiravam a imagem de 6 quadros) |
| `verify` com `BASE_N=1338` | hoje **0 válidos, 11 falsos** explicados, **9.324** pulados — a evolução lote a lote está nas tabelas acima. Com o critério de ocultação nenhum reparo fecha um quadro sozinho (ver `AGENTS.md`) |

**Frame 2361 (aprovado pelo usuário):** o reparo antigo (`77528961 0` +
`77528965 2`) dava cabeçalho inválido e o B decodificava "tudo skip" em 8 bytes —
uma interpolação que parecia perfeita, ignorando 30 KB de dado. Saiu a linha
`77528965 2`, entrou `77528966 4`; o `77528961 0` é o `frame_num` e fica. Agora o
dado real decodifica até o MB 989 e o resto é ocultação de vizinhos bons. O
`serie` com `TARJA=1` ainda o aceita (tarja 16); os outros 166 bons seguem byte a
byte iguais. Virou alvo de reparo: dano no corpo a partir da fileira 8, numa ilha
com as referências intactas.

**Consertado por reparo neste lote: cabeçalhos, não imagem.** Nenhum quadro novo
ficou bom — o que já se sabia do trabalho de cabeçalho anterior (RASTREIO.md):
o dano continua no corpo. O ganho é que toda busca futura nesses 569 quadros
parte de um cabeçalho correto; 179 quadros que não geravam imagem passam a gerar.

## Medida de 2026-09-17 (o 209 está inflado — ver acima)

Medido com `TARJA=1 ./reparador.exe "$MP4" index.txt patches.txt serie 0 3444`,
que é o critério rigoroso do projeto. **O `reparador` usa `thread_count = 1`,
então esta medida é determinística** — ver armadilha 47.

| | |
|---|---|
| quadros que passam no critério rigoroso | **209** de 3.445 — **42 são falsos positivos**, ver acima |
| quadros que analisam 100% dos macroblocos **e** emitem imagem **e** têm cabeçalho válido | **2.006** (medido em 2026-09-18) |
| quadros com tarja 16,0000 / 0,0000 (`panorama`) | **166** |
| tempo de vídeo bom | **6,97 s** de 114,95 s |
| trechos contínuos | **28**, sendo 20 deles de 1 ou 2 quadros |

Os trechos com 3 quadros ou mais:

| trecho | quadros | duração | início |
|---|---|---|---|
| **3319–3444** | **126** | 4,20 s | 110,74 s — o final do filme inteiro |
| **2333–2361** | **29** | 0,97 s | 77,84 s |
| 0–10 | 11 | 0,37 s | 0,00 s |
| 1140–1142 | 3 | 0,10 s | 38,04 s |
| 1583–1585 | 3 | 0,10 s | 52,82 s |
| 1685–1687 | 3 | 0,10 s | 56,22 s |
| 1979–1981 | 3 | 0,10 s | 66,03 s |
| 2161–2163 | 3 | 0,10 s | 72,11 s |

**O `mapa` sozinho dava 2.376, e estava inflado** (armadilha 55). Quando o
ffmpeg rejeita o cabeçalho do slice, ele não imprime erro de macrobloco, e o
`mapa` contava o quadro como 8160 de 8160. Medido em 2026-09-18:

| | quadros |
|---|---|
| o `mapa` diz 8160/8160 | 2.376 |
| … mas não emitem imagem nenhuma | 324 |
| … emitem imagem sobre cabeçalho inválido (alinhamento CABAC = 0) | 46 |
| **inteiros de verdade** | **2.006** |

Os 1.439 restantes estão classificados em
[`data/medidas/alvos.txt`](../data/medidas/alvos.txt): 435 com cabeçalho do slice inválido,
407 que param antes de 512 bytes, 57 entre 512 B e 2 KB, 517 depois de 2 KB e
23 sem imagem sem causa visível.

**Cuidado com "quadros emitidos".** O ffmpeg emite ~3.100 quadros deste filme,
e só 209 passavam no critério rigoroso de então: o resto é ocultação ou borrão
(os 3.236 que eu citava aqui são 3.445 − 209, os quadros não bons — não os
emitidos). A diferença entre duas remontagens pode ser
inteiramente diferença de quanta ocultação o decodificador fabricou. Ver
armadilhas 1 e 48.

---

## Medida histórica — 2026-09-13

O texto abaixo é o registro da medida anterior. O modo `report` que ele cita
ainda existe no `reparador.c`, mas com o critério de 2026-09-13 — sem a cadeia
de referência (armadilha 56) nem a ocultação (armadilha 59). Quem mede o estado
hoje são o `serie`, o `mapa` e o `panorama`; os números do `report` não valem
como estado atual. (Este parágrafo dizia que o modo não existia mais — errado,
`docs/MODOS.md`.)

Medido em 2026-09-13 com `report` (ffmpeg 8.1.1). O critério agora tem **duas
partes**, e a segunda é indispensável: além do sintático (flush, quadros ==
pacotes, zero logs), exige-se que a imagem não seja propagação vertical — ver
armadilha 7 do `ARMADILHAS.md`. Sem ela o número fica ~2x inflado por lixo.

| classificação | frames | o que é |
|---|---|---|
| **real** | **149** | decodifica limpo **e** tem imagem de verdade |
| propagado | 137 | "limpo", mas slice terminou cedo: listra vertical |
| uniforme | 16 | imagem chapada (preto/fade); pode ser legítima |
| quebrado | 3143 | falha no critério sintático |

Os 149 reais estão em **apenas 4 trechos contínuos** — não em 53, como a medida
antiga sugeria:

| trecho | frames | duração | início | origem |
|---|---|---|---|---|
| **3319–3444** | **126** | **4,20 s** | 110,74 s | íntegro, **o final do filme inteiro** |
| 2333–2359 | 27 | 0,90 s | 77,84 s | íntegro por conta própria |
| 1138–1141 | 4 | 0,13 s | 37,97 s | — |

**Vídeo real hoje: 5,10 s de 114,95 s.** Confirmado por inspeção visual: o frame
2333 mostra o noivo ajustando a gravata diante do espelho; o 3319 mostra o noivo
calçando o sapato.

**O trecho final está completo, sem nenhum frame corrompido.** São 5 GOPs
seguidos (IDRs 3319, 3348, 3368, 3397, 3426) e os 126 frames decodificam. Os
últimos ~10 frames aparecem como `uniforme`/`propagado` nas classificações
automáticas, mas **são o fade para preto que encerra o filme**, não dano: o
brilho médio cai monotonicamente 54,5 → 44,5 → 36,5 → 32,7 → 25,9 → 22,8 → 16,0
e o número de tons vai de 110 a 1. Não tentar "consertar" esses frames.

**Os 5 reparos do `patches.txt` não produziram nenhum frame com imagem.** Eles
pertencem aos frames **2362–2366**, e os cinco estão classificados como
`propagado` — listra vertical.

> **Desatualizado.** Hoje o `patches.txt` tem 15 reparos reais além da base
> determinística, incluindo o frame 12 (campo 41,000, as duas tarjas 16,000) e o
> desfazimento de dois patches errados do GOP 3426, que consertou seis quadros
> de uma vez. Ver a seção "Estado de hoje" no topo e o `docs/RASTREIO.md`. O trecho real de 0,90 s é o 2333–2359, que não
tem patch algum: estava íntegro por conta própria. A anotação antiga de "1,03 s
a partir de 77,84 s exigiu 4 reparos" confundia as duas coisas, porque só media
pelo critério sintático.

Ou seja: **todo o vídeo real que existe hoje sobreviveu sozinho.** O trabalho de
reparo até aqui rendeu zero segundo de imagem.

A medida anterior dizia "306 perfeitos, 5,61 s assistíveis". Dos 306, **137 eram
listra vertical** e 16 chapados. E a região intacta encolheu de 4,20 s para
3,87 s: os frames 3435–3444 também são propagados.

**Atenção:** a contagem de keyframes abaixo usa só o critério sintático, de
antes da armadilha 7 ser conhecida. Os IDRs 29, 128, 215 e 323 foram inspecionados
visualmente e são **listra vertical**, apesar de constarem como "perfeitos". O
número real de IDRs com imagem é muito menor que 57 e precisa ser remedido.

**Keyframes: 57 dos 128 IDRs decodificam perfeitos**, espalhados por todo o
filme (0,0 / 1,0 / 4,3 / 6,2 / 7,2 / 10,8 / 12,7 / 13,7 / 14,6 / 15,2 / 17,2 /
24,5 / 25,5 / 27,2 / 31,8 / 36,9 / 37,9 / 40,1 / 41,0 / 42,3 / 43,3 / 44,1 /
47,0 / 49,9 / 52,8 / 56,2 / 59,1 / 61,2 / 62,1 / 65,0 / 66,0 / 67,0 / 67,9 /
69,1 / 72,0 / 74,0 / 77,8 / 78,8 / 80,7 / 86,2 / 89,1 / 90,1 / 91,0 / 93,5 /
95,4 / 96,2 / 98,2 / 100,0 / 101,7 / 104,3 / 106,5 / 107,4 / 110,7 / 111,7 /
112,4 / 113,3 / 114,3 s). A anotação antiga de "7 keyframes" é de antes da
correção do SPS/PPS.

**Isto tem consequência estratégica.** Todo reparo ancora no IDR anterior
(`ancora_de`), então um GOP cujo IDR está quebrado é irreparável enquanto o IDR
não for consertado — os ~27 frames dele estão bloqueados. Há 57 GOPs com âncora
limpa, prontos para reparo, e **71 GOPs bloqueados pelo próprio IDR**. Consertar
IDR quebrado rende muito mais que consertar frame comum: destrava o GOP inteiro.

Os 5 reparos reais foram revalidados sob o ffmpeg 8.1.1: `verify` com
`BASE_N=1338` dá **5 válidos, 0 falsos**.

Rodar `verify` sem `BASE_N` julga também os 1338 base e reporta 1328 "falsos".
Isso é esperado e não indica problema: o teste pergunta "sem este bit o frame
quebra e com ele fecha perfeito?", e um frame com outra corrupção no corpo nunca
fecha, por mais correto que esteja o cabeçalho. Dado útil desse run: **10 dos
1338 base validam sozinhos** — frames cuja corrupção era só de cabeçalho.
Reforça a anomalia do início do NAL do `INVESTIGACOES.md`.

**A anotação antiga de "2808 dos 3445 frames" era a contagem do ffmpeg** — a
métrica que a armadilha 1 do `ARMADILHAS.md` desmascara. O número rigoroso é 306.

Que 47 dos 53 trechos tenham apenas 2 a 5 frames diz que o dano é **denso e bem
distribuído**, não concentrado: o decoder trava, recupera por poucos frames e
trava de novo, ao longo do filme inteiro.

### Medição de 2026-09-14 (depois da correção do pts)

O casamento do quadro por `pts` e a exigência de imagem mudaram os números. Não
é o arquivo que mudou, é a régua — e a régua anterior lia o quadro errado.

| estado | frames | |
|---|---|---|
| `real` | **186** | decodifica limpo e tem conteúdo |
| `uniforme` | 2 | |
| `propagado` | **0** | agora reprovam no critério, viram `quebrado` |
| `quebrado` | 3257 | |

**Depois dos seis reparos de 2026-09-14** — frames 2360, 2361, 3435, 3439 e 3442
— **149 frames com imagem confiável** (4,97 s).

Os 4 quadros do GOP 1683 que a classificação conta como bons são **listra**: o
IDR 1683 decodifica mas tem 34,3% das linhas idênticas à anterior. Ver armadilha
16. São **6 IDRs utilizáveis** no filme, não 7. O `verify` dá `7 válidos, 4
falsos, 31 determinísticos pulados`.

O número bruto do modo `estado` é 193, mas **40 deles não valem**: estão em GOPs
cujo IDR não decodifica, e saem em listras verticais mesmo passando no critério.
Ver armadilha 12 do `ARMADILHAS.md`. Contagem honesta é sempre com o filtro do IDR.

**Medir trecho contínuo em ordem de decodificação está errado** — quem assiste vê
em ordem de exibição, e dentro do GOP elas não coincidem. Corrigido aqui;
ordenando por `poc`:

| frames | duração | em decodificação |
|---|---|---|
| 108 | **3,60 s** | 3319–3426 |
| **29** | **0,97 s** | **2333–2361 — GOP COMPLETO** |
| 10 | **0,33 s** | 3431–3442 |

**4,90 s assistíveis** (eram 4,54 s no começo do dia).

### Cinco GOPs completos: 2333, 3319, 3348, 3368, 3397

O **2333 fechou em 29 de 29** com os reparos dos frames 2360 e 2361, e é o
primeiro GOP íntegro fora do bloco final — 0,97 s de cena real, o noivo diante
do espelho ajustando a gravata.

Os 29 cabeçalhos do GOP são agora **aritmeticamente impecáveis**: zero violações
da regra da norma, com `frame_num` incrementando só nas referências e `poc_lsb`
subindo de 2 em 2. Os dois frames reparados caem exatamente nos valores
previstos:

```
2359  ref_idc 0   frame_num 8   poc_lsb 50
2360  ref_idc 0   frame_num 8   poc_lsb 52   <- reparado
2361  ref_idc 0   frame_num 8   poc_lsb 54   <- reparado
2358  ref_idc 2   frame_num 7   poc_lsb 56
```

Isso é **confirmação independente**: o bit do 2360 foi achado por varredura
exaustiva e escolhido pelos juízes de imagem, sem a aritmética participar da
decisão — e o resultado pousou no valor que ela prevê.

O final do filme em ordem de exibição, com `*` marcando quebrado:

```
3426 3428* 3427 3430* 3429 3432* 3431 3434 3433 3436 3435 3438 3437 3440 3439 3442 3441* 3444* 3443*
```

Só **três buracos** — 3428, 3430 e 3432 — separam os 3,60 s do trecho novo.
Fechá-los emenda tudo em ~4,0 s contínuos, e é o alvo de maior retorno no final.

### O final do filme é um fade, e isso é medida, não impressão

Medindo só a área útil (linhas 136–943, sem as tarjas), o desvio padrão cai:
41,9 no frame 3420 · 21,2 no 3423 · 6,4 no 3427 · 1,7 no 3429 · **0,00 do 3431
em diante**. Dali para frente `min == max`: são campos de um único valor.

A cadência do GOP 3426 é de **período 2**, e a ordem de exibição não é a de
decodificação. Por `poc`: `3434 3433 3436 [3435] 3438 3437 3440 [3439] …`. Os
valores caem linearmente: 43, 41, 38, 36, **34**, 32, 29, 27.

Isso dá um gabarito aritmético — o valor de um frame quebrado é a média dos
vizinhos de exibição. Foi assim que saiu o reparo do 3435. **Cuidado:** ancorar
nos vizinhos de decodificação dá o frame errado; esse erro foi cometido e
elegeu o candidato errado antes de ser pego.

Assinatura de um frame bom do fade, que é o que um candidato precisa reproduzir:

- topo (linhas 0–129) uniforme 16;
- campo (136–**949**) uniforme, no valor previsto — inclusive as seis últimas
  linhas, que valem o mesmo que o resto;
- borda **seca** na linha 950, sem rampa: a rampa esfumada é o borrão da
  ocultação;
- tarja inferior (951–1079) com **média 16,00 e desvio ≤ 0,18**.

**A tarja NÃO é chapada** — corrigido em 2026-09-14 depois de medir o filme
inteiro. Nos frames bons ela varia de **9 a 24**, com média exatamente 16,00 no
topo e embaixo, em qualquer ponto do filme: é grão que o encoder preservou.
Filtrar por "tarja uniforme 16" rejeita frame realista e premia frame liso
demais. Esse erro foi cometido e descartou 15 candidatos corretos do frame 3442
antes de ser pego.

**A tarja é o gabarito mais útil que este projeto tem**, e não estava sendo
usada. Ela cobre ~25% de cada quadro (259 de 1080 linhas), o conteúdo dela é
conhecido *a priori* e vale para **todo frame do filme** — inclusive onde não há
vizinho íntegro, que é onde todos os outros critérios falham. E localiza o erro:
o topo é decodificado primeiro e a tarja de baixo por último, então topo limpo
com tarja suja diz que o bit ruim está no fim do NAL.

### Nenhum frame do fade é reparável com 1 bit

Varredura exaustiva do NAL inteiro dos seis quebrados do trecho final:

| frame | bytes | soluções de 1 bit | melhor candidato |
|---|---|---|---|
| 3435 | 963 | **14** | **REPARADO** (`114237506 4`): campo 34, tarja com desvio 0,41 (vizinhos ≤ 0,18) |
| 3439 | 988 | 349 | **REPARADO** (`114244542 6`): imagem **perfeita**, linhas 136–949 uniformes em 25, como os vizinhos bons. 300 candidatos empatam nisso; a tarja desempatou |
| 3441 | 940 | **1** | campo 16–19 e tarja 19–20: errado |
| 3442 | 2939 | 959 | 15 com campo 23 e tarja perfeita, mas a fileira de macroblocos 944–949 sai +1,3 a +2,0 acima do campo (nos frames bons ela iguala o campo) |
| 3443 | 261 | **0** | |
| 3444 | 266 | 2 | borda borrada |
| 3428 | 5211 | 25537 | ambíguo demais |
| 3430 | 7223 | 17448 | ambíguo demais |

Todos precisam de **mais de um bit**, e isso foi reconfirmado com o critério
corrigido da tarja. A busca linear pelo segundo bit do 3435 (fixando o primeiro,
já aplicado, e varrendo o resto) achou 1244 soluções e **nenhuma** melhora a
tarja — 1205 delas dão a tarja idêntica, o que diz que aquele defeito não está
neste NAL. Cada solução de 1 bit conserta uma parte
do quadro e deixa defeito em outra — é o sinal de que o dano é múltiplo, e a
peneira por região do quadro é o que revela isso. Sem olhar a tarja inteira, o
3442 passaria por resolvido com 15 candidatos "limpos".

### Descartado: "um bit conserta a imagem, outro conserta a tarja"

Hipótese natural depois de ver que as soluções de 1 bit acertam o campo e erram
a tarja. **Testada e negativa** no frame 3435, em 2026-09-14.

Método (e vale reaproveitar, porque é linear em vez de quadrático): fixar cada
uma das 14 soluções de 1 bit como âncora e varrer o NAL inteiro atrás de um
segundo bit. São 1244 a 3381 segundos bits por âncora, **35.291 pares no total,
e nenhum melhora a tarja**. Com a âncora aplicada no `patches.txt`, 1205 dos
1244 dão a tarja *idêntica* — mil flips que não mexem naquela região dizem que
o defeito não está codificado ali.

Alcance do resultado, para não virar conclusão maior do que é: só cobre pares em
que **um dos bits é, sozinho, solução completa**. Um par em que nenhum dos dois
funciona isolado ficaria de fora, e esse espaço tem 29,4 milhões de pares — 0,12%
foi testado. Mas foi o subconjunto que a hipótese previa.

A hipótese só se aplicaria a 3 dos 6 frames do fade de qualquer forma: 3435,
3439 e 3442 têm solução de 1 bit que acerta o campo (34, 25 e 23, os valores que
o fade prevê); 3441 e 3444 não, e o 3443 não tem solução de 1 bit nenhuma.

Custo da varredura exaustiva de pares, para quem for tentar: o `varre2` roda
~170 pares/s por frame pequeno. O 3443 (261 bytes) são 2,1 milhões de pares,
~3,5 h — foi iniciado e interrompido por decisão de prioridade. O 3442 (2939
bytes) seriam 275 milhões, ~450 h. Não é caminho para NAL grande.

### `verify`: 4 patches ficaram insuficientes, não falsos

Com o critério atual dá `2 válidos, 4 falsos`; com `VISUAL=0`, que é o critério
da época em que entraram, dá `5 válidos, 1 falso`. Os patches dos frames 2362,
2364, 2365 e 2366 continuam satisfazendo a sintaxe — o que mudou foi a régua,
que ganhou a exigência de imagem e a correção do pts. **Não removê-los:** podem
ser bits necessários de um reparo de vários bits. O append-only está certo aqui.

O espelho disso é o patch novo do 3435, que aparece como falso sob `VISUAL=0`
com `com=0 sem=0`: aquele frame sempre passou na sintaxe e só falhava na imagem.
Os dois critérios medem coisas diferentes; nenhum sozinho decide.

## Classificação por GOP — medida em 2026-09-15, frame a frame

Reclassificados os 7 GOPs cujo IDR decodifica, com o índice de 132 IDRs e os
cabeçalhos corrigidos. `bom` = decodifica limpo pelo critério do `reparador.c`.

| GOP | frames | bons | quebrados |
|---|---|---|---|
| 1683 | 29 | **0** | **29** — ver abaixo |
| **2333** | 29 | **29** | 0 |
| **3319** | 29 | **29** | 0 |
| **3348** | 20 | **20** | 0 |
| **3368** | 29 | **29** | 0 |
| **3397** | 29 | **29** | 0 |
| 3426 | 19 | 13 | 6 — 3428, 3430, 3432, 3441, 3443, 3444 |

**Cinco GOPs completos**, um a mais do que a contagem anterior: o frame 2361
está reparado e o GOP 2333 fechou em 29 de 29.

### O GOP 1683 está inteiramente danificado

Medido pelo `panorama`: dos 26 frames que o decoder emite, **nenhum tem tarja
correta**. Todos ficam entre 125 e 133 com desvio ~60, contra 16,000 / 0,000 dos
genuínos, e a razão V/H fica entre 0,29 e 0,77 contra o piso 0,78.

**Os "4 frames bons" que a classificação contava nunca foram bons.** Eles
passam no critério sintático e têm tarja em 132,8. Inspecionados em resolução
cheia, mostram ~30% de conteúdo no topo e o resto esticado em colunas, sem
tarja preta nenhuma.

Isto encerra o GOP 1683 como alvo: não é o IDR listrado bloqueando frames bons,
é o GOP inteiro perdido.

**Nenhum GOP está disponível para reparo hoje.** Cinco estão completos, o 3426
só tem fade, e o 1683 está perdido. Abrir um novo exige consertar um IDR — linha
que está em 13 varridos e zero reparos.

## Panorama do filme — medido em 11 s, todo quadro emitido

O modo `panorama` decodifica cada GOP numa passada e mede todo quadro que o
decoder emite. Critério de aceite: **tarja em 16,000 com desvio 0,000**, que é
gabarito conhecido a priori e não se burla, mais cena de verdade (listra < 5% e
razão V/H ≥ 0,70) ou campo uniforme legítimo de fade.

| | frames |
|---|---|
| o decoder emite | 2.623 de 3.445 |
| com tarja perfeita | 160 |
| **com imagem confiável** | **158** |
| destes, que passam no critério rigoroso | 144 |
| **destes, que NÃO passam** | **14** |

Os 14 são exatamente as duas pontas do filme:

| trecho | frames | o que é |
|---|---|---|
| abertura | 0, 1, 2, 4, 5, 7, 8, 9, 12 | fade-in a partir do preto |
| encerramento | 3428, 3430, 3441, 3443, 3444 | fade-out para o preto |

Em ordem de exibição, os dois fades são rampas monotônicas perfeitas — o
encerramento vai 36, 34, 32, 29, 27, 25, 23, 21, 19, 16, com desvio de campo
0,00 e tarja 16,0000 em todos. **Os frames 3441, 3443 e 3444, que foram alvo de
varredura e tiveram candidatos reprovados, já produziam o valor certo.**

**A hipótese de que havia muito mais filme assistível estava errada.** De 3.445
frames, o critério rigoroso e o gabarito da tarja discordam em 14. O critério
está bem calibrado; o ganho é modesto e real.

Trechos contíguos em ordem de decodificação: **3319–3428 (110 frames)**,
**2333–2361 (29)**, **0–12 (11)**, mais alguns isolados na cauda.

## Vídeo assistível — 168 frames, 5,6 s

Montado com `TARJA=1`, que faz o `serie` aceitar também o quadro cuja imagem
está certa mas não passa no critério rigoroso.

| trecho | frames | segundos | o que é |
|---|---|---|---|
| 0–12 | 13 (11 reais + 2 sintetizados) | 0,43 | fade-in de abertura |
| 2333–2361 | **29 de 29** | 0,97 | o noivo diante do espelho |
| 3319–3444 | **126 de 126** | 4,20 | bloco final, fade-out incluído |
| **total** | **168** | **5,61** | |

O bloco final passou de 120 para **126 de 126** — o `TARJA=1` recuperou 3428,
3430, 3432, 3441, 3443 e 3444, que antes entravam como buraco. **Nenhum deles
precisou de reparo**: já produziam o valor certo.

Só 2 frames em 168 são sintetizados (os 10 e 11 da abertura), e estão
registrados no `remontados.txt`. *(Era assim em 2026-09-15. Desde 2026-09-28/29
o 11 — recodificado inteiro — e o 10 — pelo gêmeo 6 — decodificam dos próprios
dados. Remontado de novo em 2026-12-03: os sintetizados são outros 3, o 2359, o
2360 e o 2361, que o critério de ocultação recusa; vêm da média do 2354 e do
2358 e diferem da imagem do decodificador em ~1 nível. 168 = 165 decodificados
+ 3 sintetizados — ver `data/reconstrucao/remontados.txt`.)*

## O mapa do dano — três ilhas, não manchas

Procurei sobreviventes fora dos trechos conhecidos, testando a hipótese de que
**NAL pequeno teria menos superfície para a rajada atingir**. Ela é falsa, e o
resultado é definitivo:

| tamanho do NAL | frames fora dos trechos | com tarja correta |
|---|---|---|
| até 3 KB | 8 | **0** |
| 3–10 KB | 519 | **0** |
| 10–50 KB | 2.082 | **0** |
| acima de 50 KB | 668 | **0** |
| **total** | **3.277** | **0** |

A correlação que parecia existir era confusão: os NALs pequenos do filme são os
quadros de fade, e os fades ficam dentro das regiões que já estavam boas.
**Tamanho não protege.**

E o que sobra é isto:

| ilha | frames | posição no arquivo |
|---|---|---|
| abertura | 0–12 | 0,1% |
| o espelho | 2333–2361 | 66,9% a 67,9% |
| bloco final | 3319–3444 | 97,4% a 100% |
| *buraco 1* | *13–2332* | *76,3 MB* |
| *buraco 2* | *2362–3318* | *33,7 MB* |

**168 frames de 3.445 — 4,9% do filme.** De 114 MB, cerca de 110 MB estão
perdidos.

Vale corrigir a linguagem que este projeto vinha usando: o dano não é "rajada"
no sentido de mancha num arquivo são. **O arquivo está quase todo destruído, e
há três ilhas que escaparam.** Os 5 reparos bem sucedidos da história do projeto
estão todos nas bordas dessas ilhas, o que é coerente com a armadilha 20 — mas
em escala oposta à que ela descrevia.

**Consequência para o planejamento:** não existem sobreviventes escondidos. A
busca por frames bons fora das três ilhas está encerrada com medida, não com
estimativa.


## Bloco de abertura (GOP 0) — estado em 16/09/2026

Os treze primeiros quadros do filme, que abrem no fade-in a partir do preto:

| quadro | campo | tarja | como chegou aqui |
|---|---|---|---|
| 0–9 | 16 a 38 | 16,000 | intactos ou consertados pelos cabeçalhos |
| **10** | 36,00 | 16,000 | **reparado** — 3 bits, campo previsto pela rampa antes da busca |
| **11** | 43,00 | 16,000 | imagem própria; **tarja repintada** (ocultação registrada) |
| **12** | **41,00** | **16,000** | **reparado** — 2 bits, `150530 4` + `150538 0` |
| 13 | — | — | quebrado, primeiro quadro de conteúdo real |

**13 de 13 quadros do bloco de abertura decodificam**, cada um com conteúdo
próprio — nenhum hash repetido. Um só deles tem parte sintetizada, e é a tarja
do frame 11, cujo valor verdadeiro é conhecido a priori.

A rampa completa do fade-in, toda medida:

```
16  18  21  23  25  27  29  32  34  36  38  41  43
```

## GOP 3426 fechado — desfazendo dois patches, em 16/09/2026

O fade-out final do filme está completo. Onze quadros, todos com tarja
**16,0000 / 0,0000** e campo em cima da rampa:

```
3434 40,994   3433 37,999   3436 36,000   3435 33,997   3438 31,997   3437 29,001
3440 27,001   3439 25,000   3442 23,009   3441 21,000   3443 16,000
```

Não custou bit novo nenhum: custou **desfazer dois** que estavam errados desde
que foram aceitos. Ver o `docs/RASTREIO.md`.

**Estado das três ilhas de dano:**

| ilha | situação |
|---|---|
| 0–28 | 12 quadros bons, **17 em aberto** |
| 2333–2361 | **fechada** |
| 3319–3444 | **fechada** |
