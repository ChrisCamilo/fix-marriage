# Plano: dano denso simulado no vídeo auxiliar

Pedido pelo usuário em 2026-12-23. **FECHADO no mesmo dia, com as fases 0, 1 e 2 feitas em P, B e IDR.** A
busca parou na fase 1, e a fase 3 não se abriu. O juiz ordena melhor, mas não a 28 bits, e não entrou no
`reparador.c`.

## A pergunta

O vídeo auxiliar (`data/20261204_180623.mp4`, `LABORATORIO.md`) é íntegro. Dá para estragar uma
cópia dele como o filme se estragou e, com a resposta na mão, procurar padrões que sirvam:

1. **à busca:** o que separa cedo o caminho certo do lixo, para abrir menos candidatos;
2. **ao juiz:** o que põe a verdade na frente entre os melhores candidatos, com o erro seguinte
   a ~28 bits.

O que o vídeo auxiliar dá e o filme não: ~66 IDRs e ~1.900 P e B com a resposta conhecida, contra
os 7 IDRs e ~160 P e B íntegros do filme.

## O que já se sabe — não repetir

| medido | resultado | onde |
|---|---|---|
| dano denso no próprio filme, só em quadros íntegros | a troca certa nunca sai em 1º (0 de 80, erros a ~30 bits) | `MELHORIAS.md`, item 8 |
| aprender com os pares e triplas que falham | 0,04 ± 0,04 bits de pista, de 7,6 necessários | `INVESTIGACOES.md` |
| regras e características do codificador, 6 IDRs | ~0,008 bits de evidência por bit lido, de 0,219 | `INVESTIGACOES.md` |
| busca guiada por imagem vizinha | a verdade sai do feixe em até 27 blocos | `INVESTIGACOES.md` |
| no vídeo auxiliar | dois erros, a 300 bytes ou mais; **dano denso, nunca** | `LABORATORIO.md` §2 |
| evidência por bit em P e B, em qualquer vídeo | não medida até a fase 1 | `LABORATORIO.md` §5 |

## A régua que decide

Um juiz só conserta uma densidade de erros se der, por bit lido, mais evidência que a entropia das
trocas (limite de Shannon). Isso traduz cada medida em "que dano ela alcança":

| evidência por bit lido | dano que alcança, no máximo |
|---|---|
| 0,008 (hoje, IDR de cena) | 1 erro a cada ~1.500 bits |
| 0,03 (hoje, IDR de cena lisa) | 1 a cada ~330 |
| 0,05 | 1 a cada ~180 |
| 0,1 | 1 a cada ~77 |
| **0,219** | **1 a cada ~29: os blocos ruins do filme** |

## Fase 0 — a cópia que imita o filme, e o estrago

**Por que recodificar:** o vídeo é High com transformada 8×8 e não tem B; os leitores rápidos
(`leitor_pb.c`, `guia_idr.c`) só leem o que o filme usa. Uma cópia em x264 com Main, GOP de 29,
3 B entre os P, QP fixo por quadro, sem 8×8 e sem partições menores que 8×8 resolve os dois.

**Medido:** 117 quadros saíram em 1,4 s, com 5 IDRs, 112 P e B e um NAL de slice por quadro. Com
QP 20 a média é 146 KB por quadro, contra ~32 KB no filme: o QP precisa subir.

- Ajustar o QP por tipo até os bits por MB ficarem na faixa do filme.
- O leitor de cabeçalho tem as constantes do SPS do filme: passar a aceitar as da cópia.
- **Estrago:** `tools/lab/estraga.py`, a escrever: 16 KB ruins a cada 48 KB, fase sorteada, 3,5% dos
  bits, trocas independentes (é o que as 4.818 trocas provadas do filme mostram). Grava a lista das
  trocas: é o gabarito. O vídeo original não muda.

**Só segue se:** todos os quadros sem estrago se lerem inteiros, com o bit de parada no lugar, e se
souber quais hábitos do codificador do filme o x264 também tem. Hábito que ele não tem sai da medida.

**Feita em 2026-12-23** (`imita.py`, `estraga.py`; números no `LABORATORIO.md` §4). As duas condições
passaram: os 1.877 P e B e os 68 IDRs se leem inteiros, e das seis regras do filme o x264 segue quatro.
O estrago é parecido com o do filme em P; em B o lixo vive mais na cópia (256 contra 144 bits).

