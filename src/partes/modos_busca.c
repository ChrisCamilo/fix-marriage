/* modos_busca.c -- parte do reparador.c: modos de varredura: corta, avanco, varrek, cresce e campo.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- modo corta ----
 * Onde comeca cada fileira de macrobloco, medido em vez de estimado.
 * Trunca o NAL em k bytes e le no log ate onde o decodificador chegou: isso
 * e exatamente "quantos macroblocos cabem em k bytes".
 *
 * Tem que truncar POR DENTRO, ajustando o prefixo AVCC e o tamanho do
 * pacote juntos. Patchar so o prefixo nao serve -- o ffmpeg confere o
 * tamanho contra o buffer e descarta o NAL inteiro, e ai o unico erro que
 * sobra e de outro quadro da cadeia, o que parece resposta e nao e. */
static int modo_corta(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        int ini  = argc > 6 ? atoi(argv[6]) : 100;
        int fim  = argc > 7 ? atoi(argv[7]) : ix[alvo].size;
        int passo = argc > 8 ? atoi(argv[8]) : 500;
        int len = ix[alvo].size, anc = ancora_de(alvo);
        uint8_t *copia = malloc(len);
        cap_buf = malloc((size_t)1920 * 1088);
        printf("frame %d: %d bytes, cortando de %d a %d de %d em %d\n",
               alvo, len, ini, fim, len, passo);
        for (int k = ini; k <= fim; k += passo) {
            if (k < 8) continue;
            memcpy(copia, arq + ix[alvo].off, len);
            int n = k - 4;                      /* payload que sobra */
            copia[0] = n >> 24; copia[1] = n >> 16; copia[2] = n >> 8; copia[3] = n;
            decodifica(anc, alvo, copia, k, NULL);
            /* A medida aqui e do PARSE, nao da saida. O frame 19 nao emite
             * quadro nenhum, e exigir cap_w > 0 devolvia -1 em todo corte --
             * o modo ficava cego justamente no caso em que mais interessa.
             * O macrobloco do log diz ate onde a analise sintatica chegou,
             * exista quadro ou nao; a coluna "quadro" registra se saiu. */
            int mb = mb_alcancado();
            printf("  corte %6d -> macrobloco %5d   fileira %3d   quadro %s\n",
                   k, mb, mb >= 8160 ? -1 : mb / 120, cap_w > 0 ? "sim" : "nao");
        }
        free(copia); free(cap_buf); cap_buf = NULL;
    return 0;
}

