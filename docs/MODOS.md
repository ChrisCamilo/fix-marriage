# Os modos do `reparador.c`

Referência rápida dos 26 modos e das variáveis de ambiente. **O contrato de
cada modo** (nome, argumentos obrigatórios, texto de uso) mora na tabela
`MODOS` do `src/reparador.c`, que valida o `argc` antes de chamar; o detalhe
de cada um está no bloco de documentação dele, em `src/partes/`. Este arquivo é o mapa: o que
cada modo responde e quando usar. Se divergir do código, vale o código —
corrigir aqui.

```bash
./reparador.exe "$MP4" index.txt patches.txt <modo> [args]   # sem modo: report
```

O MP4 **nunca** é aberto para escrita: os patches entram por XOR na cópia em
memória. **Só o `repair` escreve**, e escreve no `patches.txt` que recebeu —
ver armadilha 58 antes de passar o arquivo verdadeiro.

Posições: `ini`/`fim` de faixa são bytes **da amostra** (com o prefixo AVCC
de 4 bytes; o byte 4 é o cabeçalho do NAL e o 5 o primeiro depois dele). Os bits de saída vêm como
`offset bit` absolutos, o formato do `patches.txt`.

## Estado do filme — só leem

| modo | argumentos | o que responde |
|---|---|---|
| `mapa` | — | em que MB cada quadro para, o filme inteiro em ~11 s; um decodificador para o filme (armadilha 55). É a régua de "andou / recuou" de todo lote |
| `panorama` | — | tarja de cima e de baixo, campo, listra e razão V/H de todo quadro emitido |
| `serie` | `<ini> <fim> <saida.yuv> <mapa.txt>` | **o critério rigoroso**: extrai a faixa em I420 e marca `ok`/`quebrado` (cadeia de referência boa e zero ocultados). Com `TARJA=1`, aceita o quadro de fade com tarja 16 exata. É a matéria-prima do `remontar.py` |
| `report` | — | estado de cada quadro pelo critério **de 2026-09-13** (real / propagado / uniforme / quebrado) — não vale como estado atual |
| `ranking` | — | quantas linhas de imagem real cada IDR tem |
| `cortes` | `[folga]` | o ponto de corte de todo IDR que não decodifica (armadilhas 9 e 14) |
| `corte` | `<alvo>` | o ponto de corte e a listra de um quadro |

## Inspeção de um quadro

| modo | argumentos | o que responde |
|---|---|---|
| `dump` | `<alvo> <saida.pgm>` | o plano Y em PGM, para olhar |
| `dumpyuv` | `<alvo> <saida.yuv>` | o quadro em I420, com tarja e campo; com `VISUAL=0` diz se o decode é limpo (armadilha 25) |
| `trinca` | `<alvo> <lista>` | as cinco medidas do juiz de três partes para cada candidato, em vez do veredito |
| `borda` | `<alvo> <lista> [saida]` | **o juiz de borda** sobre a saída do `avanco`, em quadro P e B: decodifica cada candidato em modo limpo, mede a emenda dos MBs novos com os vizinhos contra a referência e dá a corrida limpa de cada um. A maior é MELHOR (EMPATE / DÚVIDA se mais de uma), o resto REPROVADO (`CRITERIOS.md` §"Juiz de borda"). Antes do veredito, **o juiz de ritmo** compara os bytes que cada candidato gasta com os de um irmão íntegro do mesmo GOP e tipo: quem anda rápido demais (r < 0,4) sai da disputa como REPROVADO, "ritmo: rapido demais"; entre 0,4 e 0,6, o MELHOR vira DÚVIDA. Coluna `ritmo <nivel> [r X.XX] [irmao N]`, com o r exato só para os 10 primeiros (`CRITERIOS.md` §"Juiz de ritmo"). Por último, **o juiz do acaso**: MELHOR que não anda mais do que um caminho errado da própria lista andaria vira DÚVIDA; coluna `acaso limpo <MBs> <esperados> alcance <MBs> <esperados>`, com mais de 100 candidatos (`CRITERIOS.md` §"Juiz do acaso") |
| `campo` | `<alvo> <lista> [ref.pgm]` | campo, tarja, croma e blocagem de cada candidato de uma lista; o despejo traz o hash da cadeia (vale enquanto ela não mudar) |

## Buscas — não gravam nada

Antes de qualquer uma: `docs/RASTREIO.md` (já foi feita?) e as três
conferências do topo dele; skill `fm-varredura`.

