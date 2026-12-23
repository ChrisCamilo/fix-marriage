# Para começar uma sessão nova

Escrito em 2026-12-23, com o repositório no commit `eae8576` e o `patches.txt` em
6.609 linhas. Serve para uma sessão que vai **procurar melhorias** e **escolher um
IDR candidato**. Não substitui os outros documentos: diz por onde entrar neles. Se
divergir de um deles, vale o outro; se for velho, conferir com os comandos da
seção 2.

## 1. Texto para colar na sessão nova

> Leia `CLAUDE.md`, `AGENTS.md` e `docs/NOVA_SESSAO.md` do fix-marriage. Quero (1)
> analisar que melhorias ainda valem a pena e (2) avaliar os IDRs candidatos da
> seção 6. Antes de propor qualquer ideia, procure se ela já foi tentada. Não rode
> nada que passe de uns 10 minutos nem mude o `patches.txt` sem me perguntar.

## 2. O estado, e como conferir

| medida | valor |
|---|---|
| quadros do filme | 3.445, em 131 GOPs |
| quadros bons de verdade | 168; o `serie` (`TARJA=1`) dá 165 |
| onde estão | ilhas 0–12, 2333–2361 e 3319–3444 |
| quadros que se leem até o fim no `mapa` | 988 (a maioria sobre referência quebrada) |
| IDRs quebrados | 124 de 131 |
| P e B quebrados, com cabeçalho válido | 2.265; mais 67 NALs com cabeçalho inválido |
| `verify` com `BASE_N=1338` | 0 válidos, 11 falsos explicados, 5.260 pulados |

```bash
git status --short; wc -l patches.txt; python tools/medidas/painel.py --confere
```

O painel (`output/painel.html`) mostra GOP a GOP o que bloqueia cada um.

## 3. Regras que não se quebram

- Repositório privado, material de família: nada é publicado. **O push é do usuário.**
- O MP4 nunca é modificado. **Toda linha do `patches.txt` passa pelo usuário antes**
  (`fm-lote`), e depois dela o painel é refeito.
- Antes de propor ou codar: procurar a ideia em `MELHORIAS.md` ("Descartada"),
  `RASTREIO.md`, `INVESTIGACOES.md`, `docs/planos/fechados/` e `git log -S`, pelo
  mecanismo e não só pelo nome. Dizer o que já existe.
- Corrida longa salva e retoma com o mesmo comando, e só começa quando o usuário
  pedir: ele joga na mesma máquina. `THREADS=6` deixa folga.
- Imagem do filme nunca entra no git: gravar em `logs/`, que é ignorado.
- Commits `tipo: Descrição`, uma ideia por commit (`fm-commit`).

## 4. As ferramentas rápidas (2026-12-23)

Leem só a sintaxe do CABAC, retomam do estado salvo no macrobloco do bit trocado e
param no que o codificador do filme nunca faz.

| ferramenta | para quê | ritmo com 12 threads |
|---|---|---|
| `tools/buscas/pares_pb.py <pasta>` | 1 a 3 trocas em P e B; salva e retoma | todos com 2 trocas em ~20 min |
| `tools/buscas/pares_idr.py <pasta>` | 2 trocas nos IDRs; salva e retoma | 100 a 800 mil pares/s |
| `tools/lab/guia_pb.py lista` e `confere` | os P e B em RBSP; o leitor contra os íntegros | ~45 s |
| `tools/lab/leitor_pb.c`, `idr_pares.c` | os motores em C | 2 a 3 milhões/s no 2359 (B), 0,3 a 0,9 em P |
| `PARALELO=12 bash tools/testes/regressao.sh confere data/regression` | nada mudou no `reparador.c` | ~4 min |

