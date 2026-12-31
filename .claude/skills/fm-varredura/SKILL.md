---
name: fm-varredura
description: Planejar, disparar e registrar uma busca de bits com o reparador.c (avanco, varrek, corta, unico, idr) no fix-marriage — as três conferências do RASTREIO, a faixa certa, THREADS, PREFIXO e CORTE_ALVO, corrida em background e o registro do veredito. Use antes de qualquer varredura ou força bruta sobre um quadro, IDR ou GOP.
---

# Uma varredura de bits

`docs/RASTREIO.md` (o que já foi varrido e as três conferências do topo) e
`docs/MODOS.md` (os modos e as variáveis) são a fonte da verdade. Leia antes;
esta skill é o procedimento. Nenhuma busca grava no `patches.txt` — o que ela
acha vira proposta de lote (`fm-lote`).

## 1. Já foi feita?

Procurar o alvo no `docs/RASTREIO.md` e no `docs/INVESTIGACOES.md`. Corrida
marcada `INVÁLIDA` foi medida sob condição impossível e não conta; `sem
solução` com a mesma faixa e o mesmo k não se repete sem motivo novo.

## 2. As três conferências

1. **Cadeia limpa até o alvo** — qualquer quadro quebrado entre a âncora (o IDR
   do GOP) e o alvo faz nenhum candidato passar (armadilha 13). Ver no `mapa`.
   GOP de IDR quebrado é bloqueado por dependência: consertar o IDR primeiro
   (`AGENTS.md` §5).
2. **O ponto de corte é medida** — só vale com imagem estruturada (armadilhas
   14 e 18); onde o decodificador para não é onde o bit está (armadilha 44).
3. **A faixa certa** — `[5, corte+1024]`, não `[corte-1024, corte+1024]`; e os
   primeiros ~256 bytes do NAL, a janela que mais se esquece.

4. **Só os bits suspeitos** (desde 2026-12-31) — em bloco ruim, 95% das trocas
   caem em 16% dos bits, e `tools/medidas/chave_flash.py` diz quais
   (`RASTREIO.md`, "A chave da memória"). Busca nova testa esses primeiro, e
   veredito `sem solução` anterior a essa data foi dado sem ela. É indício:
   uns 5% das trocas ficam fora.

E o juiz tem que ser satisfazível: rodar os mesmos pisos num quadro bom e ver
que ele passa, antes de ler um zero (armadilhas 33 e 45).

## 3. Escolher o modo e estimar o tempo

| pergunta | modo |
|---|---|
| que bit faz o quadro andar mais (k = 1 ou 2) | `avanco`, em etapas pelo `tools/buscas/encadeia.py` |
| dois erros perto num quadro, nenhum bit sozinho se decide | `tools/buscas/busca_2bits.py` (~2.000 pares/s com `PREFIXO` em B não-referência; salva e retoma) |
| dois erros perto num IDR | `tools/buscas/pares_idr.py` (até ~2 h para os 124 com a regra do bloco vazio, ainda não feita; salva e retoma). 1 bit em IDR já está encerrado (RASTREIO, 2026-12-23) |
| 1 a 3 erros num P ou B | `tools/buscas/pares_pb.py` (salva e retoma; todos os quebrados com 2 trocas em ~20 min). 1 troca, e 2 com a 1ª nos últimos 3.000 bits, já encerradas (RASTREIO, 2026-12-23). Fechar não dispensa a imagem: duas trocas podem empatar |
| as melhores combinações por MB alcançado | `varrek` |
| quantos MBs cabem em k bytes | `corta` |
| IDRs quebrados: 1 bit no corte / no início / 2 bits | `idr`; todas as soluções de 1 bit: `unico` |

Candidatos = 8 × bytes da faixa (k = 1); k = 2 é o quadrado — quase nunca é o
certo sem `JANELA2`. Velocidade medida: 90–150 combinações/s no fim do GOP 0;
`PREFIXO` (quadros sintéticos do `tools/buscas/prefixo.py`) dá ~5× com a mesma
nota. `CORTE_ALVO=n` corta o alvo no byte n e ancora a posição. Estimar antes e
dizer ao usuário quando passar de ~30 min.

