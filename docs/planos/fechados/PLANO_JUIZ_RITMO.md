# Plano: o juiz de ritmo (bytes por MB contra um irmão íntegro)

Rascunho de 2026-12-04. A fase 0 foi medida no mesmo dia e passou com
ressalva (seção "Resultado da fase 0"). Ela mudou a escolha do irmão e o
limiar, e o texto abaixo já está corrigido por ela. As fases 1 (o C), 2
(o 2359 rejulgado) e 3 (os documentos) também foram feitas no mesmo dia: o
plano está fechado.

## Por que

No 2359, o juiz de borda escolheu um MELHOR em quatro estágios seguidos, com
a imagem limpa no juiz e no olho, e a cadeia era falsa (armadilha 69). O que
denunciou foi a curva `corta`: até o byte 19.000, o 2359 anda igual ao irmão
íntegro 2355, MB a MB. Daí em diante a cadeia andou ~15× mais rápido, com
MBs de skip/direct que copiam a referência íntegra e saem limpos por
construção. Ela deixou ~14.000 bytes do NAL sem uso.

O juiz de borda mede se a imagem está limpa, não se a sintaxe gasta o
arquivo. Os dois juntos fecham a brecha: o falso rápido demais passa na
borda e cai no ritmo; o falso que fabrica resíduo (armadilha 52) cai nos
dois.

## O que já se sabe, e onde já se errou

- **36 (corrigida):** quadro de conteúdo real consome 100% do NAL (IDRs
  2333, 3319, 3426); quadro de fade liso termina com muito menos dado e não
  serve de régua. O "refutado" que ainda está no `MODOS.md` e no comentário
  do `CONSUMO` no `reparador.c` é anterior à correção.
- **52:** a razão bytes por MB pegou a cadeia do frame 11 fabricando resíduo
  (27 B/MB numa tarja chapada que custa 0,15).
- **53:** consumo como **nota** é fabricado pela busca. A forma certa é
  maximizar o progresso e usar o consumo como **sanidade**, nos dois sentidos.
  Este plano segue a 53: o ritmo é veto, nunca nota, e o `avanco` não muda.
- **O que o decodificador já entrega:** o `reparador.c` lê o `bytestream`
  restante da linha "error while decoding MB" (`log_bytestream`). Candidato
  que para **sem** erro (o slice acaba cedo, armadilha 59, como a base do
  2359) não tem esse número, e só o truncamento mede.

## A medida

Para um candidato com o bit no byte `b0` do NAL, que para no MB `m1`:

- `m0`: o MB que a base decodifica no byte `b0`. Antes do bit, candidato e
  base são o mesmo quadro, então `m0` sai da curva da própria base.
- `E`: os bytes que o irmão gasta de `m0` a `m1`, pela curva dele
  (interpolada entre os pontos do `corta`).
- `r = (b1 − b0) / E`, com `b1` o menor corte do NAL em que o candidato
  ainda alcança `m1 − 16`. Mede os dois lados (rápido e lento) sem depender
  da linha de erro.
- **No C bastam dois decodes**, porque só importa de que lado de cada limiar
  o `r` cai. Corta-se o candidato em `b0 + 0,4 × E` e em `b0 + 0,6 × E`, e
  vê-se se ele ainda alcança `m1 − 16`. A verdade precisa de ~`E` bytes,
  então, cortada antes, para antes.
- **Dois níveis**, porque a banda natural dos B tem cauda (fase 0):
  - `r < 0,4`: **REPROVADO (ritmo)**;
  - `0,4 ≤ r < 0,6`: **DÚVIDA (ritmo)**, que vai para o olho;
  - acima de 0,6: sem objeção.
- **Sem lado lento no veto.** A verdade foi até 1,52, e falsos de imagem
  suja até 1,94. Os B íntegros chegam a 3,5 contra o irmão, então um teto não
  separaria nada.
