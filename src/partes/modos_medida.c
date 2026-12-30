/* modos_medida.c -- parte do reparador.c: modos que medem o filme: mapa, panorama, cortes, serie, trinca e outros.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- modo mapa ----
 * Onde cada quadro do filme para, num arquivo so. Uma decodificacao por
 * GOP, como o panorama: manda pacote por pacote, zera o log antes de cada
 * um e le depois, entao o macrobloco que sobra e o DAQUELE quadro.
 *
 * Serve para escolher alvo por medida em vez de por ordem: quadro que para
 * cedo tem dano de cabecalho e janela pequena; quadro que para tarde tem
 * dessincronizacao e janela grande; e quadro que nao para esta bom. */
static int modo_mapa(int argc, char **argv) {
    (void)argc; (void)argv;
        cap_qualquer = 1;
        cap_buf = malloc((size_t)1920 * 1088);
        printf("frame bytes mb_parada fileira pct_decodificado\n");
        fflush(stdout);
        AVPacket *pkt = av_packet_alloc();
        AVFrame *fr = av_frame_alloc();
        /* Silencio de macrobloco nao e quadro inteiro: quando o ffmpeg rejeita o
         * cabecalho do slice ele nao emite imagem nenhuma e tambem nao imprime
         * erro de MB (armadilha 55). Cada pacote leva pts = i, entao o quadro
         * que sai diz de qual pacote veio, e pacote sem imagem sai com
         * mb_parada -1, a mesma convencao do avanco.
         *
         * UM decodificador para o filme inteiro, como o ffprobe. Reabrir a cada
         * GOP -- como era antes -- faz o h264 reaprender a profundidade de
         * reordenacao dos B em todo GOP e descartar quadros no caminho: 2.769
         * imagens em vez de 3.107, e 338 quadros bons contados como sem imagem.
         * Medido: com um so decodificador o conjunto sem imagem e EXATAMENTE o
         * do ffprobe. A saida vem reordenada, entao imprime tudo no fim. */
        int *mbs = malloc((size_t)n_ix * sizeof *mbs);
        char *emitiu = calloc((size_t)n_ix, 1);
        abre_decoder();
        for (int i = 0; i < n_ix; i++) {
            av_new_packet(pkt, ix[i].size);
            memcpy(pkt->data, arq + ix[i].off, ix[i].size);
            pkt->pts = i;
            log_zerar();
            log_ocultados_quadro = -1;
            if (avcodec_send_packet(ctx, pkt) == 0) { }
            av_packet_unref(pkt);
            while (avcodec_receive_frame(ctx, fr) == 0) {
                if (fr->pts >= 0 && fr->pts < n_ix) emitiu[fr->pts] = 1;
                av_frame_unref(fr);
            }
            /* Sem erro de MB mas com ocultacao: o slice acabou cedo e o resto
             * foi preenchido. O que se decodificou de fato e 8160 - ocultados
             * (armadilha 59); antes isto saia 8160. */
            mbs[i] = (log_mbx >= 0) ? log_mby * 120 + log_mbx
                   : (log_ocultados_quadro > 0) ? 8160 - log_ocultados_quadro : 8160;
        }
        avcodec_send_packet(ctx, NULL);
        while (avcodec_receive_frame(ctx, fr) == 0) {
            if (fr->pts >= 0 && fr->pts < n_ix) emitiu[fr->pts] = 1;
            av_frame_unref(fr);
        }
        for (int i = 0; i < n_ix; i++) {
            int mb = emitiu[i] ? mbs[i] : -1;
            printf("%d %d %d %d %.1f\n", i, ix[i].size, mb,
                   (mb < 0 || mb >= 8160) ? -1 : mb / 120,
                   mb < 0 ? 0.0 : 100.0 * mb / 8160.0);
        }
        free(mbs); free(emitiu);
        av_frame_free(&fr); av_packet_free(&pkt);
        if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
        cap_qualquer = 0; free(cap_buf); cap_buf = NULL;
    return 0;
}

