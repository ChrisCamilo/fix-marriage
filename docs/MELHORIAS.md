# Melhorias no reparador

O que foi feito no `reparador.c`, o que está pendente e o que foi descartado
depois de medido.

### Feitas

1. **Janela dupla** — buscar também no início do NAL. Feito, e não é opcional:
   quando o corte cai antes do byte ~64 a janela `[corte-j, corte+3]` colapsa e
   essa é a única busca que de fato acontece. Resolveu 7 dos 45 IDRs.
2. **Paralelização da enumeração exaustiva** — feita, com saída byte a byte
   idêntica à sequencial (mesmo SHA-256), validada em 6 e 10 threads:

   | threads | tempo (71 IDRs) | ganho | eficiência |
   |---|---|---|---|
   | 1 (sequencial) | 2064 s | 1,0x | 100% |
   | 6 | 430 s | 4,8x | 80% |
   | 10 | 319 s | 6,5x | 65% |
   | **12 (default)** | **298 s** | **6,9x** | 58% |

   Controlada por `THREADS`, teto em `núcleos-2`. O ganho satura perto de 7x:
   de 10 para 12 threads são só 6,6% a mais de velocidade por 20% mais threads.
   O default 12 é escolha deliberada de priorizar o relógio sobre a eficiência.
   A saturação indica gargalo serial por IDR — `acha_corte`, a decodificação de
   checagem e a ordenação final — que é o que a melhoria 3 atacaria. Desenho e
   justificativa em `PARALELIZACAO.md`. **Não** mexer no `thread_count` do
   libavcodec — ver seção 1 daquele documento.
3. **Janela própria para o 2º bit no `avanco`** (2026-09-23) —
   `JANELA2=ini:fim`, só com `k = 2`. O 1º bit sai da faixa principal
   `[ini,fim)`, o 2º de `[ini2,fim2)` e sempre depois do 1º; os dois em bytes do
   NAL, e o corte do enchimento vale para os dois.

   ```bash
   JANELA2=32560:34317 ./reparador.exe "$MP4" index.txt $SB/pt.txt avanco 1773 2 32560 32720 $SB/saida.txt
   ```

   Existe porque o primeiro bit errado é localizável (curva de truncamento,
   imagem, avanço de 1 bit) e o segundo não: fica em qualquer lugar depois. No
   IDR 1773 isso separa 17 M pares de ~99 M que uma faixa única até o fim do
   NAL daria. Conferido: com `JANELA2` igual à faixa principal a saída é byte a
   byte a mesma de sem ela; numa janela assimétrica pequena saem exatamente os
   476 pares da conta, todos com a mesma nota que têm na varredura comum.
   Sem `JANELA2` nada muda (regressão inteira com o mesmo SHA-256).
4. **Saída do `avanco` guarda as melhores, não as primeiras** (2026-09-23).
   O arquivo tinha teto fixo de 40.000 linhas preenchido na ordem da
   combinação; no IDR 1773 passaram 305.175 pares e o de melhor nota (7.652)
   ficou de fora — ordenar o arquivo não o recuperava. Agora, passando do teto,
   ficam as de **maior nota** (empate no corte pela ordem da combinação), e o
   arquivo segue em ordem de combinação e no mesmo formato (o `encadeia.py` lê
   igual). O teto virou `TETO=n` (0 = sem limite), e o stdout ganhou as **5
   melhores** combinações. Conferido: abaixo do teto o arquivo sai byte a byte
   igual ao de antes; com `TETO` 100, 500, 605 e 0 sai exatamente o top-N
   esperado, calculado à parte a partir da varredura completa. Muda o stdout
   dos três casos `avanco_*` da regressão (as 5 melhores), e só deles.