- **Sem medida** (sem veto, com o motivo na saída):
  - trecho curto: `m1 − m0` < 240 MBs (duas fileiras);
  - irmão liso: o irmão gasta < 1 B/MB no trecho, ou seja, fade, tarja ou
    skip puro. Ali, escolher skip varia de quadro para quadro;
  - nenhum irmão acompanha o alvo antes do bit (abaixo).

No 2359, o MELHOR do estágio 1 (`77467445 0`, `b0` = 18.933, `m0` = 4.706,
`m1` = 5.152, `b1` = 19.677) gastou 744 bytes onde o 2355 gasta 2.703:
`r` = 0,275. Os estágios 2 a 4 deram 0,047, 0,028 e 0,035.

## O irmão: o que acompanha, não o de tamanho parecido

Entre os quadros íntegros (8.160 no `mapa`) do **mesmo GOP**, com o mesmo
`nal_ref_idc`, vale o que mais se parece com o próprio alvo nas **960 MBs
antes de `m0`**: o menor `|log r_pre|`, sendo `r_pre` a razão dos gastos
dos dois nesse trecho. Só se julga com `r_pre` em [0,8; 1,25]. Fora disso, o
alvo não se parece com nenhum irmão, e o juiz fica sem medida.

- **Por que não o de tamanho parecido:** na fase 0, a banda natural dos B
  contra esse irmão foi de 0,01 a 78. Os GOPs 3348 e 3368 têm B de fade e B
  quase todo skip.
- **Por que não o mais barato do GOP:** os B do começo do GOP (2335–2337)
  gastam uma fração dos do fim. Contra eles, até o falso do 2359 parecia
  normal (2,4).
- **No 2359,** o que acompanha é o 2355 (`r_pre` 0,96): os dois andam igual
  até o byte 19.000.

As curvas são o `corta` a cada 250 bytes (500 em P), mais o último byte do
NAL, por causa da tarja de baixo. `RITMO_IRMAO=n` força um irmão. Sem
irmão íntegro, por exemplo num GOP de IDR quebrado, o juiz fica fora, com
aviso.

## Fases

### Fase 0: medir antes de escrever C — FEITA em 2026-12-04, passou com ressalva

Script no scratchpad. Para cada caso, roda o `corta` do candidato numa cópia
do `patches.txt` e calcula `r`. O resultado está em "Resultado da fase 0",
mais abaixo. O que vem a seguir é o desenho original.

1. **A banda natural:** a curva dos B íntegros do GOP 2333 (2351–2357) e de
   2 ou 3 P, uns contra os outros, trecho a trecho de 240 MBs. Dá quanto `r`
   varia entre quadros certos, e daí os limiares iniciais (a
   suspeita é ~0,6 e ~1,6).
2. **O banco de dois bits** (`viz/banco_2b`, 33 casos, P e B): `r` da
   verdade (primeiro bit plantado) e dos três primeiros falsos.
3. **O 2359:** `r` dos 20 primeiros do estágio 1. Os cinco da imagem
   mostrada ao usuário têm que cair.
4. **Quantos candidatos têm linha de erro:** decide se o lado lento vale a
   pena.

**Critério para seguir:**
- a verdade nunca REPROVADA pelo ritmo no banco;
- a cadeia do 2359 reprovada desde o estágio 1;
- a banda natural deixa uma margem entre o limiar e o `r` dos falsos.

Se a banda dos irmãos for larga demais (a cena muda entre B do mesmo GOP), o
plano B é a curva da própria base, ou seja, o ritmo das fileiras de cima do
alvo. Isso volta à fase 0.

### Resultado da fase 0

Curvas `corta` dos 100 quadros íntegros dos GOPs 2333, 3319, 3348 e 3368.
Os 15 casos do banco de dois bits que têm o veredito por corrida, cada um com
a verdade e os 3 primeiros falsos. Os 20 primeiros do estágio 1 do 2359 e os
MELHOR dos estágios 2–4. ~5 min de máquina.

**1. A verdade nunca cai.** Com o irmão que acompanha, as 13 verdades com
medida ficam entre 0,81 e 1,52:

| caso | tipo | r | caso | tipo | r |
|---|---|---|---|---|---|
| 2340 | B | 1,12 | 3331 | B | 1,15 |
| 2344 | B | 1,07 | 3337 | B | 0,84 |
| 2348 | B | 0,97 | 3352 | B | 1,02 |
| 2350 | P | 1,05 | 3357 | P | 0,91 |
| 2352 | B | 1,01 | 3359 | B | 1,34 |
| 3323 | B | 1,17 | 3381 | P | 0,96 |
| 3328 | P | 0,81 | | | |

Ficam sem medida o 3372, onde nenhum irmão acompanha (`r_pre` 0,57), e o
3378, com irmão liso (0,30 B/MB; a verdade deu 1,52 assim mesmo).

**2. A cadeia do 2359 cai desde o estágio 1.** O MELHOR dá 0,275; os
estágios 2–4 dão 0,047, 0,028 e 0,035. Entre os 20 primeiros do estágio 1:

- 11 ficam abaixo de 0,4 e seriam REPROVADOS, o MELHOR entre eles;
- 4 ficam entre 0,4 e 0,6 e seriam DÚVIDA;
- 4 têm trecho curto (< 240 MBs) e ficam sem medida;
- só 1 fica acima de 0,6: `77467376 0` (0,73, limpo 16/21).

**3. Os falsos do banco.** Dos 45 falsos, 14 ficam sem medida (trecho curto,
irmão liso ou irmão que não acompanha), 18 abaixo de 0,4, 3 entre 0,4 e 0,6
e 10 acima de 0,6. Dos 10 que passam:
- 3 são irmãos da verdade no mesmo byte e têm o mesmo `r` (2352, 3323 e
  3359; o bypass da armadilha 66);
- os outros 7 já eram REPROVADOS pela borda.

Nenhum falso que passou no ritmo era MELHOR na borda. Os dois juízes se
completam.

**4. A banda natural: aqui está a ressalva.** É o `r` de cada quadro íntegro
contra o irmão que acompanha, em trechos com o irmão gastando ≥ 1 B/MB:

| tipo | L (MBs) | trechos | < 0,6 | < 0,5 | < 0,4 |
|---|---|---|---|---|---|
| P | 240 | 515 | 0,8% | 0,2% | 0,2% |
| P | 960 | 469 | 0,6% | 0% | 0% |
| B, GOP 2333 | 240 / 960 | 372 / 340 | 0% | 0% | 0% |
| B, todos | 240 | 865 | 3,4% | 1,7% | 1,4% |
| B, todos | 960 | 835 | 2,9% | 1,7% | 1,1% |

- Os trechos baixos dos B ficam espalhados por 19 de 51 quadros, sempre em
  região barata: as fileiras 52–58, logo acima da tarja, ou B quase todo
  skip (10 bytes num trecho em que o irmão gasta 150–250).
- Subir o piso do irmão para 2–3 B/MB não tira essa cauda.
- **Por isso dois níveis em vez de um:** abaixo de 0,4 reprova, com risco
  natural de ~1% em B e ~0,2% em P; de 0,4 a 0,6 vira DÚVIDA.
- O 2359 é o caso favorável: o irmão gasta ~6 B/MB no trecho, e o alvo
  anda MB a MB com ele antes do bit.

**5. A linha de erro não importa.** O `b1` por corte mede os dois lados sem
ela, então a pergunta 4 do desenho original caiu.

**Também sobre a armadilha 36:** o corte deu curvas coerentes em todos os
quadros de conteúdo. O "completa cedo" só apareceu nos irmãos lisos, que
ficam sem medida.

**Veredito:** passa, com a ressalva dos B. A fase 1 segue com o desenho
corrigido acima: o irmão que acompanha, dois níveis (0,4 e 0,6), sem medida
para trecho curto, irmão liso ou irmão que não acompanha, e sem teto.

### Fase 1: o porte para o C, dentro do modo `borda` — FEITA em 2026-12-04

Feita como desenhada abaixo, com três diferenças:
- **Sem cache das curvas.** Elas são refeitas a cada corrida, a um decode
  por ponto (250 bytes abaixo de 60 KB, 500 acima). No 2342 da regressão:
  1.160 cortes de curva, 83 s com `THREADS=1` e 12 s com 12 threads. No 2359:
  3.038 cortes de curva e 652 de candidato, 53 s dos 87 s da corrida.