/* Modo `avanco`: varre TODAS as combinacoes de k bits (1 a 4) de uma faixa do
 * NAL do alvo e da a cada uma uma NOTA DE PROGRESSO -- ate onde o decodificador
 * chegou -- em vez do sim/nao do `varrek`. Serve para localizar dano e para
 * encadear etapas (`encadeia.py`), nao para aprovar reparo: 8160 aqui quer
 * dizer "o decodificador nao reclamou e nao ocultou nada", e so a imagem e a
 * tarja dizem se esta certo (CRITERIOS.md).
 *
 * Com k = 2 e JANELA2, o 2o bit sai de uma faixa propria (ver abaixo): o
 * primeiro bit errado costuma ser localizavel e o segundo nao, e uma faixa so
 * para os dois gasta quase tudo com o 1o bit onde ele sabidamente nao esta.
 *
 *   argv[5]  alvo     indice do quadro no index.txt
 *   argv[6]  k        bits por combinacao, 1 a 4 (fora disso e grampeado)
 *   argv[7]  ini      1o byte da faixa, no NAL (com o prefixo de 4 bytes);
 *                     padrao e minimo 5, o 1o byte depois do cabecalho NAL
 *   argv[8]  fim      fim da faixa, exclusivo; padrao o tamanho do NAL
 *   argv[9]  saida    arquivo das combinacoes que passam; sem ele imprime 25
 *
 * Variaveis de ambiente que mudam o que o modo faz:
 *   JANELA2=ini:fim  so com k = 2: 1o bit em [ini,fim) da faixa principal, 2o
 *                    em [ini2,fim2) e sempre depois do 1o; exige
 *                    ini_principal <= ini2 < fim2. Em bytes do NAL.
 *   SEM_CLAMP=1      nao corta o enchimento (00 00 03 / 00 finais) da faixa;
 *                    o corte vale para as duas janelas
 *   PORTA=n          so conta e grava nota >= n
 *   BASE=n           substitui a nota medida sem flip (a linha de corte);
 *                    BASE=0 grava todo candidato (armadilha 70)
 *   IGUAIS=1         grava tambem as que EMPATAM com a base
 *   TETO=n           linhas do arquivo, 40.000 por padrao; 0 = sem limite
 *   PONTUA_CONSUMO=1 nota em bytes consumidos antes do erro, nao em MB
 *   PISO_TARJA, PISO_TOPO, PISO_BASE, PISO_CROMA, PISO_TRINCA, INTACTO_ATE,
 *   TARJA_DESCE      pisos de imagem: reprovado vira nota -1. So valem AQUI
 *                    (worker_avanco), nao no `varrek` nem no `cresce`
 *   CONSUMO=n        veto do consumo: quem fecha o quadro truncado em n bytes
 *                    reprova. Vale em quadro de conteudo real, nao em quadro
 *                    liso (correcao da armadilha 36); nunca como nota (53)
 *   CORTE_ALVO=n     o NAL do alvo cortado no byte n (da amostra) antes de
 *                    decodificar, base e candidatos: a nota vira o MB onde o
 *                    dado acaba -- ancora de posicao (corta_amostra)
 *   SESSAO=0         um decodificador novo por candidato, como antes. O padrao,
 *                    em alvo nao-referencia e sem pisos de imagem nem CONSUMO,
 *                    e ler o GOP uma vez por thread e mandar os candidatos em
 *                    seguida: mesma nota, ~6x mais rapido no 2359
 *   SESSAO_CONFERE=n 1 em n candidatos (padrao 500) roda tambem do zero; nota
 *                    diferente para a corrida, sem gravar nada
 *   PREFIXO=arquivo  quadros anteriores ao alvo trocados pelos sinteticos do
 *                    tools/buscas/prefixo.py (mesmo cabecalho, corpo pulado;
 *                    os de nal_ref_idc 0 tirados): mesma nota, ~5x mais rapido
 *                    no fim do GOP 0; nao combina com os pisos de imagem, e a
 *                    faixa comeca nos dados do slice (troca no cabecalho mexe
 *                    no POC e no DPB, e ai a nota pode mudar)
 *
 * Nota de cada combinacao (worker_avanco + mb_alcancado): o endereco linear do
 * MB onde o alvo parou, mb_y * 120 + mb_x, de 0 a 8159; 8160 - ocultados
 * quando o slice acabou cedo sem erro; 8160 so quando saiu inteiro; -1 quando
 * nao sai quadro ou reprova num piso.
 *
 * Saida no stdout: a linha da faixa, o histograma das notas em 7 faixas de
 * 1.166 MB, a nota da base sem flip, a melhor nota e quantas passam da base,
 * e as 5 MELHORES combinacoes (empate pela ordem da combinacao), no formato do
 * arquivo. Quando o teto corta, uma linha diz a nota de corte.
 * No arquivo: uma linha por combinacao que passa da base (ou empata, com
 * IGUAIS) e da PORTA, "off bit [off bit ...]   mb N", em ordem de combinacao
 * e NAO de nota, ate TETO linhas. Passando do teto ficam as de MAIOR nota
 * (empate no corte pela ordem da combinacao). Ate 2026-09-23 ficavam as
 * primeiras 40.000 na ordem da combinacao, e no 1773 o par da melhor nota
 * (7.652, de 305.175 que passaram) ficou de fora do arquivo.
 *
 * Devolve: 0; 1 se JANELA2 vier malformada ou com k != 2, se a faixa ficar
 * vazia, ou se a conferencia da sessao achar nota diferente.
 */
/* Por que: o criterio binario "decodifica limpo" desperdica a informacao mais
 * util que o decoder da: ATE ONDE ele chegou antes de falhar. Num slice CABAC
 * nao existe ponto de ressincronizacao, entao tudo que vem ANTES do
 * primeiro erro esta correto -- e empurrar o primeiro erro para a frente e
 * progresso medivel, mesmo quando o quadro ainda nao fecha.
 *
 * Ressalva que o texto acima nao fazia: "primeiro erro" e o bit errado, nao o
 * MB onde o decodificador RECLAMA. Entre os dois ele segue lendo lixo valido,
 * as vezes por milhares de bytes (armadilha 9), e empurrar a reclamacao para a
 * frente pode ser so disfarcar melhor o lixo -- e assim que o encadeamento
 * guloso sobe em ramo falso (frame 12, IDRs 1683 e 3047). Onde o bit errado
 * esta de fato se ve cruzando a curva do `corta` com a imagem (IDR 1773,
 * RASTREIO.md). */
