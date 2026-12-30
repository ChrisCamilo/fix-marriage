# O áudio do filme

Tudo sobre o som: o que voltou, o que está perdido, como refazer e o que já foi testado.
Medido em 2026-12-23.

**Estado de hoje**, dos 5.390 pacotes (115 s; cada pacote vale 21,3 ms):

| | pacotes | tempo | o que é |
|---|---|---|---|
| lidos inteiros | 3.573 | **76,2 s** | som que já estava intacto; o `build` antigo o cortava no lugar errado |
| aproveitados em parte | 63 | 1,3 s | bordas do dano: o começo é do arquivo, o resto sai mudo ou quase |
| calados | 1.754 | **37,4 s** | perdidos; silêncio posto pelo `build` |

Nada disto mexe no MP4, nem no `patches.txt` (que só tem as tabelas, seção 3). Silêncio, bordas e suavização são
**reconstrução, não reparo**.

A trilha é uma música só: "Your Love Is My Home", de The Light The Heat (dito pelo usuário).
Formato: AAC-LC, 48 kHz, estéreo, 345 chunks.

## 1. Os arquivos, e como refazer

| arquivo | o que é |
|---|---|
| `tools/arquivo/aac_tamanhos.c` | lê o tamanho de cada pacote → `data/medidas/audio_tamanhos.txt` |
| `tools/arquivo/aac_bordas.c` | aproveita os pacotes da borda → `data/medidas/audio_bordas.txt` |
| `tools/arquivo/ferramentas.py build` | monta o filme com as duas listas → `output/reparado.mp4` |
| `tools/reconstrucao/suaviza_audio.py` | suaviza os cortes → `output/audio_suave.m4a` e `output/reparado_suave.mp4` |

```bash
export PATH=/c/msys64/ucrt64/bin:$PATH
MP4="original.mp4"; SB=<scratchpad>
L="$(pkg-config --cflags --libs libavcodec libavutil) -lm"
gcc -O2 -fopenmp -o $SB/aac_tamanhos.exe tools/arquivo/aac_tamanhos.c $L
gcc -O2 -fopenmp -o $SB/aac_bordas.exe   tools/arquivo/aac_bordas.c   $L
$SB/aac_tamanhos.exe "$MP4" > data/medidas/audio_tamanhos.txt      # ~3 s
$SB/aac_bordas.exe   "$MP4" > data/medidas/audio_bordas.txt        # ~12 s; lê a lista de cima
python tools/arquivo/ferramentas.py build "$MP4" patches.txt output/reparado.mp4
ffmpeg -i output/reparado.mp4 -map 0:a -c copy output/audio_reparado.m4a
python tools/reconstrucao/suaviza_audio.py
```

Os três programas do áudio têm o modo `controle`. O som extraído fica fora do git (`.gitignore`).

## 2. O que estava errado

