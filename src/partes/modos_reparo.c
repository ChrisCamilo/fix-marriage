/* modos_reparo.c -- parte do reparador.c: modos que procuram e gravam conserto: repair, verify, idr, unico e outros.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* =========================== OS MODOS ==============================
 *
 * Uma funcao por modo, todas com a mesma assinatura (argc, argv) e devolvendo
 * 0 no sucesso ou 1 em erro. O CONTRATO de cada uma -- nome, argumentos
 * obrigatorios e texto de uso -- nao esta repetido aqui: mora na tabela MODOS,
 * no reparador.c, que e o unico lugar onde a validacao acontece.
 *
 * Deixar o contrato em um lugar so foi deliberado. Antes ele estava em dois --
 * uma string de uso no comeco do main e a leitura de argv espalhada em cada
 * bloco -- e os dois dessincronizaram: a string documentava cinco modos de
 * vinte e cinco, e citava um `report` que nao existia como entrada propria.
 *
 * Os corpos vieram da cadeia de else-if do main sem uma linha alterada. Ver
 * docs/planos/fechados/REFATORACAO.md, secao 3, e a prova de 27 modos identicos no arnes.
 * ==================================================================== */

static int modo_repair(int argc, char **argv) {
    (void)argc; (void)argv;
        int a = atoi(argv[5]), b = atoi(argv[6]);
        int janela = argc > 7 ? atoi(argv[7]) : 4096;
        int ok = 0, duro = 0, jaok = 0;
        for (int t = a; t <= b && t < n_ix; t++) {
            int bit, r = repara(t, janela, &bit);
            if (r == -2) { jaok++; continue; }
            if (r >= 0) {
                long abs = ix[t].off + r;
                arq[abs] ^= (1 << bit);
                grava_patch(arq_patches, abs, bit);
                ok++;
                printf("frame %5d: REPARADO offset %ld bit %d (byte %d de %d)\n",
                       t, abs, bit, r, ix[t].size);
            } else {
                duro++;
                printf("frame %5d: sem solucao de 1 bit na janela\n", t);
            }
            fflush(stdout);
        }
        printf("\n[+] ja estavam bons: %d | reparados: %d | duros: %d\n",
               jaok, ok, duro);
    return 0;
}