| modo | argumentos | o que faz |
|---|---|---|
| `avanco` | `<alvo> <k> [ini] [fim] [saida]` | **a busca principal**: k bits (na prática 1 ou 2) na faixa, nota = MB alcançado (8.160 − ocultados quando o slice acaba cedo); pisos de imagem opcionais; `PREFIXO` e `CORTE_ALVO` aceleram e ancoram. Etapas encadeadas pelo `tools/buscas/encadeia.py` |
| `varrek` | `<alvo> <k> [ini] [fim] [saida]` | exaustivo de k bits pontuando por MB, guardando as `TETO` melhores |
| `corta` | `<alvo> [ini] [fim] [passo]` | a curva de truncamento: quantos MBs cabem em k bytes. Diz onde o decodificador **para**, não onde o bit está (armadilha 44) |
| `idr` | `[j1] [j2] [max]` | diagnóstico dos IDRs quebrados: 1 bit no corte, 1 bit no início, 2 bits |
| `unico` | `[jc] [ji] [max]` | **todas** as soluções de 1 bit por IDR (os argumentos são tamanhos de janela, não faixa de quadros) |
| `varre1` | `<alvo> [saida] [jini] [jfim]` | exaustivo de 1 bit no NAL inteiro de um quadro comum |
| `varre2` | `<alvo> [saida]` | todos os pares de bits do quadro inteiro — horas a dias; quase nunca é o certo |
| `cresce` | `<alvo> [ini] [fim] [saida]` | guloso pela imagem (menos linhas idênticas): burlado no 1683 (armadilha 17) |
| `vizinho` | `<alvo> <ref> [janela] [passos]` | usa um vizinho íntegro como gabarito |
| `recupera` | `<alvo> [janela] [passos]` | aceita o bit que faz a imagem crescer e repete |
| `testa` | `<lista>` | testa uma lista de candidatos (formato `t gop pos campo visto esp off bit est`) |
| `oraculo` | `[n_amostras] [n_flips]` | em IDRs bons: quanto dano visual um bit aleatório causa, e se a blocagem o vê |

## O `patches.txt`

| modo | argumentos | o que faz |
|---|---|---|
| `repair` | `<ini> <fim> [janela]` | **GRAVA** no `patches.txt` o bit que fecha cada quadro. Hoje o critério de ocultação o faz achar quase nada; nunca rodar sobre o arquivo verdadeiro sem cópia |
| `verify` | — | reconfere cada patch isolado (com ele fecha, sem ele quebra). Com `BASE_N=1338`, o esperado hoje é **0 válidos, 11 falsos, 9.430 pulados** (`AGENTS.md` §3); pula as 16 listas de `data/` |

## Variáveis de ambiente

**Gerais**

| variável | efeito |
|---|---|
| `THREADS=n` | workers das buscas; padrão **12**, teto `nproc − 2` — não subir (armadilha 51, `PARALELIZACAO.md`). `THREADS=1` é o caminho sequencial da validação |
| `VISUAL=0` | desliga o juiz de imagem: só o sintático |
| `ACEITA_OCULTO=1` | volta ao critério sem a ocultação (antes da armadilha 59) |
| `TARJA=1` | o `serie` aceita quadro de imagem certa com tarja 16 exata (os fades) |
| `REPINTA=a,b,...` | o `serie` repinta a tarja desses quadros — ocultação, lista explícita |
| `ERROS_BASE=n` | linhas de erro que a cadeia já tem (armadilha 30) |
| `BASE_N=n` | o `verify` só julga as linhas depois da n-ésima |
| `DET=arquivo` | troca a 1ª lista de pulados do `verify` |
| `SPS=hex`, `PPS=hex` | troca os parâmetros (os provados estão no README §1) |
| `LOG=1` | o log cru do ffmpeg no stderr |
| `TRACO=1` | log em nível DEBUG |
| `EF_RECOG=n` | `err_recognition` do libavcodec — não ajuda (armadilha 7) |

**Das buscas** (`avanco`; a lista completa está no bloco do `modo_avanco`)

