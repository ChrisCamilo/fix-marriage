# Convenções deste repositório

Recuperação de um vídeo de casamento de 2017 danificado por bit-rot. Leia o
`README.md` antes de qualquer coisa: ele tem os parâmetros já resolvidos, os
comandos e o mapa dos outros documentos. E leia o `docs/ARMADILHAS.md` antes de medir
qualquer coisa — são **70** maneiras de medir errado que já custaram horas aqui.

## 1. Privacidade — inegociável

Este repositório é **público** (decisão do usuário, 2026-12-30): **tudo o que
entra num commit pode ser lido por qualquer pessoa.** O vídeo é material pessoal
de família e não é público.

- **Nunca vão para o git:** o vídeo e o som (o original, o reparado ou um
  trecho), foto de pessoas, os nomes do casal, e-mail, senha ou chave. Na dúvida,
  perguntar ao usuário antes do commit.
- Existe **um** remoto, `origin` = `git@github.com:ChrisCamilo/fix-marriage.git`,
  criado pelo próprio usuário em 2026-09-18. **Nunca** adicionar outro remoto,
  nunca mudar a visibilidade dele: isso é do usuário. **O push é sempre do
  usuário**: o agente faz os commits e nunca roda `git push` — nem quando o commit
  parece pronto para subir.
- **Nunca** publicar nada do projeto em outro lugar: nem artifact, nem gist, nem
  pastebin, nem serviço de diagrama ou de conversão online.
- **Apagar depois não resolve:** o que subiu pode já ter sido copiado. Conferir
  antes do commit. Qualquer repositório novo nasce privado.
- **Os nomes do casal nunca entram no git** (usuário, 2026-12-30), nem em
  mensagem de commit. O vídeo se chama `original.mp4` nos programas e nos
  documentos: na máquina é um hard link para o arquivo com o nome de verdade.
- **Imagem e vídeo nunca entram no git:** o MP4, o reparado e os quadros
  extraídos (`output/*.png`, `*.pgm`, `*.yuv`) estão no `.gitignore`. O que vai para o remoto é só texto — código, patches, índices e
  documentação. **Única exceção** (usuário, 2026-12-30): recortes **só da
  parede**, em `docs/imagens/`, para o `docs/FLUXOGRAMAS.md`. Nunca o homem, nem
  outra parte do filme; antes de pôr um recorte, conferir de que colunas ele é.

## 2. As duas fontes de verdade

| arquivo | regra |
|---|---|
| `original.mp4` | **nunca modificar.** Fica fora do git; integridade em `CHECKSUMS.txt` |
| `patches.txt` | cada linha é `offset bit`. **Toda mudança passa pelo usuário antes** — incluindo remoção |

Tudo o mais é derivado e reconstruível: `index.txt`, `reparado.mp4` e o binário
saem desses dois. Se precisar mexer em algo, mexa nos patches, nunca no MP4.

Antes de qualquer operação de git que possa descartar trabalho, confira o
`git status` e o número de linhas do `patches.txt`.

**Linha duplicada se cancela** — XOR duas vezes é identidade. Isso foi usado de
propósito para desfazer reparos aceitos por engano, e hoje há **18 pares assim**
no arquivo. Nenhum é acidente: conferidos um a um, remover qualquer um deles
piora o filme. Não "limpar" duplicata sem medir os dois estados.

## 3. Só entra patch que passa no critério rigoroso

O critério é o do `reparador.c`: **flush do decoder e exigir quadros == pacotes,
com zero linhas de log**. Nada mais conta.

Desde 2026-09-18 o critério tem mais duas partes: a **cadeia de referência boa**
(quadro sem erro sobre referência borrada não conta, armadilha 56) e **zero
macroblocos ocultados** no alvo (slice que acaba cedo sem erro não conta,
armadilha 59). Com as duas, o `serie 0 3444` (`TARJA=1`) dá **165** (medido
em 2026-09-28, depois do frame 11), subconjunto exato dos 168 visualmente bons
(os 167 de antes mais o 11): saem 2359, 2360 e 2361 (slice encerrado cedo).
Antes do frame 11 eram 163 — o 11 e o 12 entraram juntos. `ACEITA_OCULTO=1` desliga a parte da ocultação.

