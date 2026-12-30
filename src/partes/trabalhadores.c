/* trabalhadores.c -- parte do reparador.c: a sessao do GOP e os workers dos modos de busca.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- sessao: o GOP decodificado uma vez so ----
 * O `avanco` abria um decodificador por candidato e relia do IDR ate o alvo. No
 * 2359, com PREFIXO, quase todo o tempo ia nisso: cortar o alvo no byte 200
 * custava o mesmo que le-lo inteiro. Quadro com nal_ref_idc 0 nao entra no DPB
 * nem mexe em frame_num ou POC de referencia, entao o decodificador que ja leu
 * os anteriores aceita um candidato atras do outro, cada um como mais um quadro
 * nao-referencia com o mesmo cabecalho.
 *
 * So para nota de macrobloco ou de consumo. O WARM de 2026-09-14 fazia o mesmo
 * para juiz de imagem e foi reprovado: o candidato que falha deixa ocultacao, e
 * a imagem do seguinte muda (MELHORIAS.md, "Descartada" 6). */
static int sessao_ligada = 0;          /* decidido em modo_avanco: sessao_serve() */
static int sessao_confere = 500;       /* SESSAO_CONFERE=n: 1 em n candidatos nos dois caminhos */
static atomic_int sessao_falhou = 0;   /* algum candidato deu nota diferente nos dois */
static _Thread_local AVCodecContext *ses_ctx = NULL;

/* Troca em byte antes deste vai pelo caminho antigo: pode cair no cabecalho do
 * slice, que mexe no POC e no DPB. O maior cabecalho dos 2.392 nao-referencia
 * que se leem acaba no byte 13, ja com o prefixo de 4 (2026-12-23). */
#define SESSAO_INI 16

/* Diz se o `avanco` do alvo pode reusar o decodificador.
 *
 *   alvo  indice do quadro no index.txt
 *
 * Variavel de ambiente: SESSAO=0 desliga (o caminho antigo, para comparar).
 *
 * Devolve: 1 se o alvo e nao-referencia, sai do decodificador sem nenhum flip e
 * a nota nao depende da imagem nem de outra decodificacao (pisos, CONSUMO,
 * FOLGA); 0 se nao. */
static int sessao_serve(int alvo) {
    if (getenv("SESSAO") && !atoi(getenv("SESSAO"))) return 0;
    if (ix[alvo].idr || ix[alvo].size < 5 || ((arq[ix[alvo].off + 4] >> 5) & 3)) return 0;
    if (piso_tarja || piso_topo || piso_base || piso_croma || piso_trinca
        || tarja_desce || intacto_ate || consumo_t || folga_lookahead || traco) return 0;
    /* Alvo que o decodificador nem emite (3041, 3187: o POC contradiz a ordem)
     * vale -1 para todo candidato, e a sessao nao ve isso: ela so le o log. */
    decodifica(ancora_de(alvo), alvo, NULL, 0, NULL);
    return cap_w > 0;
}

/* Manda um quadro ao decodificador da sessao e le o que o log disse dele.
 *
 *   src, len  a amostra, com o prefixo de 4 bytes
 *   pts       indice do quadro
 *   pkt, fr   pacote e quadro de trabalho, de quem chama
 *
 * Devolve: 1 se o decodificador aceitou, 0 se recusou o pacote (nao sai quadro;
 * no caminho antigo e o cap_w <= 0). Preenche log_* e ocultados_alvo. */
static int sessao_manda(const uint8_t *src, int len, int pts, AVPacket *pkt, AVFrame *fr) {
    log_mbx = -1; log_mby = -1; log_bytestream = -1; log_ocultados_quadro = -1;
    av_new_packet(pkt, len);
    memcpy(pkt->data, src, len);
    pkt->pts = pts;
    int r = avcodec_send_packet(ctx, pkt), q;
    av_packet_unref(pkt);
    while ((q = avcodec_receive_frame(ctx, fr)) == 0) av_frame_unref(fr);
    ocultados_alvo = log_ocultados_quadro;
    return r == 0 && (q == AVERROR(EAGAIN) || q == AVERROR_EOF);
}

/* Decodifica um candidato do alvo no decodificador da sessao desta thread; na
 * primeira chamada, abre e le do IDR ate o quadro antes do alvo.
 *
 *   anc, alvo      indices no index.txt; o alvo tem que passar em sessao_serve
 *   alt, alt_len   a amostra do candidato, ja cortada
 *   pkt, fr        pacote e quadro de trabalho, de quem chama
 *
 * Devolve: 1 se saiu quadro, 0 se nao. A nota sai de mb_alcancado() e do
 * log_bytestream, como depois de decodifica(). */
static int decodifica_sessao(int anc, int alvo, const uint8_t *alt, int alt_len,
                             AVPacket *pkt, AVFrame *fr) {
    AVCodecContext *outro = ctx;
    ctx = ses_ctx;
    if (!ctx) {
        abre_decoder();
        /* a nota le o macrobloco do log, nunca a imagem */
        ctx->skip_loop_filter = AVDISCARD_ALL;
        for (int i = anc; i < alvo; i++) {
            if (prefixo_ligado && pre_len[i] < 0) continue;
            if (prefixo_ligado && pre_nal[i]) sessao_manda(pre_nal[i], pre_len[i], i, pkt, fr);
            else sessao_manda(arq + ix[i].off, ix[i].size, i, pkt, fr);
        }
        ses_ctx = ctx;
    }
    int saiu = sessao_manda(alt, alt_len, alvo, pkt, fr);
    ctx = outro;
    return saiu;
}

/* A nota do ultimo candidato decodificado, sem os pisos de imagem.
 *
 *   saiu  se saiu quadro
 *   len   tamanho do NAL do alvo
 *
 * Devolve: -1 sem quadro; o macrobloco alcancado; com PONTUA_CONSUMO=1, os
 * bytes consumidos antes do erro (`len` quando nao ha linha de erro). */