static int modo_verify(int argc, char **argv) {
    (void)argc; (void)argv;
        /* testa cada patch isoladamente: sem ele o frame quebra? com ele fecha?
         *
         * Pula os DETERMINISTICOS, listados em deterministicos.txt. Sao patches
         * provados por invariante do encoder, nao por busca: o cabecalho de um
         * IDR so pode comecar com 65 88 80, porque e a unica codificacao de
         * first_mb=0, slice_type=7, pps_id=0 e frame_num=0. Eles nao fazem o
         * frame decodificar sozinhos, entao apareceriam como falsos e afogariam
         * o sinal -- que e justamente "0 falsos" querer dizer "nenhum patch
         * ruim". Foram 31 de uma vez, contra 4 falsos de verdade. */
        int bons = 0, falsos = 0, pulados = 0;
        int base_n = getenv("BASE_N") ? atoi(getenv("BASE_N")) : 0;
        static long det_off[16384]; static int det_bit[16384]; int n_det = 0;
        /* Os cabecalhos de slice consertados por coerencia (patches_cabecalho,
         * tools/cabecalho/cabecalho_slice.py) sao do mesmo tipo: provam o
         * cabecalho, nao fazem o quadro fechar -- o dano segue no corpo. Sem
         * pula-los, 791 linhas viram "falsos" e afogam o sinal. O arquivo tem
         * comentarios e texto depois do bit, entao a leitura e por linha.
         *
         * As correcoes de cauda de IDR (patches_cauda, tools/anchor/,
         * docs/planos/fechados/PLANO_ANCORA_CAUDA.md) tambem: a tarja recodificada com CABAC
         * prova os bits do fim do NAL, mas o dano do meio continua e o quadro
         * nao fecha. Mesmo tratamento, mesmo motivo.
         *
         * E as caudas de quadros P/B (patches_cauda_pb, cauda_pb.py): a tarja
         * de baixo deles e so skip e prova os ultimos bytes do NAL do mesmo
         * jeito. Sao 308 linhas (perdeu 167 em 2026-12-31, e o patches_cauda
         * 32 em 2026-09-25, comentadas com #).
         *
         * E o frame 11 recodificado inteiro (patches_f11, plano 5,
         * tools/anchor/f11.py): as 873 linhas so fecham o quadro juntas;
         * uma por uma, cada uma sairia "falsa".
         *
         * E a tarja de cima recodificada (patches_cabeca, docs/CENSO_CABECA.md,
         * tools/anchor/cabeca.py): prova os bits da cabeca, o dano do meio
         * continua, como nas caudas.
         *
         * E os B 10 e 12 recodificados pelos gemeos (patches_gemeos,
         * tools/anchor/gemeos.py): so as linhas juntas fecham cada quadro. O
         * teto do det_off era 4.096 e passou a 16.384 (lista maior que o teto
         * era cortada em silencio).
         *
         * E o nivel B da cabeca (patches_cabeca_b, folga >= 10), do mesmo tipo
         * do patches_cabeca, e a tarja de cima do frame 15 com o MB 0 pela
         * fisica (patches_cabeca_f15), e a do 17 e do 19 depois do QP
         * consertado (patches_cabeca_fis), e a do GOP 29 (patches_cabeca_gop29,
         * IDR quebrado: o QP do 30, os irmaos do 54, o nivel C dos B que paravam
         * dentro da tarja), e a do GOP 58 (patches_cabeca_gop58, idem, com os
         * escapes antes da cena), e o que os irmaos de GOP provam no filme
         * inteiro (patches_irmaos, tools/cabecalho/varre_irmaos.py), e o que faz um
         * P ou B ler ate o fim exato dos dados com a cadeia ainda quebrada
         * (patches_fecho, tools/buscas/pares_pb.py e tools/lab/zona.py), e as tabelas do audio no moov
         * (patches_audio, tools/arquivo/tabelas_audio.py), que ficam fora de
         * qualquer quadro; e o comeco do cabecalho de P e B pelo ctts
         * (patches_ctts, tools/cabecalho/inicio_ctts.py), e o resto dele (n0, n1,
         * QP) pela chave da memoria (patches_cabecalho_chave,
         * tools/cabecalho/cabecalho_chave.py). Das dezessete listas juntas
         * saem 9.324 pulados. */
        const char *listas[17] = {
            getenv("DET") ? getenv("DET") : "data/lotes/deterministicos.txt",
            "data/lotes/patches_cabecalho.txt", "data/lotes/patches_cauda.txt",
            "data/lotes/patches_cauda_pb.txt", "data/lotes/patches_f11.txt",
            "data/lotes/patches_cabeca.txt", "data/lotes/patches_gemeos.txt",
            "data/lotes/patches_cabeca_b.txt", "data/lotes/patches_cabeca_f15.txt",
            "data/lotes/patches_cabeca_fis.txt", "data/lotes/patches_cabeca_gop29.txt",
            "data/lotes/patches_cabeca_gop58.txt", "data/lotes/patches_irmaos.txt",
            "data/lotes/patches_fecho.txt", "data/lotes/patches_audio.txt",
            "data/lotes/patches_ctts.txt", "data/lotes/patches_cabecalho_chave.txt" };
        for (int f = 0; f < 17; f++) {
            FILE *fd = fopen(listas[f], "r");
            if (!fd) continue;
            char linha[512]; long o; int b, n0 = n_det;
            while (n_det < 16384 && fgets(linha, sizeof linha, fd))
                if (linha[0] != '#' && sscanf(linha, "%ld %d", &o, &b) == 2) {
                    det_off[n_det] = o; det_bit[n_det] = b; n_det++;
                }
            fclose(fd);
            fprintf(stderr, "[+] %d patches de %s serao pulados\n", n_det - n0, listas[f]);
        }
        for (int k = base_n; k < n_patch; k++) {
            long o = patches[k].off;
            int det = 0;
            for (int j = 0; j < n_det; j++)
                if (det_off[j] == o && det_bit[j] == patches[k].bit) { det = 1; break; }
            if (det) { pulados++; continue; }
            int alvo = -1;
            for (int t = 0; t < n_ix; t++)
                if (o >= ix[t].off && o < ix[t].off + ix[t].size) { alvo = t; break; }
            if (alvo < 0) continue;
            int anc = ancora_de(alvo);
            int com = decodifica(anc, alvo, NULL, 0, NULL);
            arq[o] ^= (1 << patches[k].bit);
            int sem = decodifica(anc, alvo, NULL, 0, NULL);
            arq[o] ^= (1 << patches[k].bit);
            if (com == 0 && sem != 0) { bons++; }
            else {
                falsos++;
                printf("FALSO patch %ld bit %d (frame %d): com=%d sem=%d\n",
                       o, patches[k].bit, alvo, com, sem);
            }
        }
        printf("\n[+] patches validos: %d | falsos: %d | deterministicos pulados: %d\n", bons, falsos, pulados);
    return 0;
}

