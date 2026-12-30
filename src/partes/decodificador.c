/* decodificador.c -- parte do reparador.c: o log do libavcodec, o decodificador e a captura da imagem.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- captura do log do decoder ----
 * Por thread: o callback do av_log e global, mas cada worker decodifica no
 * proprio contexto e o libavcodec (com thread_count=1) chama o callback na
 * mesma thread que decodifica. */
static int traco = 0;           /* TRACO=1: mapa de tipos de macrobloco */
/* Modo limpo (so o modo `borda` liga): sem deblocking e sem ocultacao, como o
 * `-ec 0 -skip_loop_filter all` do ffmpeg. O juiz de borda mede degrau na grade
 * dos MBs, e o filtro alisa justamente o degrau; a ocultacao mascara os MBs onde
 * o falso erra (armadilha 65). */
static int modo_limpo = 0;
/* Os cortes do juiz de ritmo decodificam em modo NORMAL dentro do `borda`, como
 * o `corta` da fase 0: com a ocultacao desligada o log nao conta os MBs
 * ocultados, e o mb_alcancado de um slice que acaba cedo viraria 8160. */
static _Thread_local int limpo_suspenso = 0;
static _Thread_local int log_erros = 0;
static int erros_base = 0;      /* erros que o caminho ja tem sem nenhum flip */
static _Thread_local long log_bytestream = -1;
static _Thread_local int log_ocultados = -1;
static _Thread_local int log_mbx = -1, log_mby = -1;
/* Macroblocos que o ffmpeg OCULTOU no quadro cujo pacote acabou de ser enviado.
 * A mensagem "concealing N DC" sai no nivel INFO, e o filtro abaixo descartava
 * tudo acima de ERROR: o reparador nunca viu ocultacao -- nem o `log_ocultados`,
 * que so era preenchido depois do filtro e por isso sempre valeu -1. Slice que
 * acaba cedo (end_of_slice antes do ultimo MB) nao gera erro nenhum; so esta
 * mensagem o denuncia (armadilha 59). Sem CHUNKS, o h264 fecha cada quadro no
 * fim do proprio pacote, entao a mensagem chega durante o envio dele. */
static _Thread_local int log_ocultados_quadro = -1;

/* Callback de log do libavcodec. E daqui que sai TODA a informacao de
 * diagnostico: o decodificador escreve o macrobloco onde falhou e quantos bytes
 * sobraram, e nao ha outra forma de saber isso de fora.
 *
 *   avcl   contexto, ignorado
 *   nivel  severidade do libavcodec; acima de ERROR so passa com TRACO=1
 *   fmt,vl a mensagem
 *
 * Nao devolve nada; preenche log_mbx, log_mby, log_bytestream, log_ocultados e
 * conta log_erros. Todos sao _Thread_local, senao workers se atropelariam.
 *
 * `bytestream` e o gradiente barato: consumo = tamanho - bytestream. */
static void meu_log(void *avcl, int nivel, const char *fmt, va_list vl) {
    /* TRACO=1 deixa passar o nivel de depuracao, que e onde o h264 do ffmpeg
     * imprime o mapa de tipos de macrobloco -- uma linha por fileira, um
     * caractere por macrobloco. E o unico jeito de ver ONDE o CABAC saiu do
     * lugar em vez de so onde o erro apareceu. */
    if (nivel > (traco ? AV_LOG_DEBUG : AV_LOG_INFO)) return;
    char buf[1024];
    vsnprintf(buf, sizeof(buf), fmt, vl);
    long bs; int mb1, mb2, oc;
    if (sscanf(buf, "concealing %d DC", &oc) == 1) log_ocultados_quadro = oc;
    if (nivel > AV_LOG_ERROR) {           /* INFO e DEBUG: nao contam como erro */
        if (traco) fputs(buf, stderr);
        return;
    }
    if (sscanf(buf, "error while decoding MB %d %d, bytestream %ld",
               &mb1, &mb2, &bs) == 3) {
        log_bytestream = bs;
        /* O decoder informa a COORDENADA do macrobloco onde falhou, em unidades
         * de 16 pixels. E medida na fonte, nao inferida do pixel de saida --
         * imune ao lixo colorido que burlou a contagem de linhas propagadas tres
         * vezes. Endereco linear = mb_y * 120 + mb_x, de 0 a 8159. */
        log_mbx = mb1; log_mby = mb2;
    }
    if (sscanf(buf, "concealing %d DC", &oc) == 1) log_ocultados = oc;
    if (getenv("LOG")) fputs(buf, stderr);   /* ver o que o decoder diz, cru */
    log_erros++;
}
static void log_zerar(void) { log_erros = 0; log_bytestream = -1; log_ocultados = -1;
                              log_mbx = -1; log_mby = -1; }