5. **Prefixo sintético no `avanco` e no `corta`** (2026-09-30) —
   `PREFIXO=arquivo`, gerado por `tools/buscas/prefixo.py <alvo> <arquivo>`.
   É a versão possível da melhoria 2 (não redecodificar o prefixo da cadeia),
   sem a contaminação do `WARM` (item 6 das descartadas). O contexto continua
   novo a cada candidato; o que muda é o que se manda antes do alvo. A leitura
   CABAC do alvo não depende dos pixels das referências, só da **estrutura** do
   DPB (quadros, `frame_num`, POC, marcação), que vem dos cabeçalhos. Então cada
   quadro anterior vira um NAL com o mesmo cabeçalho (do arquivo remendado) e o
   corpo todo pulado, e os de `nal_ref_idc` 0 saem da cadeia.

   **Conferido no fim do GOP 0:**
   - a base: com o prefixo, o MB de parada é o mesmo do `mapa` nos 16 quadros
     do 13 ao 28;
   - as seis buscas de 1 bit de 2026-09-30 (17, 19, 21, 23, 27 e 28, 85.640
     combinações) saem com o mesmo histograma e o mesmo arquivo, com **uma**
     exceção.

   A exceção está no cabeçalho do 17: o bit que leva o POC de 36 a 164 sem
   prefixo parava no MB 1.151 e com prefixo não sai quadro (−1). Sem os B, o
   quadro não é emitido. **Então a faixa começa nos dados do slice.** Uma
   troca de cabeçalho mexe na saída e no DPB, que é justamente o que o
   prefixo simplifica.

   A imagem do alvo não é a verdadeira. Por isso o `reparador` recusa o
   `PREFIXO` fora do `avanco` e do `corta`, e junto de qualquer piso de
   imagem: serve para achar candidato, e o candidato se confere depois sem
   ele.

   **Ganho medido:**

   | medida | sem prefixo | com prefixo |
   |---|---|---|
   | 1 thread, alvo 28 (ms por combinação) | 85 | 17 |
   | 12 threads, alvo 19 (combinações/s) | 125 | 243 |
   | 12 threads, alvo 23 (combinações/s) | 82 | 196 |

   A composição dos 17 ms: ~0,8 ms para montar o decoder, ~4 ms o IDR, ~0,6 ms
   cada sintético (14 no 28) e ~4 ms o alvo.

   Com o prefixo a vazão **satura em ~6 threads**, e é da máquina, não do
   processo:
   - 223/s com 6 threads, 205/s com 20, 192/s com 26;
   - três buscas simultâneas de 6 threads dão ~214/s no total.

   As threads ficam em código de usuário (74 s de CPU em 12 s, só 8,8 s de
   kernel), mas cada combinação custa o dobro de CPU com 12 threads. É
   contenção de memória: cada decodificação percorre dezenas de MB de quadros.

   **Testado e descartado no mesmo dia:**
   - reaproveitar o contexto com `avcodec_flush_buffers`: quase não ganha, e
     uma nota mudou (68 reprovadas em vez de 69, no 19). É a dependência de
     história do `WARM` de novo;
   - desligar a ocultação de vetor (`error_concealment` = 2) ou a deblocagem:
     nenhum ganho, dentro do ruído.

6. **Reuso do decodificador no `avanco`** (2026-12-23) — cada candidato abria um
   decodificador e relia o GOP desde o IDR. No 2359, com `PREFIXO`, cortar o
   alvo no byte 200 custava o mesmo que lê-lo inteiro: o tempo ia quase todo na
   cadeia. Alvo com `nal_ref_idc` 0 não entra no DPB, então cada thread lê a
   cadeia uma vez e manda os candidatos em seguida (`decodifica_sessao`).

   | 2359, 12.000 candidatos | tempo | por segundo |
   |---|---|---|
   | antes | 36,6 s | 328 |
   | **reuso, 12 threads** | **5,9 s** | **2.040** |
   | reuso, 20 threads | 5,0 s | 2.410 |

   Vale para 2.422 dos 3.445 quadros. Fica no caminho antigo: IDR e quadro de
   referência, troca antes do byte 16 (cabeçalho), pisos de imagem, `CONSUMO`,
   `FOLGA`, e o alvo que o decodificador nem emite (o 3041 e o 3187, onde o
   reuso daria nota a quadro que não sai). Prova: arquivo e saída idênticos aos
   do programa anterior em 58.680 candidatos de seis quadros (2335, 2359, 2360,
   2361, 14 e 16) e numa amostra de 93 quadros sorteados, em `THREADS=1` e com
   20. Em toda corrida, 1 em 500 candidatos roda também do zero, e nota
   diferente para a corrida sem gravar (`SESSAO_CONFERE`).

   **É o `WARM` (item 6 das descartadas) com outra nota**, e só vale por causa
   dela. O `WARM` alimentava juízes de imagem, e um candidato que falha deixa
   ocultação que contamina a imagem do seguinte. Aqui a nota é o macrobloco
   lido, que não depende de pixel nenhum, e a troca no cabeçalho (`frame_num`,
   POC) fica no caminho antigo. **Nunca ligar a sessão a um juiz de imagem**
   (pisos, `vizinho`, `borda`): a reprovação de 2026-09-14 continua valendo lá.

   **O que sobra**, por candidato e por thread: ~3 ms, dos quais 1,3 é abrir e
   ocultar o quadro, 1,7 é reler o começo do alvo e só ~0,04 é o trecho depois
   do bit. Um leitor CABAC próprio, que guardasse o estado no bit e não montasse
   imagem, pagaria só o último (estimativa, não medida).

### Pendentes

3. **Cache do estado do decoder na âncora** — impossível como descrito, e a
   versão possível foi medida e descartada. Ver item 6 abaixo. Não tente. O que
   deu certo foi baratear o prefixo em vez de guardá-lo (item 5 das feitas) e,
   só para a nota de macrobloco, reusar o decodificador (item 6 das feitas).