static int nota_simples(int saiu, int len) {
    if (!saiu) return -1;
    if (!pontua_consumo) return mb_alcancado();
    return (log_bytestream < 0 || log_bytestream > len) ? len : (int)(len - log_bytestream);
}

/* Varre combinacoes de k bits e pontua por PROGRESSO, para o modo `avanco`.
 *
 *   p  ignorado; a tarefa vem de `prox_combo` e de `combos_k`
 *
 * Pontua, em `placar[indice]`: por padrao o macrobloco alcancado, 8160 quando
 * nao ha erro, -1 quando reprova num piso -- ou quando a combinacao cria uma
 * sequencia 00 00 0x proibida no NAL (cria_proibida; PERMITE_PROIBIDA=1
 * desliga). Com PONTUA_CONSUMO=1 a nota vira
 * bytes consumidos antes do erro.
 *
 * E aqui que moram os pisos -- e SO aqui, o que nao esta obvio: passar
 * PISO_TARJA para o `varrek` ou o `cresce` nao da erro, da silencio. O item 6
 * do REFATORACAO.md tira essa linha daqui para valer em todo modo.
 *
 *   p  ignorado; a tarefa vem de `prox_combo` e de `combos_k`
 *
 * Devolve: NULL sempre. O resultado sai em `placar[indice]`.
 */