static int modo_panorama(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Decodifica cada GOP numa passada e mede TODO quadro emitido. Uma
         * decodificacao por frame, contra as ~13 que medir um a um custaria. */
        panorama = 1; cap_qualquer = 1;
        cap_buf = malloc((size_t)1920 * 1088);
        printf("frame campo_med campo_des tarja_med tarja_des listra vh\n");
        fflush(stdout);
        for (int t = 0; t < n_ix; t++) {
            if (!ix[t].idr) continue;
            int fim = t + 1;
            while (fim < n_ix && !ix[fim].idr) fim++;
            decodifica(t, fim - 1, NULL, 0, NULL);
            fflush(stdout);
        }
        panorama = 0; cap_qualquer = 0;
        free(cap_buf); cap_buf = NULL;
    return 0;
}

static int modo_cortes(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Lista o ponto de corte de todo IDR que nao decodifica. E o que define
         * a faixa a varrer: a armadilha 9 mede o bit ~2600 bytes ANTES do corte,
         * entao a janela util e [5, corte+folga] -- e nao a de +-1024 em volta do
         * corte das varreduras antigas, que erra o alvo quando o corte e cedo. */
        int folga = argc > 5 ? atoi(argv[5]) : 1024;
        cap_buf = malloc((size_t)1920 * 1088);
        long total = 0; int n = 0;
        printf("idr tamanho corte fim_faixa candidatos listra pct\n");
        for (int t = 0; t < n_ix; t++) {
            if (!ix[t].idr) continue;
            if (decodifica(t, t, NULL, 0, NULL) == 0) continue;   /* ja decodifica */
            /* Quanto do quadro e listra, medido ANTES do acha_consumo, que
             * redecodifica e sobrescreve o cap_buf. A blocagem nao separa
             * listra de cena (armadilha 18) e foi por isso que o IDR 1712
             * entrou na lista dos reparaveis sendo 71% propagacao. */
            int listra = cap_w > 0 ? linhas_identicas(cap_buf, cap_w, cap_h) : -1;
            int c = acha_consumo(t);
            int fim = c + folga; if (fim > ix[t].size) fim = ix[t].size;
            long cand = (long)(fim - 5) * 8;
            printf("%d %d %d %d %ld %d %.1f\n", t, ix[t].size, c, fim, cand,
                   listra, listra < 0 ? -1.0 : listra * 100.0 / 813.0);
            fflush(stdout);
            total += cand; n++;
        }
        fprintf(stderr, "[+] %d IDRs quebrados, %ld candidatos na soma das faixas\n",
                n, total);
        free(cap_buf); cap_buf = NULL;
    return 0;
}

static int modo_corte(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        cap_buf = malloc((size_t)1920 * 1088);
        printf("frame %d (%d bytes): o decoder para de consumir por volta do byte %d\n",
               alvo, ix[alvo].size, acha_consumo(alvo));
        free(cap_buf); cap_buf = NULL;
    return 0;
}

static int modo_varre1(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Varredura exaustiva de 1 bit sobre o NAL INTEIRO de um frame comum.
         * O modo `unico` so olha IDR; este serve para os frames quebrados que
         * estao cercados de frames bons, que sao os melhores alvos de reparo. */
        int alvo = atoi(argv[5]);
        int len = ix[alvo].size, anc = ancora_de(alvo);
        /* Janela opcional. Sem ela varre o NAL inteiro; com ela repete o recorte
         * do INVESTIGACOES.md (em volta do corte e no inicio do NAL), que e
         * ordens de grandeza mais barato num IDR de 150 KB. */
        int jini = argc > 7 ? atoi(argv[7]) : 5;
        int jfim = argc > 8 ? atoi(argv[8]) : len;
        if (jini < 5) jini = 5;
        if (jfim > len) jfim = len;
        int nthr = quantas_threads();
        int cap = 4096;
        Sol *sol = malloc((size_t)cap * sizeof(Sol));
        /* Sem teto: o 4096 fixo truncava pelo indice, que e a ordem do offset,
         * e guardava justamente o comeco do NAL. No IDR 1773 as 26.865 solucoes
         * viraram as 4.096 de rel 10537 a 21067, e o corte esta em 33489 -- a
         * regiao onde o bit provavelmente esta ficou de fora do arquivo. */
        int maxsol = (jfim - jini) * 8;
        int *offs = malloc((size_t)maxsol * sizeof(int));
        int *bits = malloc((size_t)maxsol * sizeof(int));
        int guardados = 0;
        printf("frame %d: %d bytes, ancora %d, faixa [%d,%d), %d candidatos, %d threads%s",
               alvo, len, anc, jini, jfim, (jfim - jini) * 8, nthr, "\n");
        fflush(stdout);
        time_t t0 = time(NULL);
        int total = conta_solucoes_par(anc, alvo, jini, jfim, offs, bits,
                                       maxsol, &guardados, nthr);
        printf("[+] frame %d: %d solucoes de 1 bit [%.0fs]%s",
               alvo, total, difftime(time(NULL), t0), "\n");
        if (argc > 6) {
            FILE *g = fopen(argv[6], "w");
            for (int i = 0; i < guardados; i++)
                fprintf(g, "%ld %d\n", ix[alvo].off + offs[i], bits[i]);
            fclose(g);
            printf("    %d solucoes gravadas em %s\n", guardados, argv[6]);
        } else {
            for (int i = 0; i < guardados && i < 40; i++)
                printf("    off %ld bit %d  (rel %d)\n",
                       ix[alvo].off + offs[i], bits[i], offs[i]);
        }
        free(sol); free(offs); free(bits);
    return 0;
}