**A outra via é a da prova por conteúdo conhecido.** Patch que prova o
cabeçalho, a tarja ou um escape não faz o quadro passar — o dano segue no
corpo — e por isso não passa pelo critério acima. Entra por lote, com uma
condição aprovada pelo usuário para cada tipo, e o `verify` pula o arquivo do
lote. **O que cada lote é, quando entrou e o que mudou está na tabela do
`patches.txt` no `README.md` (seção 2)** — não repetir aqui. As condições de
entrada, que valem para o próximo lote do mesmo tipo:

| tipo de prova | condição de entrada | arquivo do lote |
|---|---|---|
| invariante de formato | o campo só tem uma codificação possível (o começo `65 88 80` do IDR, o molde do cabeçalho de IDR e de slice, o `00 00 01` dentro do NAL), conferida nos quadros que decodificam | `data/lotes/deterministicos.txt` |
| cabeçalho de slice por coerência | solução **única** de 1 ou 2 bits; as imagens dos quadros bons **byte a byte iguais** com o lote; **o parse de nenhum quadro pode piorar** sem que a imagem de antes fosse borrão (armadilha 57 — medir parse, não emissão) | `data/lotes/patches_cabecalho.txt` |
| invariante que liga dois campos | decide um terceiro dado (a cadência de `frame_num` dos vizinhos), nunca a ordem em que os campos são lidos (armadilha 63) | idem |
| cauda de IDR (tarja de baixo recodificada) | distância ≤ 3; **todas** as hipóteses empatadas apontando os mesmos bits; a cauda corrigida fechando em distância 0 e sem violação de escape; `mapa` do filme idêntico; **encaixe desde a fileira 65 ou antes** (3+ fileiras: a tarja pode ter uma coluna com outro modo, armadilha 61) | `data/lotes/patches_cauda.txt` |
| cauda de P/B (tarja de skips) | distância ≤ **2** (só ~30 bits testáveis); as mesmas regras de hipóteses e fechamento; fora os quadros com enchimento no fim. **Só isto não basta** (2026-12-31): errou em 1 quadro de cada 3, e 167 linhas saíram. Lote novo deste tipo tem de passar também pela chave da memória e pelo `03` de proteção estragado (`docs/RASTREIO.md`), com condição aprovada antes | `data/lotes/patches_cauda_pb.txt` |
| quadro inteiro recodificado (conteúdo todo conhecido) | trocas uniformes, com estatística de trocas independentes; o NAL corrigido fecha no tamanho exato; JM e ffmpeg sem erro; imagem exata; `mapa` muda só no quadro; controle: o irmão íntegro recodificado bate em 0 bits. Uma a uma as linhas não fecham nada — só juntas | `data/lotes/patches_f11.txt`, `data/lotes/patches_gemeos.txt` |
| tarja de cima recodificada | comparação **no NAL, byte a byte** (no RBSP, escape trocado desloca tudo); nível A: P/B a distância 1–3 com 16+ bits iguais depois da última troca; nível B: folga ≥ 10 bits; nível I: IDR com dano uniforme, ≤ 12 diferenças por janela de 64 bits; só quadro que parava na tarja e que o `mapa` faz avançar | `data/lotes/patches_cabeca*.txt` |
| irmãos de GOP | bytes gêmeos do começo do slice diferentes de **todos** os irmãos sãos do mesmo grupo (tipo, cabeçalho, QP, n0/n1); cabeçalho inválido remontado pelos campos esperados, sem empate; nenhum quadro recua no `mapa` | `data/lotes/patches_irmaos.txt` |
| fecho pela sintaxe | aprovado **caso a caso, só para o bit do 336** (2026-12-23) **e as 8 trocas do 2792** (2026-12-31); condição geral ainda sem aprovação. O que o 2792 cumpriu: única combinação que fecha entre todas as de até 9 trocas nos bits suspeitos, com o resto do quadro limpo, e nada fecha com suspeitos sorteados (`docs/LABORATORIO.md` §16). O que o 336 cumpriu: uma troca só, única entre todas as de 1 bit do quadro; os 8.160 MBs lidos e o bit de parada no lugar; o ffmpeg confirma e nenhum outro quadro muda no `mapa` | `data/lotes/patches_fecho.txt` |
| tabelas do áudio (`stsc`, `stsz`) | só nas duas tabelas e no bloco ruim. `stsc` e cabeçalho do `stsz`: remontados inteiros, fechando no byte exato. Tamanho: lido no AAC em bytes limpos, em pacotes seguidos desde uma ponta do chunk, ou o único que falta para a soma exata; entrada sem isso leva só os bits que a norma obriga a ser zero, nunca o estimado. Controle na parte limpa sem nenhum erro; `mapa` e `reparado.mp4` idênticos | `data/lotes/patches_audio.txt` |
| começo do cabeçalho pelo `ctts` | só os 31 primeiros bits de P e B (byte NAL, tipo, `frame_num`, POC), com valor vindo do `ctts`, nunca de outro campo do próprio cabeçalho; todo P e B inteiro igual ao previsto, sem exceção; bit que já é linha nossa se conserta **tirando a linha**. Quadro já quebrado pode recuar no `mapa`; os bons têm de sair idênticos. O resto do cabeçalho (n0, n1, QP) não entra por aqui | `data/lotes/patches_ctts.txt` |
| resto do cabeçalho pela chave da memória | só P e B, e só n0, n1, QP e deblocking, com tipo, `frame_num` e POC já fixados pelo `ctts` (`tools/cabecalho/cabecalho_chave.py`); a chave da memória tem de cobrir o começo do quadro e **todas** as trocas cair em bit suspeito; o segundo colocado custa 7 bits ou mais; a tarja de cima sai pulada (custo até 3,7). Controle: dano plantado em quadros sãos sem acusar nenhum são, e suspeitos sorteados passando quase nada. Quadro já quebrado pode recuar no `mapa`; os bons têm de sair idênticos | `data/lotes/patches_cabecalho_chave.txt` |
| escape `00 00 02` → `03` | pela estatística dos quadros bons (705 escapes contra 2 casos da alternativa de 1 bit) e conferindo o `mapa` de cada quadro; `00 00 00` não entra (voltar custa 2 bits). **Com o NAL cortado, o `mapa` não julga escape** — o avanço era falso, e restaurar pode recuar o quadro para o dano real | `data/lotes/deterministicos.txt` |