- **Os dois cortes rodam em todo candidato medível,** não só nos que a borda
  não reprovou: o veto tem que vir antes do veredito, para que o "melhor dos
  rápidos" não seja eleito.
- **`ritmo_veredito` virou duas funções:** `ritmo_medivel` (ou o motivo de
  não haver medida) e `ritmo_nivel` (o nível pelos dois cortes).

**Prova:**
- os testes sintéticos passam;
- `BORDA_SEM_RITMO=1` dá a saída antiga byte a byte;
- `THREADS=1` dá a mesma saída que o padrão;
- da regressão, só o caso `borda` muda.

**No 2359** (o `av.txt` do estágio 1, 2.204 candidatos, irmãos 2351–2357):
- `77467445 0` cai como na fase 0: REPROVADO, r 0,28 contra o 2355;
- 112 candidatos são reprovados pelo ritmo, 97 ficam em dúvida e 117 ok;
- 1.878 ficam sem medida: 1.862 por trecho curto e 16 sem irmão.

O MELHOR passa a ser `77467500 2`, com corrida 18 (a seguinte é 17) e r
0,41: DÚVIDA. Julgá-lo é a fase 2.

- O ritmo entra no `borda`, que já decodifica cada candidato, e não no
  `avanco`, que continua ordenando por MB alcançado (armadilha 53).
- Em `src/juizes.c`:
  - `ritmo_bytes(curva, n, mb)`: a inversa interpolada da curva;
  - `ritmo_irmao(...)`: o que acompanha, `|log r_pre|` mínimo nas 960 MBs
    antes de `m0`, com a janela [0,8; 1,25];
  - `ritmo_veredito(...)`: o nível, ou o motivo de não haver medida (curto,
    irmão liso, não acompanha);
  - testes sintéticos no `testes_juizes.c`, com os números da fase 0 (2359:
    0,275; 3337: 0,84; 3372: não acompanha).
- No `src/reparador.c`:
  - **as curvas** de todos os íntegros do mesmo GOP e tipo, uma vez por
    corrida, em cache em `data/medidas/ritmo/curvas_<gop>.txt`. Em Python
    custaram ~5 min para os 100 quadros, e no C o cache evita refazer;
  - **a curva da base** do alvo nas 960 MBs antes de cada `m0`: a mesma para
    todos os candidatos, em cortes de 100 bytes;
  - **dois decodes cortados por candidato** (em 0,4 e 0,6 × `E`), só para os
    que a borda não reprovou. O `r` exato, por busca, só para os 10 de cima;
  - **coluna nova na saída:** `ritmo 0,28 REPROVADO`, `ritmo 0,47 DUVIDA`,
    `ritmo 1,02` ou `ritmo - (irmao liso)`;
  - **variáveis:** `RITMO_REPROVA=0.4`, `RITMO_DUVIDA=0.6`, `RITMO_IRMAO=n`,
    e `BORDA_SEM_RITMO=1` para comparar com o juiz antigo.
- O veredito: um REPROVADO (ritmo) não concorre ao MELHOR, e a corrida dos
  outros decide como hoje. Se nenhum sobrar, a saída diz isso, e não elege o
  melhor dos rápidos.
- Prova (`fm-build`):
  - o caso `borda` da regressão muda de saída pela coluna nova. Regravar a
    referência num commit `test:` próprio, dizendo por quê; os outros 27
    modos ficam iguais;
  - `THREADS=1` igual ao padrão;
  - `confere_doc` (o bloco de cada função mudada).

### Fase 2: o 2359 de novo — FEITA em 2026-12-04: nenhum sobra

Resultado (`RASTREIO.md`, "Rejulgado pelo juiz de ritmo"):
- os 7 primeiros da corrida antiga caem pelo ritmo;
- o novo primeiro, `77467500 2`, é DÚVIDA (r 0,41, fora da banda dos B do
  GOP 2333; folga 1,06×), e não vai a lote;