static void *worker_avanco(void *p) {
    (void)p;
    int alvo = alvok, len = ix[alvo].size, anc = ancora_de(alvo);
    uint8_t *copia = malloc(len);
    uint8_t *corte = malloc(len);
    cap_buf = malloc((size_t)1920 * 1088);
    AVPacket *pkt = av_packet_alloc();
    AVFrame *fr = av_frame_alloc();
    for (;;) {
        long c = atomic_fetch_add(&prox_combo, 1);
        if (c >= n_combos || atomic_load(&sessao_falhou)) break;
        const int *comb = combos_k + c * prof_k;
        memcpy(copia, arq + ix[alvo].off, len);
        for (int q = 0; q < prof_k; q++)
            copia[ini_k + comb[q] / 8] ^= (1 << (comb[q] % 8));
        /* Troca que cria 00 00 0x (x < 3) dentro do NAL e reprovada sem
         * decodificar: a sequencia e proibida, o ffmpeg CORTA o NAL ali e o
         * quadro "fecha" sem ler o resto -- num B, todo pulado, a interpolacao
         * das referencias (armadilha 62). No frame 16 era o unico candidato que
         * chegava a 8160: o escape 03 do byte 13 virando 02. Sequencia que ja
         * estava no arquivo nao conta contra o candidato. PERMITE_PROIBIDA=1
         * desliga. */
        if (!permite_proibida && cria_proibida(copia, arq + ix[alvo].off, len, comb, prof_k)) {
            placar[c] = -1;
            continue;
        }
        /* Sessao: os bits da combinacao vem em ordem crescente, entao o
         * primeiro diz se alguma troca pode cair no cabecalho. */
        int na_sessao = sessao_ligada && ini_k + comb[0] / 8 >= SESSAO_INI, nota_ses = 0;
        if (na_sessao) {
            nota_ses = nota_simples(decodifica_sessao(anc, alvo, copia, corta_amostra(copia, len), pkt, fr), len);
            if (sessao_confere <= 0 || c % sessao_confere) { placar[c] = nota_ses; continue; }
            memcpy(copia, arq + ix[alvo].off, len);      /* corta_amostra mexe no tamanho */
            for (int q = 0; q < prof_k; q++)
                copia[ini_k + comb[q] / 8] ^= (1 << (comb[q] % 8));
        }
        decodifica(anc, alvo, copia, corta_amostra(copia, len), NULL);
        /* Sem quadro na saida nao ha pontuacao possivel. Se o decoder rejeita o
         * pacote antes de decodificar macrobloco nenhum, nao sai linha "error
         * while decoding MB", o log_mbx fica em -1 e o candidato tirava 8160 --
         * a nota maxima para um quadro que nem existe. Medido: os tres flips no
         * slice_type do frame 12 dao "0 de 1" no serie e tiravam 8160 aqui.
         * Ver armadilha 32.
         *
         * E "quadro existe" nao basta. No frame 13, 51,6% dos flips de 1 bit
         * tiravam 8160 porque o decodificador desiste em silencio e devolve
         * ocultacao -- quadro liso, sem uma linha de erro. A base, que erra no
         * macrobloco 6600, tirava MENOS que o desastre completo. O piso que
         * separa e a tarja, que e conhecida a priori em todo quadro do filme.
         * Ver armadilha 33. */
        int mb = (cap_w <= 0) ? -1
               : (piso_tarja && !tarja_baixo_e_16(cap_buf, cap_w, cap_h)) ? -1
               : (piso_topo  && !tarja_topo_uniforme(cap_buf, cap_w, cap_h, piso_topo >= 2 ? 16 : -1)) ? -1
               : (piso_base  && !tarja_baixo_uniforme(cap_buf, cap_w, cap_h)) ? -1
               : (piso_croma && !croma_mb_na_faixa(160, 640)) ? -1
               : (piso_trinca && !trinca_ok()) ? -1
               : mb_alcancado();

        /* PONTUA_CONSUMO=1: a nota passa a ser BYTES CONSUMIDOS antes do erro,
         * nao o macrobloco alcancado.
         *
         * Existe porque o macrobloco nao tem gradiente em alvo como o frame 11.
         * Ali o ffmpeg descarta o quadro inteiro ao errar em qualquer
         * macrobloco -- os MB 0 a 14, decodificados de verdade, saem iguais ao
         * resto ocultado -- entao a imagem nao informa progresso, e o
         * macrobloco informa pouco: a base para no 15 e os candidatos que
         * "avancam" param no 21.
         *
         * O consumo informa muito mais, e vem de graca: o decodificador escreve
         * o bytestream restante na propria mensagem de erro. Medido no frame
         * 11, mesma escala, mesmo erro `Reference 3 >= 3`:
         *
         *     base ....... macrobloco 15, consome  54 de 2.832
         *     byte 8 b5 .. macrobloco 21, consome 348      <- 6,4x
         *
         * Candidato SEM linha de erro nao tem bytestream para ler. Recebe `len`,
         * a nota maxima, mas isso NAO quer dizer que consumiu: os 14 bits que
         * "completam" o frame 11 leem ~216 bytes e declaram os 8.160
         * macroblocos prontos. Sao poucos e conferidos um a um com o `corta`. */
        if (pontua_consumo && mb >= 0)
            mb = (log_bytestream < 0 || log_bytestream > len)
               ? len : (int)(len - log_bytestream);

        /* Veto do consumo: valido em quadro de CONTEUDO REAL, nunca como nota.
         *
         * A ideia: um slice sem cabac_zero_word gasta o payload inteiro, entao
         * quem fecha o quadro muito antes atravessou a cauda como skip. O frame
         * 13 com o candidato 184311 bit 6 completava no byte 31.900 de 36.528.
         *
         * Foi dado como refutado, e a refutacao estava errada duas vezes
         * (armadilha 36 e a correcao dela): o controle, o frame 12, e campo
         * chapado de fade, legitimamente barato; e o "reparo verificado" dele
         * era o NAL cortado da armadilha 62. Em quadro de conteudo real o
         * consumo e 100% (IDRs 2333, 3319 e 3426); em quadro liso (fade, IDR 0)
         * nao vale. A armadilha 69 e o caso: a cadeia falsa do 2359 fechava o
         * quadro com ~14.000 bytes sobrando.
         *
         * Como nota (PONTUA_CONSUMO) continua errado: a busca fabrica consumo
         * (armadilha 53). A forma automatica e medida deste veto e o juiz de
         * ritmo do `borda`, contra um irmao integro; este fica desligado por
         * padrao, como veto manual. */
        if (consumo_t > 0 && mb >= 8160) {
            memcpy(corte, copia, consumo_t);
            int n = consumo_t - 4;
            corte[0] = n >> 24; corte[1] = n >> 16; corte[2] = n >> 8; corte[3] = n;
            decodifica(anc, alvo, corte, consumo_t, NULL);
            int mb2 = (cap_w <= 0) ? -1 : mb_alcancado();
            if (mb2 >= 8160) mb = -1;        /* fechou sem o pedaco: atalho */
        }
        placar[c] = mb;
        if (na_sessao && mb != nota_ses) {
            fprintf(stderr, "[!] sessao: combinacao %ld deu %d, e %d do zero\n", c, nota_ses, mb);
            atomic_store(&sessao_falhou, 1);
        }
    }
    free(copia); free(corte); free(cap_buf); cap_buf = NULL;
    av_packet_free(&pkt); av_frame_free(&fr);
    if (ses_ctx) avcodec_free_context(&ses_ctx);
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Varre combinacoes de k bits pontuando por aceita/rejeita, para o `varrek`.
 *
 *   p  ignorado; a tarefa vem de `prox_combo` e de `combos_k`
 *
 * Pontua: binario, sem os pisos do `avanco`. A diferenca entre os dois e
 * justamente essa -- aqui nao ha nota de progresso nem piso.
 *
 *   p  ignorado; a tarefa vem de `prox_combo` e de `combos_k`
 *
 * Devolve: NULL sempre.
 */
static void *worker_varrek(void *p) {
    (void)p;
    int alvo = alvok, len = ix[alvo].size, anc = ancora_de(alvo);
    uint8_t *copia = malloc(len);
    cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        long c = atomic_fetch_add(&prox_combo, 1);
        if (c >= n_combos) break;
        const int *comb = combos_k + c * prof_k;
        memcpy(copia, arq + ix[alvo].off, len);
        for (int q = 0; q < prof_k; q++)
            copia[ini_k + comb[q] / 8] ^= (1 << (comb[q] % 8));
        int r = decodifica(anc, alvo, copia, len, NULL);
        int bom = aceita_imagem ? (cap_w > 0 && !sem_imagem(cap_buf, cap_w, cap_h))
                                : (r == 0);
        if (bom) {
            int n = atomic_fetch_add(&n_achk, 1);

            /* Nao truncar em constante: o teto de 4096 do varre1 guardou as
             * solucoes pela ordem em que as threads acharam, e as que sobraram
             * nao eram as do lado certo do NAL. Aqui a alocacao e n_combos. */
            if (n < achk_cap) {
                achk_c[n] = c;
                for (int q = 0; q < prof_k; q++) achk[n * 4 + q] = comb[q];
            }
        }
    }
    free(copia); free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Gera C(nbits_k, prof_k) combinacoes em ordem lexicografica.
 *
 * Sem argumentos: le `nbits_k` e `prof_k`.
 *
 * Nao devolve valor; aloca `combos_k` e preenche `n_combos`. A tabela e
 * materializada inteira -- com profundidade 4 numa janela larga isso passa de
 * um gigabyte, e a decisao de nao trocar por aritmetica combinatoria esta no
 * docs/planos/fechados/REFATORACAO.md, secao 4.
 */
static void gera_combos(void) {
    long total = 1;
    for (int q = 0; q < prof_k; q++) total = total * (nbits_k - q) / (q + 1);
    combos_k = malloc((size_t)total * prof_k * sizeof(int));
    int idx[8];
    for (int q = 0; q < prof_k; q++) idx[q] = q;
    long w = 0;
    for (;;) {
        for (int q = 0; q < prof_k; q++) combos_k[w * prof_k + q] = idx[q];
        w++;
        int q = prof_k - 1;
        while (q >= 0 && idx[q] == nbits_k - prof_k + q) q--;
        if (q < 0) break;
        idx[q]++;
        for (int r = q + 1; r < prof_k; r++) idx[r] = idx[r - 1] + 1;
    }
    n_combos = w;
}

/* Gera os pares (i, j) com o 1o bit na faixa principal e o 2o numa faixa
 * propria, sempre j > i. Existe porque o primeiro bit errado de um quadro
 * costuma ser localizavel -- curva de truncamento, imagem, avanco de 1 bit --
 * e o segundo nao: ele fica em qualquer lugar DEPOIS do primeiro. No IDR 1773
 * o primeiro cabe em 160 bytes e o segundo pode estar ate o fim do NAL; com
 * uma faixa so para os dois, cobrir isso custava ~13 M pares a mais, todos com
 * o primeiro bit onde ele sabidamente nao esta.
 *
 *   j0, j1  faixa do 2o bit, em bits relativos a `ini_k` (j0 >= 0)
 *
 * Le `nbits_k` (tamanho da faixa do 1o bit). Aloca `combos_k` e preenche
 * `n_combos`; a ordem e lexicografica, como no `gera_combos`.
 *
 * Devolve: nada -- o resultado fica em `combos_k` e `n_combos`.
 */
static void gera_combos_janelas(int j0, int j1) {
    long total = 0;
    for (int i = 0; i < nbits_k; i++) {
        int a = j0 > i + 1 ? j0 : i + 1;
        if (a < j1) total += j1 - a;
    }
    combos_k = malloc((size_t)(total ? total : 1) * 2 * sizeof(int));
    long w = 0;
    for (int i = 0; i < nbits_k; i++) {
        int a = j0 > i + 1 ? j0 : i + 1;
        for (int j = a; j < j1; j++) {
            combos_k[w * 2] = i;
            combos_k[w * 2 + 1] = j;
            w++;
        }
    }
    n_combos = w;
}



/* ---- modo cresce: objetivo CONTINUO, para frame que passa no criterio ----
 * Existe frame que decodifica sem erro e mesmo assim so mostra metade da
 * imagem: a slice para no meio e o ffmpeg preenche repetindo a ultima linha,
 * sem reclamar. O IDR 1683 e assim -- consome 49% do NAL e decodifica 49% da
 * altura. Para ele o criterio binario e inutil, porque ja esta satisfeito: a
 * varredura do frame 1684, que depende dele, devolveu 75.909 "solucoes".
 *
 * Aqui o alvo e outro: MINIMIZAR as linhas identicas. E nota continua, nao
 * binaria, entao cada candidato diz quantas fileiras de macrobloco a mais
 * foram decodificadas. Determinismo pela regra de sempre: vence a menor nota,
 * empate pelo menor indice. */
/* O criterio nao pode ser SO "menos linhas identicas": medido no IDR 1683, o
 * melhor candidato por essa nota trocava propagacao limpa por lixo colorido --
 * ruido nao tem linha identica, entao a nota cai e a imagem piora. E a armadilha
 * 8 outra vez. Por isso a nota so conta se o quadro passar em duas guardas que
 * o lixo nao consegue satisfazer junto:
 *   - croma perto de 128, porque o filme e desaturado (medido U 101-135 nos
 *     quadros bons; o lixo vai a 56-171);
 *   - blocagem dentro da faixa dos genuinos. */
/* Estatistica de croma numa faixa de linhas. Min/max NAO serve de guarda --
 * listra pastel cabe dentro da faixa e passa; foi assim que o segundo candidato
 * do IDR 1683 escapou. O DESVIO separa: cena real fica em 4 a 8, e o lixo pastel
 * deu 10,1.
 *
 *   y0, y1          a faixa, [y0, y1), em linhas do quadro
 *   um, ud, vm, vd  recebem media e desvio de U e de V
 *
 * Nao devolve valor; com faixa vazia todos saem zero. Amostra 1 coluna em 2.
 */
static void croma_media_desvio(int y0, int y1, double *um, double *ud, double *vm, double *vd) {
    int cw = cap_w / 2, ch = cap_h / 2;
    if (y1 / 2 > ch) y1 = ch * 2;
    double su = 0, sv = 0, qu = 0, qv = 0; long n = 0;
    for (int y = y0 / 2; y < y1 / 2; y++)
        for (int x = 0; x < cw; x += 2) {
            int u = cap_u[(size_t)y * cw + x], v = cap_v[(size_t)y * cw + x];
            su += u; qu += (double)u * u; sv += v; qv += (double)v * v; n++;
        }
    *um = n ? su / n : 0; *vm = n ? sv / n : 0;
    *ud = n ? sqrt(qu / n - *um * *um) : 0;
    *vd = n ? sqrt(qv / n - *vm * *vm) : 0;
}

/* Guarda calibrada pela PROPRIA metade integra do quadro: a regiao danificada e
 * a mesma cena continuando, entao o croma dela tem que ter media e desvio
 * parecidos com os de cima. Referencia medida no 1683 integro: U media 125,8
 * desvio 6,7; V media 136,3 desvio 7,8. */
static double gu_med, gu_des, gv_med, gv_des;
static int gy0 = 581;

/* Diz se o croma do quadro bate com a referencia medida do proprio trecho.
 *
 * Sem argumentos: le a captura da thread e as globais gu_med/gv_med/gu_des/
 * gv_des, preenchidas antes da varredura a partir de quadros integros vizinhos.
 *
 * Devolve: 1 quando as medias ficam a 4 niveis da referencia e os desvios
 * dentro de 15% dela; 0 caso contrario, inclusive sem captura.
 *
 * A referencia e do TRECHO, nao do filme: faixa calibrada em quadro claro
 * reprova quadro escuro de fade, e foi assim que uma varredura do frame 13 deu
 * zero sem testar nada (armadilha 45). */
static int croma_bate_referencia(void) {
    if (!cap_u || !cap_v || cap_w <= 0) return 0;
    double um, ud, vm, vd;
    croma_media_desvio(gy0, 950, &um, &ud, &vm, &vd);
    return fabs(um - gu_med) <= 4.0 && fabs(vm - gv_med) <= 4.0
        && ud <= gu_des * 1.15 && vd <= gv_des * 1.15;
}

/* Despejo de TODOS os candidatos, para filtrar depois sem refazer a corrida.
 * Motivo concreto: o IDR 1683 custou tres corridas de 12 min so porque eu mudei
 * o limiar da guarda entre elas, e as tres mediram a mesma coisa. Com o despejo
 * e uma corrida e tres filtragens de segundos.
 *
 * Cada worker escreve so no proprio indice k, entao nao ha trava nem corrida --
 * e a saida sai ordenada por construcao. Sao 8 bytes por candidato: 5 MB para os
 * 654 mil do 1683, no scratchpad, descartavel quando o frame fechar. */
typedef struct {
    int nota;              /* linhas identicas; <0 = nao produziu imagem */
    short prim;            /* primeira linha propagada */
    unsigned char um, ud, vm, vd;   /* croma da regiao nova: media e desvio x10 */
    unsigned char bloc;    /* blocagem x50, saturando em 255 */
} Medida;
static Medida *medidas = NULL;

typedef struct { int alvo, ancora, ini; int nota, off, bit, idx; } WorkerC;

/* Cresce uma solucao bit a bit a partir de uma base, para o modo `cresce`.
 *
 *   p  ponteiro para WorkerC, com o alvo e a faixa da tarefa
 *
 * Pontua: mede a imagem resultante e guarda as que melhoram, com guardas de
 * media e desvio calibradas pela metade integra do proprio quadro -- sem elas a
 * busca sobe em lixo colorido saturado.
 *
 *   p  ponteiro para WorkerC, com o alvo e a faixa
 *
 * Devolve: NULL sempre.
 */
static void *worker_cresce(void *p) {
    WorkerC *w = p;
    int len = ix[w->alvo].size;
    uint8_t *copia = malloc(len);
    memcpy(copia, arq + ix[w->alvo].off, len);
    if (!cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    guardar_croma = 1;
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_cand) break;
        int off = w->ini + k / 8, bit = k % 8;
        copia[off] ^= (1 << bit);
        decodifica(w->ancora, w->alvo, copia, len, NULL);
        int nota = 1 << 20;
        int cru = cap_w > 0 ? linhas_identicas(cap_buf, cap_w, cap_h) : -1;
        double b = cap_w > 0 ? blocagem(cap_buf, cap_w, cap_h) : 0;
        if (cap_w > 0 && croma_bate_referencia() && b > 0.4 && b < 2.0) nota = cru;
        if (medidas) {                     /* despejo, ANTES de qualquer guarda */
            Medida *m = &medidas[k];
            m->nota = cru; m->prim = -1;
            if (cap_w > 0) {
                double um, ud, vm, vd;
                croma_media_desvio(gy0, 950, &um, &ud, &vm, &vd);
                m->um = (unsigned char)(um > 255 ? 255 : um);
                m->vm = (unsigned char)(vm > 255 ? 255 : vm);
                m->ud = (unsigned char)(ud * 10 > 255 ? 255 : ud * 10);
                m->vd = (unsigned char)(vd * 10 > 255 ? 255 : vd * 10);
                m->bloc = (unsigned char)(b * 50 > 255 ? 255 : b * 50);
                short pr = 950;
                for (int y = 137; y < 950 && y < cap_h; y++) {
                    long dd = 0;
                    for (int x = 0; x < cap_w; x += 8)
                        dd += abs((int)cap_buf[(size_t)y*cap_w+x]
                                - (int)cap_buf[(size_t)(y-1)*cap_w+x]);
                    if (dd == 0) { pr = (short)y; break; }
                }
                m->prim = pr;
            }
        }
        copia[off] ^= (1 << bit);
        if (nota < w->nota || (nota == w->nota && k < w->idx)) {
            w->nota = nota; w->off = off; w->bit = bit; w->idx = k;
        }
    }
    free(copia);
    if (cap_buf) { free(cap_buf); cap_buf = NULL; }
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* ---- modo campo: mede o quadro resultante de cada candidato ----
 * Nasceu do trecho final do filme, que e um fade: dali para a frente o frame
 * certo e um campo UNIFORME de valor previsivel, e o valor sai da media dos
 * dois vizinhos na ordem de EXIBICAO (poc), nao na de decodificacao. Isso da um
 * gabarito aritmetico, nao um proxy visual.
 *
 * Alem do valor, dois detalhes separam o frame verdadeiro da ocultacao:
 *   - a borda da tarja e SECA (o preto comeca de uma linha para a outra);
 *     a ocultacao deixa uma rampa esfumada, que e o borrao vertical.
 *   - o fundo da tarja e uniforme 16; a ocultacao poe ruido la.
 * Imprime as medidas e deixa a decisao para quem le. */
typedef struct { long off; int bit; long off2; int bit2;   /* off2 < 0 = candidato de 1 bit */
                 int pmin, pmax, l949, l952, l960, bmin, bmax;
                 double bmed, bdes, tmed, dref;
                 double tmed2, tdes2; int tmaxdev; double tfora;
                 double imed, ides, ibloc; } Campo;
static Campo *campos = NULL;
static int n_campos = 0;
static int campo_alvo = 0;
/* Referencia opcional: o quadro que o candidato DEVERIA produzir. Numa cena
 * parada que so escurece, o frame certo e quase a interpolacao dos dois
 * vizinhos de exibicao -- gabarito que vale onde o campo nao e uniforme. */
static uint8_t *alvo_img = NULL;
static int alvo_w = 0, alvo_h = 0;

/* Mede o CAMPO e as tarjas de uma lista de candidatos, para o modo `campo`.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `campos`
 *
 * Pontua: nao aceita nem rejeita -- preenche, para cada candidato, vinte
 * medidas do quadro resultante. E modo de MEDICAO, nao de busca: quem decide e
 * quem le a tabela.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `campos`
 *
 * Devolve: NULL sempre. O resultado sai nos campos de `campos[k]`.
 */
static void *worker_campo(void *p) {
    (void)p;
    cap_buf = malloc((size_t)1920 * 1088);
    int len = ix[campo_alvo].size, anc = ancora_de(campo_alvo);
    uint8_t *copia = malloc(len);
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_campos) break;
        memcpy(copia, arq + ix[campo_alvo].off, len);
        copia[campos[k].off - ix[campo_alvo].off] ^= (1 << campos[k].bit);
        /* Par: o varrek devolve combinacoes de 2 bits, e medir so o primeiro
         * daria leitura de um candidato que nao existe. */
        if (campos[k].off2 >= 0)
            copia[campos[k].off2 - ix[campo_alvo].off] ^= (1 << campos[k].bit2);
        campos[k].pmin = -1;
        if (decodifica(anc, campo_alvo, copia, len, NULL) != 0 || cap_w <= 0) continue;
        int W = cap_w, H = cap_h;
        int pmin = 255, pmax = 0;
        for (int y = 136; y < 944 && y < H; y++)
            for (int x = 0; x < W; x += 4) {
                int v = cap_buf[(size_t)y * W + x];
                if (v < pmin) pmin = v;
                if (v > pmax) pmax = v;
            }
        /* A tarja nao e chapada: nos frames bons ela varia de 9 a 24, com media
         * EXATAMENTE 16,00 em todo o filme -- e grao que o encoder preservou.
         * Entao o gabarito e a media e o desvio, nao o intervalo. Filtrar por
         * "tarja uniforme 16" rejeita frame realista e premia frame liso
         * demais; foi erro cometido antes de medir o filme inteiro.
         *
         * E ela tem DUAS REGIOES com tolerancias muito diferentes, porque a
         * fronteira imagem/tarja cai DENTRO da fileira de macroblocos 59 (linhas
         * 944-959). Medido em 144 quadros genuinos:
         *
         *   transicao 950-956: desvio ate 1,36, pixel desviando ate 14 de 16,
         *                      ate 0,238% dos pixels fora de +-10
         *   fundo    957-1079: desvio ate 0,40, pixel ate 7, ZERO fora de +-10
         *
         * Julgar a faixa inteira com o limiar do fundo condena quadro genuino --
         * erro ja cometido. Por isso as duas regioes saem separadas. */
        /* transicao: 950-956 */
        double tsoma2 = 0, tq2 = 0; long tn2 = 0; int tmaxdev = 0; long tfora = 0;
        for (int y = 950; y < 957 && y < H; y++)
            for (int x = 0; x < W; x += 4) {
                int v = cap_buf[(size_t)y * W + x];
                int dv = v > 16 ? v - 16 : 16 - v;
                if (dv > tmaxdev) tmaxdev = dv;
                if (dv > 10) tfora++;
                tsoma2 += v; tq2 += (double)v * v; tn2++;
            }
        double tmed2 = tn2 ? tsoma2 / tn2 : 0;
        double tdes2 = tn2 ? sqrt(tq2 / tn2 - tmed2 * tmed2) : 0;
        /* fundo: 957 ate o fim */
        int bmin = 255, bmax = 0;
        double bsoma = 0, bq = 0; long bn = 0;
        for (int y = 957; y < H; y++)
            for (int x = 0; x < W; x += 4) {
                int v = cap_buf[(size_t)y * W + x];
                if (v < bmin) bmin = v;
                if (v > bmax) bmax = v;
                bsoma += v; bq += (double)v * v; bn++;
            }
        double bmed = bn ? bsoma / bn : 0;
        double bdes = bn ? sqrt(bq / bn - bmed * bmed) : 0;
        double tsoma = 0; long tn = 0;
        for (int y = 0; y < 130 && y < H; y++)
            for (int x = 0; x < W; x += 4) { tsoma += cap_buf[(size_t)y * W + x]; tn++; }
        double tmed = tn ? tsoma / tn : 0;
        /* JUIZ DE IMAGEM: so a area que se assiste, linhas 136-949. E o juiz que
         * MANDA -- ver CRITERIOS.md. Blocagem baixa nao e defeito; dano de
         * macrobloco a EMPURRA PARA CIMA. */
        double ib = 0, ii = 0; long inb = 0, ini_ = 0;
        double isoma = 0, iq = 0; long inn = 0;
        for (int y = 144; y < 944 && y < H; y++)
            for (int x = 1; x < W; x++) {
                int v = cap_buf[(size_t)y * W + x];
                int dd = abs(v - (int)cap_buf[(size_t)y * W + x - 1]);
                if (x % 16 == 0) { ib += dd; inb++; } else { ii += dd; ini_++; }
                if ((x & 1) == 0) { isoma += v; iq += (double)v * v; inn++; }
            }
        double imed = inn ? isoma / inn : 0;
        double ides = inn ? sqrt(iq / inn - imed * imed) : 0;
        double ibloc = (inb && ini_ && ii > 0) ? (ib / inb) / (ii / ini_) : 0;
        double dref = -1;
        if (alvo_img && W == alvo_w) {
            double sd = 0; long nd = 0;
            for (int y = 136; y < 950 && y < H; y++)
                for (int x = 0; x < W; x += 2) {
                    sd += abs((int)cap_buf[(size_t)y * W + x]
                              - (int)alvo_img[(size_t)y * W + x]);
                    nd++;
                }
            dref = nd ? sd / nd : -1;
        }
        long s9 = 0, s2 = 0, s6 = 0;
        for (int x = 0; x < W; x++) {
            s9 += cap_buf[(size_t)949 * W + x];
            s2 += cap_buf[(size_t)952 * W + x];
            s6 += cap_buf[(size_t)960 * W + x];
        }
        campos[k].pmin = pmin; campos[k].pmax = pmax;
        campos[k].l949 = (int)(s9 / W); campos[k].l952 = (int)(s2 / W);
        campos[k].l960 = (int)(s6 / W);
        campos[k].bmin = bmin; campos[k].bmax = bmax;
        campos[k].bmed = bmed; campos[k].bdes = bdes; campos[k].tmed = tmed;
        campos[k].dref = dref;
        campos[k].tmed2 = tmed2; campos[k].tdes2 = tdes2;
        campos[k].tmaxdev = tmaxdev;
        campos[k].tfora = tn2 ? 100.0 * tfora / tn2 : 0;
        campos[k].imed = imed; campos[k].ides = ides; campos[k].ibloc = ibloc;
    }
    free(copia); free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* ---- modo testa: prova candidatos de cabecalho no decoder ----
 * Recebe uma lista de flips propostos (um por linha, com o frame alvo) e diz
 * quais fazem o frame passar no criterio rigoroso. E o unico juiz que vale: o
 * cabecalho consistente prova que o bit estava errado, nao que era o UNICO
 * errado. Paralelo porque sao centenas de candidatos independentes. */
