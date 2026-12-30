# Como o conserto funciona, em fluxogramas

> ## Todo o trabalho aqui visa consertar o vídeo
>
> Cada ferramenta existe para achar quais bits do arquivo foram trocados e devolver o valor certo. O conserto não pinta nem
> inventa imagem.

Números medidos até 2026-12-30. A fonte de cada um está no fim da página.

| Como o arquivo está | Uma hipótese da busca |
|---|---|
| ![Trecho da parede com a última fileira cheia de riscos e quadrados](imagens/parede_hoje.png) | ![O mesmo trecho com a última fileira continuando o desenho das flores](imagens/parede_hipotese.png) |
| Parede do quadro 13, clareada. A faixa de baixo é a fileira 54, onde o dano começa. | 66 bits trocados. É bonita, mas **quase com certeza ainda está errada**: pelo dano medido, seriam umas 143 trocas. Não entrou no conserto. |

**Nesta página:** [o caminho](#o-caminho-de-um-conserto) · [a busca](#a-busca-que-guarda-as-60-melhores) ·
[o juiz](#como-o-juiz-dá-a-nota) · [o treino](#como-o-juiz-aprendeu-sem-ver-lixo) · [os conceitos de IA](#os-conceitos-de-ia-com-exemplos-do-projeto) ·
[o que falta](#o-que-o-juiz-já-consegue-e-o-que-falta)

## O caminho de um conserto

Um bit só entra no conserto quando há prova e o usuário aprova. O vídeo original nunca é alterado.
Em marrom, onde entra a IA. Em verde, o conserto provado. Em vermelho tracejado, o que é só hipótese.

```mermaid
flowchart TD
  A["<b>Vídeo danificado</b><br/>3.445 quadros"] --> B["<b>Achar onde a leitura quebra</b><br/>O decodificador diz em que<br/>bloco da imagem se perdeu"]
  B --> C{"Já sabemos o que<br/>devia estar ali?"}
  C -->|Sim| D["<b>Conta exata</b><br/>Gera-se de novo o trecho certo<br/>e compara-se bit a bit"]
  C -->|Não| E["<b>Testar trocas de bits</b><br/>As que quebram as regras<br/>do formato saem na hora"]
  E --> F["<b>O juiz dá nota à imagem</b><br/>O desenho, a cor e o<br/>brilho continuam?"]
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

**O que conta como prova:** o quadro se lê inteiro, sem erro, ou o conteúdo já era conhecido, como a faixa preta de cima e
a de baixo. As condições completas estão no [`AGENTS.md`](../AGENTS.md), seção 3.

## A busca que guarda as 60 melhores

Testar todas as combinações de uma fileira é impossível: cada troca a mais multiplica o trabalho por umas 250 a 350 vezes. Por
isso a busca anda um bloco por vez e leva adiante só as melhores.

```mermaid
flowchart TD
  A["<b>60 hipóteses vivas</b><br/>Cada uma é uma lista de<br/>bits trocados até aqui"] --> B["<b>Testar até 2 trocas no próximo bloco</b><br/>Exemplo: 48.586 leituras no bloco 118"]
  B --> C["<b>O juiz dá nota a cada leitura</b><br/>Cada troca de bit também custa pontos"]
  C --> D["<b>Guardar só as 60 melhores</b>"]
  D -->|"Próximo bloco, do 49 ao 119"| A
  D -->|"Depois do 119"| E["<b>Fileira 54 completa, como hipótese</b>"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  classDef hip fill:#ffffff,stroke:#b3261e,color:#b3261e,stroke-dasharray:5 4
  class C ia
  class E hip
```

O ponto fraco: se a leitura certa sair das 60 em algum bloco, ela não volta mais.

## Como o juiz dá a nota

São três redes neurais pequenas, treinadas para responder a uma pergunta: este bloco parece a continuação verdadeira da imagem?

```mermaid
flowchart TD
  A["<b>Brilho</b><br/>40 x 40 pontos<br/>em volta do bloco"] --> R
  B["<b>Cor</b><br/>20 x 20 pontos<br/>de cada cor"] --> R
  C["<b>Molde</b><br/>A mesma parede,<br/>em outros quadros"] --> R
  D["<b>Escrita</b><br/>9 contas sobre como<br/>o bloco foi gravado"] --> R
  R["<b>As 3 redes olham as mesmas entradas</b><br/>Cada uma dá a sua nota"] --> M["<b>Média das três</b><br/>Um erro isolado de uma rede pesa menos"]
  M --> N["<b>Nota do bloco</b><br/>Alta: parece verdadeira<br/>Baixa: parece falsa"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  class R ia
```

O mesmo pedaço da parede, lido de três jeitos. O que muda está dentro do retângulo:

| Verdadeira | Falsa | Falsa |
|---|---|---|
| ![A curva escura continua dentro do retângulo verde](imagens/continua_verdadeira.png) | ![Barras claras retas dentro do retângulo vermelho](imagens/continua_falsa_barras.png) | ![Riscos e um quadrado claro dentro do retângulo vermelho](imagens/continua_falsa_riscos.png) |
| A curva escura continua e se fecha. | Surgem barras retas que nada têm a ver com o desenho. | Surgem riscos e um quadrado claro. |

## Como o juiz aprendeu sem ver lixo

Ele só aprende com partes do quadro 13 que já se leem certas. A fileira 54, que é a danificada, nunca entra no treino.

```mermaid
flowchart TD
  A["<b>Fileiras 8 a 43</b><br/>1.227 pontos certos, para aprender"] --> B["<b>Estragar de propósito</b><br/>Trocam-se bits, e nascem as falsas"]
  B --> C["<b>Treinar as 3 redes</b><br/>Separar a verdadeira das falsas"]
  D["<b>Fileiras 44 a 53</b><br/>Certas também, mas<br/>escondidas do treino"] --> E["<b>Montar a prova</b><br/>A verdadeira no meio<br/>de 4.000 falsas"]
  C --> F["<b>Prova com pontos que o juiz nunca viu</b><br/>Na parede, a verdadeira ficou<br/>em 1º lugar em 19 de 23"]
  E --> F
  F --> G["<b>Só então, a fileira 54</b><br/>Aqui não há gabarito:<br/>a nota é indício, não prova"]
  classDef ia fill:#8f4f24,stroke:#8f4f24,color:#ffffff
  classDef hip fill:#ffffff,stroke:#b3261e,color:#b3261e,stroke-dasharray:5 4
  class C ia
  class G hip
```

## Os conceitos de IA, com exemplos do projeto

| Conceito | O que é | No projeto |
|---|---|---|
| **Rede neural convolucional** | Um programa que aprende a reconhecer desenhos olhando pedacinhos da imagem. | É o que percebe se a pétala continua no bloco de baixo. |
| **Aprendizado supervisionado** | Aprender com exemplos que já têm a resposta. | 1.227 pontos certos, cada um ao lado de versões estragadas. |
| **Conjunto de modelos** (ensemble) | Juntar a opinião de vários modelos em vez de confiar em um. | A nota é a média de 3 redes. |
| **Treino separado da prova** | Avaliar só com o que o modelo nunca viu, para ele não passar por decorar. | Aprende nas fileiras 8 a 43 e é avaliado nas 44 a 53. |
| **Teste cego** | Responder antes de abrir o gabarito. | Só olhando as imagens, o agente acertou 10 de 10 na rodada mais difícil, entre 8 opções por vez. |
| **Grupo de controle** | Repetir o treino com as respostas embaralhadas. Se ainda acertar, há algo errado na medida. | Embaralhado, cerca de 1.530 falsas em 4.000 ficaram acima da verdadeira. Com as respostas certas, só 2 (medianas). |
| **Retirar uma peça e medir** (ablation) | Descobrir o que cada informação vale. | A cor somou 2,1 bits. O molde quase não mudou o resultado. |
| **Aprender com os próprios erros** (hard negatives) | Treinar de novo com as falsas que mais enganaram o modelo. | Passou a recusar 84% delas, contra 70% antes. Mas outras tomaram o lugar, e o ganho não se separou do acaso. |
| **Busca em feixe** (beam search) | Levar adiante só as melhores opções de cada etapa. | As 60 hipóteses vivas da fileira 54. |
| **Agradar a nota sem acertar** | Quando se procura a maior nota, aparecem respostas que só agradam o juiz. | O fim da fileira ficou liso demais, com nota alta. O usuário percebeu no olho, e a medida confirmou. |

**O que não usamos:** IA que gera imagem, porque criaria uma parede bonita, mas inventada. Também não é RAG, que busca textos
para um modelo de linguagem responder.

## O que o juiz já consegue, e o que falta

A força do juiz se mede em bits. Cada bit a mais corta pela metade as falsas que passam por verdadeiras.

| Onde | Tem | Precisa | |
|---|---|---|---|
| Na parede | 15,1 bits | 30,9 bits | `██████████░░░░░░░░░░` 49% |
| No homem | 10,0 bits | 29,7 bits | `███████░░░░░░░░░░░░░` 34% |

| Erros no trecho da parede | Falsas acima da verdadeira |
|---|---|
| 1 erro | Nenhuma: a verdadeira fica em 1º em 22 de 23 |
| 2 erros | Cerca de 6 |
| 3 erros | Cerca de 139 |
| 5 erros, o comum na fileira 54 | Dezenas de milhares |

Por isso nenhum bit escolhido pelo juiz entrou no conserto até hoje. As 6.616 linhas do `patches.txt` vêm quase todas de contas
exatas e da comparação com o que já se conhece.

**Onde o filme está:** 168 dos 3.445 quadros estão bons, 5,6 segundos de 115. A maior parte deles já estava intacta, e 3 foram
montados a partir dos vizinhos, só para assistir.

## De onde vêm os números

- **O juiz, o treino, os testes e a fileira 54:** [`RASTREIO.md`](RASTREIO.md), nas entradas do quadro 13 de 2026-12-28 em diante.
- **O tamanho da busca e quanto custa cada troca a mais:** [`MELHORIAS.md`](MELHORIAS.md), item 11.
- **Os quadros bons e o `patches.txt`:** [`RESULTADOS.md`](RESULTADOS.md).
- **A ferramenta da busca:** [`LABORATORIO.md`](LABORATORIO.md), seção 14.

As imagens desta página mostram **só a parede**: é a exceção que o usuário abriu em 2026-12-30 à regra de imagem fora do git
([`AGENTS.md`](../AGENTS.md), seção 1).