Os `.exe` e `logs/` ficam fora do git. Para refazer:

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
gcc -O3 -march=native -fopenmp -o leitor_pb.exe tools/lab/leitor_pb.c
gcc -O3 -march=native -fopenmp -o idr_pares.exe tools/lab/idr_pares.c -lm
python tools/lab/guia_pb.py lista && python tools/lab/guia_pb.py confere
```

O `reparador.exe` está na `fm-build`. O `confere` tem de dar 982 quadros lidos com e
sem as regras, 980 com o fim certo, e falhar só no 3444 (enchimento depois do fim).

**O que mata o lixo:** `mb_qp_delta` diferente de 0, bloco marcado com dados que vem
vazio, direto sem resíduo escrito, sub-bloco menor que 8x8, vetor além de 144 pixels;
nos IDRs, também brilho fora da faixa. Zero exceções nos quadros íntegros.

**Quanto a leitura anda depois do erro** (erros plantados):

| | mediana | 90% | 99% |
|---|---|---|---|
| B | 125 bits | 587 bits | 1.668 bits |
| P | 510 bits | 2.728 bits | 6.399 bits |
| IDR | 67 bytes | 263 bytes | ~700 bytes |

## 5. O que já está encerrado — não repetir

Os números estão no `RASTREIO.md`, seções de 2026-12-23. Vale enquanto o cabeçalho
e os patches do quadro forem os de hoje.

- **1 troca:** em todos os IDRs (0) e em todos os P e B (só o 336, já aplicado).
- **2 trocas nos P e B,** com a 1ª nos últimos 3.000 bits: só o 336.
- **2359:** 2 trocas no quadro todo; 3 com a 1ª nos últimos 3.000 bits.
- **21 e 23:** 2 trocas nos últimos 8.000 bits. **1773:** 2 trocas nos últimos 2.000 bytes.
- **13:** cerca de 1.000 bits errados da fileira 54 em diante; busca não resolve.
- **IDR guiado por uma imagem parecida:** reprovado (`INVESTIGACOES.md`).
- **Cabeçalho válido com valor errado** como única causa: descartado (`RASTREIO.md`).
- **Mais regras baratas nos P:** vetores, ±1 solitário, partições iguais; sem ganho.
- **Rust ou placa de vídeo:** não recomendado. O ganho veio de o lixo morrer antes.

**A parede é o dano denso:** 2 a 5% dos bits, uns 80 errados a cada 300 bytes. Cada
erro a mais multiplica a busca por centenas ou milhares.

## 6. IDRs candidatos

**Só o GOP 2304 depende apenas do IDR dele.** Em todos os outros o primeiro P também
está quebrado, e consertar o IDR dá só a imagem do próprio IDR. Medido com o
`patches.txt` de hoje; "2 trocas" é o tempo estimado com a 1ª nos últimos 1.000 bytes,
por uma amostra pequena:

| IDR | quadros no GOP | referências quebradas | onde a leitura morre | 2 trocas |
|---|---|---|---|---|
| **2304** | 29 | **0 de 7** | MB 960, byte 106 | **feito: nenhuma** |
| 1831 | 2 | 1 de 1 | MB 1.001, byte 601 | 5 s |
| 1770 | 3 | 1 de 1 | MB 2.274, byte 27.272 | 30 s |
| 215 | 4 | 1 de 1 | MB 1.467, byte 22.554 | 30 s |
| 3184 | 7 | 2 de 2 | MB 960, byte 80 | **feito: nenhuma** |
| 2065 | 7 | 2 de 2 | MB 2.385, byte 41.511 | 3 min |
| 1230 | 9 | 2 de 2 e um cabeçalho inválido | MB 1.123, byte 5.027 | 6 min |
| 1135 | 8 | 2 de 3 | MB 1.849, byte 25.122 | 2 min |
| 1069 | 8 | 2 de 2 | MB 1.544, byte 11.206 | 35 s |
| 3278 | 12 | 3 de 3 | MB 960, byte 99 | **feito: nenhuma** |
| 87 | 12 | 3 de 3 | MB 2.043, byte 29.457 | 35 s |

```bash
python tools/buscas/pares_idr.py logs/pares_idr --idr 1831,1770,215,1069,87,1135,2065,1230
```

São uns 15 minutos. Os 124 levam até 2 h; em 2026-12-23 o usuário **não quis** rodar
todos: perguntar antes.

### O 2304 de perto

- **A tarja de cima está certa** (561 bits, como nos outros IDRs de QP 10). A cena
  começa no bit 633 do RBSP e a leitura morre no 850. **O primeiro erro que resta está
  nesses 217 bits**, no primeiro macrobloco da cena.
- **1 e 2 trocas dali não fecham** (127.496 pares, melhor MB 1.121).
- Entre os bytes 15 e 80 já foram corrigidos 21 bits, ~3,5%: a zona é densa e não se
  sabe onde acaba. **Descobrir onde ela acaba é a primeira pergunta.**
- **Os 7 P e os 21 B depois dele se leem inteiros.** Com a imagem do 2333 no lugar do
  2304, os 29 quadros saem sem erro do decodificador: fundo certo em boa parte e
  fantasmas onde as pessoas se moveram.
- **Dois caminhos,** nenhum autorizado ainda:
  1. *Reconstrução para assistir, não reparo:* melhorar essa imagem desfazendo o
     movimento e o resíduo a partir do 2333 (plano 3, `fm-reconstrucao`). É o que
     tem mais chance de dar imagem nova: 29 quadros, cerca de 1 segundo de filme.
  2. *Reparo de bits:* só com um juiz novo. Busca cega não passa de três erros.

## 7. Melhorias em aberto, na ordem que eu tentaria

1. **Consertar um erro de cada vez** (`MELHORIAS.md`, Pendentes, item 6). Em setembro
   funcionou com erros a milhares de bytes e falhou com erros a centenas, porque o
   juiz demorava a notar o lixo; esse atraso caiu muito. Repetir aquele teste leva
   minutos e diz se há quadros para tentar.
2. **Os oito IDRs da tabela com 2 trocas:** uns 15 min. Chance baixa, resposta certa.
3. **Por que tantos quadros morrem no começo.** 979 dos 2.265 P e B quebrados param
   antes de ler 600 bits, perto do fim da tarja, e 792 antes de 300. O `README.md` §6
   já notava o excesso. Não é só o cabeçalho (seção 5). Saber a causa pode dar um
   padrão de dano, que vale mais que velocidade. Com tão poucos bits, 3 trocas nesses
   quadros pode caber; medir o custo numa amostra antes.
4. **O quadro 1295** lê os 8.160 MBs, mas o bit de parada não está no lugar: o erro
   pode estar no fim. As buscas o pulam por ele contar como inteiro. O IDR dele, o
   1268, está quebrado: daria bits, não imagem.
5. **Os 67 NALs com cabeçalho inválido** ficaram fora de tudo. O leitor rápido pode
   julgar cada cabeçalho possível por quanto o corpo se lê (`fm-cabecalho`).
6. **O juiz de borda em IDR** (`docs/planos/PLANO_JUIZ_IDR.md`, aberto): a fase 0
   pergunta se o dano perto do corte é esparso, o mesmo que o item 1 mede.

## 8. Cuidados que custaram caro

- **Fechar não é prova sozinho.** Com duas trocas já houve empate entre o par certo e
  um vizinho, e no 336 centenas de pares fecham por causa de um bit só. A imagem e o
  FFmpeg confirmam; o usuário aprova.
- **Quanto mais tentativas, mais longe vai o melhor falso.** Em 1,29 bilhão de pares
  o melhor falso avançou 1.439 MBs. Todo limiar tem de contar as tentativas.
- **Andar muitos macroblocos engana:** corridas de pulados custam poucos bits
  (armadilha 69). Medir em bits lidos.
- **Controle antes do resultado:** quadro íntegro lido inteiro e erro plantado achado.
- **Tempo se mede antes de prometer,** numa amostra. Os P custam várias vezes mais que
  os B; um controle de 3 erros num P chegou a ~1h45 por falta dessa conta.
- **Separar o que melhora o vídeo do que só conserta bits.** O 336 foi consertado e
  nenhum quadro bom novo apareceu.

## 9. Onde ler mais

`README.md` (parâmetros, comandos, mapa do dano), `docs/RASTREIO.md` (toda busca já
feita), `docs/IDRS.md` (os quadros-chave), `docs/ARMADILHAS.md` (antes de medir),
`docs/CRITERIOS.md` (como julgar) e as skills `fm-*` (procedimentos).