typedef struct { int alvo; long off; int bit; int ok; } Cand;
static Cand *cands = NULL;
static int n_cands = 0;

/* Reconfere candidatos ja achados, para o modo `testa`.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `cands`
 *
 * Pontua: marca `ok` em cada candidato que faz o quadro decodificar limpo.
 * Serve para revalidar uma lista vinda de outra corrida, sem refazer a busca.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `cands`
 *
 * Devolve: NULL sempre. Marca `ok` em cada candidato aprovado.
 */
static void *worker_testa(void *p) {
    (void)p;
    cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_cands) break;
        int t = cands[k].alvo, len = ix[t].size;
        long rel = cands[k].off - ix[t].off;
        if (rel < 0 || rel >= len) { cands[k].ok = -1; continue; }
        uint8_t *copia = malloc(len);
        memcpy(copia, arq + ix[t].off, len);
        copia[rel] ^= (1 << cands[k].bit);
        cands[k].ok = decodifica(ancora_de(t), t, copia, len, NULL) == 0;
        free(copia);
    }
    free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* O "contexto aquecido" -- reaproveitar um mesmo contexto entre candidatos,
 * porque decodificar frame nao-referencia nao suja o buffer de referencias --
 * foi implementado aqui, medido e DESCARTADO em 2026-09-14. Dava 31x de ganho e
 * resultado nao reproduzivel: candidato quebrado deixa estado para tras, entao a
 * nota de um candidato passa a depender de quais candidatos vieram antes na
 * mesma thread. Postmortem no item 6 do MELHORIAS.md. Nao reimplementar.
 */

