---
name: fm-build
description: Compilar o reparador.c, os testes dos juízes e os ancora*.c no MSYS2 UCRT64, e provar que uma mudança no src/ não quebrou nada — regressão byte a byte, testes sintéticos, padrão de documentação e THREADS=1 contra o padrão. Use depois de qualquer mudança em src/ ou tools/anchor/*.c, ou quando o exe não roda, não acha DLL ou sai sem mensagem.
---

# Compilar e provar

`README.md` §3 (ambiente e comandos), `docs/planos/fechados/REFATORACAO.md` §4c (o bloco de
documentação) e `AGENTS.md` §7 (validação da paralelização) são a fonte da
verdade. Leia antes; esta skill é o procedimento.

## 0. Antes de otimizar: já foi tentado?

Instrução do usuário (2026-12-23): não repetir o que já foi testado. Antes de
propor ou escrever qualquer aceleração ou mudança de desenho:

1. ler "Feitas", "Pendentes" e "Descartada" do `docs/MELHORIAS.md`;
2. procurar a ideia pelo mecanismo, não só pelo nome:
   `grep -rniE "contexto|reus|reaproveit|cache|aquecid" docs`, e
   `git log --oneline -S'<termo>' -- src docs`;
3. se já foi tentada, dizer ao usuário o que se mediu e **o que mudou** desde
   então. Sem diferença concreta, não refazer.

O caso: o decodificador reusado de 2026-12-23 repetia o `WARM` de 2026-09-14, e
só vale porque a nota deixou de ser a imagem. Isso apareceu depois do código
pronto.

## 1. Ambiente

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH        # em TODO comando que roda exe
MP4="original.mp4"
```

Sem o PATH, o `reparador.exe` sai **sem saída nenhuma** (faltam as DLLs do
ffmpeg). UCRT64, não MINGW64: o `%td` do log do decodificador. Versões e
reinstalação: `docs/BIBLIOTECAS.md`.

## 2. Compilar

```bash
gcc -O2 -o reparador.exe src/reparador.c src/juizes.c $(pkg-config --cflags --libs libavcodec libavutil)
gcc -O2 -Isrc -o testes.exe src/testes/testes_juizes.c src/juizes.c -lm && ./testes.exe
gcc -O2 -fopenmp -o $SB/ancora4.exe tools/anchor/ancora4.c   # os ancora*.c: libgomp no PATH
```

Os `.exe` estão no `.gitignore`. O `reparador.c` inclui as partes de `src/partes/`,
que não se compilam sozinhas: o comando continua com os mesmos dois arquivos.

## 3. Provar que nada mudou

```bash
bash tools/testes/regressao.sh confere data/regression   # um caso por modo, SHA-256
python tools/testes/confere_doc.py                        # o bloco de cada função
python tools/testes/confere_feixe.py                      # mexeu em feixe*, monta_p.h ou leitor_pb*.h: ~8 s
```

- A regressão usa `THREADS=1` e **nunca** o `patches.txt` verdadeiro
  (armadilha 58: o `repair` grava no arquivo que recebe).
- Mudança que **deve** mudar a saída de um modo: dizer qual e por quê, e só
  então regravar a referência (`bash tools/testes/regressao.sh grava data/regression`)
  num commit `test:` próprio — nunca para fazer a regressão passar.
- Função mudada: o bloco acima dela muda no mesmo commit (parâmetros,
  variáveis de ambiente, saída, retorno). O bloco fica **acima** da função.

## 4. Paralelização

Código que distribui candidatos se prova com `THREADS=1` contra o padrão:

```bash
THREADS=1 ./reparador.exe "$MP4" index.txt patches.txt <modo> > $SB/seq.txt
          ./reparador.exe "$MP4" index.txt patches.txt <modo> > $SB/par.txt
diff <(sed -E 's/ *\[[0-9.]+s\]//' $SB/seq.txt) <(sed -E 's/ *\[[0-9.]+s\]//' $SB/par.txt)
```

Se divergir, o desenho está errado: corrigir o código, nunca a referência. Usar
o `varre_par` que existe em vez de escrever laço novo.

## 5. Commit

`feat:`/`fix:`/`refactor:`/`perf:` com o resultado da regressão no corpo
(`fm-commit`); `refactor:` só com saída byte a byte igual.