static int modo_avanco(int argc, char **argv) {
    (void)argc; (void)argv;
        alvok  = atoi(argv[5]);
        prof_k = atoi(argv[6]);
        int len = ix[alvok].size;
        ini_k   = argc > 7 ? atoi(argv[7]) : 5;
        int fim = argc > 8 ? atoi(argv[8]) : len;
        if (ini_k < 5) ini_k = 5;
        if (fim > len) fim = len;
        /* JANELA2=ini:fim -- faixa propria para o 2o bit (so com k = 2), em
         * bytes do NAL como a faixa principal. Ver gera_combos_janelas. */
        const char *j2 = getenv("JANELA2");
        int ini2 = 0, fim2 = 0;
        if (j2) {
            if (sscanf(j2, "%d:%d", &ini2, &fim2) != 2 || prof_k != 2
                || ini2 < ini_k || fim2 <= ini2) {
                fprintf(stderr, "JANELA2=ini:fim exige k = 2 e ini_principal <= ini < fim\n");
                return 1;
            }
            if (fim2 > len) fim2 = len;
        }
        /* Enchimento nao e dado. Depois que a slice acaba vem cabac_zero_word,
         * que pela norma e 00 00 -- aqui aparece como 00 00 03 repetido por
         * causa do byte de prevencao de emulacao. Trocar bit dali para o
         * decodificador andar mais nao conserta nada, fabrica dado: foi
         * exatamente assim que o encadeamento de 8 etapas do frame 12 subiu num
         * ramo falso, com dois dos oito bits nos bytes 1136 e 1140 de um payload
         * que acaba no 1135. Medido e cortado sozinho, para valer em qualquer
         * quadro; SEM_CLAMP=1 desliga. */
        if (!getenv("SEM_CLAMP")) {
            const uint8_t *p = arq + ix[alvok].off;
            int f = len;
            while (f >= 3 && p[f-3] == 0 && p[f-2] == 0 && p[f-1] == 3) f -= 3;
            while (f > 0 && p[f-1] == 0) f--;
            if (f < fim) {
                printf("[+] enchimento cortado: dados acabam no byte %d de %d, "
                       "faixa vai ate ai\n", f, len);
                fim = f;
            }
            if (j2 && f < fim2) {
                printf("[+] enchimento cortado: faixa do 2o bit vai ate o byte %d\n", f);
                fim2 = f;
            }
        }
        /* Com CORTE_ALVO, bit depois do corte nao existe para o decodificador. */
        if (corte_alvo > 4) {
            if (fim > corte_alvo) fim = corte_alvo;
            if (j2 && fim2 > corte_alvo) fim2 = corte_alvo;
        }
        /* Faixa vazia (ini depois do fim dos dados): sem isto o nbits_k sai
         * negativo e o gera_combos derrubava o programa. */
        if (fim <= ini_k) {
            fprintf(stderr, "faixa vazia: [%d,%d)\n", ini_k, fim);
            return 1;
        }
        if (prof_k < 1) prof_k = 1;
        if (prof_k > 4) prof_k = 4;
        nbits_k = (fim - ini_k) * 8;
        if (j2) gera_combos_janelas((ini2 - ini_k) * 8, (fim2 - ini_k) * 8);
        else    gera_combos();
        placar = malloc((size_t)n_combos * sizeof(int));
        int nthr = quantas_threads();
        if (j2)
            printf("frame %d: 1o bit em [%d,%d) = %d bits, 2o bit em [%d,%d) e depois do 1o, "
                   "%ld combinacoes, %d threads\n",
                   alvok, ini_k, fim, nbits_k, ini2, fim2, n_combos, nthr);
        else
            printf("frame %d: faixa [%d,%d) = %d bits, %d a %d, %ld combinacoes, %d threads\n",
                   alvok, ini_k, fim, nbits_k, prof_k, prof_k, n_combos, nthr);
        fflush(stdout);
        atomic_store(&prox_combo, 0);
        time_t t0 = time(NULL);
        /* A linha de base tem que ser medida ANTES dos workers: o criterio da
         * trinca compara cada candidato contra ela. */
        if (piso_trinca) {
            cap_buf = malloc((size_t)1920 * 1088);
            decodifica(ancora_de(alvok), alvok, NULL, 0, NULL);
            if (cap_w > 0) {
                base_fronteira = fronteira_borrao(cap_buf, cap_w, cap_h, 160);
                estrutura_borrao(cap_buf, cap_w, cap_h, base_fronteira,
                                 &base_ntrechos, &base_maior, &base_linhas, &base_longos);
                if (intacto_ate > 0) {
                    if (intacto_ate > cap_h) intacto_ate = cap_h;
                    img_base = malloc((size_t)cap_w * intacto_ate);
                    memcpy(img_base, cap_buf, (size_t)cap_w * intacto_ate);
                    printf("[+] guardadas %d linhas da base que nao podem mudar\n", intacto_ate);
                }
                base_tarja_desvio = tarja_baixo_desvio(cap_buf, cap_w, cap_h);
                if (tarja_desce)
                    printf("[+] tarja da base: desvio %.4f (alvo: zero)\n", base_tarja_desvio);
            }
            printf("[+] base da trinca: fronteira na linha %d, %d trechos cobrindo %d linhas "
                   "(densidade %.4f, media %.2f), maior de %d linhas\n",
                   base_fronteira, base_ntrechos, base_linhas,
                   base_fronteira >= 0 ? (double)base_ntrechos / (1080 - base_fronteira) : 0.0,
                   base_ntrechos ? (double)base_linhas / base_ntrechos : 0.0, base_maior);
            free(cap_buf); cap_buf = NULL;
        }
        pthread_t *th = calloc(nthr, sizeof *th);
        sessao_ligada = sessao_serve(alvok);
        if (getenv("SESSAO_CONFERE")) sessao_confere = atoi(getenv("SESSAO_CONFERE"));
        for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_avanco, NULL);
        for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
        free(th);
        if (atomic_load(&sessao_falhou)) {
            fprintf(stderr, "[!] o decodificador reusado nao da a mesma nota neste alvo; rodar com SESSAO=0\n");
            return 1;
        }
        /* linha de base: sem flip nenhum (e com o mesmo corte dos candidatos) */
        cap_buf = malloc((size_t)1920 * 1088);
        if (corte_alvo) {
            uint8_t *b = malloc(ix[alvok].size);
            memcpy(b, arq + ix[alvok].off, ix[alvok].size);
            decodifica(ancora_de(alvok), alvok, b, corta_amostra(b, ix[alvok].size), NULL);
            free(b);
        } else
            decodifica(ancora_de(alvok), alvok, NULL, 0, NULL);
        int base = (cap_w <= 0) ? -1
                 : mb_alcancado();
        /* A base tem que ser lida na MESMA escala dos candidatos. Sem isto a
         * linha imprime macrobloco enquanto o placar guarda consumo, e comparar
         * os dois numeros leva a conclusao errada. */
        if (pontua_consumo && base >= 0)
            base = (log_bytestream < 0 || log_bytestream > ix[alvok].size)
                 ? ix[alvok].size : (int)(ix[alvok].size - log_bytestream);
        /* BASE=n substitui a base medida. Existe porque a base nao passa pelos
         * pisos: no IDR 29 ela vale 8160 -- o quadro "completa" disparando --
         * e com isso nada abaixo dela e gravado, mesmo os 361.434 candidatos
         * que PARAM de disparar e decodificam de verdade ate o macrobloco
         * 1.700. Sem isto a varredura mede certo e nao guarda nada. BASE=0
         * grava todo candidato, inclusive quem para antes da base -- onde fica
         * a verdade quando o erro seguinte esta perto (armadilha 70). A base
         * medida continua no log. */
        if (getenv("BASE")) {
            printf("[+] base medida: macrobloco %d; BASE=%s no lugar dela\n", base, getenv("BASE"));
            base = atoi(getenv("BASE"));
        }
        /* Histograma das notas. Sem ele a corrida do frame 13 devolveu "150.794
         * passam da base" e eu so descobri que eram todas 8160 -- e todas lixo
         * -- depois de abrir os candidatos um a um. Ver armadilha 33. */
        {
            long fx[9] = {0};
            for (long c = 0; c < n_combos; c++) {
                int v = placar[c];
                int k;
                if (v < 0)          k = 0;
                else if (v >= 8160) k = 8;
                else { k = 1 + v / 1166; if (k > 7) k = 7; }
                fx[k]++;
            }
            printf("[+] histograma: reprovadas %ld", fx[0]);
            for (int k = 1; k <= 7; k++) printf(" | mb %d-%d: %ld", (k-1)*1166, k*1166-1, fx[k]);
            printf(" | sem erro: %ld\n", fx[8]);
        }
        printf("[+] base sem flip: macrobloco %d [%.0fs]\n", base, difftime(time(NULL), t0));
        /* Medir o croma da BASE e obrigatorio antes de confiar no piso: e o
         * unico jeito de saber se a faixa calibrada cabe neste quadro. Sem isto
         * eu media candidatos quebrados, achava 0,00 e concluia que o juiz
         * estava com defeito -- quando o defeito era o meu teste. */
        if (piso_croma) {
            if (getenv("CROMA_DEBUG")) {
                int cw0 = cap_w / 2;
                fprintf(stderr, "[base] cap_w=%d cap_h=%d hash=%llx  u[200][500]=%d u[201][500]=%d u[200][501]=%d\n",
                        cap_w, cap_h, (unsigned long long)cap_hash,
                        cap_u ? cap_u[(size_t)200 * cw0 + 500] : -1,
                        cap_u ? cap_u[(size_t)201 * cw0 + 500] : -1,
                        cap_u ? cap_u[(size_t)200 * cw0 + 501] : -1);
            }
            int ok = croma_mb_na_faixa(160, 640);
            printf("[+] croma da base: %s a faixa calibrada\n",
                   ok ? "DENTRO de" : "FORA da");
        }
        int melhor = -1;
        for (long c = 0; c < n_combos; c++) if (placar[c] > melhor) melhor = placar[c];
        long quantos = 0;
        for (long c = 0; c < n_combos; c++) if (placar[c] > base) quantos++;
        /* Porta da tarja. A imagem comeca na linha 130, entao as fileiras de
         * macrobloco 0 a 7 sao SO tarja: 960 macroblocos chapados e iguais a
         * referencia, que num slice P ou B tem que sair como skip com residuo
         * zero. Candidato que para antes do 960 errou dentro da tarja, e tarja
         * nao tem o que errar -- e descarte, nao e progresso. */
        int porta = getenv("PORTA") ? atoi(getenv("PORTA")) : 0;
        long passam = 0;
        for (long c = 0; c < n_combos; c++) if (placar[c] > base && placar[c] >= porta) passam++;
        printf("[+] melhor macrobloco alcancado: %d   (%ld passam da base, %ld tambem da porta %d)\n",
               melhor, quantos, passam, porta);
        /* Quem vai para o arquivo: nota >= porta e acima da base. Quando a base
         * ja esta no maximo -- caso do encadeamento, em que o bit anterior
         * fecha o quadro -- exigir "> base" nao deixa passar nada e o arquivo
         * sai vazio mesmo havendo milhares de candidatos validos. IGUAIS=1
         * tambem grava os que empatam com a base, e ai quem separa e o piso,
         * nao o macrobloco. */
        int piso = iguais ? base : base + 1;
        if (piso < porta) piso = porta;
        long elegiveis = 0;
        for (long c = 0; c < n_combos; c++) if (placar[c] >= piso) elegiveis++;
        /* As 5 melhores notas, empate pela ordem da combinacao. Sem isto a
         * melhor so aparecia se coubesse no arquivo -- ver o teto abaixo. */
        {
            long top[5]; int ntop = 0;
            for (long c = 0; c < n_combos; c++) {
                if (placar[c] < piso) continue;
                if (ntop == 5 && placar[c] <= placar[top[4]]) continue;
                int p = ntop < 5 ? ntop++ : 4;
                while (p > 0 && placar[c] > placar[top[p - 1]]) { top[p] = top[p - 1]; p--; }
                top[p] = c;
            }
            if (ntop) printf("[+] as %d melhores:\n", ntop);
            for (int t = 0; t < ntop; t++) {
                const int *comb = combos_k + top[t] * prof_k;
                printf("   ");
                for (int q = 0; q < prof_k; q++)
                    printf(" %ld %d", ix[alvok].off + ini_k + comb[q] / 8, comb[q] % 8);
                printf("   mb %d\n", placar[top[t]]);
            }
        }
        /* TETO=n: quantas linhas o arquivo guarda, 40.000 por padrao. Passando
         * disso ficam as de MAIOR nota -- empate no corte pela ordem da
         * combinacao -- e o arquivo continua em ordem de combinacao. Antes
         * ficavam as PRIMEIRAS 40.000 na ordem da combinacao: no IDR 1773
         * (2026-09-22) passaram 305.175 pares e o de melhor nota, 7.652, nao
         * estava no arquivo; ordenar o arquivo nao o recuperava. */
        long teto = getenv("TETO") ? atol(getenv("TETO")) : 40000;
        int nota_corte = piso;
        long vagas_corte = -1;              /* -1: tudo que passa cabe */
        if (elegiveis > teto && teto > 0) {
            long *hist = calloc((size_t)(melhor - piso + 1), sizeof *hist);
            for (long c = 0; c < n_combos; c++) if (placar[c] >= piso) hist[placar[c] - piso]++;
            long acima = 0;
            int v = melhor;
            while (v > piso && acima + hist[v - piso] < teto) acima += hist[v-- - piso];
            nota_corte = v;
            vagas_corte = teto - acima;
            free(hist);
            printf("[+] teto de %ld linhas: %ld passam; ficam as de nota > %d e as %ld primeiras de nota %d\n",
                   teto, elegiveis, v, vagas_corte, v);
        }
        FILE *g = argc > 9 ? fopen(argv[9], "w") : NULL;
        int mostradas = 0;
        for (long c = 0; c < n_combos; c++) {
            if (placar[c] < piso) continue;
            if (vagas_corte >= 0) {
                if (placar[c] < nota_corte) continue;
                if (placar[c] == nota_corte) { if (vagas_corte == 0) continue; vagas_corte--; }
            }
            const int *comb = combos_k + c * prof_k;
            for (int q = 0; q < prof_k; q++) {
                long o = ix[alvok].off + ini_k + comb[q] / 8;
                int  b = comb[q] % 8;
                if (g) fprintf(g, "%ld %d%s", o, b, q + 1 < prof_k ? " " : "");
                else if (mostradas < 25) printf("    off %ld bit %d%s", o, b,
                                                q + 1 < prof_k ? "  +" : "");
            }
            if (g) fprintf(g, "   mb %d\n", placar[c]);
            else if (mostradas < 25) printf("   -> mb %d\n", placar[c]);
            mostradas++;
        }
        if (g) { fclose(g); printf("    gravadas em %s\n", argv[9]); }
        free(combos_k); free(placar);
    return 0;
}