/* ---- decodificador ----
 * `ctx` e por thread; `extradata` e compartilhado e so-leitura apos monta_avcc. */
static _Thread_local AVCodecContext *ctx = NULL;
static uint8_t extradata[256];
static int extradata_len = 0;

/* Monta o extradata avcC a partir do SPS e do PPS em hexadecimal.
 *
 *   sps_hex, pps_hex  os parametros JA CORRIGIDOS, em hexa
 *
 * Nao devolve nada; preenche o buffer global que `abre_decoder` entrega ao
 * libavcodec. Usa os corrigidos e nao os do arquivo de proposito: o SPS do MP4
 * tem 4 bits errados e o PPS 2, e sem isso nada decodifica. Ver README.md. */
static void monta_avcc(const char *sps_hex, const char *pps_hex) {
    uint8_t sps[64], pps[64]; int ls = 0, lp = 0;
    for (const char *p = sps_hex; p[0] && p[1]; p += 2)
        sscanf(p, "%2hhx", &sps[ls++]);
    for (const char *p = pps_hex; p[0] && p[1]; p += 2)
        sscanf(p, "%2hhx", &pps[lp++]);
    uint8_t *e = extradata; int k = 0;
    e[k++] = 1; e[k++] = sps[1]; e[k++] = sps[2]; e[k++] = sps[3];
    e[k++] = 0xFF; e[k++] = 0xE1;
    e[k++] = ls >> 8; e[k++] = ls & 0xFF;
    memcpy(e + k, sps, ls); k += ls;
    e[k++] = 1; e[k++] = lp >> 8; e[k++] = lp & 0xFF;
    memcpy(e + k, pps, lp); k += lp;
    extradata_len = k;
}

/* Cria o AVCodecContext da thread, ou reaproveita o que ja existe.
 *
 * O contexto e _Thread_local: cada worker tem o seu, e por isso a varredura
 * paralela nao compartilha estado de decodificacao.
 *
 * Nao recebe nem devolve nada. Duas escolhas que nao se mexem:
 *   thread_count = 1  determinismo acima de velocidade. Ver PARALELIZACAO.md.
 *   extradata         o avcC montado do SPS/PPS corrigidos, nao o do arquivo. */
static void abre_decoder(void) {
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    const AVCodec *c = avcodec_find_decoder(AV_CODEC_ID_H264);
    ctx = avcodec_alloc_context3(c);
    ctx->extradata = av_mallocz(extradata_len + AV_INPUT_BUFFER_PADDING_SIZE);
    memcpy(ctx->extradata, extradata, extradata_len);
    ctx->extradata_size = extradata_len;
    ctx->thread_count = 1;                 /* determinismo acima de velocidade */
    /* Fica em 0 de proposito. Testei AV_EF_EXPLODE|AV_EF_BITSTREAM achando que
     * pegaria a slice que termina cedo: nao pega, e ainda piora -- o ffmpeg
     * aborta e devolve quadro de ocultacao no lugar da imagem parcialmente
     * decodificada, que e justamente o que queremos ver. Quem detecta slice
     * truncada e o criterio visual, nao o err_recognition. */
    ctx->err_recognition = getenv("EF_RECOG") ? atoi(getenv("EF_RECOG")) : 0;
    if (traco) ctx->debug = FF_DEBUG_MB_TYPE;
    if (modo_limpo && !limpo_suspenso) { ctx->skip_loop_filter = AVDISCARD_ALL; ctx->error_concealment = 0; }
    avcodec_open2(ctx, c, NULL);
}