static int modo_testa(int argc, char **argv) {
    (void)argc; (void)argv;
        FILE *f = fopen(argv[5], "r");
        if (!f) { fprintf(stderr, "nao abriu %s%s", argv[5], "\n"); return 1; }
        cands = calloc(100000, sizeof *cands);
        int t, gop, pos; char campo[32]; int visto, esp; long off; int bit; char est[32];
        while (fscanf(f, "%d %d %d %31s %d %d %ld %d %31s",
                      &t, &gop, &pos, campo, &visto, &esp, &off, &bit, est) == 9) {
            cands[n_cands].alvo = t; cands[n_cands].off = off;
            cands[n_cands].bit = bit; cands[n_cands].ok = 0; n_cands++;
        }
        fclose(f);
        int nthr = quantas_threads();
        printf("testando %d candidatos com %d threads%s", n_cands, nthr, "\n");
        atomic_store(&prox_cand, 0);
        pthread_t *th = calloc(nthr, sizeof *th);
        for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_testa, NULL);
        for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
        free(th);
        int bons = 0;
        for (int k = 0; k < n_cands; k++) {
            if (cands[k].ok == 1) {
                printf("PASSA frame %d off %ld bit %d%s",
                       cands[k].alvo, cands[k].off, cands[k].bit, "\n");
                bons++;
            }
        }
        printf("%s[+] %d de %d candidatos fazem o frame decodificar limpo%s",
               "\n", bons, n_cands, "\n");
        free(cands);
    return 0;
}