**Depois de todo lote, rodar `python tools/escapes/proibidas.py`**: nenhuma sequência
`00 00 0x` (x < 3) pode ter sido criada por patch, e quadro "inteiro" no `mapa`
com uma delas antes do fim dos dados é o NAL cortado, não conserto (armadilha
62). E **um B perfeito num trecho liso é suspeito**: conferir no JM que ele lê
os próprios dados.

A `docs/ARMADILHAS.md` lista **70** maneiras de medir errado que já produziram
conclusões falsas neste projeto. As três que mais enganam:

- **Contagem de frames do ffmpeg não mede nada** — ele emite quadros de
  ocultação cinza e infla o número. Foi assim que "2808 de 3445" virou verdade
  por um tempo. Em 2026-09-18 o filme emitia ~3.100 quadros e o critério
  rigoroso de então aprovava 209, mas **só 167 eram imagem boa** — 42
  decodificavam sem erro sobre referência borrada e herdavam as listras. Com a
  cadeia de referência e a ocultação no critério, o `serie` dá hoje **165**,
  subconjunto dos 168 bons. Armadilhas 1, 48 e 56.
- **Toda medida sobre bytes sai do buffer remendado, nunca do MP4 cru.** Script
  em Python que abre o arquivo direto enxerga dano que já foi consertado há
  centenas de commits. Armadilha 49.
- **Métrica agregada esconde falha em subgrupo.** Medir sempre separado por
  tipo (I, P, B). Um "conserto" no `weighted_pred_flag` já matou 100% dos
  frames P sem que a média acusasse.

Não mexer no `weighted_pred_flag`: ele fica em 1.