/* Diagnostico dos IDRs quebrados. Um IDR e sua propria ancora, entao cada
 * teste custa 1 decodificacao. Nao grava patches: so mede. */
static int modo_idr(int argc, char **argv) {
    (void)argc; (void)argv;
        int j1  = argc > 5 ? atoi(argv[5]) : 4096;   /* janela da busca de 1 bit */
        int j2  = argc > 6 ? atoi(argv[6]) : 24;     /* janela da busca de 2 bits */
        int max = argc > 7 ? atoi(argv[7]) : 0;      /* 0 = todos */
        int n_um = 0, n_ini = 0, n_dois = 0, n_sem = 0, n_ok = 0, feitos = 0;

        for (int t = 0; t < n_ix; t++) {
            if (!ix[t].idr) continue;
            if (decodifica(t, t, NULL, 0, NULL) == 0) { n_ok++; continue; }
            if (max && feitos >= max) break;
            feitos++;

            int len = ix[t].size, corte = acha_corte(t, t);
            clock_t t0 = clock();
            int off, bit, o1, b1, o2, b2;
            const char *via = NULL; char det[128];

            int ini = corte - j1; if (ini < 0) ini = 0;
            int fim = corte + 3;  if (fim > len) fim = len;
            if (busca1(t, t, ini, fim, &off, &bit)) {
                via = "1bit@corte"; snprintf(det, sizeof det, "off %d bit %d", off, bit);
            } else {
                /* Melhoria 1: o inicio do NAL. Quando o corte cai antes do byte
                 * ~64 a janela acima colapsa, entao esta busca e a unica real. */
                int f0 = len < 256 ? len : 256;
                int coberto = (ini == 0 && fim >= f0);
                if (!coberto && busca1(t, t, 0, f0, &off, &bit)) {
                    via = "1bit@inicio"; snprintf(det, sizeof det, "off %d bit %d", off, bit);
                } else {
                    int i2 = corte - j2; if (i2 < 0) i2 = 0;
                    int f2 = corte + 3;  if (f2 > len) f2 = len;
                    if (busca2(t, t, i2, f2, &o1, &b1, &o2, &b2)) {
                        via = "2bit@corte";
                        snprintf(det, sizeof det, "off %d bit %d + off %d bit %d", o1, b1, o2, b2);
                    }
                }
            }
            double seg = (double)(clock() - t0) / CLOCKS_PER_SEC;
            if (!via)                          { n_sem++;  via = "SEM SOLUCAO"; det[0] = 0; }
            else if (!strcmp(via, "1bit@corte"))  n_um++;
            else if (!strcmp(via, "1bit@inicio")) n_ini++;
            else                                  n_dois++;
            printf("IDR %5d (%7dB, corte %6d): %-11s %-34s [%.1fs]\n",
                   t, len, corte, via, det, seg);
            fflush(stdout);
        }
        printf("\n[+] IDRs ja bons: %d | testados: %d\n"
               "    1 bit no corte: %d | 1 bit no inicio: %d | 2 bits: %d | sem solucao: %d\n",
               n_ok, feitos, n_um, n_ini, n_dois, n_sem);
    return 0;
}