| variável | efeito |
|---|---|
| `PISO_TARJA`, `PISO_TOPO`, `PISO_BASE`, `PISO_CROMA`, `PISO_TRINCA`, `INTACTO_ATE`, `TARJA_DESCE` | pisos de imagem: reprovado vira nota −1. Conferir que o piso é satisfazível num quadro bom antes de ler um zero (armadilhas 33 e 45). Com outro erro adiante no quadro, `PISO_TARJA` e `TARJA_DESCE` vetam a verdade (armadilha 68): rodar sem eles e julgar no `borda` |
| `BASE=n` | troca a nota da base (`BASE=-1` tira o MB do filtro, armadilha 41); no `avanco`, `BASE=0` grava todo candidato, inclusive quem para antes da base (armadilha 70), e a base medida fica no log |
| `PORTA=n`, `IGUAIS=1`, `TETO=n` | quais combinações entram no arquivo de saída |
| `JANELA2=ini:fim` | com k = 2, o 2º bit noutra faixa |
| `SEM_CLAMP=1` | não corta o enchimento final da faixa |
| `PREFIXO=arquivo` | quadros antes do alvo trocados pelos sintéticos do `tools/buscas/prefixo.py`: mesma nota, ~5× mais rápido no fim do GOP. No `borda`, vale só nos cortes do juiz de ritmo (a borda continua na imagem real), com o prefixo gerado para o último quadro do GOP: no 2359, ritmo de 29 s para 6 s, saída idêntica |
| `SESSAO=0` | um decodificador novo por candidato, como até 2026-12-23. O padrão, em alvo com `nal_ref_idc` 0, sem pisos de imagem nem `CONSUMO`, é ler o GOP uma vez por thread e mandar os candidatos em seguida: mesma nota, 6× mais rápido no 2359 (`MELHORIAS.md`) |
| `SESSAO_CONFERE=n` | 1 em n candidatos (padrão 500; 0 desliga) roda também do zero; nota diferente para a corrida sem gravar nada |
| `CORTE_ALVO=n` | o alvo cortado no byte n: a nota vira âncora de posição |
| `PERMITE_PROIBIDA=1` | deixa passar combinação que cria `00 00 0x` (armadilha 62) — não usar |
| `PONTUA_CONSUMO=1` | consumo como nota — **refutado**: a busca fabrica consumo (armadilha 53) |
| `CONSUMO=n` | veto do consumo: quem fecha o quadro com o NAL cortado em n bytes reprova. Vale em quadro de conteúdo real, que consome 100% do NAL, e não em quadro liso (fade, campo chapado). A refutação da armadilha 36 estava errada; ver a correção dela e a 62. Em P e B, o juiz de ritmo do `borda` é a forma automática |
| `BORDA_PERFIL=arquivo` | o `borda` grava o excesso por MB de cada candidato, em binário, para recalibrar fora |
| `BORDA_GENUINO_REF=1` | o `borda` usa o limiar emprestado (referência contra a referência dela) mesmo com genuínos no quadro: só para validar |
| `BORDA_SEM_RITMO=1` | o `borda` sem o juiz de ritmo; com `BORDA_SEM_ACASO=1` junto, a saída do juiz antigo, byte a byte |
| `BORDA_SEM_ACASO=1` | o `borda` sem o juiz do acaso: a saída de antes de 2026-12-22, byte a byte |
| `RITMO_REPROVA=x`, `RITMO_DUVIDA=x` | os dois limiares do ritmo (0,4 e 0,6, da fase 0 do `PLANO_JUIZ_RITMO.md`) |
| `RITMO_IRMAO=n` | um irmão só, em vez dos até 6 íntegros mais próximos do mesmo tipo no GOP |
| `RITMO_PASSO=n` | o passo, em bytes, das curvas bytes → MB (250 abaixo de 60 KB, 500 acima) |
| `TOL_COPIA`, `TETO_RESPINGO`, `JANELA_RESP`, `CROMA_FAIXA`, `SEM_CROMA`, `CROMA_DEBUG`, `FOLGA`, `IMAGEM` | ajustes e depuração dos juízes do IDR 3047 e do `varrek` (`CRITERIOS.md`) |

## Testar o próprio programa

- `bash tools/testes/regressao.sh confere data/regression` — saída byte a byte de um
  caso por modo contra a referência (armadilhas 54 e 58);
- `gcc -O2 -Isrc -o testes.exe src/testes/testes_juizes.c src/juizes.c -lm && ./testes.exe`
  — os juízes com quadros sintéticos;
- `python tools/testes/confere_doc.py` — o padrão dos blocos de documentação;
- paralelização: `THREADS=1` contra o padrão, saída igual (`AGENTS.md` §7).

Skill: `fm-build`.