/* ---- criterio de referencia temporal ----
 * Todas as metricas anteriores eram proxies inventados ("isto parece imagem?"),
 * e a busca aprendeu a burlar cada uma. Aqui existe gabarito de verdade: a 30
 * quadros por segundo o frame vizinho e quase identico ao alvo. Comparar o
 * candidato com um vizinho INTEGRO nao e heuristica -- nenhum bit errado
 * reproduz a cena certa por acaso. Vale so onde ha vizinho bom, que e a borda
 * dos trechos que sobreviveram. */
static uint8_t *ref_img = NULL;          /* so-leitura nos workers */
static int ref_w = 0, ref_h = 0;

/* Diferenca media absoluta entre o quadro e a imagem de referencia carregada.
 *
 *   Y     plano de luma do candidato
 *   w, h  dimensoes, que precisam bater com as da referencia
 *
 * Devolve: a media das diferencas por pixel, ou -1 se nao houver referencia
 * carregada ou as dimensoes nao baterem. Serve para comparar contra um quadro
 * bom conhecido; sem referencia nao ha o que medir. */
static double mad_ref(const uint8_t *Y, int w, int h) {
    if (!ref_img || w != ref_w || h != ref_h) return 1e9;
    double s = 0; size_t n = 0;
    for (size_t i = 0; i < (size_t)w * h; i += 3) { s += abs((int)Y[i] - (int)ref_img[i]); n++; }
    return n ? s / n : 1e9;
}

