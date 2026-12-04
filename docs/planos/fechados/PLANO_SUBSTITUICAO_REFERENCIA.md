# Plano 3 — Substituir a referência para assistir

**Fechado em 2026-12-04** (ao separar os planos): as ferramentas existem
(`tools/reconstrucao/`, skill `fm-reconstrucao`), e aplicar ao filme ficou de
fora por decisão do usuário.

**Estado: uma amostra feita (IDR 1773, 2026-10-02); não aplicado ao filme, por decisão do usuário** (proposto em 2026-09-23). Um dos três planos para o
dano denso dos IDRs quebrados; os outros são
[`PLANO_JUIZ_ENCODER.md`](PLANO_JUIZ_ENCODER.md) e
[`PLANO_ANCORA_CAUDA.md`](PLANO_ANCORA_CAUDA.md).

**Isto não é reparo de bits.** É reconstrução visual, do lado do
`remontar.py`: não afirma nada sobre bits, não toca no MP4 e não escreve no
`patches.txt`. Todo quadro produzido assim fica registrado no
`data/reconstrucao/remontados.txt` como reconstrução.

## Por que este plano existe

- **A busca de bits está esgotada** com os métodos atuais: 85 IDRs quebrados
  sondados, dano denso em todos; 99% dos P/B quebrados dependem de IDR
  quebrado (RASTREIO.md, "Quadros P e B: censo").
- **Muitos P/B têm o próprio dado bom.** 819 quadros P/B dentro de GOP de IDR
  quebrado leem os 8.160 MBs sem erro nem ocultação: a imagem deles só sai
  errada porque a referência está errada.
- **O vídeo assistível hoje tem 168 quadros (5,6 s).**

## A ideia

Decodificar o GOP **trocando a imagem do IDR por uma reconstruída**. Os P/B
íntegros aplicam o movimento e o resíduo **verdadeiros** em cima dela. Onde o
substituto estiver certo — a parte de cima limpa do próprio IDR, que no 1773
são 85% das fileiras — os P/B saem certos; onde for estimado, saem
plausíveis, com erro que se propaga com o movimento.

O JM é código aberto e está compilado no scratchpad: dá para injetar a imagem,
coisa que a libavcodec não permite.

## Passos

1. **Modificar o JM** para aceitar "troque a imagem decodificada do quadro N
   por este YUV" antes de ela entrar no DPB como referência (na gravação da
   imagem decodificada). Mudança pequena, isolada, atrás de uma opção.
2. **Montar o IDR substituto:**
   - fileiras de cima: o próprio IDR decodificado, até a fronteira certa
     (primeiro MB com QP diferente, I_PCM ou parada — IDRS.md, seção 10b);
   - o resto, pela ordem de preferência: o quadro vizinho de exibição, se for
     bom; propagação inversa a partir de um quadro íntegro seguinte, desfazendo
     o movimento com os vetores dos P/B íntegros (a ideia 5 da lista); ou
     preenchimento a partir das bordas;
   - tarja pintada em `Y=16`, `U=V=128`.
3. **Decodificar o GOP com a substituição e medir:**
   - a tarja dos P/B (em quadro P ela é cópia da referência — deve sair 16);
   - continuidade entre quadros consecutivos;
   - inspeção visual por GOP, em resolução cheia.
   - Um P de referência com dado quebrado corta a sequência a partir dele:
     escolher GOPs pelo comprimento das sequências de P/B íntegros.
4. **Começar pelos GOPs de IDR com mais parte de cima limpa:** o 1773 (85%) e
   os de 50–80%. Depois, os demais onde houver fonte para a parte de baixo.
5. **Entregar como vídeo assistível:** estender o `remontar.py`, registrar
   cada quadro no `remontados.txt` (origem do substituto e de onde veio cada
   região) e medir o ganho em segundos assistíveis contra os 5,6 s de hoje.

## Custo e riscos

- **Custo:** 2–3 dias até o primeiro GOP.
- **Risco:** o erro do substituto se propaga com o movimento ao longo do GOP
  (até 29 quadros). Cena parada funciona bem; cena com movimento degrada. O
  critério é visual e fica declarado como reconstrução.