4. **Paralelizar a busca com parada antecipada** (`busca1`) — ainda sequencial.
   Exige a regra do menor índice descrita em `PARALELIZACAO.md`, porque com
   múltiplas soluções "a primeira que chegar" escolheria bit errado.
5. **Encadear pela fronteira de MB limpo, não pelo MB alcançado** (proposto
   2026-09-23, a partir do 1773). Cada estado se decodifica em modo limpo
   (`-ec 0 -skip_loop_filter all`, armadilha 60); a **fronteira** é o primeiro
   MB, na ordem de varredura, com artefato — a certa pelo gabarito de sintaxe
   (QP diferente do slice, I_PCM), a provável pelos juízes de imagem por MB
   (degrau de borda, croma por MB, custo em bytes). A janela da etapa são os
   bytes dos MBs entre (fronteira provável − 2 ou 3) e a fronteira certa, pela
   curva do `corta` no estado atual: dezenas de bytes. Nota do candidato:
   quanto a fronteira avança; veto se sujar MB que estava limpo; desempate
   pelos MBs com artefato que sobram na fileira. Feixe de 10–20 ramos,
   candidatos de saída idêntica fundidos, 2 bits na janela só se 1 não
   avançar. Nada entra no `patches.txt` por etapa: só a cadeia que termina com
   tarja 16/0, os 8.160 MBs no QP do slice, zero ocultados e o slice acabando
   exatamente no fim dos dados. Antes de implementar: conferir o QP constante
   no trecho limpo dos 131 IDRs e calibrar os juízes de imagem em modo limpo.

   Acrescentado depois da análise no JM (RASTREIO, "IDR 1773 no JM"): o trace
   do JM dá a sintaxe de cada MB e serve de juiz por MB — `mb_qp_delta ≠ 0` e
   I_PCM são lixo certo; nível de coeficiente muito acima das fileiras de cima
   nas mesmas colunas é lixo provável (no 1773 denunciou a coluna 101, nove MBs
   antes do I_PCM). E **antes de qualquer busca de k bits, contar o dano já
   visível no NAL** (violações de escape antes dos últimos ~8 bytes, onde os
   quadros bons também as têm): se passar de k, a
   busca não fecha — no 1773 isso teria poupado as 5 h das opções a, b e c.

   **Calibração com dano sintético (2026-09-23).** Bit aleatório trocado nos 6
   IDRs íntegros e decodificado em modo limpo; o rótulo de cada MB (igual ou
   diferente do original) é exato. Scripts no scratchpad: `calib.py`,
   `mudanca.py`, `ranking2.py`.

   | medida (900 bits aleatórios) | resultado |
   |---|---|
   | bits que dessincronizam o resto do slice | 892 (99%); 8 estragam só alguns MBs e a leitura segue igual |
   | onde o pixel começa a mudar | **no próprio MB do bit** (dano mediano 5 níveis nele, 15+ nos seguintes) |
   | QP/I_PCM denunciam | em 66%, com atraso de 3 / 20 / 62 MBs (p10/p50/p90) |
   | o ffmpeg para de ler | 8 / 59 / 177 MBs depois do bit |
   | degrau de borda, limiar fixo p99,9 | pega 82%, atraso mediano 7 MBs, **mas dispara falso nos 6 quadros íntegros** |
   | degrau 2 de 3 MBs, p99,99 | 0 disparos falsos, pega só 43%, atraso mediano 27 |
   | croma dentro do MB / salto de croma | pegam 3–23%, atraso de 50+ MBs — inúteis aqui |
   | ponto de mudança (soma da razão de verossimilhança, bom calibrado no próprio quadro) | acerta ±10 MBs em ~45%; dispara falso na transição cena → tarja |

   **O teste decisivo — o candidato certo ganha?** Dois bits estragados (A e B,
   B de 30 a 400 bytes depois de A, mediana 245) em 30 casos; todos os 512
   flips de 1 bit em ±32 bytes de A; o certo é o que desfaz A:

   | critério de ranking | certo em 1º | no top 5 | no top 20 |
   |---|---|---|---|
   | fronteira certa (QP / I_PCM / parada) — é o "MB alcançado" | 1/30 | 3 | 6 |
   | sequência limpa pelo degrau de borda | 4/30 | 10 | 15 |
   | comparação pareada nos mesmos MBs | 1/30 | 2 | 6 |
   | oráculo (MBs iguais ao original) | 30/30 | 30 | 30 |

   **Por quê:** 245 bytes numa cena detalhada são poucos MBs — o candidato
   certo ganha só **7 MBs limpos (mediana)** antes de B quebrar tudo de novo,
   enquanto o lixo dos rivais passa **~50 MBs** pelo juiz antes de ser pego. A
   vantagem do certo some dentro do atraso do juiz. **Com os juízes de hoje, o
   encadeamento guloso não acha o bit certo em dano denso**, e o feixe só
   ajuda em parte (o certo está no top 20 em metade dos casos). O que falta é
   juiz com atraso de poucos MBs; o candidato natural é o vizinho temporal
   íntegro (o quadro exibido logo antes ou depois tem quase a mesma imagem), a
   medir no mesmo banco sintético antes de qualquer implementação.

   **Vizinho temporal, medido (2026-09-23).** Juiz: para cada MB, a menor
   diferença média contra o quadro exibido logo antes, com busca de
   deslocamento em ±12 px (`tempo.py`). O vizinho anterior pertence ao GOP de
   trás e não depende do IDR — é o caso realista. Nos IDRs bons:

   | par | diferença dos MBs bons (p50 / p99,9) |
   |---|---|
   | 3397 ← 3393 | 1,0 / 9,2 |
   | 3426 ← 3425 | 2,2 / 15,4 |
   | 3348 ← 3344 | 5,1 / 47,8 (movimento) |
   | 3368 ← 3365 | **36 / 145 — corte de cena, inútil** |
   | 2333, 3319 | vizinho anterior decodifica com erro |

   No teste de 2 bits a ~245 bytes (24 casos nos 3 pares sem corte, 512
   candidatos): **o certo fica em 1º em 0 a 4 de 24** conforme a forma de usar
   o sinal (sequência limpa, soma contínua em 24/60/120/240 MBs, limiares p90 e
   p99). Não resolve: o lixo dos primeiros MBs depois do bit difere 5–15
   níveis, dentro do ruído de movimento entre quadros.

   **O regime em que o encadeamento funciona.** O mesmo teste com o 2º bit a
   1.500–4.000 bytes (mediana 3.300; 12 casos, 256 candidatos):

   | critério | certo em 1º | top 5 |
   |---|---|---|
   | sequência limpa pelo degrau de borda | **7–9 de 12** | 11 |
   | pareado nos mesmos MBs | 7–8 de 12 | 10 |
   | fronteira certa (QP / parada) | 4–6 de 12 | 10 |

   **Conclusão:** encadear bit a bit funciona quando os bits errados estão
   espaçados (milhares de bytes — o certo ganha centenas de MBs e vence o
   atraso dos juízes) e **não funciona em rajada** (centenas de bytes — o certo
   ganha ~7–12 MBs, menos que o atraso). O 1773 está em rajada: o 1º bit em
   ~32.700 e três violações de escape em 34.257–34.312, e o vizinho anterior
   dele (1771) decodifica com erro, então nem o juiz temporal existe ali.

   **Juiz de escolha ótima do encoder — refutado (2026-09-24).** O modo que o
   encoder escolheu é o melhor também no lixo (a imagem se ajusta ao modo);
   atraso mediano 52–84 MBs. Detalhes e a lição (juiz só com a saída do
   decodificador é autoconsistente) em `docs/planos/fechados/PLANO_JUIZ_ENCODER.md`.