typedef struct {
    int alvo, ancora, ini;
    double mad; int off, bit, idx;
} WorkerR;

/* Varre comparando contra uma imagem de REFERENCIA, para o modo `vizinho`.
 *
 *   p  ponteiro para WorkerR, com o alvo e a faixa da tarefa
 *
 * Pontua: pela diferenca media absoluta contra a referencia (`mad_ref`), o que
 * so vale quando existe um quadro bom conhecido para comparar.
 *
 *   p  ponteiro para WorkerR, com o alvo e a faixa
 *
 * Devolve: NULL sempre.
 */
static void *worker_ref(void *p) {
    WorkerR *w = p;
    int len = ix[w->alvo].size;
    uint8_t *copia = malloc(len);
    memcpy(copia, arq + ix[w->alvo].off, len);
    if (!cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_cand) break;
        int off = w->ini + k / 8, bit = k % 8;
        copia[off] ^= (1 << bit);
        decodifica(w->ancora, w->alvo, copia, len, NULL);
        double m = cap_w > 0 ? mad_ref(cap_buf, cap_w, cap_h) : 1e9;
        copia[off] ^= (1 << bit);
        if (m < w->mad || (m == w->mad && k < w->idx)) {
            w->mad = m; w->off = off; w->bit = bit; w->idx = k;
        }
    }
    free(copia);
    if (cap_buf) { free(cap_buf); cap_buf = NULL; }
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