/* ---- captura da imagem decodificada ----
 * Quando `cap_buf` esta setado, o plano Y do ultimo quadro recebido e copiado
 * para la. Serve ao criterio visual: a sintaxe nao distingue o bit certo, mas
 * a imagem sim. */
static _Thread_local uint8_t *cap_buf = NULL;
/* Croma, so para o modo dumpyuv: o resto do programa decide por luma. */
static _Thread_local uint8_t *cap_u = NULL, *cap_v = NULL;
static int guardar_croma = 0;
static _Thread_local int cap_w = 0, cap_h = 0;

/* Criterio de 2 partes ligado por padrao. VISUAL=0 volta ao criterio so
 * sintatico, que aceita listra vertical -- serve para reproduzir medidas
 * antigas, nao para decidir reparo. */
static int exigir_imagem = 1;

/* Lookahead: quantos quadros ALEM do alvo alimentar o decoder.
 *
 * O modelo de cadeia -- alimentar de ancora ate alvo e exigir quadros ==
 * pacotes -- supoe que todo quadro so depende do que veio antes dele em ordem
 * de decodificacao. No GOP 0 isso e falso: o frame 2 morre com "co located POCs
 * unavailable" na cadeia 0..2 e decodifica sem problema quando o GOP inteiro
 * passa. Varredura em qualquer frame daquele GOP depois do 1 devolvia zero por
 * construcao.
 *
 * Fica em 0 por padrao, que e o comportamento historico: todo resultado do
 * projeto foi medido assim, e mudar o padrao invalidaria a comparacao. FOLGA=n
 * estende o alcance, limitado ao fim do GOP -- estender alem dele traria os
 * erros de outros frames quebrados para dentro do log e reprovaria tudo. */
static int folga_lookahead = 0;
static int aceita_oculto = 0;          /* ACEITA_OCULTO=1: criterio sem a parte da ocultacao */
static _Thread_local int ocultados_alvo = -1;  /* MBs ocultados no alvo da ultima decodifica() */

static _Thread_local uint64_t cap_hash = 0;

/* Indice do frame que se quer capturar. O `decodifica` marca cada pacote com
 * pts = indice, e so o quadro que volta com esse pts e copiado.
 *
 * Guardar "o ultimo quadro recebido" estava ERRADO: com reordenacao de B-frames
 * a ordem de saida nao e a de decodificacao, entao o ultimo a sair podia ser
 * outro frame. O sintoma era diferenca 0,00 entre frames consecutivos bons --
 * eu estava comparando a mesma imagem com ela mesma. */
static _Thread_local int cap_alvo = -1;
/* So para inspecao: aceita qualquer quadro emitido, nao so o do alvo.
 * Nunca ligar durante busca -- e o casamento por pts que impede a
 * ocultacao (copia do frame anterior) de passar por reparo. */
static _Thread_local int cap_qualquer = 0;

/* Panorama: em vez de guardar um quadro, MEDE cada quadro emitido e imprime.
 * Nasceu do GOP 0, onde 10 frames produzem a rampa de fade-in correta com
 * tarja 16,000 e desvio 0,000, e so 2 passam no criterio rigoroso. O criterio
 * e mais estrito que 'produz a imagem certa', e isso nunca foi medido no filme
 * inteiro -- pode haver muito mais assistivel do que a contagem diz. */
static int panorama = 0;

/* Mede um quadro e imprime a linha do `panorama`, sem guardar nada.
 *
 *   fr  o AVFrame recem-decodificado
 *
 * Nao devolve nada. Existe para o panorama percorrer o filme inteiro numa
 * passada: medir e imprimir na hora custa menos que capturar 3.445 quadros. */