Depois de gerar patches novos, revalidar com `BASE_N=1338 ... verify`. Espera-se
hoje **`0 válidos, 11 falsos, 9324 determinísticos pulados`** (os 502 de
`data/lotes/deterministicos.txt`, os 812 de `data/lotes/patches_cabecalho.txt`, os 33 de
`data/lotes/patches_cauda.txt`, os 308 de `data/lotes/patches_cauda_pb.txt`, os 873 de
`data/lotes/patches_f11.txt`, os 943 de `data/lotes/patches_cabeca.txt`, os 406 de
`data/lotes/patches_gemeos.txt`, os 325 de `data/lotes/patches_cabeca_b.txt`, os 48 de
`data/lotes/patches_cabeca_f15.txt`, os 127 de `data/lotes/patches_cabeca_fis.txt`, os 13 de
`data/lotes/patches_cabeca_gop29.txt`, os 15 de `data/lotes/patches_cabeca_gop58.txt`, os 674 de
`data/lotes/patches_irmaos.txt`, os 9 de `data/lotes/patches_fecho.txt`, os 3.980 de `data/lotes/patches_audio.txt`, os 203 de `data/lotes/patches_ctts.txt` e os 53 de
`data/lotes/patches_cabecalho_chave.txt`), e os 11 falsos são
todos explicados — nenhum é patch ruim:

| falsos | frames | leitura |
|---|---|---|
| 6 | 2360, 2362, 2363, 2364, 2365, 2366 | `com=1 sem=1` — insuficientes, não errados: o quadro segue com dano adiante. 2360 e 2363 contavam como "válidos" até 2026-09-18 só porque o critério antigo aceitava slice encerrado cedo (armadilha 59) |
| 1 | 12 | `com=1 sem=1` — o `150530 4`, cabeçalho do 12 (QP 18, o do gêmeo 8). O `verify` usa o critério rigoroso, que recusa todo o fade do GOP 0 (sem `TARJA=1` o `serie 0 13` dá 0 de 14, até o 0–10). O outro falso do 12, o `150538 0`, saiu em 2026-09-29 (armadilha 62) |
| 4 | 3435, 3439 | `com=1 sem=1` — pares **cancelados de propósito**; o `verify` testa cada ocorrência e não entende cancelamento |

**Nenhum reparo de 1 linha hoje faz um quadro fechar sozinho pelo critério
honesto** — o último que fazia, o do 3442, era ele mesmo o defeito e saiu. O
único quadro que um reparo fez fechar é o 11, e com as 873 linhas juntas (e o 10 e o 12,
recodificados pelos gêmeos, com as linhas de cada um juntas). **Qualquer falso
além desses 11 é problema.** Rodar `verify` **sem** `BASE_N`
acusa ~1328 falsos por construção, o que é esperado e não é bug.

## 4. Manter a documentação viva

Ele é a memória do projeto entre sessões. Depois de qualquer corrida que mude
resultado, **atualizar o `docs/RESULTADOS.md`** com números medidos, não estimados:

- frames perfeitos / 3445, e a que tempo isso corresponde
- trechos contínuos e quanto dá para assistir de fato
- quantos IDRs estão limpos (isto governa o que é reparável)
- resultado do `verify`

Distinguir sempre **"consertado por reparo"** de **"já estava intacto"**. Somar
os dois num número só foi uma confusão real que aconteceu aqui.

Quando um parâmetro for resolvido, escrever no `README.md` que está resolvido,
para ninguém reinvestigar. Quando uma hipótese for descartada, registrar que foi
testada e o resultado — o `docs/INVESTIGACOES.md` existe para isso.

### O painel acompanha toda correção

O `output/painel.html` (`tools/medidas/painel.py`) é o retrato do filme quadro
a quadro e GOP a GOP: o que é bom e não se mexe, o que cada lote consertou, o
que bloqueia cada GOP. É dele que sai o plano de ação, então **ele é refeito
sempre que o `patches.txt` muda** — lote aplicado, linha retirada, par
anulado — e sempre que mudam as listas de `data/lotes/` ou `data/propostas/`.
Refeito com as três medidas do dia (`mapa`, `mapa` sem patch, `serie` com
`TARJA=1`), nunca com saída guardada de outra corrida; os comandos estão na
skill `fm-relatorio`.

```bash
python tools/medidas/painel.py --confere     # 0: em dia; 1: velho ou ausente
```