static int modo_serie(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Extrai uma faixa de frames em I420 cru, numa passada so, mais um mapa
         * de quais decodificaram. E a materia-prima da REMONTAGEM -- que e
         * ocultacao, nao reparo: os frames quebrados sao preenchidos depois pela
         * media dos vizinhos de exibicao, o que da video assistivel sem afirmar
         * nada sobre os bits. Nunca confundir com o patches.txt. */
        int ini = atoi(argv[5]), fim = atoi(argv[6]);
        int aceita_tarja = getenv("TARJA") ? atoi(getenv("TARJA")) : 0;
        guardar_croma = 1;
        cap_buf = malloc((size_t)1920 * 1088);
        FILE *g = fopen(argv[7], "wb");
        FILE *m = fopen(argv[8], "w");
        size_t ny = (size_t)1920 * 1080, nc = (size_t)960 * 540;
        uint8_t *zero = calloc(1, ny > nc ? ny : nc);
        int bons = 0;
        /* Quadro decodificado sem erro sobre referencia borrada HERDA o borrao
         * -- e o teste de propagacao nao o pega, porque o movimento desenha por
         * cima das listras (armadilha 56: 42 dos 209 "bons" eram isso). Entao
         * um quadro so passa se toda referencia decodificada antes dele no GOP
         * (IDR e quadros com nal_ref_idc > 0) tambem passou. A cadeia comeca no
         * IDR mesmo quando `ini` cai no meio do GOP: os quadros antes de `ini`
         * sao julgados so para isso, sem gravar nada. */
        int ref_quebrada = 0;
        for (int t = ancora_de(ini); t <= fim && t < n_ix; t++) {
            if (ix[t].idr) ref_quebrada = 0;
            int r = decodifica(ancora_de(t), t, NULL, 0, NULL);
            int tem = (cap_w == 1920 && cap_h == 1080);
            /* TARJA=1 aceita tambem quadro de imagem certa que o criterio
             * rigoroso rejeita -- 14 frames dos dois fades estao assim. */
            int pinta = tem && repinta_tarja(t);
            if (pinta) {
                for (int y = 0; y < 130; y++)
                    memset(cap_buf + (size_t)y * cap_w, 16, cap_w);
                for (int y = 950; y < cap_h; y++)
                    memset(cap_buf + (size_t)y * cap_w, 16, cap_w);
                if (cap_u && cap_v) {
                    int cw = cap_w / 2;
                    for (int y = 0; y < 65; y++) {
                        memset(cap_u + (size_t)y * cw, 128, cw);
                        memset(cap_v + (size_t)y * cw, 128, cw);
                    }
                    for (int y = 475; y < cap_h / 2; y++) {
                        memset(cap_u + (size_t)y * cw, 128, cw);
                        memset(cap_v + (size_t)y * cw, 128, cw);
                    }
                }
                fprintf(stderr, "[!] frame %d: tarja REPINTADA (ocultacao)\n", t);
            }
            /* As excecoes (tarja 16, repintura) sao para quadro de IMAGEM CERTA
             * que o teste de propagacao rejeita -- os fades. Quadro com MB
             * ocultado nao tem a imagem decodificada, entao nao se beneficia
             * delas: 2359, 2360, 2361 e 3442 entravam por aqui (armadilha 59). */
            int inteiro = aceita_oculto || ocultados_alvo <= 0;
            int ok = tem && !ref_quebrada && (r == 0 || (inteiro && (pinta ||
                     (aceita_tarja && tarja_baixo_e_16(cap_buf, cap_w, cap_h)))));
            if (!ok && ((arq[ix[t].off + 4] >> 5) & 3)) ref_quebrada = 1;
            if (t < ini) continue;               /* so alimentou a cadeia */
            if (ok) {
                fwrite(cap_buf, 1, ny, g);
                fwrite(cap_u ? cap_u : zero, 1, nc, g);
                fwrite(cap_v ? cap_v : zero, 1, nc, g);
                bons++;
            } else {
                fwrite(zero, 1, ny, g);
                fwrite(zero, 1, nc, g); fwrite(zero, 1, nc, g);
            }
            fprintf(m, "%d %s\n", t, ok ? "ok" : "quebrado");
        }
        fclose(g); fclose(m); free(zero);
        printf("faixa %d-%d: %d de %d decodificaram -> %s\n",
               ini, fim, bons, fim - ini + 1, argv[7]);
        free(cap_buf); cap_buf = NULL;
    return 0;
}

/* ---- modo trinca ----
 * Abre a caixa-preta do juiz de tres partes: para cada candidato de uma
 * lista imprime as CINCO medidas em vez do veredito.
 *
 * Existe porque a etapa 2 do IDR 3047 devolveu 82 candidatos com
 * "macrobloco 8160" -- sem erro nenhum -- e 8160 e nota maxima no `avanco`.
 * Se forem dessincronizacao silenciosa eles vencem o feixe e a cadeia sobe
 * num ramo falso, que foi exatamente o que aconteceu no frame 12. A unica
 * maneira de separar os dois casos e olhar a fronteira do borrao de cada
 * um: quadro consertado nao tem borrao, quadro dessincronizado tem. */
