# Plano: o juiz de ritmo (bytes por MB contra um irmão íntegro)

Rascunho de 2026-12-04. Os números citados foram medidos no 2359 nesse dia
(`RASTREIO.md`); o resto ainda não foi medido.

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
- **O teste é um decode só:** cortar o NAL do candidato em `b0 + R_MIN × E`
  e ver até onde ele chega. A verdade precisa de pelo menos ~`E` bytes para
  ir de `m0` a `m1`, então, cortada antes, para antes de `m1`. Se o
  candidato cortado ainda chega a `m1`, ele cobriu o trecho com menos de
  `R_MIN` do ritmo do irmão: **REPROVADO (ritmo)**. Funciona com ou sem
  linha de erro.
- **O lado lento** (fabricar resíduo, 52): só mede quem tem `log_bytestream`
  (`r = (len − bytestream − b0) / E`). `r > R_MAX` reprova. Sem linha de
  erro, fica sem medida desse lado.
- **Trecho curto não se julga:** com `m1 − m0` < 240 MBs (duas fileiras), a
  razão é ruído, e o candidato fica **SEM MEDIDA de ritmo**, sem veto.

No 2359, com o 2355 de irmão: o MELHOR do estágio 1 (`77467445 0`, `b0` =
18.933, `m0` ≈ 4.703, `m1` = 5.152) gastou ~800 bytes onde o 2355 gasta
~2.780, ou seja `r` ≈ 0,29 (com o 2357, ~3.050 e 0,26). A cadeia de quatro
deu `r` ≈ 0,1. Entre os dois irmãos, o trecho difere ~10%.

## O irmão

O quadro íntegro (8.160 no `mapa`) do **mesmo GOP**, com o mesmo
`nal_ref_idc` (B com B, P com P) e o tamanho mais perto do alvo. A curva é o
`corta` dele a cada 250 bytes (~140 decodificações, segundos), guardada por
GOP. `RITMO_IRMAO=n` força outro. Sem irmão íntegro, por exemplo num GOP de
IDR quebrado, o juiz fica fora, com aviso.

## Fases

### Fase 0: medir antes de escrever C (~1 h, Python sobre o `reparador.exe`)

Script no scratchpad. Para cada caso, roda o `corta` do candidato numa cópia
do `patches.txt` e calcula `r`.

1. **A banda natural:** a curva dos B íntegros do GOP 2333 (2351–2357) e de
   2 ou 3 P, uns contra os outros, trecho a trecho de 240 MBs. Dá quanto `r`
   varia entre quadros certos, e daí os `R_MIN` e `R_MAX` iniciais (a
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
- a banda natural deixa uma margem entre `R_MIN` e o `r` dos falsos.

Se a banda dos irmãos for larga demais (a cena muda entre B do mesmo GOP), o
plano B é a curva da própria base, ou seja, o ritmo das fileiras de cima do
alvo. Isso volta à fase 0.

### Fase 1: o porte para o C, dentro do modo `borda`

- O ritmo entra no `borda`, que já decodifica cada candidato, e não no
  `avanco`, que continua ordenando por MB alcançado (armadilha 53).
- Em `src/juizes.c`:
  - `ritmo_curva_bytes(curva, n, mb)`: interpolação da curva;
  - `ritmo_veredito(b0, m0, m1, corte_mb, r_min, ...)`;
  - testes sintéticos no `testes_juizes.c`.
- No `src/reparador.c`:
  - a curva do irmão no começo do `borda` (escolha automática, ou
    `RITMO_IRMAO`);
  - um decode cortado a mais por candidato, só para os que não foram
    reprovados pela borda (no 2359, ~2.000 × 1 decode, segundos);
  - coluna nova na saída: `ritmo 0,29 REPROVADO (ritmo)` ou `ritmo 0,93`;
  - variáveis: `RITMO_MIN`, `RITMO_MAX`, `RITMO_IRMAO`, e `BORDA_SEM_RITMO=1`
    para comparar com o juiz antigo.
- O veredito: um REPROVADO (ritmo) não concorre ao MELHOR, e a corrida dos
  outros decide como hoje. Se nenhum sobrar, a saída diz isso, e não elege o
  melhor dos rápidos.
- Prova (`fm-build`):
  - o caso `borda` da regressão muda de saída pela coluna nova. Regravar a
    referência num commit `test:` próprio, dizendo por quê; os outros 27
    modos ficam iguais;
  - `THREADS=1` igual ao padrão;
  - `confere_doc` (o bloco de cada função mudada).

### Fase 2: o 2359 de novo

Rejulgar o `av.txt` do estágio 1 (sem rodar o `avanco` de novo). A base
segue o irmão até onde para, nos bytes ~19.700–20.000, então o bit
verdadeiro deve estar perto desse ponto, não centenas de bytes antes.

- **Um MELHOR com ritmo e folga:** a imagem para o usuário, as conferências
  do `fm-lote` e a proposta de lote.
- **Nenhum sobra:** o erro não se abre com um bit, e o 2359 fica registrado
  assim.

Rejulgar também o 13 (zona densa), só para ver se o ritmo muda o quadro de
lá.

### Fase 3: documentos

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
| irmão de cena diferente, banda larga | 4, 15 | fase 0 mede a banda antes; plano B com a curva da própria base |
| quadro liso termina com pouco dado | 36 | sem veto quando o irmão anda mais de ~1 MB por byte (fade) |
| vetar a verdade que para perto de outro erro | 68 | trecho curto fica sem medida; o banco tem dois bits |
| validar com bit único | 67 | o banco de dois bits, como na borda |
| controle depois do código | 36 | fase 0 inteira antes do C |

## Custo

| fase | tempo |
|---|---|
| 0 | ~1 h (cortas em Python; o banco já existe) |
| 1 | uma sessão, se a fase 0 passar |
| 2 | minutos de máquina; o olho do usuário se sair MELHOR |
| 3 | junto da 1 e da 2 |