6. **Consertar um erro de cada vez, julgado por bits lidos** — medido em 2026-12-23 e
   descartado: item 8 das descartadas.

### RETRATADA: "o modelo de cadeia não serve para todo GOP"

**Esta seção afirmava um defeito que não existe. Fica registrada em vez de
apagada, porque o erro é instrutivo.**

Eu havia concluído que o `decodifica(ancora, alvo)` não conseguia validar o GOP
0: o frame 2 morria com `co located POCs unavailable` e o `panorama`, que
decodifica o GOP inteiro, o emitia sem problema. Propus reformar o critério.

**Estava errado.** Com o `patches.txt` puro o frame 2 decodifica **limpo** em
`FOLGA=0`, e os frames 0 a 9 também. O modelo de cadeia funciona.

Quem quebrava a cadeia era **um bit que eu mesmo tinha adicionado** para
"destravá-la" — um dos 15.537 do IDR 0 que produzem imagem byte a byte
idêntica ao original. A imagem é idêntica; o **bitstream não é**, e o estado que
ele deixa no decoder impede os quadros seguintes.

Três varreduras nos frames 10, 11 e 13 foram invalidadas por isso, e eu
atribuí o zero delas ao modelo em vez de ao meu próprio patch.

O `FOLGA=n` foi implementado antes da retratação e **fica no código**, em 0 por
padrão: é inofensivo, custou pouco, e serve se algum dia aparecer um GOP que
precise mesmo. Testado de 1 a 26 no GOP 0, não muda nada — o que confirma que
não havia problema de lookahead.

### Estudo de velocidade da varredura — medido, não estimado

Com o `panorama` dando o custo puro de decodificação (**4,45 ms por quadro,
1 thread**), a decomposição fecha:

| alvo | cadeia | ms/candidato | composição |
|---|---|---|---|
| IDR 0 | 1 | 5,25 | 4,45 decode + **0,80 montar o decoder** |
| frame 3443 | 17 | 73,41 | 17 × 4,45 = 75,6 — **a cadeia é tudo** |