O painel guarda a impressão (SHA-256) do `patches.txt` e das listas com que
foi medido. **Commit `patch:` só entra com o `--confere` dando 0**, e o
relatório do lote ao usuário diz que o painel foi refeito. O HTML fica fora do
git (só números, mas derivado): quem precisa dele numa máquina nova o refaz.

### A documentação da função muda junto com a função

**Toda mudança numa função atualiza, no mesmo commit, o bloco de documentação
acima dela** (padrão do `docs/planos/fechados/REFATORACAO.md`, seção 4c): o que faz, os
parâmetros, as variáveis de ambiente que mudam o comportamento, a saída e o
valor de retorno com o caso de falha. Parâmetro, variável de ambiente, escala
de nota ou formato de saída novo que não esteja no bloco é mudança incompleta.

Comentário no meio da função continua bem-vindo — é onde mora a justificativa
medida de cada linha —, mas **não substitui o bloco**: quem chama a função lê
o bloco, não o corpo. Se só der tempo de um, é o bloco.

O limite de 8 linhas da seção 4c vale para funções auxiliares; os `modo_*`
podem passar dele, porque o bloco é o manual do modo. E o bloco fica **acima da
função que descreve** — na separação dos modos em funções vários comentários
ficaram no fim da função anterior, onde ninguém os procura.

## 5. Ordem de ataque

Todo reparo ancora no IDR anterior (`ancora_de`). Um GOP cujo IDR está quebrado
é **irreparável** enquanto o IDR não for consertado: os ~27 frames dele estão
bloqueados por dependência, não por dano próprio.

Portanto: **consertar IDR quebrado primeiro.** Rende ~27 frames destravados por
conserto, contra 1 de um frame comum. O modo `idr` do `reparador.c` faz esse
diagnóstico sem gravar nada.

Duas janelas importam, e a segunda foi ignorada por muito tempo:

1. em volta do ponto de corte que o decoder informa;
2. **os primeiros ~256 bytes do NAL** — quando o corte cai antes do byte ~64,
   a janela do corte colapsa e esta é a única busca que existe de verdade.

**E em bloco ruim, os bits suspeitos primeiro** (2026-12-31): 95% das trocas caem
em 16% dos bits, e o `tools/medidas/chave_flash.py` diz quais. Veredito "sem
solução" anterior a essa data foi dado sem isso. A regra e as provas estão no
`docs/RASTREIO.md`, "A chave da memória". Ser suspeito é indício, e não basta para
o `patches.txt`.

## 6. Ambiente

