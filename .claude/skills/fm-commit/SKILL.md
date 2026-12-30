---
name: fm-commit
description: Commitar no fix-marriage no formato tipo: descrição, uma ideia por commit, com as conferências que protegem o patches.txt e o reparador.c antes de cada commit. Use quando for commitar qualquer coisa neste repositório, ou quando o usuário pedir commit, push ou para "salvar" o trabalho.
---

# Commitar no fix-marriage

`AGENTS.md` §8 (formato e tipos) e §1 (privacidade) são a fonte da verdade.
Leia antes; esta skill é o procedimento.

## 1. Separar as ideias

Uma ideia por commit. Se a mensagem precisa de "e", são dois. Separar sempre:

- o lote (`patch:`) dos números que ele rendeu (`docs:`);
- o código (`feat:`/`fix:`/`refactor:`) do README/RESULTADOS com os números;
- uma medida regerada em `data/` (`data:`) do documento que a cita (`docs:`).

Commitar assim que a ideia fecha — antes de disparar corrida longa, o código
vai commitado.

## 2. Conferir antes de cada commit

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="original.mp4"
git status --short
git diff --cached --stat
wc -l patches.txt            # mudou? só com aprovação do usuário (fm-lote)
```

- **Nada de imagem ou vídeo** no stage (`*.mp4`, `*.yuv`, `*.pgm`, `*.png`; exceção
  só para a parede em `docs/imagens/`, `AGENTS.md` §1) nem
  `.claude/settings.local.json`. Adicionar arquivo por arquivo, nunca `git add -A`.
- **Mexeu no `patches.txt`:** `python tools/escapes/proibidas.py` e
  `BASE_N=1338 ./reparador.exe "$MP4" index.txt patches.txt verify`
  (o esperado está no `AGENTS.md` §3 — qualquer falso além dos 11 é problema);
  e `python tools/medidas/painel.py --confere` dando 0 — painel velho se refaz
  antes do commit (`fm-relatorio`, `AGENTS.md` §4).
- **Mexeu no `src/`:** compilar e rodar a skill `fm-build` (regressão, testes
  dos juízes, `confere_doc.py`). Função mudada leva o bloco de documentação
  atualizado no mesmo commit.
- **Mexeu em documento com número:** o número é medido, com data; separa
  consertado de já intacto (`fm-relatorio`).

## 3. A mensagem

```
tipo: Descrição em português, verbo no presente, sem ponto final

Corpo: o porquê e a descoberta, com os números medidos.

Co-Authored-By: <a linha de atribuição que a sessão der>
```

Tipos: `patch`, `feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `data`,
`dev`, `chore`, `revert` (tabela no `AGENTS.md` §8). Regras que pegam:

- `patch:` leva no corpo a aprovação: "Aprovado pelo usuário em AAAA-MM-DD"
  e o arquivo de `data/` do lote;
- `refactor:` leva a prova de que a saída não mudou (regressão ou byte a byte);
- heredoc **entre aspas** para a mensagem, sem barra invertida dentro:

```bash
git commit -q -F - <<'EOF'
docs: Atualiza os resultados com o lote dos irmãos

...
EOF
git log --oneline -1
```

## 4. Nunca `git push`

O push é do usuário, sempre — também quando ele pede. Responder com o comando
para ele rodar (`git push origin master`) e quantos commits estão à frente
(`git status -sb`). Nunca criar remoto, nunca mudar visibilidade.