- os que andam no ritmo do irmão sujam cedo, e os limpos são rápidos ou
  curtos. O 2359 não se abre com um bit no byte 18.800–19.436.

A curva da própria base pôs o erro perto do byte ~19.150, onde ela deixa o
ritmo do 2355. No 13 o ritmo fica sem medida: os irmãos são os P do começo
do fade, lisos demais antes do bit.

O desenho original da fase:

Rejulgar o `av.txt` do estágio 1 (sem rodar o `avanco` de novo). A base
segue o irmão até onde para, nos bytes ~19.700–20.000, então o bit
verdadeiro deve estar perto desse ponto, não centenas de bytes antes. Na
fase 0, entre os 20 primeiros, só o `77467376 0` (0,73, limpo 16/21)
passou no ritmo. Os 2.184 restantes ainda não foram medidos.

- **Um MELHOR com ritmo e folga:** a imagem para o usuário, as conferências
  do `fm-lote` e a proposta de lote.
- **Nenhum sobra:** o erro não se abre com um bit, e o 2359 fica registrado
  assim.

Rejulgar também o 13 (zona densa), só para ver se o ritmo muda o quadro de
lá.

### Fase 3: documentos — FEITA em 2026-12-04

Feita, item por item:
- o `CRITERIOS.md` e a `fm-varredura` já vieram com a fase 1;
- o `MODOS.md` separa as duas linhas. O `PONTUA_CONSUMO` (nota) continua
  refutado, pela 53. O `CONSUMO` (veto) vale em conteúdo real, pela correção
  da 36;
- o comentário do `CONSUMO` no `reparador.c` foi reescrito. O executável
  compilado é idêntico byte a byte;
- a armadilha 69 ganhou a regra do irmão que acompanha e o resultado das
  fases 0 a 2;
- o `PLANO_JUIZ_IDR.md` ganhou as duas réguas de consumo para a fase 1 de
  lá: o veto de fechar cedo e a curva da própria base.

O desenho original da fase:

- `CRITERIOS.md`: o juiz de ritmo junto do de borda; o ponto cego da 69 passa
  a ter defesa automática.
- `MODOS.md`: a coluna e as variáveis; a linha do `PONTUA_CONSUMO`/`CONSUMO`
  ganha a nota da correção da 36 (válido em conteúdo real, e ainda nunca
  como nota, pela 53). O comentário do `CONSUMO` no `reparador.c` também.
- `fm-varredura`: a conferência manual do `corta` vira a coluna do `borda`.
- `ARMADILHAS.md`: a 69 já cita a 38, a 52 e a 53 e aponta para este plano; acrescentar o resultado da fase 0.
- `PLANO_JUIZ_IDR.md`: no IDR não há irmão do mesmo GOP, mas a regra dos
  100% da 36 vale. É candidata a referência de consumo na fase 1 de lá.

## O que pode dar errado

| risco | armadilha | defesa |
|---|---|---|
| virar nota e ser fabricado | 53 | veto, não nota; o `avanco` não muda |
| irmão de cena diferente, banda larga | 4, 15 | medido: o irmão que acompanha antes do bit, sem medida quando nenhum acompanha ou o irmão é liso; a cauda dos B (~1% abaixo de 0,4) vira DÚVIDA de 0,4 a 0,6 |
| quadro liso termina com pouco dado | 36 | sem veto quando o irmão anda mais de ~1 MB por byte (fade) |
| vetar a verdade que para perto de outro erro | 68 | trecho curto fica sem medida; o banco tem dois bits |
| validar com bit único | 67 | o banco de dois bits, como na borda |
| controle depois do código | 36 | fase 0 inteira antes do C |

## Custo

| fase | tempo |
|---|---|
| 0 | feita: ~5 min de máquina por corrida, ~1 h com as análises |
| 1 | uma sessão (a fase 0 passou com ressalva) |
| 2 | minutos de máquina; o olho do usuário se sair MELHOR |
| 3 | junto da 1 e da 2 |