static int modo_varrek(int argc, char **argv) {
    (void)argc; (void)argv;
        alvok  = atoi(argv[5]);
        prof_k = atoi(argv[6]);
        int len = ix[alvok].size;
        ini_k   = argc > 7 ? atoi(argv[7]) : 5;
        int fim = argc > 8 ? atoi(argv[8]) : len;
        if (ini_k < 5) ini_k = 5;
        if (fim > len) fim = len;
        if (prof_k < 1) prof_k = 1;
        if (prof_k > 4) prof_k = 4;
        nbits_k = (fim - ini_k) * 8;
        aceita_imagem = getenv("IMAGEM") ? atoi(getenv("IMAGEM")) : 0;
        gera_combos();
        achk_cap = n_combos;
        achk = malloc((size_t)achk_cap * 4 * sizeof(int));
        achk_c = malloc((size_t)achk_cap * sizeof(long));
        int nthr = quantas_threads();
        printf("frame %d: %d bytes, faixa [%d,%d) = %d bits, %d a %d, %ld combinacoes, %d threads, aceite %s\n",
               alvok, len, ini_k, fim, nbits_k, prof_k, prof_k, n_combos, nthr, aceita_imagem ? "produz imagem" : "decodifica limpo");
        fflush(stdout);
        atomic_store(&prox_combo, 0);
        atomic_store(&n_achk, 0);
        time_t t0 = time(NULL);
        pthread_t *th = calloc(nthr, sizeof *th);
        for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_varrek, NULL);
        for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
        free(th);
        int n = atomic_load(&n_achk);
        printf("[+] frame %d: %d combinacoes de %d bits resolvem [%.0fs]\n",
               alvok, n, prof_k, difftime(time(NULL), t0));
        /* Os workers gravam na ordem em que acham, que depende do escalonamento.
         * A saida tem que sair na ordem da combinacao, senao 1 thread e 12 dao
         * arquivos diferentes -- foi o que aconteceu na primeira versao. */
        int lim = n < achk_cap ? n : (int)achk_cap;
        for (int a = 1; a < lim; a++) {
            long ca = achk_c[a]; int tmp[4];
            for (int q = 0; q < prof_k; q++) tmp[q] = achk[a * 4 + q];
            int b = a - 1;
            while (b >= 0 && achk_c[b] > ca) {
                achk_c[b + 1] = achk_c[b];
                for (int q = 0; q < prof_k; q++) achk[(b + 1) * 4 + q] = achk[b * 4 + q];
                b--;
            }
            achk_c[b + 1] = ca;
            for (int q = 0; q < prof_k; q++) achk[(b + 1) * 4 + q] = tmp[q];
        }
        FILE *g = argc > 9 ? fopen(argv[9], "w") : NULL;
        for (int k = 0; k < lim; k++) {
            for (int q = 0; q < prof_k; q++) {
                long o = ix[alvok].off + ini_k + achk[k * 4 + q] / 8;
                int  b = achk[k * 4 + q] % 8;
                if (g) fprintf(g, "%ld %d%s", o, b, q + 1 < prof_k ? " " : "\n");
                else if (k < 30) printf("    off %ld bit %d%s", o, b,
                                        q + 1 < prof_k ? "  +" : "\n");
            }
        }
        if (g) { fclose(g); printf("    gravadas em %s\n", argv[9]); }
        free(combos_k); free(achk); free(achk_c); achk = NULL; achk_c = NULL;
    return 0;
}

