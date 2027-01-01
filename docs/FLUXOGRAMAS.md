# Como o conserto funciona, em fluxogramas

> ## Todo o trabalho aqui visa consertar o vídeo
>
> Cada ferramenta existe para achar quais bits do arquivo sofreram bit flip e devolver o valor certo. O conserto não pinta nem
> inventa imagem.

Números medidos até 2026-12-30. A fonte de cada um está no fim da página.

| Como o arquivo está | Uma hipótese da busca |
|---|---|
| ![Trecho da parede com a última fileira cheia de riscos e quadrados](imagens/parede_hoje.png) | ![O mesmo trecho com a última fileira continuando o desenho das flores](imagens/parede_hipotese.png) |
| Parede do frame 13, clareada. A faixa de baixo é a fileira 54, onde o dano começa. | 66 bit flips. É bonita, mas **quase com certeza ainda está errada**: pelo dano medido, seriam uns 143. Não entrou no conserto. |

**Nesta página:** [o caminho](#o-caminho-de-um-conserto) · [o beam search](#beam-search-a-busca-que-guarda-as-60-melhores) ·
[o score](#como-o-juiz-dá-o-score) · [o training](#training-como-o-juiz-aprendeu-sem-ver-lixo) · [os conceitos de IA](#os-conceitos-de-ia-com-exemplos-do-projeto) ·
[os termos de vídeo](#os-termos-de-vídeo) · [o que falta](#o-que-o-juiz-já-consegue-e-o-que-falta)

## O caminho de um conserto

Um bit só entra no conserto quando há prova e o usuário aprova. O vídeo original nunca é alterado.
Em marrom, onde entra a IA. Em verde, o conserto provado. Em vermelho tracejado, o que é só hipótese.

```mermaid
flowchart TD
  A["<b>Vídeo danificado</b><br/>3.445 frames"] --> B["<b>Achar onde a leitura quebra</b><br/>O decoder diz em que<br/>macroblock se perdeu"]
  B --> C{"Já sabemos o que<br/>devia estar ali?"}
  C -->|Sim| D["<b>CABAC re-encoding</b><br/>Gera-se de novo o trecho certo<br/>e compara-se bit a bit"]
  C -->|Não| E["<b>Testar bit flips</b><br/>Os que quebram a syntax<br/>do H.264 saem na hora"]
  E --> F["<b>Scoring model (o juiz)</b><br/>O desenho, a cor e o<br/>brilho continuam?"]
  D --> G{"Há prova?"}
  F --> G
  G -->|Não| H["<b>Fica como hipótese</b><br/>Guardada com imagem,<br/>para comparar e voltar atrás"]
  G -->|Sim| I{"O usuário<br/>aprova?"}
  I -->|Sim| J["<b>Entra no conserto</b><br/>Uma linha no patches.txt,<br/>e o vídeo é remontado"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  classDef ok fill:#0b6e66,stroke:#0b6e66,color:#ffffff
  classDef hip fill:#ffffff,stroke:#b3261e,color:#b3261e,stroke-dasharray:5 4
  class F ia
  class J ok
  class H hip
```

**O que conta como prova:** o frame se lê inteiro, sem erro, ou o conteúdo já era conhecido, como a faixa preta de cima e
a de baixo. As condições completas estão no [`AGENTS.md`](../AGENTS.md), seção 3.

## Beam search: a busca que guarda as 60 melhores

Testar todas as combinações de uma fileira é impossível: cada bit flip a mais multiplica o trabalho por umas 250 a 350
vezes. Por isso a busca anda um macroblock por vez e leva adiante só as melhores.

```mermaid
flowchart TD
  A["<b>Beam width: 60 hipóteses vivas</b><br/>Cada uma é uma lista de<br/>bit flips até aqui"] --> B["<b>Testar até 2 bit flips no próximo macroblock</b><br/>Exemplo: 48.586 leituras no macroblock 118"]
  B --> C["<b>O juiz dá um score a cada leitura</b><br/>Cada bit flip também custa pontos (penalty)"]
  C --> D["<b>Pruning: guardar só as 60 melhores</b>"]
  D -->|"Próximo macroblock, do 49 ao 119"| A
  D -->|"Depois do 119"| E["<b>Fileira 54 completa, como hipótese</b>"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  classDef hip fill:#ffffff,stroke:#b3261e,color:#b3261e,stroke-dasharray:5 4
  class C ia
  class E hip
```

O ponto fraco: se a leitura certa sair das 60 em algum macroblock, ela não volta mais.

## Como o juiz dá o score

O juiz é um scoring model: três neural networks pequenas, treinadas para responder a uma pergunta. Este macroblock parece a continuação verdadeira da imagem?

```mermaid
flowchart TD
  A["<b>Luma</b><br/>O brilho: 40 x 40 pixels<br/>em volta do macroblock"] --> R
  B["<b>Chroma</b><br/>A cor: 20 x 20 pixels<br/>de cada canal"] --> R
  C["<b>Template</b><br/>A mesma parede,<br/>em outros frames"] --> R
  D["<b>Syntax features</b><br/>9 contas sobre como o<br/>macroblock foi gravado"] --> R
  R["<b>3 CNNs olham os mesmos inputs</b><br/>Cada uma dá o seu score"] --> M["<b>Ensemble: a média das três</b><br/>Um erro isolado de uma pesa menos"]
  M --> N["<b>Score do macroblock</b><br/>Alto: parece verdadeiro<br/>Baixo: parece falso"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  class R ia
```

O mesmo pedaço da parede, lido de três jeitos. O que muda está dentro do retângulo:

| Verdadeira | Falsa | Falsa |
|---|---|---|
| ![A curva escura continua dentro do retângulo verde](imagens/continua_verdadeira.png) | ![Barras claras retas dentro do retângulo vermelho](imagens/continua_falsa_barras.png) | ![Riscos e um quadrado claro dentro do retângulo vermelho](imagens/continua_falsa_riscos.png) |
| A curva escura continua e se fecha. | Surgem barras retas que nada têm a ver com o desenho. | Surgem riscos e um quadrado claro. |

## Training: como o juiz aprendeu sem ver lixo

Ele só aprende com partes do frame 13 que já se leem certas. A fileira 54, que é a danificada, nunca entra no training set.

```mermaid
flowchart TD
  A["<b>Training set: fileiras 8 a 43</b><br/>1.227 pontos certos, para aprender"] --> B["<b>Negative samples</b><br/>Plantam-se bit flips,<br/>e nascem as falsas"]
  B --> C["<b>Training das 3 CNNs</b><br/>Separar a verdadeira das falsas"]
  D["<b>Test set: fileiras 44 a 53</b><br/>Certas também, mas<br/>escondidas do training"] --> E["<b>Montar o teste</b><br/>A verdadeira no meio<br/>de 4.000 falsas"]
  C --> F["<b>Evaluation com pontos que o juiz nunca viu</b><br/>Na parede, a verdadeira ficou<br/>em 1º lugar em 19 de 23"]
  E --> F
  F --> G["<b>Só então, a fileira 54</b><br/>Aqui não há ground truth:<br/>o score é indício, não prova"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  classDef hip fill:#ffffff,stroke:#b3261e,color:#b3261e,stroke-dasharray:5 4
  class C ia
  class G hip
```

## Os conceitos de IA, com exemplos do projeto

| Conceito | O que é | No projeto |
|---|---|---|
| **Convolutional neural network (CNN)** | Um programa que aprende a reconhecer desenhos olhando pedacinhos da imagem. | É o que percebe se a pétala continua no macroblock de baixo. |
| **Supervised learning** | Aprender com exemplos que já têm a resposta. | 1.227 pontos certos, cada um ao lado de versões estragadas. |
| **Binary classification** | Responder a uma pergunta de só duas respostas. | Verdadeira ou falsa? O score diz para que lado, e com quanta força. |
| **Ensemble** | Juntar a opinião de vários modelos em vez de confiar em um. | O score é a média de 3 CNNs. |
| **Train/test split** | Avaliar só com o que o modelo nunca viu, para ele não passar por decorar. | Training nas fileiras 8 a 43 e evaluation nas 44 a 53. |
| **Blind test** | Responder antes de abrir a resposta certa. | Só olhando as imagens, o agente acertou 10 de 10 na rodada mais difícil, entre 8 opções por vez. |
| **Shuffled-label control** | Repetir o training com as respostas embaralhadas. Se ainda acertar, há algo errado na medida. | Embaralhado, cerca de 1.530 falsas em 4.000 ficaram acima da verdadeira. Com as respostas certas, só 2 (medianas). |
| **Ablation study** | Tirar uma informação e medir de novo, para saber quanto ela vale. | O chroma somou 2,1 bits. O template quase não mudou o resultado. |
| **Hard negative mining** | Treinar de novo com as falsas que mais enganaram o modelo. | Passou a recusar 84% delas, contra 70% antes. Mas outras tomaram o lugar, e o ganho não se separou do acaso. |
| **Beam search** | Levar adiante só as melhores opções de cada etapa. | As 60 hipóteses vivas da fileira 54. |
| **Reward hacking** (Goodhart's law) | Quando se procura o maior score, aparecem respostas que só agradam o juiz. | O fim da fileira ficou liso demais, com score alto. O usuário percebeu no olho, e a medida confirmou. |

**O que não usamos:** generative AI, porque criaria uma parede bonita, mas inventada. Também não é RAG (retrieval-augmented
generation), que busca textos para um large language model (LLM) responder.

## Os termos de vídeo

| Termo | O que é |
|---|---|
| **Bit flip** | Um bit que virou o contrário: era 0 e ficou 1, ou era 1 e ficou 0. É o dano do arquivo, e também o conserto. |
| **Bit rot** | O estrago lento de um arquivo guardado, que espalha bit flips. |
| **Frame** | Um quadro do filme. São 3.445. |
| **Macroblock** | Um quadradinho de 16 x 16 pixels. Cada fileira do frame tem 120. |
| **Decoder** | O programa que lê o arquivo e monta a imagem. Aqui é o FFmpeg. |
| **Syntax** | As regras de escrita do H.264, o formato do vídeo. |
| **CABAC** | O jeito como o H.264 aperta os dados. Um bit errado estraga a leitura de tudo o que vem depois no mesmo frame. |
| **CABAC re-encoding** | Gravar de novo um trecho já conhecido e comparar com o arquivo: a diferença mostra os bit flips. |
| **Luma e chroma** | O brilho e a cor da imagem, guardados separados. |

## O que o juiz já consegue, e o que falta

A força do juiz se mede em bits. Cada bit a mais corta pela metade as falsas que passam por verdadeiras.

| Onde | Tem | Precisa | |
|---|---|---|---|
| Na parede | 15,1 bits | 30,9 bits | `██████████░░░░░░░░░░` 49% |
| No homem | 10,0 bits | 29,7 bits | `███████░░░░░░░░░░░░░` 34% |

| Bit flips no trecho da parede | Falsas acima da verdadeira |
|---|---|
| 1 | Nenhuma: a verdadeira fica em 1º em 22 de 23 |
| 2 | Cerca de 6 |
| 3 | Cerca de 139 |
| 5, o comum na fileira 54 | Dezenas de milhares |

Por isso nenhum bit escolhido pelo juiz entrou no conserto até hoje. As linhas do `patches.txt` que tocam a imagem (6.693; outras 3.980 são das tabelas do áudio) vêm quase todas de CABAC
re-encoding e de outras contas exatas, comparadas com o que já se conhece.

**Onde o filme está:** 168 dos 3.445 frames estão bons, 5,6 segundos de 115. A maior parte deles já estava intacta, e 3 foram
montados a partir dos vizinhos, só para assistir.

## De onde vêm os números

- **O juiz, o training, os testes e a fileira 54:** [`RASTREIO.md`](RASTREIO.md), nas entradas do quadro 13 (frame 13) de 2026-12-28 em diante.
- **O tamanho da busca e quanto custa cada bit flip a mais:** [`MELHORIAS.md`](MELHORIAS.md), item 11.
- **Os frames bons e o `patches.txt`:** [`RESULTADOS.md`](RESULTADOS.md).
- **A ferramenta da busca:** [`LABORATORIO.md`](LABORATORIO.md), seção 14.

As imagens desta página mostram **só a parede**: é a exceção que o usuário abriu em 2026-12-30 à regra de imagem fora do git
([`AGENTS.md`](../AGENTS.md), seção 1).