Windows com **MSYS2 UCRT64** — não é Linux, não há `apt-get`. Toda sessão:

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="original.mp4"
```

UCRT64 e não MINGW64: o reparador lê `%td` das mensagens do decoder, que a
msvcrt antiga não interpreta — a heurística falharia em silêncio. Detalhes na
seção 3 do `README.md`.

Com o PATH acima, `python` é o do MSYS2 (3.14.5), não o `C:\Python314` do
Windows — comparar resultados só no mesmo Python. Dentro de string
passada com `python -c`, usar caminho `C:/...`; o Git Bash só converte `/c/...`
quando é argumento.

## 7. Paralelizar tudo que der, sem abrir mão do determinismo

Trabalho que testa candidatos independentes **deve** ser paralelizado. As
corridas duram dezenas de minutos; deixar isso numa thread só é desperdício.

**`THREADS=12` é o certo, e é o padrão.** A máquina tem 28 núcleos e o teto do
código é `NUMBER_OF_PROCESSORS - 2` = 26, mas **não se satura**: cada worker
carrega um `AVCodecContext` de 1920×1080 com buffers de referência, e 26 deles
viram pressão de cache que come o ganho; o ganho já é sublinear bem antes disso;
e a máquina precisa continuar usável durante corrida de meia hora. A
justificativa completa está na seção 5 do `docs/PARALELIZACAO.md`, junto com o
histórico — o default foi 6, subiu para 12 por decisão explícita, e 12 fica.

Não "otimizar" isto para 26 achando que metade da máquina está parada: ela está
parada de propósito.

A maquinaria de paralelização já existe no `reparador.c` (`varre_par`) — use-a em
vez de escrever laço sequencial novo. Já aconteceu de eu paralelizar um modo e,
logo depois, escrever outro com laços sequenciais próprios ao lado.

**Onde não paralelizar:** o `thread_count` do libavcodec fica em 1. Detalhes e
justificativa na seção 1 do `docs/PARALELIZACAO.md`.

O determinismo vem do desenho, não de sorte de escalonamento:

- candidatos numerados na ordem da varredura sequencial;
- distribuídos por contador atômico, não por blocos fixos — o custo varia muito
  com a posição do bit;
- saída ordenada pelo índice do candidato no final;
- com parada antecipada, vale a **regra do menor índice**: ao achar solução em
  `k`, parar de puxar índices `>= k` mas terminar os já em voo com índice menor.
  Nunca "a primeira que chegar" — há frames com milhares de soluções válidas, e
  a escolha por ordem de chegada pegaria bit errado.

### Cuidado com a memória

A máquina tem **15,7 GB**, e com o uso normal sobram uns 5 (medido em 2026-12-28). Núcleo sobra, memória não: 12
processos de Python com FFTs grandes já estouraram a memória e derrubaram a corrida. Antes de rodar em paralelo:

- **ver quanto há livre** e calcular o pico de um processo (vezes o número deles); o total fica **abaixo de metade do
  que está livre**, porque o computador está em uso enquanto a corrida roda;
- **medir um processo sozinho** antes de abrir vários, quando a conta não for óbvia;
- **Python com numpy: sempre com `OMP_NUM_THREADS=2` ou `4`.** Sem ela, a OpenBLAS do MSYS2 reserva **3,6 GB por
  processo** só ao importar; com `OMP_NUM_THREADS=2`, 274 MB. `OPENBLAS_NUM_THREADS` não muda a reserva (medido);
- **poucos processos** (até 4) se cada um passa de ~300 MB. Threads do C dividem a memória; processos do Python não;
- **trabalhar em partes:** ler com `mmap`, montar os lotes na hora, guardar em `uint8` e soltar o que já foi usado.
  Quadro inteiro em `float64` ocupa 16 MB; cem deles, 1,6 GB;
- **corrida longa grava o parcial**, para não perder tudo se for interrompida.

### Validação obrigatória

**Toda paralelização se prova comparando `THREADS=1` com o default.** Não é
opcional e não se pula por parecer óbvio:

```bash
THREADS=1 ./reparador.exe "$MP4" index.txt patches.txt <modo> > seq.txt
              ./reparador.exe "$MP4" index.txt patches.txt <modo> > par.txt
# iguais ignorando só o campo de tempo:
diff <(sed -E 's/ *\[[0-9.]+s\]//' seq.txt) <(sed -E 's/ *\[[0-9.]+s\]//' par.txt)
```

`THREADS=1` cai no caminho sequencial original, então a comparação é honesta:
mesmo binário, mesma máquina, mesmos dados. Se divergir, **o desenho está errado
— corrija o código, nunca ajuste a referência.**

Referência já validada: modo `unico` sobre os IDRs deu saída byte a byte
idêntica (mesmo SHA-256) em 1, 6 e 10 threads, com ganho de 4,8x e 6,5x. (O
filme tem **132** IDRs no `index.txt`; anotações antigas falam em 71 ou 128 —
ver `docs/IDRS.md`.)

## 8. Commits — um por ideia

Formato (o mesmo padrão do APC Universal Repair, com a descrição em
português):

```
tipo: Descrição curta do que muda

Corpo explicando o porquê e a descoberta que motivou a mudança.