static int modo_cresce(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        int len = ix[alvo].size, anc = ancora_de(alvo);
        int ini = argc > 6 ? atoi(argv[6]) : 5;
        int fim = argc > 7 ? atoi(argv[7]) : len;
        if (ini < 5) ini = 5;
        if (fim > len) fim = len;
        int nthr = quantas_threads();
        cap_buf = malloc((size_t)1920 * 1088);
        guardar_croma = 1;
        decodifica(anc, alvo, NULL, 0, NULL);
        int base = cap_w > 0 ? linhas_identicas(cap_buf, cap_w, cap_h) : -1;
        /* calibra a guarda pela parte integra: ate a primeira linha propagada */
        gy0 = 950;
        for (int y = 137; y < 950 && y < cap_h; y++) {
            long dd = 0;
            for (int x = 0; x < cap_w; x += 4)
                dd += abs((int)cap_buf[(size_t)y*cap_w+x] - (int)cap_buf[(size_t)(y-1)*cap_w+x]);
            if (dd == 0) { gy0 = y; break; }
        }
        croma_media_desvio(136, gy0, &gu_med, &gu_des, &gv_med, &gv_des);
        printf("  parte integra ate a linha %d | croma U %.1f+-%.1f  V %.1f+-%.1f\n",
               gy0, gu_med, gu_des, gv_med, gv_des);
        printf("  guarda: media a menos de 4,0 e desvio ate 1,15x disso, na faixa [%d,950)\n", gy0);
        printf("frame %d: %d bytes, faixa [%d,%d), %d candidatos, %d threads\n",
               alvo, len, ini, fim, (fim - ini) * 8, nthr);
        printf("  linhas identicas hoje: %d de 813  (quadro bom = 0)\n", base);
        fflush(stdout);
        free(cap_buf); cap_buf = NULL;
        n_cand = (fim - ini) * 8;
        if (argc > 8) {
            medidas = calloc((size_t)n_cand, sizeof *medidas);
            if (medidas)
                printf("  despejando %d medidas em %s (%.1f MB)\n",
                       n_cand, argv[8], n_cand * sizeof(Medida) / 1e6);
        }
        atomic_store(&prox_cand, 0);
        WorkerC *w = calloc(nthr, sizeof *w);
        pthread_t *th = calloc(nthr, sizeof *th);
        time_t t0 = time(NULL);
        for (int i = 0; i < nthr; i++) {
            w[i].alvo = alvo; w[i].ancora = anc; w[i].ini = ini;
            w[i].nota = 1 << 20; w[i].idx = n_cand + 1;
            pthread_create(&th[i], NULL, worker_cresce, &w[i]);
        }
        int nota = 1 << 20, off = -1, bit = -1, idx = n_cand + 1;
        for (int i = 0; i < nthr; i++) {
            pthread_join(th[i], NULL);
            if (w[i].nota < nota || (w[i].nota == nota && w[i].idx < idx)) {
                nota = w[i].nota; off = w[i].off; bit = w[i].bit; idx = w[i].idx;
            }
        }
        free(w); free(th);
        printf("[+] melhor: off %ld bit %d -> %d linhas identicas "
               "(era %d) [%.0fs]\n",
               ix[alvo].off + off, bit, nota, base, difftime(time(NULL), t0));
        if (medidas) {
            FILE *g = fopen(argv[8], "w");
            /* CARIMBO. As medidas valem so enquanto a CADEIA do alvo nao mudar:
             * patch no proprio frame ou em qualquer um entre a ancora e ele
             * invalida tudo. Patch em outra parte do filme nao. Sem isto, usar
             * um despejo velho seria erro silencioso -- os numeros pareceriam
             * bons medindo um estado que nao existe mais. */
            long ini_b = ix[anc].off, fim_b = ix[alvo].off + ix[alvo].size;
            uint64_t h = 1469598103934665603ULL; int n_cad = 0;
            for (int k2 = 0; k2 < n_patch; k2++) {
                if (patches[k2].off < ini_b || patches[k2].off >= fim_b) continue;
                h ^= (uint64_t)patches[k2].off; h *= 1099511628211ULL;
                h ^= (uint64_t)patches[k2].bit; h *= 1099511628211ULL;
                n_cad++;
            }
            fprintf(g, "# alvo %d ancora %d faixa [%d,%d) cadeia_patches %d cadeia_hash %016llx\n",
                    alvo, anc, ini, fim, n_cad, (unsigned long long)h);
            fprintf(g, "# vale enquanto a cadeia nao mudar: refazer o hash dos patches em"
                       " [%ld,%ld) e comparar\n", ini_b, fim_b);
            fprintf(g, "# off bit nota primeira_propagada U_med U_des V_med V_des blocagem\n");
            for (int k = 0; k < n_cand; k++) {
                Medida *m = &medidas[k];
                if (m->nota < 0) continue;          /* sem imagem, nao interessa */
                fprintf(g, "%ld %d %d %d %d %.1f %d %.1f %.2f\n",
                        ix[alvo].off + ini + k / 8, k % 8, m->nota, m->prim,
                        m->um, m->ud / 10.0, m->vm, m->vd / 10.0, m->bloc / 50.0);
            }
            fclose(g);
            printf("  despejo gravado em %s\n", argv[8]);
            free(medidas); medidas = NULL;
        }
    return 0;
}