static void mede_e_imprime(const AVFrame *fr) {
    int w = fr->width, h = fr->height, ls = fr->linesize[0];
    const uint8_t *Y = fr->data[0];
    if (w <= 0 || h < 1080) return;
    double si = 0, si2 = 0; long ni = 0;
    for (int y = 130; y < 950; y += 3)
        for (int x = 0; x < w; x += 11) {
            double v = Y[(size_t)y * ls + x]; si += v; si2 += v * v; ni++;
        }
    double mi = si / ni, di = sqrt(si2 / ni - mi * mi);
    double st = 0, st2 = 0; long nt = 0;
    for (int y = 962; y < 1080; y++)
        for (int x = 0; x < w; x += 8) {
            double v = Y[(size_t)y * ls + x]; st += v; st2 += v * v; nt++;
        }
    double mt = st / nt, dt = sqrt(st2 / nt - mt * mt);
    int listra = 0;
    for (int y = 131; y < 950; y++) {
        long d = 0;
        for (int x = 0; x < w; x += 4)
            d += labs((long)Y[(size_t)y * ls + x] - (long)Y[(size_t)(y - 1) * ls + x]);
        if (d == 0) listra++;
    }
    double gv = 0, gh = 0; long ng = 0;
    for (int y = 140; y < 940; y += 3)
        for (int x = 4; x < w - 4; x += 13) {
            gv += labs((long)Y[(size_t)y * ls + x] - (long)Y[(size_t)(y-1) * ls + x]);
            gh += labs((long)Y[(size_t)y * ls + x] - (long)Y[(size_t)y * ls + x - 1]);
            ng++;
        }
    printf("%d %.3f %.3f %.4f %.4f %.1f %.4f\n", (int)fr->pts, mi, di, mt, dt,
           listra * 100.0 / 819.0, gh > 0 ? gv / gh : -1.0);
}

/* Guarda o quadro decodificado nos buffers da thread, se for o quadro pedido.
 *
 *   fr  o AVFrame que o decodificador acabou de entregar
 *
 * Nao devolve nada; preenche cap_buf, cap_w, cap_h, cap_hash e, quando
 * `guardar_croma`, tambem cap_u e cap_v.
 *
 * Casa por pts: quadro cujo pts nao e o alvo e IGNORADO, senao a medida sairia
 * do quadro errado numa cadeia de doze. `cap_qualquer` desliga esse casamento,
 * e ai o que se captura e ocultacao -- util para inspecao, nunca para julgar. */
static void captura_frame(AVFrame *fr) {
    if (panorama) { mede_e_imprime(fr); return; }
    if (!cap_buf || fr->width <= 0) return;
    if (cap_alvo >= 0 && fr->pts != cap_alvo) return;
    cap_w = fr->width; cap_h = fr->height;
    uint64_t hh = 1469598103934665603ULL;
    for (int y = 0; y < cap_h; y++) {
        const uint8_t *src = fr->data[0] + (size_t)y * fr->linesize[0];
        memcpy(cap_buf + (size_t)y * cap_w, src, cap_w);
        for (int x = 0; x < cap_w; x += 8) { hh ^= src[x]; hh *= 1099511628211ULL; }
    }
    cap_hash = hh;
    if (guardar_croma && fr->data[1] && fr->data[2]) {
        int cw = cap_w / 2, ch = cap_h / 2;
        if (!cap_u) { cap_u = malloc((size_t)cw * ch); cap_v = malloc((size_t)cw * ch); }
        for (int y = 0; y < ch; y++) {
            memcpy(cap_u + (size_t)y * cw, fr->data[1] + (size_t)y * fr->linesize[1], cw);
            memcpy(cap_v + (size_t)y * cw, fr->data[2] + (size_t)y * fr->linesize[2], cw);
        }
    }
}




/* Diferenca entre duas imagens Y: quanto o flip de fato estragou. */
static void difere(const uint8_t *A, const uint8_t *B, int w, int h,
                   double *media, int *maxd, double *frac) {
    double s = 0; int mx = 0; long mud = 0;
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; i++) {
        int d = abs((int)A[i] - (int)B[i]);
        s += d; if (d > mx) mx = d; if (d) mud++;
    }
    *media = s / n; *maxd = mx; *frac = (double)mud / n;
}