static int modo_trinca(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        guardar_croma = 1;
        cap_buf = malloc((size_t)1920 * 1088);
        decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
        if (cap_w <= 0) { fprintf(stderr, "base do frame %d nao da imagem\n", alvo); return 1; }
        base_fronteira = fronteira_borrao(cap_buf, cap_w, cap_h, 160);
        estrutura_borrao(cap_buf, cap_w, cap_h, base_fronteira, &base_ntrechos, &base_maior, &base_linhas, &base_longos);
        if (intacto_ate > 0) {
            if (intacto_ate > cap_h) intacto_ate = cap_h;
            img_base = malloc((size_t)cap_w * intacto_ate);
            memcpy(img_base, cap_buf, (size_t)cap_w * intacto_ate);
        }
        int base_mb = mb_alcancado();
        croma_mb_na_faixa(160, 640);
        printf("# base: mb %d fronteira %d trechos %d maior %d linhas %d "
               "densidade %.4f media %.2f croma %.2f/%.2f\n",
               base_mb, base_fronteira, base_ntrechos, base_maior, base_linhas,
               (double)base_ntrechos / (cap_h - base_fronteira),
               base_ntrechos ? (double)base_linhas / base_ntrechos : 0.0,
               cr_dentro, cr_p99);
        printf("# base: longos %d = %.4f da area\n", base_longos,
               (double)base_longos / (cap_h - base_fronteira));
        printf("off bit mb fronteira blocagem respingo cobertura dpU dpV tarja_med tarja_des intacta veredito\n");
        FILE *f = fopen(argv[6], "r");
        if (!f) { fprintf(stderr, "nao abriu a lista\n"); return 1; }
        char linha[256];
        while (fgets(linha, sizeof linha, f)) {
            long o; int b;
            if (sscanf(linha, "%ld %d", &o, &b) != 2) continue;
            arq[o] ^= (1 << b);
            cr_dentro = cr_p99 = -1;
            decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
            int mb = (cap_w <= 0) ? -1 : mb_alcancado();
            int ok = trinca_ok();
            int fr = -1, nt = -1, mx = -1, ln = -1, lg = -1; double bl = -1;
            if (cap_w > 0) {
                fr = fronteira_borrao(cap_buf, cap_w, cap_h, 160);
                if (fr > base_fronteira)
                    bl = blocagem_faixa(cap_buf, cap_w, base_fronteira, fr);
                estrutura_borrao(cap_buf, cap_w, cap_h, fr, &nt, &mx, &ln, &lg);
                croma_mb_na_faixa(160, 640);
            }
            int jr2 = base_fronteira + janela_resp; if (jr2 > cap_h) jr2 = cap_h;
            int rp = (cap_w > 0 && fr > base_fronteira) ? croma_salto_p99(base_fronteira, jr2) : -1;
            double du = -1, dv = -1;
            if (cap_w > 0) croma_desvio_plano(base_fronteira, jr2, &du, &dv);
            /* Tarja de baixo: media e desvio, e o VALOR sai junto. Pode ser 16
             * ou 15 -- o frame 11 deixa 15 no DPB e a tarja de cima do 13 sai
             * 15 -- entao o criterio de chegada e "uniforme", com o valor
             * livre, e nao "igual a 16". */
            double tm = -1, td = -1;
            if (cap_w >= 1920 && cap_h >= 1080) {
                double s = 0, s2 = 0; long n = 0;
                for (int y = 962; y < 1080; y++)
                    for (int x = 0; x < cap_w; x++) {
                        double c = cap_buf[(size_t)y * cap_w + x]; s += c; s2 += c * c; n++;
                    }
                tm = s / n; double va = s2 / n - tm * tm; td = va > 0 ? sqrt(va) : 0;
            }
            int intacta = (intacto_ate > 0 && img_base && cap_w > 0)
                        ? (memcmp(cap_buf, img_base, (size_t)cap_w * intacto_ate) == 0) : -1;
            printf("%ld %d %d %d %.3f %d %.4f %.2f %.2f %.3f %.3f %d %s\n",
                   o, b, mb, fr, bl, rp,
                   (fr >= 0 && cap_h > fr) ? (double)ln / (cap_h - fr) : -1.0,
                   du, dv, tm, td, intacta, ok ? "passa" : "nao");
            arq[o] ^= (1 << b);
        }
        fclose(f);
        free(cap_buf); cap_buf = NULL;
    return 0;
}