static int modo_campo(int argc, char **argv) {
    (void)argc; (void)argv;
        campo_alvo = atoi(argv[5]);
        FILE *f = fopen(argv[6], "r");
        if (!f) { fprintf(stderr, "nao abriu %s%s", argv[6], "\n"); return 1; }
        campos = calloc(4000000, sizeof *campos);   /* sem teto: o de 200 mil truncaria como o do varrek */
        char linha[256];
        while (fgets(linha, sizeof linha, f)) {
            long o, o2; int b, b2;
            int n = sscanf(linha, "%ld %d %ld %d", &o, &b, &o2, &b2);
            if (n != 2 && n != 4) continue;
            campos[n_campos].off = o; campos[n_campos].bit = b;
            campos[n_campos].off2 = (n == 4) ? o2 : -1;
            campos[n_campos].bit2 = (n == 4) ? b2 : 0;
            n_campos++;
        }
        fclose(f);
        if (argc > 7) {
            FILE *r = fopen(argv[7], "rb");
            if (r) {
                char m[3]; int mx;
                fscanf(r, "%2s %d %d %d", m, &alvo_w, &alvo_h, &mx);
                fgetc(r);
                alvo_img = malloc((size_t)alvo_w * alvo_h);
                fread(alvo_img, 1, (size_t)alvo_w * alvo_h, r);
                fclose(r);
                fprintf(stderr, "[+] referencia %dx%d carregada de %s\n",
                        alvo_w, alvo_h, argv[7]);
            }
        }
        int nthr = quantas_threads();
        printf("frame %d: medindo %d candidatos com %d threads%s",
               campo_alvo, n_campos, nthr, "\n");
        fflush(stdout);
        atomic_store(&prox_cand, 0);
        pthread_t *th = calloc(nthr, sizeof *th);
        for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_campo, NULL);
        for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
        free(th);
        printf("off bit campo_min campo_max L949 L952 L960 tarja_min tarja_max tarja_media tarja_desvio topo_media dif_referencia trans_media trans_desvio trans_maxdev trans_fora%% img_media img_desvio img_blocagem\n");
        for (int k = 0; k < n_campos; k++) {
            if (campos[k].pmin < 0) continue;
            printf("%ld %d %d %d %d %d %d %d %d %.3f %.3f %.3f %.4f %.2f %.2f %d %.3f %.2f %.2f %.4f\n",
                   campos[k].off, campos[k].bit, campos[k].pmin, campos[k].pmax,
                   campos[k].l949, campos[k].l952, campos[k].l960,
                   campos[k].bmin, campos[k].bmax,
                   campos[k].bmed, campos[k].bdes, campos[k].tmed, campos[k].dref,
                   campos[k].tmed2, campos[k].tdes2, campos[k].tmaxdev, campos[k].tfora,
                   campos[k].imed, campos[k].ides, campos[k].ibloc);
        }
        free(campos);
    return 0;
}