No `borda`, o mesmo `PREFIXO` acelera só os cortes do ritmo (8,5× no 2359,
saída idêntica). O alvo do `prefixo.py` é o **último quadro do GOP**, e não o
quadro julgado, porque há irmãos depois dele:
`python tools/buscas/prefixo.py <IDR seguinte - 1> $SB/prefixo_gop.txt`.
O `prefixo.py` só lê cabeçalhos do filme, não os do vídeo do laboratório.

## 4. Disparar

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="original.mp4"; SB=<scratchpad>
python tools/buscas/prefixo.py <alvo> $SB/prefixo.txt       # opcional
PREFIXO=$SB/prefixo.txt ./reparador.exe "$MP4" index.txt patches.txt \
    avanco <alvo> 1 <ini> <fim> $SB/av.txt > logs/av_<alvo>.log 2>&1
```

- `THREADS` fica no padrão (12); não subir (armadilha 51). Código de busca
  novo se valida com `THREADS=1` contra o padrão (`AGENTS.md` §7).
- Corrida longa em background (`run_in_background`), saída inteira num arquivo
  em `logs/` — nunca filtrar com `grep` no redirecionamento.
- Código novo vai commitado antes de disparar.

## 5. Ler e registrar

- Conferir os melhores candidatos com a hierarquia do `docs/CRITERIOS.md`
  (`fm-medida`): nota alta de MB não é bit certo (armadilha 2); o `mapa` com o
  bit aplicado numa cópia; `tools/escapes/proibidas.py`.
- **Saída do `avanco` passa pelo juiz de borda**, em quadro P e B:
  `./reparador.exe "$MP4" index.txt patches.txt borda <alvo> $SB/av.txt $SB/borda.txt`.
  O `trinca_ok` aprova sem julgar as fileiras entre a linha intacta e a tarja,
  e o juiz de borda é o que pega o falso de defeito quase invisível
  (`CRITERIOS.md` §"Juiz de borda", armadilhas 65 e 67). O veredito é pela
  maior corrida limpa:
  - **MELHOR** sozinho é o candidato; a folga para a seguinte sai no resumo;
  - **EMPATE** ou **DÚVIDA** vão para o olho do usuário, e também todo
    veredito com limiar **emprestado** (dano no topo do quadro).
  Nas primeiras vezes em quadro real, conferir o MELHOR no olho: o juiz foi
  validado em bits plantados.
- **MELHOR agora pede avanço que o acaso não explica** (`CRITERIOS.md` §"Juiz
  do acaso"). Com 100 candidatos ou menos não há régua, e MELHOR volta a ser só
  o melhor da lista. Com `BASE=0`, conferir se ele não para no mesmo MB da
  base: esse não consertou nada.
- **Ler a coluna `ritmo` do MELHOR antes de seguir** (armadilha 69;
  `CRITERIOS.md` §"Juiz de ritmo"). O `borda` já veta quem anda rápido demais
  contra o irmão íntegro que acompanha (r < 0,4), e o MELHOR entre 0,4 e 0,6
  sai como DÚVIDA. Quando o MELHOR sai **sem medida** (curto, irmão liso, não
  acompanha, sem irmão), o juiz não olhou o ritmo. Nesse caso, conferir à
  mão: o `corta` com o bit numa cópia, contra o do irmão, e nunca encadear
  estágios sem isso.
- Quadro com dano **depois** do corte: rodar o `avanco` sem `PISO_TARJA` e
  `TARJA_DESCE`, que vetam a verdade (armadilha 68), e deixar o `borda` julgar.
- Registrar no `docs/RASTREIO.md` uma seção datada: alvo, modo, faixa, k,
  variáveis, tempo, candidatos, veredito. Commit `docs:` (`fm-commit`).