Para as próximas fases: `REGRAS=15` na cópia; e o "fim certo" do `leitor_pb` só vale em metade dos
quadros dela (o x264 deixa um bit a mais), então lá "ler tudo" é chegar ao MB 8.160.

## Fase 1 — padrões para a busca

1. **Evidência por bit em P e B,** que falta. Começar pelos íntegros do filme e repetir na cópia.
2. **Um modelo aprendido, no lugar das regras feitas à mão.** Com ~66 IDRs e ~1.900 P e B dá para
   treinar um que veja o MB, os vizinhos já lidos e o mesmo lugar do quadro anterior. Características
   novas: como a leitura morreu, sequência de tipos de MB, vetor contra os vizinhos, níveis por
   posição. Treino e teste em GOPs diferentes.
3. **Controle:** embaralhar os rótulos tem de dar zero.

**Decisão, pela régua acima:**
- 0,219 ou mais: fase 3;
- entre 0,03 e 0,219: não abre os blocos ruins, mas diz que densidade abriria. Procurar no filme
  quadro com esse dano, e seguir só se houver;
- abaixo de 0,03: a busca para aqui, registrada. A fase 2 segue.

**Feita em 2026-12-23** (`LABORATORIO.md` §5): no filme, com o melhor ajuste, 0,022 em P e 0,046 em B.
P fica abaixo de 0,03. B alcançaria 1 erro a cada ~200 bits, e o trecho mais leve com trocas provadas no
filme tem 1 a cada 72. **A busca em dano denso para aqui, e a fase 3 não se abre.** Reabrir só com uma
pista de outro tipo, não com mais dados nem rede maior.

## Fase 2 — padrões para o juiz

Um banco com erros a 28, 100, 300, 1.000 e 3.000 bits, em P, B e IDR, com listas **com** e **sem** a
verdade.

1. **Os juízes de hoje** (borda, ritmo, acaso): quantas vezes elegem um falso, e o posto da verdade.
   O juiz do acaso foi calibrado com um segundo erro a 300 bytes ou mais; no denso, não se sabe.
2. **O juiz novo**, ajustado na cópia, que ensinou o filme melhor que o próprio filme: a soma da evidência da fase 1 ao longo do trecho lido, comparada com "até onde
   chegou", que hoje é a melhor pista: posto 0,42 a 28 bits, 0,22 a 300 e 0,10 a 1.000
   (0 = primeiro, 0,5 = acaso).
3. **Validação nos íntegros do filme**, com o limiar recalibrado lá: número do laboratório não se
   transfere (`LABORATORIO.md`).

**Entra no `reparador.c` só se** baixar o posto da verdade em P e B do filme e não eleger nenhum
falso nas listas sem a verdade.

**Feita em 2026-12-23 em P e B** (`LABORATORIO.md` §6). O posto da verdade no filme baixa de 0,27 para 0,14
em P e de 0,14 para 0,06 em B, a 300 bits; a 28 bits não muda em P e fica no limite do erro em B. Com o limiar
da cópia, 2 falsos em 240 listas de P sem a verdade, 1 com ela, e nenhum em B. **Não entra no `reparador.c`.**
Com os pixels crus (§9 e §10) a ordem em B melhora mais um pouco, sem mudar a conclusão.

**IDR, no mesmo dia** (`LABORATORIO.md` §7): evidência de 0,0086 por bit, 25 vezes menos que a régua. O posto
baixa de 0,33 para 0,20 a 300 bits e não muda a 28. Nenhum falso em 2.400 listas do filme, mas nenhum certo
eleito com erros a 300 bits ou menos. Também não entra.

## Fase 3 — a busca em etapas, só se a fase 1 passar

Feixe sobre trocas com o juiz novo, primeiro na cópia estragada, com erros cada vez mais juntos.
Mede-se quantos bits seguidos ele conserta certo. No filme, só depois de fechar na cópia um bloco com
a densidade de 3,5%. **Nada entra no `patches.txt` sem a aprovação do usuário.**

## Limites

- O x264 não é o codificador do filme (MainConcept, da Adobe). Padrão achado na cópia é hipótese até
  se confirmar nos quadros íntegros do filme.
- Um quadro consertado não basta: o IDR do GOP dele também precisa estar bom.
- O vídeo auxiliar e as cópias ficam fora do git.

## Ordem e corridas

Fase 0, depois 1.1, que decide o tamanho do resto. As corridas são partidas para nenhuma passar de 10
minutos, com 12 threads. Cada fase termina com o número no `LABORATORIO.md`, também se reprovar.