O dano é o mesmo do vídeo: um bloco ruim de 16 KB a cada 48 KB (`RASTREIO.md`, "O dano tem
período de 48 KB"). Dos 5.390 pacotes, 3.577 estão em bytes limpos. Dois defeitos estragavam
também o som bom:

**1. Os tamanhos.** A tabela de tamanhos (`stsz`) do áudio caiu num bloco ruim do `moov`: 3.770
entradas. O `build` chutava as ilegíveis e cortava som intacto no lugar errado.

**2. Um pacote ruim calava o resto.** O decodificador AAC guarda estado sujo: depois de certos
lixos ele recusa ou emudece os pacotes bons, e o `avcodec_flush_buffers` não limpa. No filme, o
som sumia perto dos 20 s até o fim.

## 3. Os tamanhos se leem no próprio AAC

O menor corte de um pacote que ainda decodifica é o tamanho dele (300 de 300 conhecidos, nenhum
corte menor passa). O `aac_tamanhos.c` junta isso com os bits da tabela e a soma exata de cada
chunk.

| | resultado |
|---|---|
| pacotes limpos lidos | 3.548 de 3.577, mais 25 em bloco ruim |
| controle: parte limpa da tabela estragada em 3,5% dos bits | 1.129 de 1.129 lidos em bytes limpos; 390 de 487 estimados |
| bits trocados na tabela, pelos tamanhos lidos | 3,49%, a taxa dos blocos ruins |
| chunks que somam o espaço exato | 345 de 345 |

**No `patches.txt` desde 2026-12-30** (3.980 linhas, `data/lotes/patches_audio.txt`, `tools/arquivo/tabelas_audio.py`): os
bits provados do `stsz` e do `stsc`, que diz quantos pacotes há em cada chunk e caiu no mesmo bloco. Com as tabelas
corrigidas e o começo do arquivo refeito, o FFmpeg abre o áudio sem aviso e lê 5.389 pacotes; com as do arquivo, recusa.
Ficam 1.831 entradas sem tamanho provado, só com os zeros da norma. **O som não muda:** o `build` já usava os tamanhos
medidos, e os 37,4 s perdidos seguem perdidos.

## 4. As bordas do dano

O AAC guarda primeiro o canal 1, dos graves para os agudos. Num pacote que o dano corta no
meio, o `aac_bordas.c` fica com os bits limpos e completa com zeros, um canal 2 vazio se ele não
chegou, e o END. De 77 pacotes, 63 aproveitados: 1 inteiro, 16 com parte do canal 2, 46 só com o
canal 1.

Controle, 462 pacotes bons cortados nos mesmos lugares: sinal/ruído de 2,9 para 11,9 dB na
mediana, **nenhum pior que o silêncio**.

## 5. Os cortes suavizados, para ouvir

O `suaviza_audio.py` prolonga cada ponta até 0,1 s para dentro do buraco, por previsão linear do
som ao lado, com o volume caindo. O quadro da ponta já traz a metade do pacote bom vizinho, que
fica: a fórmula dela (janela KBD) bate com o decodificador em 150 dB.

| em 100 buracos falsos de 0,21 s | antes | suavizado |
|---|---|---|
| queda de nível na entrada, em 10 ms | 8 dB | 3,6 dB |
| sinal/ruído nos primeiros 21 ms | 3,2 dB | 4,7 dB |
| sinal/ruído no buraco todo | 0,5 dB | 0,6 dB |

**Disfarça o corte, não recupera a música.** O silêncio absoluto do filme cai de 34,1 para
14,1 s. O som exato só passa pela recodificação em AAC a 320 kb/s (42,8 dB). O `reparado.mp4`
não muda.

## 6. O que foi testado para os trechos perdidos

| caminho | teste | veredito |
|---|---|---|
| consertar os bits do pacote | 206 pacotes bons com 3,5% trocados | **não**: nenhum aceito; mesmo desfazendo as trocas que descarrilam, −7,8 dB na mediana, pior que o silêncio |
| 1 bit por pacote | 1 bit plantado | **não julga**: ~75% das trocas não descarrilam a leitura |
| pacote gêmeo intacto em outro ponto | todos os pares, 600 primeiros bytes | **não há**: 46–47% dos bits diferem; só o silêncio das pontas se repete |
| repetição da própria música | 150 buracos falsos de 0,21 s | **não**: correlação 0,2 no buraco (o buscador acha 3 de 3 repetições plantadas) |
| interpolar pelos dois lados | 12 buracos falsos por tamanho | **não**: 2,4 dB em 0,04 s; 0,2 dB em 0,21 s |
| começo limpo do pacote da borda | 462 cortes | **serve**, aplicado (seção 4) |

**Por que não dá para consertar os bits:** um pacote perdido tem ~240 bits trocados em ~6.800,
não há soma de verificação que diga quando se acertou, e o AAC já tirou a redundância que
serviria de pista. **Não repetir** busca de bits no áudio.

A música tem 108 batidas por minuto: os atrasos mais parecidos são múltiplos de 4,4444 s, e três
deles são 625 pacotes exatos. O ritmo se repete, a mistura não.

**Só falta tentar** a gravação original da música como gabarito: alinhar pelos 76 s que temos,
provar que é a mesma versão, testar em buracos falsos e só então preencher. O arquivo iria em
`logs/musica/`, fora do git. O usuário não o tem (2026-12-23).

## 7. Como não medir errado

- **Quadro de áudio emitido não prova som.** Numa versão saíam 3.582 quadros, 3.036 mudos. Medir
  o nível.
- **Ler até o fim não prova pacote sem erro**, pela mesma razão dos 75%. O que prova é estar em
  bytes limpos.
- **Um decodificador novo a cada tentativa sobre lixo.** Com um só, a primeira versão do
  `aac_tamanhos.c` leu 977 pacotes em vez de 3.548.
- **A contagem de erros no log do ffmpeg engana.** Ele parava cedo no filme antigo, e a versão
  certa parecia ter mais erros que a errada. Contar pacote a pacote.
- **Estalos:** os dois maiores (12,74 e 52,74 s) são da música: estão a 40 s exatos um do outro,
  72 batidas.