/* Conta TODAS as solucoes de 1 bit por IDR quebrado. Nao grava. */
static int modo_unico(int argc, char **argv) {
    (void)argc; (void)argv;
        int jc = argc > 5 ? atoi(argv[5]) : 1024;   /* janela em volta do corte */
        int ji = argc > 6 ? atoi(argv[6]) : 256;    /* janela no inicio do NAL  */
        int offs[64], bits[64];
        int n_unico = 0, n_multi = 0, n_zero = 0;
        int nthr = quantas_threads();
        fprintf(stderr, "[+] modo unico com %d thread(s)%s\n", nthr,
                nthr <= 1 ? " (caminho sequencial)" : "");

        for (int t = 0; t < n_ix; t++) {
            if (!ix[t].idr) continue;
            if (decodifica(t, t, NULL, 0, NULL) == 0) continue;

            int len = ix[t].size;
            /* Centro da busca: a fronteira de consumo, nao o corte. Ver
             * acha_consumo(). O corte so vale quando o decoder reclamou. */
            int corte = exigir_imagem ? acha_consumo(t) : acha_corte(t, t);
            clock_t t0 = clock();
            int ini = corte - jc; if (ini < 0) ini = 0;
            int fim = corte + 3;  if (fim > len) fim = len;
            int f0  = len < ji ? len : ji;

            int g = 0;
            int n = conta(t, t, ini, fim, offs, bits, 64, &g, nthr);
            /* Faixa do inicio do NAL ainda nao coberta por [ini,fim). Quando o
             * corte e pequeno, ini==0 e o que falta fica DEPOIS de fim. */
            if (ini == 0) {
                if (f0 > fim) n += conta(t, t, fim, f0, offs, bits, 64, &g, nthr);
            } else {
                int lim = ini < f0 ? ini : f0;
                if (lim > 0)  n += conta(t, t, 0, lim, offs, bits, 64, &g, nthr);
            }
            double seg = (double)(clock() - t0) / CLOCKS_PER_SEC;

            if (n == 0) n_zero++; else if (n == 1) n_unico++; else n_multi++;
            printf("IDR %5d (corte %6d): %d solucao(oes)", t, corte, n);
            for (int k = 0; k < n && k < 8; k++) printf("  %d/%d", offs[k], bits[k]);
            printf("   [%.1fs]\n", seg);
            fflush(stdout);
        }
        printf("\n[+] unica: %d | multipla: %d | nenhuma: %d\n",
               n_unico, n_multi, n_zero);
    return 0;
}

/* Duas perguntas de uma vez, em IDRs que ja decodificam limpos:
 *
 * 1. Quanto dano visual um bit corrompido causa de fato? Medido contra a
 *    imagem limpa (a verdade conhecida), em pixels alterados e diferenca.
 * 2. A blocagem detecta esse dano? Se nao subir acima do valor limpo, o
 *    criterio visual nao serve e nao ha por que segui-lo.
 *
 * A versao anterior injetava um flip que QUEBRASSE o decode. Nao existe na
 * pratica: 6.300 flips em quatro keyframes e nenhum quebrou. Este desenho
 * usa essa tolerancia a favor -- injeta flips que nao quebram, que e o caso
 * real, e pergunta se a imagem denuncia o que a sintaxe deixa passar. */
static int modo_oraculo(int argc, char **argv) {
    (void)argc; (void)argv;
        int n_am = argc > 5 ? atoi(argv[5]) : 5;
        int n_fl = argc > 6 ? atoi(argv[6]) : 24;
        size_t PX = 1920 * 1088;
        uint8_t *R = malloc(PX);
        cap_buf = malloc(PX);
        int feitos = 0, testes = 0, acima = 0;

        for (int t = 0; t < n_ix && feitos < n_am; t++) {
            if (!ix[t].idr) continue;
            if (decodifica(t, t, NULL, 0, NULL) != 0) continue;   /* precisa estar limpo */
            int w = cap_w, h = cap_h, len = ix[t].size;
            memcpy(R, cap_buf, (size_t)w * h);
            double m0 = blocagem(R, w, h);
            uint8_t *base = arq + ix[t].off;

            int passo = len / (n_fl + 2); if (passo < 1) passo = 1;
            int n = 0, n_acima = 0, quebrou = 0, pior_max = 0;
            double som_m = 0, som_dif = 0, som_frac = 0, pior_dif = 0, pior_m = 0;

            for (int off = len / 4; off < len && n < n_fl; off += passo) {
                int b = off % 8;                       /* bit deterministico */
                base[off] ^= (1 << b);
                int r = decodifica(t, t, NULL, 0, NULL);
                if (r != 0) { quebrou++; }
                else {
                    double m = blocagem(cap_buf, cap_w, cap_h), media, frac; int mx;
                    difere(R, cap_buf, w, h, &media, &mx, &frac);
                    n++; som_m += m; som_dif += media; som_frac += frac;
                    if (media > pior_dif) pior_dif = media;
                    if (m > pior_m) pior_m = m;
                    if (mx > pior_max) pior_max = mx;
                    if (m > m0) n_acima++;
                }
                base[off] ^= (1 << b);
            }
            if (!n) continue;
            feitos++; testes += n; acima += n_acima;
            printf("IDR %5d: %2d flips (%d quebraram) | pixels alterados %5.1f%% | "
                   "dif media %5.2f pior %5.2f maxpix %3d | blocagem limpo %.4f "
                   "media %.4f pior %.4f | %d/%d acima\n",
                   t, n, quebrou, 100 * som_frac / n, som_dif / n, pior_dif, pior_max,
                   m0, som_m / n, pior_m, n_acima, n);
            fflush(stdout);
        }
        printf("\n[+] IDRs: %d | flips: %d | com blocagem acima do limpo: %d (%.0f%%)\n",
               feitos, testes, acima, testes ? 100.0 * acima / testes : 0.0);
        free(R); free(cap_buf); cap_buf = NULL;
    return 0;
}

