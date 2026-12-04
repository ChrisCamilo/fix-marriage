# Plano: o juiz de borda em quadro I (IDR)

Rascunho de 2026-12-04. Nada aqui foi medido ainda, fora o que está citado.

## Por que

O juiz de borda (`CRITERIOS.md` §"Juiz de borda") só vale onde a cadeia de
referência está inteira. Hoje isso dá **4 quadros no filme**
(`data/medidas/alvos_borda.txt`): **125 dos 132 GOPs têm o IDR quebrado**, e
todo P/B deles herda o lixo. Consertar um IDR destrava o GOP inteiro para o
juiz de P/B. É a única alavanca que mexe nos 99%.

## O que já se sabe (`IDRS.md`)

- **124 IDRs quebrados.** 72 acabam o slice cedo sem erro (o resto é
  ocultação, armadilha 59), 48 têm erro de MB e 4 não dão imagem.
- **Onde param** (fileira, 0 a 67): mediana **12**; 41 antes da 10, 57 de 10
  a 19, 18 de 20 a 29, 4 a partir da 30 (1143, 1683, 1773, 1802). Pela
  armadilha 44, o dano começa antes.
- **O QP é constante dentro do IDR** (§10b): MB com QP diferente do MB 0, ou
  I_PCM, é lixo certo. Detector tardio (3 a 388 MBs depois do começo do lixo),
  mas sem falso.
- **Já falhou:** 1 bit no NAL inteiro do 1773 (26.865 "soluções", todas com a
  tarja errada) e do 1143. Eram juízes de tarja e de proxy de imagem, e o
  1683 enganou três vezes proxies de imagem (armadilha 17).
- **O dano vem em rajada** (armadilha 20, `mapa_dano.txt`): zonas com 2–5% de
  bits trocados e arquivo limpo fora delas. No 13, uma zona densa deixou o
  juiz sem escolha (`RASTREIO.md`, 2026-12-04).

## As três perguntas que decidem

1. **O dano perto do corte é esparso?** O juiz precisa de um trecho limpo
   entre um erro e o seguinte maior que a corrida dos falsos. Em zona densa
   (o 13), todo bit isolado esbarra no erro seguinte em menos de um MB, e
   nenhum juiz bit a bit escolhe. Se os IDRs forem assim, o plano para na
   fase 0.
2. **O que faz o papel da referência?** Em P, subtrair o mesmo bloco do quadro
   anterior tira a borda que a cena já tem; sem isso o limiar das fileiras de
   cima não valia para as de baixo (3381: 2,55 contra 1,32). Um IDR não tem
   quadro anterior utilizável: o GOP de antes quase sempre está quebrado.
3. **De onde vem o limiar?** Metade dos IDRs para até a fileira 12, e as
   fileiras medidas começam na 11: quase nenhum genuíno no próprio quadro. O
   limiar emprestado errou a verdade em 4 de 34 em P.

## Fases

### Fase 0 — piloto no 1773, a pergunta 1 (~30 min)

O 1773 é o caso mais favorável: para na fileira 58, então tem ~47 fileiras
genuínas acima (limiar do próprio quadro, sem empréstimo), e já foi muito
estudado (`docs/planos/fechados/PLANO_ESCAPES_1773.md`). Rodar o `avanco` de 1 bit na
janela antes do corte e o juiz com a referência zerada (R0, abaixo) e
`BORDA_PERFIL`.

- **Corridas planas** (dezenas de candidatos com corrida parecida, todos
  parando logo), como no 13: o 1773 está em zona densa. Repetir num segundo
  IDR de parada alta (1143 ou 1802). Se der igual, **parar o plano** e
  registrar que os IDRs não se abrem bit a bit com este juiz.
- **Um candidato destacado:** seguir para a fase 1. Não propor o bit antes
  do banco: um destacado sem validação é o 1683 de novo.

### Fase 1 — banco de dois bits nos IDRs íntegros, as perguntas 2 e 3

IDRs com cena: 2333, 3319, 3348, 3368, 3397. O 0 e o 3426 são fades lisos e
entram só como controle de piso. Por IDR, dois cenários **realistas**:

- primeiro bit onde os quebrados param: fileiras 10–20, e alguns em 30–50;
- segundo bit 10–20% do NAL adiante, que fica (armadilha 67);
- `avanco` **sem** `PISO_TARJA` (armadilha 68).

Ao todo, 15 a 20 casos. O `banco.py` do scratchpad faz isso com `SEGUNDO=` e
`SEM_PISO=1`; ele vira `tools/medidas/banco_juiz.py` se o plano seguir.