- **Risco de confusão:** nada disto pode ser contado como "quadro consertado".
  RESULTADOS.md separa sempre "consertado por reparo", "já estava intacto" e,
  agora, "reconstruído".

## Onde registrar

Ferramenta e decisões no README.md (seção de arquivos); quadros produzidos no
`data/reconstrucao/remontados.txt`; segundos assistíveis no RESULTADOS.md, em linha
própria de reconstrução.

## Amostra: o IDR 1773 completo até a tarja (2026-10-02)

Feita à mão e depois virada ferramenta (`tools/reconstrucao/reconstroi_faixa.py`, que a
reproduz byte a byte). **Não entrou no vídeo nem no `data/reconstrucao/remontados.txt`** —
o usuário pediu a amostra e decidiu não estender ao filme por ora.

- **Real:** o IDR decodificado em modo limpo (`-ec 0 -skip_loop_filter all`)
  até o primeiro MB quebrado — fileiras 0–56 e a 57 até a coluna 99 (~85% do
  quadro). O primeiro MB quebrado (coluna 100, MB 6.940) foi apontado pelo
  usuário: um artefato quase imperceptível no cinza que o `mapa` e o QP não
  acusam (eles só pegam o MB 6.950).
- **Tarja de baixo** (da linha 962): Y 16, croma 128 — conhecida.
- **A faixa estimada** (linhas 912–961 a partir da coluna 100, ~50 linhas, <5%
  do quadro): cada bloco de 16 colunas continua a imagem de cima na direção
  local da estrutura — o deslocamento que melhor leva as 16 linhas de cima nas
  16 seguintes; bloco liso herda a mediana dos vizinhos, e a direção passa por
  uma mediana de 5 blocos. A direção única (45° no quadro todo) entortava o
  poste branco vertical; sem a mediana, a moldura ficava com emendas
  verticais entre blocos.
- **Resultado:** a moldura e os reflexos descem contínuos até a tarja, o fundo
  segue liso, o poste fica vertical; o player hoje estica a última linha boa
  (listras) e enche a tarja de listras. Imagens no scratch, fora do git.

Limites: a faixa é estimada — objeto que entrasse por baixo não apareceria.
Para o filme, falta achar sozinho a fronteira real/lixo de cada IDR quebrado
(aqui foi o olho do usuário) e, nos GOPs, usar o quadro reconstruído como
referência dos P/B (os passos 1 e 3 acima).

    python tools/reconstrucao/reconstroi_faixa.py 1773 57 100 <saida.yuv>

## O passo 3 na amostra: o IDR em I_PCM sob o GOP (2026-10-02)

Para os P/B usarem o quadro completo como referência, ele vira um IDR novo:
a imagem decodificada **com** o filtro de blocos e completada, recodificada
com os 8.160 MBs em I_PCM, num PPS 1 igual ao do filme mas em CAVLC (em CABAC
o I_PCM reinicia o motor a cada MB), e o GOP original decodificado sobre ele.
Ferramenta: `tools/reconstrucao/idr_pcm.py` (a amostra ficou só no scratchpad e se perdeu;
refeita em 2026-12-03 com o mesmo resultado).

- o IDR novo tem 3.126.727 bytes (o original, 34.313) e decodifica
  **exatamente** na imagem alvo (pixel 0 não existe em PCM: piso 1);
- quadros de exibição 0–10: a tarja de baixo vai de ~190 (listras) a
  16–17,5 e o fundo fica limpo;
- do 12 em diante a tarja volta a subir (60, 112, … 165): a cadeia de P do
  arquivo está quebrada (o 1774 para no MB 1.087, o 1778 no 772), e cada P
  quebrado oculta copiando blocos com vetores estimados sobre referências já
  erradas — o "tremido" que se acumula pela cadeia. Faltaria reconstruir cada
  P em cadeia.

**Não aplicado ao filme**, como a faixa. É fluxo derivado, não reparo.

    python tools/reconstrucao/idr_pcm.py 1773 57 100 1802 <dir_saida>
