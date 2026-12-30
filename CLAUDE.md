As convenções deste repositório estão em [AGENTS.md](AGENTS.md) — leia antes de
começar. O contexto técnico e o estado atual do reparo estão em
[README.md](README.md).

Cinco coisas que não podem ser esquecidas:

1. **Repositório público, vídeo de família.** Qualquer pessoa lê o que entra num
   commit. Nunca vão para o git: vídeo, som, foto de pessoas e os nomes do casal
   (`AGENTS.md` §1). Existe **um** remoto, criado pelo usuário em 2026-09-18:
   `git@github.com:ChrisCamilo/fix-marriage.git`. Nunca criar outro remoto,
   nunca mudar a visibilidade, nunca publicar nada em outro lugar. **O push é
   sempre do usuário**: o agente faz os commits e nunca roda `git push`.
2. **O MP4 nunca é modificado.** O `patches.txt` **não** é append-only, mas
   **toda mudança nele passa pelo usuário antes** — é fonte de verdade, e linha
   que entra afirma "este bit estava corrompido". As duas juntas são a base;
   todo o resto é derivado.
3. **Manter o `README.md` atualizado** com números medidos depois de cada
   corrida — separando o que foi consertado do que já estava intacto.
4. **Refazer o painel a cada correção.** Toda mudança no `patches.txt` (ou nas
   listas de `data/lotes/` e `data/propostas/`) refaz o `output/painel.html`
   com as medidas do dia, e commit `patch:` só entra com
   `python tools/medidas/painel.py --confere` dando 0 (`AGENTS.md` §4; comandos
   na skill `fm-relatorio`). O painel nunca é publicado: só números, mas fica
   na máquina.
5. **Cuidado com a memória do computador.** São 15,7 GB, e sobram uns 5. Antes
   de rodar em paralelo, ver quanto há livre, calcular o pico de cada processo
   e ficar abaixo da metade; poucos processos, e trabalhar em partes
   (`AGENTS.md` §7).

Commits no formato `tipo: Descrição` (tabela de tipos no `AGENTS.md` §8).

## Skills

Os procedimentos moram em `.claude/skills/fm-*`. Elas apontam para o
`AGENTS.md` e os `docs/` em vez de repeti-los — se divergirem, vale o
documento, e a skill se corrige.

| skill | quando |
|---|---|
| `fm-commit` | todo commit: tipos, uma ideia, conferências, nunca push |
| `fm-relatorio` | depois de corrida ou lote: medir e atualizar README, RESULTADOS, RASTREIO e o painel |
| `fm-lote` | bits candidatos para o `patches.txt`: rascunho, aprovação, aplicação |
| `fm-varredura` | antes de qualquer busca de bits com o `reparador.c` |
| `fm-medida` | antes de medir, julgar ou inventar métrica (as armadilhas) |
| `fm-build` | mudança em `src/` ou nos `ancora*.c`: compilar e provar |
| `fm-cabecalho` | cabeçalho de slice inválido ou incoerente |
| `fm-reconstrucao` | vídeo assistível, quadros sintetizados, IDR em I_PCM |
| `fm-ffmpeg` | decodificar por fora, ou mexer no log do libavcodec |
| `fm-jm` | o decodificador de referência: usar, conferir e remontar |
| `fm-cabac` | recodificar sintaxe conhecida e comparar com o arquivo |