**A referência**, três candidatas, medidas lado a lado sobre o mesmo
`BORDA_PERFIL`:
- **R0:** sem subtração; só o excesso cru.
- **R1:** linha de base espacial, ou seja, o excesso típico de cada coluna
  nas fileiras genuínas do próprio quadro.
- **R2:** o quadro anterior de exibição, quando íntegro. Só existe no banco
  (3348, 3368, 3397 e 3426 vêm depois de GOP inteiro); serve de teto, para
  saber quanto se perde sem referência.

**O limiar:**
- 2× o p99 dos genuínos do próprio quadro, como em P, quando há ≥ 20 blocos;
- para os que param cedo, emprestado dos IDRs bons, com a taxa de erro medida
  como em P (`BORDA_GENUINO_REF`), e sempre DÚVIDA.

**Medir também o veto do QP.** Testar se a corrida que para no primeiro MB com
QP diferente do slice (ou I_PCM) ajuda. Pela §10b, ele não erra, mas chega
tarde; a pergunta é se corta falsos que a borda deixa passar.

**Medir também o consumo** (armadilha 69, `PLANO_JUIZ_RITMO.md`). O juiz de
ritmo do `borda` não serve aqui como está. Ele mede contra um irmão íntegro
do mesmo GOP e tipo, e cada GOP tem um IDR só. Mas a regra que o sustenta vale
em I: IDR de conteúdo real consome 100% do NAL (2333, 3319 e 3426, correção
da armadilha 36), e o IDR 29 atravessou 7.000 MBs com 2 KB (armadilha 38).
Duas réguas para testar no banco:
- **o veto de fechar cedo** (`CONSUMO=n`): quem completa o quadro e deixa
  bytes sem ler é atalho. Não vale em quadro liso: o IDR 0, fade preto,
  fecha com 18% do NAL. O 3426, fade com imagem, consome 100% e serve de
  controle;
- **a curva da própria base**: os bytes por MB das fileiras certas, acima do
  bit, contra os do candidato depois dele. É o plano B da fase 0 do ritmo e
  ainda não foi medido em quadro nenhum.

Como no ritmo, é veto, nunca nota (armadilha 53).

**Critério para seguir:**
- a verdade nunca REPROVADA com o limiar do próprio quadro;
- MELHOR sozinha em pelo menos 80% dos casos;
- folga de pelo menos 1,3× para a seguinte.

Abaixo disso, o juiz em I serve só para ordenar e mandar para o olho, e o
plano termina com isso documentado.

### Fase 2 — porte para o C

O `modo_borda` hoje recusa o IDR ("não há referência anterior"). Falta:
- a referência escolhida na fase 1;
- o limiar por tamanho do genuíno;
- talvez `BORDA_TOPO` menor em IDR, porque a tarja de cima de um IDR acaba
  na fileira 7, e as fileiras 8–10 são genuínas que hoje ficam de fora;
- o veto do QP, se a fase 1 mostrar ganho. Ele pede o QP por MB do
  libavcodec, que o `reparador.c` ainda não lê.

Testes sintéticos, regressão com um caso de IDR e `THREADS=1` igual
(`fm-build`).

### Fase 3 — a fila real

Do `mapa` de hoje, IDRs quebrados em ordem de parada decrescente: primeiro os
4 a partir da fileira 30, depois os 18 de 20–29. Por IDR:
1. as três conferências do `fm-varredura`;
2. `avanco` sem piso de tarja, na janela antes da sujeira que o perfil
   mostra, e não antes do corte;
3. o juiz.

Um MELHOR com folga vira proposta de lote (`fm-lote`), com a imagem para o
usuário. Cada IDR consertado entra no `alvos_borda.py`, e o GOP dele vira fila
do juiz de P/B.

## O que pode dar errado

| risco | armadilha | defesa |
|---|---|---|
| IDRs em zona densa, como o 13 | 20 | a fase 0 decide em 30 min, antes de investir |
| a corrida virar o proxy que o 1683 burla | 2, 17, 46 | banco de dois bits antes de qualquer lote; olhar a imagem |
| validar com um bit só | 67 | segundo bit adiante em todo caso do banco |
| piso de tarja vetar a verdade | 68 | `avanco` sem `PISO_TARJA` |
| achar o bit no lugar onde o decodificador para | 44, 60 | janela pela sujeira da imagem em modo limpo, não pelo corte |
| cena lisa esconder lixo pastel | ponto cego do 1297 | olhar os MELHOR sobre região lisa |

## Custo

| fase | tempo | condição |
|---|---|---|
| 0 | ~30 min | decide se o resto vale |
| 1 | algumas horas de máquina (o `avanco` em IDR decodifica um quadro só, é rápido) e uma sessão de análise | |
| 2 | uma sessão | só se a fase 1 passar |
| 3 | por IDR, minutos de máquina e o olho do usuário em cada lote | |