**O que dá ganho, em ordem de tamanho:**

1. **Escolher alvo de cadeia curta.** Medido: 2.284 cand/s num IDR contra
   **163 cand/s** num frame de cadeia 17. **14x, e é de graça** — só depende de
   qual alvo se escolhe.

2. **Não redecodificar o prefixo da cadeia** (a melhoria 2 deste arquivo).
   Valeria até 94% num alvo de cadeia 17. **Feito em 2026-12-23 para alvo
   não-referência**, sem snapshot: ele não entra no DPB, e os candidatos vão um
   atrás do outro no mesmo decodificador ("Feitas", o reuso do decodificador).
   Para IDR e quadro de referência vale o que segue. **Provavelmente não é
   implementável:** a libavcodec não expõe snapshot nem clone do estado do
   decoder, e o prefixo termina com o DPB carregado de quadros de referência que
   não há como reinjetar. Antes de tentar, confirmar se existe API para isso —
   se não existir, a melhoria 2 deve ser marcada como descartada em vez de
   pendente.

3. **Reusar o `AVCodecContext`** com `flush_buffers` em vez de
   `free_context` + `alloc` + `open2` por candidato. Vale os **0,80 ms**, ou
   seja **15% num IDR e ~1% num alvo de cadeia longa**. Exige revalidar
   `THREADS=1` contra o default, porque o motivo de estar assim é determinismo.

4. **Reduzir o número de candidatos em vez do custo de cada um.** É o que o
   `molde_idr.py` faz: trocou busca por aritmética e fechou 130 de 131
   cabeçalhos sem decodificar nada.

**Um efeito colateral que ninguém esperaria:** consertar cabeçalho deixa a
varredura **mais lenta**. O IDR 3290 rodava a 34.000 cand/s quando morria no
byte 10; depois da correção de cabeçalho os candidatos passaram a decodificar
de verdade e a taxa caiu para **1.747 cand/s**, 20x. Qualquer estimativa de
tempo medida antes de uma correção de cabeçalho está otimista demais.

### Descartada

**Ler esta lista antes de propor ou implementar qualquer aceleração**, e
procurar o nome da ideia no `docs/` e no `git log -S`. Se já foi tentada, dizer
o que mudou desde então, antes de escrever código.

5. ~~**Busca de 2 bits**~~ — implementada e testada: 0 soluções em todas as
   corridas. E o `INVESTIGACOES.md` mostra que a premissa estava errada de qualquer forma.

6. ~~**Contexto aquecido entre candidatos**~~ — implementado atrás de `WARM=1`,
   medido em 2026-09-14, **descartado**. Era a versão possível da melhoria 3.

   A premissa: decodificar um frame **não-referência** (`nal_ref_idc == 0`) não
   altera o buffer de referências, então um contexto que já decodificou
   `âncora..alvo-1` continuaria válido de um candidato para o seguinte — 28
   decodificações viram 1, em 70% dos frames (2395 de 3445).

   O ganho era real: `vizinho 2360 2359 256 3` caiu de **93 s para 3 s** (31x).
   Mas reprovou nas duas validações da seção 7 do `AGENTS.md`:

   | | passo 1, candidato `off 8 bit 2` | reprodutível |
   |---|---|---|
   | `WARM=0`, 1 thread | 0,47 | sim |
   | `WARM=0`, 12 threads | 0,47 | sim |
   | `WARM=1`, 1 thread | 0,46 | sim, mas ≠ referência |
   | `WARM=1`, 12 threads | 0,46 / 0,46 / 0,47 | **não** |

   O dado que fecha o diagnóstico é a última linha: **o mesmo candidato recebe
   nota diferente a cada corrida.** Não é "escolheu outro candidato igualmente
   válido" — a métrica é que tem ruído, e aí o mínimo vira sorteio. O `melhor_ref`
   varre tudo e desempata pelo menor índice, então ordem de varredura não
   explicaria divergência nenhuma.

   Causa: a premissa vale para um frame não-referência **íntegro**. Quase todo
   candidato de uma varredura é lixo, e um decode que falha deixa estado para
   trás (ocultação, buraco de `frame_num`, POC). O resultado do candidato *k*
   passa a depender de quais candidatos aquela thread viu antes — dependência de
   história, que a regra do menor índice não conserta. Com 1 thread o efeito é
   determinístico, mas continua contaminado: por isso ele reproduz a si mesmo e
   não reproduz o `WARM=0`.

   `AV_CODEC_FLAG_LOW_DELAY` foi suspeito e **está inocente**: separando o flag
   do modo (`LOWDELAY=1 WARM=0`), a saída ficou idêntica à de `LOWDELAY=0` nos
   alvos 2358 e 2360. O flag não muda nada.

   Não há limpeza barata: `avcodec_flush_buffers` zera o estado mas leva junto os
   frames de referência, forçando a redecodificação da cadeia que a otimização
   existia para evitar. **A ideia morre no desenho, não na implementação.**

   **Limite dessa conclusão (2026-12-23):** ela vale para nota tirada da
   **imagem**. Para o macrobloco alcançado a história não pesa, e o reuso
   entrou no `avanco` (item 6 das feitas), com conferência em toda corrida.

   Sinal de alerta a guardar: com 12 threads o resultado contaminado sai
   *melhor* (0,42) que o limpo (0,46–0,47). Ruído que melhora a nota significa
   que o contexto sujo empurra o decoder para a ocultação — que copia o frame
   anterior, que é justamente a referência contra a qual se mede.

