/* modos_saida.c -- parte do reparador.c: modos que gravam quadro ou relatorio: dumpyuv, dump e report.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

static int modo_dumpyuv(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Grava o quadro inteiro em I420 cru, para remontagem externa. O resto
         * do programa decide por luma; aqui o croma importa porque a saida vai
         * virar video para assistir. */
        int alvo = atoi(argv[5]);
        guardar_croma = 1;
        cap_buf = malloc((size_t)1920 * 1088);
        int r = decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
        if (cap_w <= 0) { fprintf(stderr, "frame %d nao produz imagem\n", alvo); return 1; }
        FILE *g = fopen(argv[6], "wb");
        fwrite(cap_buf, 1, (size_t)cap_w * cap_h, g);
        int cw = cap_w / 2, ch = cap_h / 2;
        if (cap_u) { fwrite(cap_u, 1, (size_t)cw * ch, g); fwrite(cap_v, 1, (size_t)cw * ch, g); }
        fclose(g);
        printf("frame %d -> %s  %dx%d I420 (decode %s)\n",
               alvo, argv[6], cap_w, cap_h, r ? "COM ERRO" : "limpo");
        free(cap_buf); cap_buf = NULL;
    return 0;
}

/* Despeja o plano Y de um frame como PGM, para inspecao visual. */
static int modo_dump(int argc, char **argv) {
    (void)argc; (void)argv;
        int alvo = atoi(argv[5]);
        const char *saida = argv[6];
        cap_buf = malloc((size_t)1920 * 1088);
        int r = decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
        /* Frame que nao decodifica nao produz quadro com o pts dele -- a captura
         * casada por pts devolve vazio, que e a resposta correta. Mas para
         * INSPECAO interessa ver o que o decoder poe na tela no lugar dele: o
         * quadro de ocultacao. Por isso a segunda tentativa, sem casar o pts, e
         * rotulada como ocultacao para ninguem confundir com o frame. */
        int ocultacao = 0;
        if (cap_w <= 0) {
            cap_qualquer = 1;
            r = decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
            cap_qualquer = 0;
            ocultacao = 1;
        }
        if (cap_w <= 0) { fprintf(stderr, "sem imagem nenhuma\n"); return 1; }
        FILE *g = fopen(saida, "wb");
        fprintf(g, "P5\n%d %d\n255\n", cap_w, cap_h);
        fwrite(cap_buf, 1, (size_t)cap_w * cap_h, g);
        fclose(g);
        printf("frame %d (ancora %d, decode %s)%s -> %s  %dx%d | "
               "propagacao %.1f%% | blocagem %.3f\n",
               alvo, ancora_de(alvo), r ? "COM ERRO" : "limpo",
               ocultacao ? "  [!] OCULTACAO, nao e o frame" : "",
               saida, cap_w, cap_h,
               100 * propagacao(cap_buf, cap_w, cap_h), blocagem(cap_buf, cap_w, cap_h));
    return 0;
}

static int modo_report(int argc, char **argv) {
    (void)argc; (void)argv;
        /* Saida por frame: <t> <estado> <propagacao> <blocagem>
         *   quebrado  - falhou no criterio sintatico
         *   propagado - decodificou "limpo" mas a slice terminou cedo e a
         *               imagem e listra vertical (>=99,5% das linhas repetidas)
         *   uniforme  - imagem chapada (preto/fade); pode ser legitima
         *   real      - decodificou limpo e tem conteudo de imagem */
        int quebrado = 0, propagado = 0, uniforme = 0, real = 0;
        cap_buf = malloc((size_t)1920 * 1088);
        for (int t = 0; t < n_ix; t++) {
            int q, r = decodifica(ancora_de(t), t, NULL, 0, &q);
            const char *est; double pr = 0, bl = 0;
            if (r) { est = "quebrado"; quebrado++; }
            else {
                pr = propagacao(cap_buf, cap_w, cap_h);
                bl = blocagem(cap_buf, cap_w, cap_h);
                if (bl == 0)         { est = "uniforme";  uniforme++;  }
                else if (pr >= 0.995){ est = "propagado"; propagado++; }
                else                 { est = "real";      real++;      }
            }
            printf("%d %s %.3f %.3f\n", t, est, pr, bl);
        }
        printf("\n[+] de %d frames: real %d | propagado %d | uniforme %d | quebrado %d\n",
               n_ix, real, propagado, uniforme, quebrado);
        free(cap_buf); cap_buf = NULL;
    return 0;
}