/* Quadros sinteticos no lugar dos anteriores ao alvo (PREFIXO=arquivo, gerado
 * por tools/buscas/prefixo.py): mesmo cabecalho do arquivo remendado, corpo
 * todo pulado. A leitura CABAC do alvo so depende da ESTRUTURA do DPB (quadros,
 * frame_num, POC, marcacao), que vem dos cabecalhos -- nao dos pixels. Entao o
 * MB onde o alvo para e o mesmo, e cada combinacao custa o alvo e ~1 ms por
 * quadro anterior, em vez de decodificar o GOP inteiro. A imagem do alvo NAO e
 * a mesma: so vale para nota de progresso (`avanco`, `corta`), e o main recusa
 * outro modo e os pisos de imagem com ele ligado. */
static uint8_t *pre_nal[MAXS];
static int pre_len[MAXS];
static int prefixo_ligado = 0;
/* No `borda` o prefixo vale so nos cortes do juiz de ritmo, que leem o MB
 * alcancado e nunca a imagem: prefixo_ritmo diz que ele foi carregado, e
 * prefixo_agora o liga na thread so durante o corte (ritmo_corte_mb). */
static int prefixo_ritmo = 0;
static _Thread_local int prefixo_agora = 0;

/* Le o arquivo do PREFIXO: uma linha `indice hexa` por quadro trocado, o hexa
 * com o prefixo de 4 bytes do tamanho, como no MP4; `indice -` tira o quadro da
 * cadeia (os de nal_ref_idc 0, que nao entram no DPB). pre_len -1 = tirado.
 *
 *   caminho  o arquivo
 *
 * Devolve: quantos quadros foram lidos; -1 se o arquivo nao abre ou uma linha
 * nao se le. */
static int carrega_prefixo(const char *caminho) {
    FILE *f = fopen(caminho, "r");
    if (!f) return -1;
    int idx, n = 0;
    static char hexa[1 << 20];
    while (fscanf(f, "%d %1048575s", &idx, hexa) == 2) {
        if (idx < 0 || idx >= n_ix) { fclose(f); return -1; }
        if (!strcmp(hexa, "-")) { pre_len[idx] = -1; n++; continue; }
        int len = (int)strlen(hexa) / 2;
        if (len < 5) { fclose(f); return -1; }
        pre_nal[idx] = malloc(len);
        for (int k = 0; k < len; k++) sscanf(hexa + 2 * k, "%2hhx", &pre_nal[idx][k]);
        pre_len[idx] = len; n++;
    }
    fclose(f);
    return n;
}

/* Decodifica a cadeia [ancora..alvo]. Opcionalmente troca o payload do alvo.
 * Devolve 0 se TUDO saiu perfeito: nenhum log de erro e o numero de quadros
 * emitidos (apos flush) igual ao numero de pacotes enviados.
 * O flush e essencial: sem ele a reordenacao de B-frames mascara falhas. */