7. **Regras de vetor de movimento nos quadros P** — implementadas em 2026-12-23 no
   `leitor_pb.h` e **sem ganho de tempo** (28,7 contra 28,4 s): o lixo raramente
   passa dos limites do codificador. Também não servem o ±1 solitário nem as
   partições de vetor igual. Medidas no `RASTREIO.md`, "Regras de vetor nos P".

8. **Consertar um erro de cada vez, julgado por bits lidos** — medido em 2026-12-23. **O
   método funciona, mas o filme não tem quadro para ele.** A troca certa, sozinha, leva a
   leitura até o erro seguinte; se ele estiver longe, ela se destaca. Cinco erros
   plantados em quadros íntegros, e em quantos casos a troca certa saiu em 1º entre todas:

   | distância entre erros | P | B | IDR |
   |---|---|---|---|
   | ~30 bits (zona densa) | 0 de 40 | 0 de 40 | — |
   | 500 bits | 0 de 40 | 2 de 40 | — |
   | 2.000 bits | 15 de 40 | 25 de 40 | 5 de 40 |
   | 5.000 bits | 27 de 40 | 34 de 40 | 18 de 40 |
   | 10.000 bits | 34 de 40 | 38 de 40 | 34 de 40 |
   | 20.000 bits | 39 de 40 | 40 de 40 | 39 de 40 |

   Em setembro, a ~2.000 bits, era 1 a 4 de 30. **No filme:** nos 2.264 P e B e nos 124
   IDRs quebrados, a folga entre o 1º e o 2º colocados nunca passou do máximo visto em zona
   densa plantada (P 8.852 contra 13.554 bits; B 6.440 contra 7.432; IDR 9.346 contra
   10.458). Uma 2ª etapa nos 74 P e B mais destacados também não fechou nenhum. O motivo está no
   `RASTREIO.md`, "O dano tem período de 48 KB": os erros vêm em blocos densos de 16 KB.
   Só reabrir com um quadro de dano esparso.

9. **Retomar a leitura do IDR no trecho limpo depois do dano** — testado no 2333 em
   2026-12-23. Achar a posição e o intervalo do CABAC é viável (cerca de 1 min); os
   contextos não se estimam, e três errados por um estado já derrubam a leitura. Medidas no
   `RASTREIO.md`, "Retomar a leitura no trecho limpo".

10. **Acelerar mais o leitor de CABAC** — medido em 2026-12-30, e não compensa. Retomar do estado guardado, matar pelas regras e copiar a resposta de estado
   repetido já estão em uso. O que faltava:
   - ler vários bits de uma vez na renormalização, e compilar com perfil: mesmas respostas (147 mil e 208 mil candidatos no 2359 e no 13), ganho de 0% a 5%;
   - abrir cada candidato no ponto exato da troca, e não no começo do bloco: não feito, porque o teto é pequeno. Das decisões lidas por candidato, 12% a 30%
     vêm antes da troca (13, 2359 e 2355), ou seja, no máximo 1,1 a 1,4 vez;
   - na busca da fileira 54 a sintaxe é 1% do tempo; redes 43%, reaprender a memória do FFmpeg 31% a 39%, imagem 10% a 14%.
   Cada troca a mais multiplica o trabalho por ~250 a 350 nesses quadros: dobrar a velocidade não compra nem um quarto de troca.
   Contador e roteiro em `logs/lab/acel/`.