static double melhor_ref(int ancora, int alvo, int ini, int fim, int nthr,
                         int *off_out, int *bit_out) {
    if (fim <= ini) return 1e9;
    n_cand = (fim - ini) * 8;
    atomic_store(&prox_cand, 0);
    WorkerR *w = calloc(nthr, sizeof *w);
    pthread_t *th = calloc(nthr, sizeof *th);
    for (int i = 0; i < nthr; i++) {
        w[i].alvo = alvo; w[i].ancora = ancora; w[i].ini = ini;
        w[i].mad = 1e9; w[i].idx = n_cand + 1;
        pthread_create(&th[i], NULL, worker_ref, &w[i]);
    }
    double mad = 1e9; int off = -1, bit = -1, idx = n_cand + 1;
    for (int i = 0; i < nthr; i++) {
        pthread_join(th[i], NULL);
        if (w[i].mad < mad || (w[i].mad == mad && w[i].idx < idx)) {
            mad = w[i].mad; off = w[i].off; bit = w[i].bit; idx = w[i].idx;
        }
    }
    free(w); free(th);
    *off_out = off; *bit_out = bit;
    return mad;
}

/* ---- recuperacao incremental ----
 * Exigir frame perfeito nao funciona quando ha varios bits corrompidos por
 * frame: nenhum flip sozinho conserta tudo, e a busca devolve zero. Aqui o
 * criterio e PROGRESSO -- aceita o flip que faz a imagem crescer, e repete.
 * Determinismo: vence o maior numero de linhas; empate, o menor indice. */