static int decodifica(int ancora, int alvo, const uint8_t *alt, int alt_len,
                      int *quadros_out) {
    if (exigir_imagem && !cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    /* Zerar antes de decodificar. Se nenhum quadro sair, estes tem que denunciar
     * a ausencia em vez de manter o valor da decodificacao anterior -- foi o que
     * fez a busca binaria de acha_consumo ler "nao mudou" e convergir para 5. */
    cap_hash = 0; cap_w = 0; cap_h = 0; cap_alvo = cap_qualquer ? -1 : alvo;
    abre_decoder();
    log_zerar();
    AVPacket *pkt = av_packet_alloc();
    AVFrame *fr = av_frame_alloc();
    int enviados = 0, quadros = 0;
    /* Nao passa do fim do GOP: o proximo IDR reinicia as referencias, entao
     * alimentar alem dele nao ajuda o alvo e so traz erro alheio. */
    int ate = alvo + folga_lookahead;
    if (ate >= n_ix) ate = n_ix - 1;
    for (int i = alvo + 1; i <= ate; i++)
        if (ix[i].idr) { ate = i - 1; break; }
    for (int i = ancora; i <= ate; i++) {
        const uint8_t *src; int len;
        if (i == alvo && alt) { src = alt; len = alt_len; }
        else if ((prefixo_ligado || prefixo_agora) && i < alvo && pre_len[i] < 0) continue;
        else if ((prefixo_ligado || prefixo_agora) && i < alvo && pre_nal[i]) { src = pre_nal[i]; len = pre_len[i]; }
        else { src = arq + ix[i].off; len = ix[i].size; }
        /* O log guarda o ULTIMO erro visto. Zerando aqui, o que sobrar depois
         * de mandar o alvo e o erro DO ALVO -- e -1 quer dizer que ele nao
         * errou, mesmo que quadros anteriores da cadeia tenham errado. */
        if (i == alvo) { log_mbx = -1; log_mby = -1; log_bytestream = -1; }
        log_ocultados_quadro = -1;
        av_new_packet(pkt, len);
        memcpy(pkt->data, src, len);
        pkt->pts = i;                  /* casa o quadro de saida com o frame pedido */
        if (avcodec_send_packet(ctx, pkt) == 0) enviados++;
        av_packet_unref(pkt);
        while (avcodec_receive_frame(ctx, fr) == 0) { quadros++; captura_frame(fr); av_frame_unref(fr); }
        if (i == alvo) ocultados_alvo = log_ocultados_quadro;
    }
    avcodec_send_packet(ctx, NULL);
    while (avcodec_receive_frame(ctx, fr) == 0) { quadros++; captura_frame(fr); av_frame_unref(fr); }
    av_frame_free(&fr); av_packet_free(&pkt);
    if (quadros_out) *quadros_out = quadros;
    int esperado = ate - ancora + 1;
    /* Erros que o proprio caminho ja tem, antes de qualquer flip, nao podem
     * reprovar o candidato -- senao a varredura fica insatisfazivel e o zero
     * nao quer dizer nada. O frame 11 emite duas linhas de erro em TODA
     * decodificacao do GOP 0, e com ERROS_BASE=0 a varredura do frame 12
     * devolveu 0 solucoes sem ter testado nada de verdade.
     * Medir a base antes de varrer, e passar aqui. */
    int ok = (log_erros <= erros_base && quadros == esperado);
    /* Terceira parte: o alvo nao pode ter macrobloco OCULTADO. Slice que acaba
     * cedo passa nas duas partes acima -- sem erro, quadro emitido -- e a imagem
     * vira ocultacao de vizinhos bons, que parece certa. Foi assim que o reparo
     * antigo do 2361 "passou em tudo" e que o `repair` achou outro atalho igual
     * (armadilha 59). ACEITA_OCULTO=1 volta ao criterio antigo, para comparar. */
    if (ok && !aceita_oculto) ok = (ocultados_alvo <= 0);
    /* Segunda parte do criterio: a imagem tem que existir. Sem isto passa
     * slice que termina cedo e vira listra -- armadilha 7 do ARMADILHAS.md. */
    if (ok && exigir_imagem)
        ok = (cap_w > 0 && propagacao(cap_buf, cap_w, cap_h) < 0.995);
    return ok ? 0 : 1;
}

/* Quantos macroblocos do alvo da ultima decodifica() foram decodificados DE FATO.
 *
 * Sem argumentos: le log_mbx/log_mby e ocultados_alvo da thread.
 *
 * Devolve: o endereco do MB do erro quando houve erro; 8160 - ocultados quando
 * o slice acabou cedo SEM erro; 8160 quando o quadro saiu inteiro. Antes o
 * segundo caso valia 8160 -- nota maxima para o atalho do end_of_slice que o
 * `repair` e o reparo antigo do 2361 acharam (armadilha 59). */
static int mb_alcancado(void) {
    if (log_mbx >= 0) return log_mby * 120 + log_mbx;
    if (ocultados_alvo > 0) return 8160 - ocultados_alvo;
    return 8160;
}

/* Acha o IDR que ancora um quadro: o ultimo quadro-chave em `alvo` ou antes.
 *
 *   alvo  indice do quadro no index.txt
 *
 * Devolve: o indice do IDR, ou 0 se nao houver nenhum antes. Toda decodificacao
 * comeca aqui, porque quadro comum nao decodifica sozinho -- e por isso GOP com
 * IDR quebrado esta bloqueado por dependencia, nao por dano proprio. */
static int ancora_de(int alvo) {
    for (int i = alvo; i >= 0; i--) if (ix[i].idr) return i;
    return 0;
}