/* Recupera um frame usando um vizinho INTEGRO como gabarito. */
static int modo_vizinho(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        int ref  = atoi(argv[6]);
        int jan  = argc > 7 ? atoi(argv[7]) : 0;      /* 0 = NAL inteiro */
        int passos = argc > 8 ? atoi(argv[8]) : 4;
        int nthr = quantas_threads();
        exigir_imagem = 0;
        cap_buf = malloc((size_t)1920 * 1088);

        if (decodifica(ancora_de(ref), ref, NULL, 0, NULL) != 0 || cap_w <= 0) {
            fprintf(stderr, "referencia %d nao decodifica limpo -- escolha outro\n", ref);
            return 1;
        }
        ref_w = cap_w; ref_h = cap_h;
        ref_img = malloc((size_t)ref_w * ref_h);
        memcpy(ref_img, cap_buf, (size_t)ref_w * ref_h);

        int anc = ancora_de(alvo), len = ix[alvo].size;
        decodifica(anc, alvo, NULL, 0, NULL);
        double m0 = cap_w > 0 ? mad_ref(cap_buf, cap_w, cap_h) : 1e9;
        printf("frame %d (%d bytes, ancora %d) vs referencia %d: "
               "diferenca inicial %.2f\n", alvo, len, anc, ref, m0);
        printf("  (quanto menor a diferenca, mais parecido com o vizinho bom)\n");
        uint8_t *base = arq + ix[alvo].off;

        for (int p = 0; p < passos; p++) {
            int ini, fim;
            if (jan == 0) { ini = 5; fim = len; }
            else { int c = acha_consumo(alvo);
                   ini = c - jan; if (ini < 0) ini = 0;
                   fim = c + jan; if (fim > len) fim = len; }
            time_t t0 = time(NULL);
            int off, bit;
            double m = melhor_ref(anc, alvo, ini, fim, nthr, &off, &bit);
            if (m >= m0) {
                printf("  passo %d: sem ganho (%.2f vs %.2f) [%.0fs]\n",
                       p+1, m, m0, difftime(time(NULL), t0));
                break;
            }
            base[off] ^= (1 << bit);
            printf("  passo %d: flip off %d bit %d | diferenca %.2f -> %.2f "
                   "(-%.2f) [%.0fs]\n", p+1, off, bit, m0, m, m0 - m,
                   difftime(time(NULL), t0));
            m0 = m;
            fflush(stdout);
        }
        printf("[+] frame %d terminou com diferenca %.2f para o vizinho %d\n",
               alvo, m0, ref);
        free(ref_img); ref_img = NULL; free(cap_buf); cap_buf = NULL;
    return 0;
}

/* Recuperacao incremental de um frame: aceita o flip que faz a imagem
 * crescer e repete. NAO grava patches -- imprime o que achou. */