11. **Juiz da busca bloco a bloco (`feixe_bloco.c`)** — FEITO em 2026-12-30: busca 1,8 vez mais rápida, redes 5,1 vezes, com as 231 saídas iguais byte a
   byte em dez blocos (45,3 s para 25,3 s).
   - *Reaproveitar a nota de imagem repetida (ideia do usuário):* 20% a 30% das leituras repetem a imagem. A nota também usa a sintaxe, então só a parte da imagem se
     guarda. Sozinho rende de 1,03 a 1,09 vez.
   - *Refazer só o que o bloco muda:* a vizinhança é a mesma em todas as leituras do bloco. É o que entrou. Com isso, guardar as repetidas quase não
     acrescenta (1,68 contra 1,66 vez no tempo dos processos), e ficou de fora.
   - *Cuidado:* somar imagem e sintaxe no mesmo laço muda o arredondamento (até 4e-6), pelo `-ffast-math`.
   - *Erro achado e consertado no mesmo dia:* o que uma leitura altera no FFmpeg só era conferido nas 150 primeiras e depois a cada 500. Um contador mudado no
     meio estragava a leitura seguinte, que manchava a imagem da fileira de cima, e essa ninguém repunha: dali em diante todas as notas do processo erravam.
     Só apareceu no bloco 118: 7.350 de 48.586 leituras (15%), em 7 de 28 hipóteses. Nos outros 20 blocos medidos, zero de 158.608. Efeito nas buscas:
     `RASTREIO.md`, fileira 54.
   - *Conserto:* repor a imagem e as estruturas de até 100 KB, e só gravar as notas depois de conferir o lote. Zero erradas em 207.194 leituras de 21 blocos
     contra a conferência a cada leitura, e 64 de 64 iguais a um processo novo por leitura. O tempo não piorou (6,5 s contra 7,4 s em cinco blocos).
   - *Não funcionou:* vigiar as páginas de memória pelo Windows (`VirtualProtect`) trava de vez em quando.
   - Roteiros em `logs/lab/nota/`; `juiz2.py` compara com a conferência a cada leitura e `ouro2.py` com um processo por leitura.

12. **Busca bloco a bloco sem o FFmpeg (`monta_p.h`) e peneira de uma rede** — FEITO em 2026-12-30, pedido do usuário. Substitui o FFmpeg congelado do item 11.

    | i7-14700HX, 8 processos | antes | agora |
    |---|---|---|
    | um passo com 2 trocas e 60 hipóteses | 7 a 8 s | 2,0 a 2,4 s |
    | uma hipótese com 3 trocas (61 e 70 mil leituras) | 2,7 e 2,8 s | 0,2 s |
    | 3 trocas nas 60 hipóteses | não medido | 13 a 14 s |
    | memória por processo | 57 MB | 14 MB |

    - *Montar só o bloco:* vetor com peso, intra e resíduo, direto da sintaxe. Nas fileiras 0 a 53 do quadro 13, 6.480 blocos iguais ao FFmpeg em todos os
      pontos de brilho e cor; em 40.887 leituras de até 2 trocas e 130.464 de até 3, a mesma nota até o último bit.
    - *Contorno sem abrir o FFmpeg:* eram uns 3 s por passo. Em 2 de 120 tiras a imagem muda até 1 nível nas últimas linhas da fileira: no FFmpeg o lixo da
      fileira 55 ligava o filtro de borda. A nova não tem esse ruído.
    - *Peneira:* a 1ª rede dá nota a todas; 10% (no mínimo 1.000 por pedaço) passam pelas outras duas. Só com 3 trocas: em 5 blocos as 60 melhores ficaram todas, na
      metade do tempo. Com 200 de mínimo, um bloco pequeno perdia 10 de 60. Com 2 trocas ganha 0,06 s e perde 0,2% das hipóteses: desligada.
    - *Hipótese que caiu:* que o lixo lido depois do bloco mexesse na nota do juiz pelo filtro de borda. Não mexe: 40.887 notas iguais.
    - *Velocidade não abre a fileira:* com 3 trocas em todas as hipóteses (`--tres 60`), a leitura certa se perde até o 3º bloco nos 6 de 6 controles, como com
      2 trocas; em 3 deles já no 1º, com 2 a 4 erros. Quem limita é o juiz. **Não repetir.** Com 300 e 1.000 vagas
      também não: `RASTREIO.md`, quadro 13, "Mais vagas".
    - Roteiros em `logs/lab/perf/`; o motor antigo está em `velho/`, para comparar.

# Planos de ação vindos do CABAC.md

Seis lacunas entre o que a norma permite explorar e o que o `reparador.c` faz
hoje. A 1 foi implementada e usada; a 2 e a 3 foram feitas por outro caminho
(os planos 2 e 5, o censo da cabeça e os gêmeos); a 4 e a 5 seguem não
implementadas; a 6 é limitação do formato.

## 1. Busca por etapas, pontuando por macrobloco — FEITO e usado

Modo `avanco <alvo> <k> [ini] [fim] [saida]`. Pontua cada candidato pelo
endereço linear do macrobloco onde o alvo parou (`mb_y * 120 + mb_x`, 8160 =
não errou), em vez de sim-ou-não.

Medido no frame 12, 1 bit, `[5,1145)`, 37 s:

| etapa | base | combinações que avançam | melhor |
|---|---|---|---|
| inicial | mb 35 | 62 | 8160 |
| com `150530 4` fixo | **mb 961** | **318** | 8160 |