typedef struct {
    int alvo, ini;
    int lin, off, bit, idx;
} WorkerL;

/* Varre pontuando por LINHAS REAIS de imagem, para o modo `recupera`.
 *
 *   p  ponteiro para WorkerL, com o alvo e a faixa da tarefa
 *
 * Pontua: quantas linhas do quadro tem conteudo de verdade, em vez de listra
 * propagada. Criterio de imagem, nao sintatico.
 *
 *   p  ponteiro para WorkerL, com o alvo e a faixa
 *
 * Devolve: NULL sempre.
 */
static void *worker_linhas(void *p) {
    WorkerL *w = p;
    int len = ix[w->alvo].size;
    uint8_t *copia = malloc(len);
    memcpy(copia, arq + ix[w->alvo].off, len);
    if (!cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_cand) break;
        int off = w->ini + k / 8, bit = k % 8;
        copia[off] ^= (1 << bit);
        decodifica(w->alvo, w->alvo, copia, len, NULL);
        int lr = cap_w > 0 ? linhas_reais(cap_buf, cap_w, cap_h) : -1;
        copia[off] ^= (1 << bit);
        if (lr > w->lin || (lr == w->lin && k < w->idx)) {
            w->lin = lr; w->off = off; w->bit = bit; w->idx = k;
        }
    }
    free(copia);
    if (cap_buf) { free(cap_buf); cap_buf = NULL; }
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

static int melhor_flip(int alvo, int ini, int fim, int nthr,
                       int *off_out, int *bit_out) {
    if (fim <= ini) return -1;
    n_cand = (fim - ini) * 8;
    atomic_store(&prox_cand, 0);
    Worker *dummy; (void)dummy;
    WorkerL *w = calloc(nthr, sizeof *w);
    pthread_t *th = calloc(nthr, sizeof *th);
    for (int i = 0; i < nthr; i++) {
        w[i].alvo = alvo; w[i].ini = ini;
        w[i].lin = -1; w[i].idx = n_cand + 1;
        pthread_create(&th[i], NULL, worker_linhas, &w[i]);
    }
    int lin = -1, off = -1, bit = -1, idx = n_cand + 1;
    for (int i = 0; i < nthr; i++) {
        pthread_join(th[i], NULL);
        if (w[i].lin > lin || (w[i].lin == lin && w[i].idx < idx)) {
            lin = w[i].lin; off = w[i].off; bit = w[i].bit; idx = w[i].idx;
        }
    }
    free(w); free(th);
    *off_out = off; *bit_out = bit;
    return lin;
}

/* Despacha entre sequencial e paralelo. THREADS=1 cai no codigo sequencial
 * original, o que torna a comparacao A/B honesta: mesma maquina, mesmos dados. */
static int conta(int ancora, int alvo, int ini, int fim,
                 int *offs, int *bits, int max, int *g, int nthr) {
    return nthr <= 1
        ? conta_solucoes(ancora, alvo, ini, fim, offs, bits, max, g)
        : conta_solucoes_par(ancora, alvo, ini, fim, offs, bits, max, g, nthr);
}

/* Default 12, teto em nucleos-2 para nao saturar a maquina em corridas longas.
 * THREADS=1 usa o caminho sequencial original, para a comparacao A/B.
 *
 * Sem argumentos: le THREADS e NUMBER_OF_PROCESSORS.
 *
 * Devolve: o numero de threads, nunca menor que 1 nem maior que nucleos-2.
 * O padrao e 12 por decisao medida; nao "otimizar" para 26.
 */
static int quantas_threads(void) {
    const char *s = getenv("NUMBER_OF_PROCESSORS");
    int nc = s ? atoi(s) : 4; if (nc < 1) nc = 4;
    int n = getenv("THREADS") ? atoi(getenv("THREADS")) : 12;
    if (n > nc - 2) n = nc - 2;
    if (n < 1) n = 1;
    return n;
}