static int modo_recupera(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        int jan   = argc > 6 ? atoi(argv[6]) : 2048;
        int passos= argc > 7 ? atoi(argv[7]) : 8;
        int nthr = quantas_threads();
        exigir_imagem = 0;                 /* aqui queremos imagem parcial */
        cap_buf = malloc((size_t)1920 * 1088);
        decodifica(alvo, alvo, NULL, 0, NULL);
        int L = cap_w > 0 ? linhas_reais(cap_buf, cap_w, cap_h) : -1;
        printf("frame %d (%d bytes): comeca com %d linhas reais\n", alvo, ix[alvo].size, L);
        uint8_t *base = arq + ix[alvo].off;

        for (int p = 0; p < passos; p++) {
            int ini, fim, c = 0;
            if (jan == 0) {                 /* forca bruta: o NAL inteiro */
                ini = 5; fim = ix[alvo].size;
            } else {
                c = acha_consumo(alvo);
                ini = c - jan; if (ini < 0) ini = 0;
                fim = c + jan; if (fim > ix[alvo].size) fim = ix[alvo].size;
            }
            time_t t0 = time(NULL);
            int off, bit;
            int lin = melhor_flip(alvo, ini, fim, nthr, &off, &bit);
            if (lin <= L) {
                printf("  passo %d: consumo %d, janela [%d,%d) -- sem ganho "
                       "(melhor %d vs %d) [%.0fs]\n",
                       p+1, c, ini, fim, lin, L, difftime(time(NULL), t0));
                break;
            }
            /* Parada: depois de acertar o frame a busca continua "melhorando" e
             * comeca a estraga-lo. No oraculo o conserto verdadeiro deu +596 e o
             * falso seguinte +45, ja com o frame completo. Ganho pequeno sobre
             * imagem quase inteira e sinal de que passou do ponto. */
            if (L > 700 && lin - L < L / 10) {
                printf("  passo %d: ganho de apenas +%d sobre %d linhas -- "
                       "provavelmente o frame ja esta correto, parando [%.0fs]\n",
                       p+1, lin - L, L, difftime(time(NULL), t0));
                break;
            }
            base[off] ^= (1 << bit);
            printf("  passo %d: consumo %d | flip off %d bit %d | linhas %d -> %d "
                   "(+%d) [%.0fs]\n",
                   p+1, c, off, bit, L, lin, lin - L, difftime(time(NULL), t0));
            L = lin;
            fflush(stdout);
        }
        printf("[+] frame %d terminou com %d linhas reais de ~850 visiveis\n", alvo, L);
        free(cap_buf); cap_buf = NULL;
    return 0;
}

/* Rankeia os IDRs por quanto de imagem real sobrou. Saida: <idr> <linhas>
 * (-1 = quadro de ocultacao, nao decodificou nada). */
static int modo_ranking(int argc, char **argv) {
    (void)argc; (void)argv;
        int salvo = exigir_imagem; exigir_imagem = 0;   /* queremos ver todos */
        cap_buf = malloc((size_t)1920 * 1088);
        for (int t = 0; t < n_ix; t++) {
            if (!ix[t].idr) continue;
            decodifica(t, t, NULL, 0, NULL);
            int lr = cap_w > 0 ? linhas_reais(cap_buf, cap_w, cap_h) : -1;
            printf("%d %d %d\n", t, lr, ix[t].size);
            fflush(stdout);
        }
        exigir_imagem = salvo;
        free(cap_buf); cap_buf = NULL;
    return 0;
}

static int modo_varre2(int argc, char **argv) {
    (void)argc; (void)argv;
        alvo2 = atoi(argv[5]);
        int len = ix[alvo2].size;
        n_bits2 = (len - 5) * 8;
        n_pares = (long)n_bits2 * (n_bits2 - 1) / 2;
        int nthr = quantas_threads();
        printf("frame %d: %d bytes, %d bits, %ld pares, %d threads\n",
               alvo2, len, n_bits2, n_pares, nthr);
        fflush(stdout);
        atomic_store(&prox_par, 0);
        atomic_store(&n_pares_achados, 0);
        time_t t0 = time(NULL);
        pthread_t *th = calloc(nthr, sizeof *th);
        for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_par2, NULL);
        for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
        free(th);
        int n = atomic_load(&n_pares_achados);
        printf("[+] frame %d: %d pares resolvem [%.0fs]\n",
               alvo2, n, difftime(time(NULL), t0));
        FILE *g = argc > 6 ? fopen(argv[6], "w") : NULL;
        for (int k = 0; k < n && k < 4096; k++) {
            long o1 = ix[alvo2].off + 5 + pares[k].a / 8;
            long o2 = ix[alvo2].off + 5 + pares[k].b / 8;
            if (g) fprintf(g, "%ld %d %ld %d\n", o1, pares[k].a % 8, o2, pares[k].b % 8);
            else if (k < 30)
                printf("    off %ld bit %d  +  off %ld bit %d\n",
                       o1, pares[k].a % 8, o2, pares[k].b % 8);
        }
        if (g) { fclose(g); printf("    gravados em %s\n", argv[6]); }
    return 0;
}