O `150530 4` decodifica a tarja inteira e morre no primeiro macrobloco da
imagem. Ele não aparecia no critério binário.

**Custo: 37 s por etapa.** Contra 45h28 da varredura exaustiva de 2 bits na
mesma faixa. Falta: rodar as etapas encadeadas e julgar cada patamar pela rampa
(campo 40) e pelo hash, para não subir num degenerado `all-skip`.

*Depois:* rodado no frame 12, no 13, no 19, nos IDRs 29 e 3047 e nos B 16 e 18
(`tools/buscas/encadeia.py`; RASTREIO), com os pisos das armadilhas 32, 33 e 62.

## 2. A tarja é gabarito de SÍMBOLO, não só de pixel — feito por outro caminho

*Depois:* a tarja recodificada com CABAC, símbolo a símbolo — a de baixo no
plano 2 (`PLANO_ANCORA_CAUDA.md`), a de cima no censo da cabeça
(`CENSO_CABECA.md`). O texto abaixo é o da proposta.

A imagem começa na linha 130, então as fileiras de macrobloco **0 a 7 são só
tarja**, 960 macroblocos cujo conteúdo é conhecido a priori.

**Correção sobre a justificativa.** Escrevi antes que os 960 "têm que sair como
skip com resíduo zero". Isso é forte demais: o comentário do `reparador.c` já
registrava desvio de até 0,40 no fundo da tarja em 144 quadros genuínos, ou
seja, parte dos macroblocos da tarja carrega resíduo e não é skip puro. Medido
nos 161 quadros de tarja 16,000 do panorama, o desvio dá 0,000 em todos — então
a tarja é chapada na esmagadora maioria, mas "todos skip" não está provado e não
pode ser usado como regra.

O que **está** provado e basta: quem para antes do macrobloco 960 parou dentro
de uma região cujo conteúdo é conhecido, e portanto avançou menos que quem
chega na imagem. A porta é filtro de **progresso**, não prova de sintaxe.

Uso imediato e de graça: **porta dura de `macrobloco >= 960`**. Candidato que
para antes disso errou dentro da tarja, e a tarja não tem o que errar. Descarta
sem olhar imagem nenhuma.

## 3. Traço de macrobloco contra o gêmeo — feito por outro caminho

*Depois:* os B 10 e 12 recodificados pela sintaxe dos gêmeos 6 e 8
(`tools/anchor/gemeos.py`, 2026-09-29). O texto abaixo é o da proposta.

Os frames 8 e 12 emitem a mesma sequência de símbolos (90% dos bytes iguais,
nenhum byte discordante com 4+ bits). Decodificar os dois com
`ctx->debug = FF_DEBUG_MB_TYPE` e comparar macrobloco a macrobloco: o primeiro
em que divergem limita o dano a uma janela de bytes.

Custo: ~30 linhas e duas decodificações. Ressalva: os cabeçalhos diferem
legitimamente (poc, referências), então parte da divergência é esperada e o
juiz tem que ser o *tipo* do macrobloco, não o vetor.

## 4. Prefixo válido: quadro parcial não vale zero — não implementado

Se não há ressincronização, tudo antes do primeiro erro está certo. Um quadro
que decodifica 7.000 dos 8.160 macroblocos está **86% recuperado**, e o
`reparador` pontua ele igual a um quadro totalmente perdido.

Para os quadros quebrados do filme (1.439 não inteiros em 2026-09-18, README
§6) isso pode valer mais que qualquer
varredura: em vez de exigir o quadro inteiro, aproveitar o prefixo correto e
ocultar só a cauda. Entra no `remontar.py` como ocultação parcial, registrada.

## 5. `codIOffset` inicial e o fim do cabeçalho — não implementado

A norma proíbe o `codIOffset` inicial valer 510 ou 511. São os 9 bits logo
depois do alinhamento de byte que fecha o cabeçalho do slice.

Vale pouco como filtro (9 bits), mas vale muito como **medida do comprimento do
cabeçalho**: varrer as posições de alinhamento possíveis e ver qual produz slice
decodificável localiza o fim do cabeçalho sem precisar parsear a
`ref_pic_list_modification`, que é onde o parser em python trava nos frames 7, 9
e 11.

## 6. O `patches.txt` não expressa mudança de comprimento — limitação estrutural

O formato é `offset bit`, um XOR. Ele **não consegue representar inserção nem
remoção de bit**. Todo campo de comprimento variável cujo conserto mude o número
de bits — `slice_qp_delta`, `num_ref_idx_override`, entradas da tabela de pesos —
está fora de alcance por construção, e as tentativas registradas no `RASTREIO.md`
falharam por isso, não por o valor estar errado.

Não é para mudar agora: o `patches.txt` é fonte de verdade. Mas
fica registrado que **a ausência de solução nesses campos é da representação, e
não do arquivo**.