Co-Authored-By: <a linha de atribuição que a sessão der>
```

- `tipo` em minúsculas, dois-pontos, espaço; a descrição começa com
  maiúscula, verbo no presente ("Aplica", "Corrige", "Adiciona"), sem ponto
  final, cabendo em ~72 caracteres.
- **Corpo em português explicando o porquê, não o quê** — o diff já diz o
  quê. A descoberta entra na mensagem: foi assim que ficou registrado que o
  IDR 1802 tem duas soluções de 1 bit válidas, informação que se perderia se o
  commit dissesse apenas "adiciona modo unico". Números medidos entram com o
  valor ("`mapa`: 305 quadros andam, nenhum recua").
- Não inventar tipo fora da tabela.

| tipo | para quê |
|---|---|
| `patch` | mudança no `patches.txt` e na lista de `data/` do lote. **Sempre com a aprovação do usuário escrita no corpo** ("aprovado pelo usuário em 2026-10-01") — a linha afirma "este bit estava corrompido" |
| `feat` | ferramenta, modo ou juiz novo |
| `fix` | correção de defeito no código |
| `refactor` | reestrutura sem mudar a saída — provado com a regressão ou com a saída byte a byte, e a prova vai no corpo |
| `perf` | mesma saída, mais rápido (o `PREFIXO`, a paralelização) |
| `test` | o arnês de regressão, os testes dos juízes, a referência em `data/regression/` |
| `docs` | documentos e números medidos: `README.md`, `AGENTS.md`, `CLAUDE.md`, `docs/` |
| `data` | registro derivado em `data/` que não é patch: medida regerada (`mapa_dano`, `alvos`, `remontados`), candidatos, comentários das listas |
| `dev` | as skills (`.claude/skills/`), comentário no meio do código, script e configuração local |
| `chore` | `.gitignore`, `.gitattributes`, compilação |
| `revert` | desfaz um commit anterior |

Os commits anteriores a 2026-12-03 não têm tipo; não reescrever o histórico.

**Cada commit carrega uma ideia só.** Se a mensagem precisa de "e" para dizer o
que foi feito, provavelmente são dois commits.

Não misturar num mesmo commit: correção de bug, funcionalidade nova, atualização
de documento, ajuste de formatação. Mesmo que tenham nascido do mesmo trabalho,
são ideias distintas e se revisam separado. Em particular, **atualizar o
`README.md` com números medidos é commit próprio**, separado do código que
produziu os números — o código é uma ideia, o resultado é outra. E o lote que
entra no `patches.txt` (`patch:`) vai separado dos números que ele rendeu
(`docs:`).

**Commitar assim que a ideia fecha**, não acumular para o fim da sessão. Se o
próximo passo é disparar uma corrida de 30 minutos, o código vai commitado
antes: aí o que se perde num acidente é o resultado, que se refaz, e não o
código.

**Nunca `git push`** — o push é do usuário (§1). Procedimento e conferências
antes de cada commit: skill `fm-commit`.

## 9. Higiene

- Finais de linha **LF** nos dados. O `.gitattributes` segura isso contra o
  `core.autocrlf`; o `reparador.c` grava com `fopen(...,"ab")` e o
  `ferramentas.py` com `newline="\n"`. Não reverter.
- Corridas longas: rodar em background e redirecionar a saída, que é volumosa.
  Não filtrar a saída com `grep` no redirecionamento — os dados dos outros casos
  se perdem e a corrida tem que ser refeita.
- **Script com escape ou aspas não vai em heredoc do bash.** Um Python com
  `\n` nas strings chegou ao arquivo com quebras de linha de verdade, e a
  compilação falhou em silêncio. Escrever o script num arquivo do scratchpad
  (ou usar a ferramenta de edição) e rodar; heredoc curto, entre aspas
  (`<<'EOF'`), só para mensagem de commit e texto sem barra invertida. Depois
  de uma edição por script, ler as linhas que ele tocou.
- **Nada de que o projeto precisa mora no scratchpad.** Ele é apagado pela
  limpeza de temporários: o JM, a amostra do IDR em I_PCM e o
  `juiz_encoder.py` se perderam assim (`docs/BIBLIOTECAS.md`; o JM foi
  remontado pelo `tools/jm/monta_jm.sh`). Ferramenta
  que vale vai para `tools/`; dependência externa, para uma pasta durável
  registrada no `BIBLIOTECAS.md`. No scratchpad ficam só saídas de corrida e
  imagens.
- **Nada na raiz sem motivo.** Na raiz ficam só o MP4, o `patches.txt`, o
  `index.txt`, o binário e os três documentos de entrada; o resto tem pasta
  por assunto (árvore no `README.md`, seção de arquivos). Script novo vai para
  a pasta do seu assunto em `tools/`, lista de lote aplicado para
  `data/lotes/`, candidato para `data/propostas/`. Script que importa de
  outra pasta começa pela linha do `tools/caminhos.py` (no README) e nunca
  fixa caminho absoluto; a raiz é `caminhos.RAIZ`.
