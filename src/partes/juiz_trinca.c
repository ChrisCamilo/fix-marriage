/* juiz_trinca.c -- parte do reparador.c: o juiz de tres partes: croma, borrao, respingo e tarja.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* O juiz que faltava, e ele veio do olho do usuario antes de vir da medida.
 *
 * A listra premia ruido: linha diferente da de cima satisfaz o criterio, e lixo
 * decodificado satisfaz trivialmente. Encadeando no IDR 3047 eu levei a listra
 * de 69,4% para 40,0% trocando borrao limpo por faixa cheia de artefato
 * colorido -- "melhorou" na metrica e piorou na imagem.
 *
 * O croma separa os tres estados, e a faixa e estreita. Medido em 12 quadros
 * verificados de dois trechos diferentes do filme, na regiao 160-639:
 *
 *     imagem real .... desvio U de 5,99 a 8,52   V de 3,40 a 7,42
 *     borrao ......... U 2,78  V 2,25   -- repetir linha achata a cor
 *     lixo ........... U 21,43 V 15,49  -- 2,5x acima do real
 *
 * Por isso e FAIXA e nao limiar: baixo demais e borrao, alto demais e lixo, e a
 * imagem verdadeira esta no meio. Ver armadilha 39. */
/* ---- o juiz de tres partes ----
 *
 * Veio da leitura do usuario sobre o IDR 3047, e cada parte corrige um jeito
 * meu de medir errado:
 *
 *  1. LIBERA  a fronteira do borrao tem que DESCER. No original o primeiro
 *             trecho grande de copia comeca na linha 292; com o candidato bom
 *             comeca na 328.
 *  2. LIMPA   a faixa liberada nao pode ter artefato. Blocagem restrita a essa
 *             faixa separa forte -- 0,97 em quadro bom, 1,34 no candidato bom,
 *             2,08 no ruim -- e eu tinha descartado a blocagem por medi-la no
 *             quadro inteiro, onde ela nao discrimina.
 *  3. INTACTA o borrao que SOBRA tem que continuar limpo. Medido: o candidato
 *             bom mantem 167 trechos com maior de 19 linhas, igual ao original;
 *             o ruim cai para 158 trechos com maior de 11. Borrao fragmentado
 *             nao e borrao, e ruido invadindo a regiao borrada.
 *
 * A terceira e a que inverte o que eu vinha fazendo: menos listra so e melhor
 * ACIMA da fronteira. Abaixo dela, a listra tem que ficar como estava. */
/* Tolerancia da comparacao entre linhas vizinhas. Era igualdade exata, e
 * igualdade exata NAO mede o borrao: mede uma coincidencia fragil.
 *
 * Medido no IDR 3047, nas linhas 400 a 1070: em 100% delas a diferenca para a
 * linha de cima e no maximo 1, mas so ~75% sao exatamente iguais, espalhadas.
 * Exigir 8 linhas exatas seguidas e um evento de sorte -- um bit de dither
 * quebra a corrida e a fronteira salta centenas de linhas. Dois quadros com o
 * MESMO borrao mediam 328 e 1080.
 *
 * Foi assim que a etapa 2 devolveu 591 candidatos "sem borrao nenhum" que, na
 * tela, sao o mesmo quadro listrado da base. TOL_COPIA=0 volta ao antigo. */



/* Blocagem: salto medio nas bordas de macrobloco contra o do interior. Num
 * quadro bom fica perto de 1,0; lixo decodificado passa de 2. */
/* Respingo de croma na faixa liberada: p99 da diferenca entre pixels VIZINHOS
 * de U e de V, o maior dos dois planos. Em histograma de 256 baldes, exato para
 * inteiros e sem ordenacao.
 *
 * Existe porque a blocagem nao pega o artefato que o olho pega. Os candidatos
 * com respingo colorido na linha da fronteira tinham blocagem MELHOR que o
 * aprovado -- 1,194 e 1,254 contra 1,375 -- porque o respingo e pequeno em area
 * e a media o dilui. O p99 do vizinho de croma, medido so na faixa liberada,
 * separa na mesma ordem do olho:
 *
 *   original (borrao liso) .... 2 / 1
 *   o candidato do olho ....... 3 / 7
 *   os dois da blocagem ....... 7 / 9  e  16 / 19
 *   o descartado pelo olho .... 14 / 14
 *
 * O teto de 8 e o dobro do pior quadro INTACTO medido (p99U ate 6, p99V ate 3,
 * em 20 faixas de 5 quadros). Isso quer dizer que nem o melhor candidato chega
 * a ter faixa liberada com cara de imagem: ele e o menos ruim, nao um acerto.
 *
 *   y0, y1  a faixa a medir, [y0, y1), em linhas do QUADRO (nao do plano)
 *
 * Devolve: o maior p99 entre os planos U e V, ou -1 quando nao da para medir --
 * sem captura, faixa curta demais ou menos de mil amostras.
 */
static int croma_salto_p99(int y0, int y1) {
    if (!cap_u || !cap_v || cap_w <= 0 || y1 > cap_h || y1 - y0 < 8) return -1;
    int cw = cap_w / 2, h0 = y0 / 2, h1 = y1 / 2, pior = -1;
    for (int p = 0; p < 2; p++) {
        const uint8_t *C = p ? cap_v : cap_u;
        int hist[256] = {0}; long n = 0;
        for (int y = h0; y < h1; y++)
            for (int x = 1; x < cw; x++) {
                int d = (int)C[(size_t)y * cw + x] - (int)C[(size_t)y * cw + x - 1];
                hist[d < 0 ? -d : d]++; n++;
            }
        if (n < 1000) return -1;
        long alvo = n - n / 100, acc = 0; int p99 = 255;
        for (int d = 0; d < 256; d++) { acc += hist[d]; if (acc >= alvo) { p99 = d; break; } }
        if (p99 > pior) pior = p99;
    }
    return pior;
}
/* Desvio padrao dos planos U e V numa faixa. E a medida calibrada da armadilha
 * 39, em 12 quadros verificados de dois trechos do filme:
 *
 *   imagem real .... U 5,99 a 8,52   V 3,40 a 7,42
 *   borrao ......... U 2,78          V 2,25
 *   lixo ........... U 21,43         V 15,49
 *
 * Repetir linha ACHATA a cor, lixo a ESTOURA, e o alvo esta no meio -- por isso
 * e faixa e nao limiar. Estava calibrada desde a armadilha 39 e o juiz nao a
 * consultava: o `croma_mb_na_faixa` mede outra coisa (variacao DENTRO do macrobloco e
 * salto entre medias de macroblocos vizinhos), nao o desvio do plano.
 *
 *   y0, y1  a faixa, [y0, y1), em linhas do quadro
 *   du, dv  recebem o desvio padrao de U e de V
 *
 * Nao devolve valor: ambos saem -1 quando nao da para medir.
 */
static void croma_desvio_plano(int y0, int y1, double *du, double *dv) {
    *du = *dv = -1;
    if (!cap_u || !cap_v || cap_w <= 0 || y1 > cap_h || y1 - y0 < 8) return;
    int cw = cap_w / 2, h0 = y0 / 2, h1 = y1 / 2;
    for (int p = 0; p < 2; p++) {
        const uint8_t *C = p ? cap_v : cap_u;
        double s = 0, s2 = 0; long n = 0;
        for (int y = h0; y < h1; y++)
            for (int x = 0; x < cw; x++) { double c = C[(size_t)y * cw + x]; s += c; s2 += c * c; n++; }
        if (n < 100) return;
        double m = s / n, var = s2 / n - m * m;
        *(p ? dv : du) = var > 0 ? sqrt(var) : 0;
    }
}

static int croma_mb_na_faixa(int y0, int y1);
static int croma_salto_p99(int y0, int y1);
static void croma_desvio_plano(int y0, int y1, double *du, double *dv);
static _Thread_local int tri_front = -1, tri_nt = -1, tri_mx = -1, tri_ln = -1, tri_lg = -1, tri_resp = -1;
static int teto_respingo = 8;   /* TETO_RESPINGO */
static int croma_faixa  = 0;   /* CROMA_FAIXA */
static int intacto_ate  = 0;   /* INTACTO_ATE: linhas que tem que ficar identicas */
static int sem_croma    = 0;   /* SEM_CROMA=1: quadro sem croma utilizavel */
static int tarja_desce  = 0;   /* TARJA_DESCE=1: guiar pela tarja, nao pela fronteira */
static int pontua_consumo = 0; /* PONTUA_CONSUMO=1: nota = bytes consumidos */
static int corte_alvo = 0;     /* CORTE_ALVO=n: o NAL do alvo cortado no byte n (avanco) */

/* Corta a amostra do alvo no byte `corte_alvo` (relativo a amostra, com o
 * prefixo de 4 bytes), reescrevendo o prefixo de tamanho -- o mesmo que o modo
 * `corta` faz. Com o dado acabando num ponto conhecido, o MB onde o
 * decodificador para diz se a leitura chegou ali no MB certo: e a ancora de
 * posicao do IDR 1773, cuja fileira 60 (tarja pura) comeca ~84 bytes antes do
 * fim nos IDRs integros (RASTREIO.md, plano 4).
 *
 *   buf  a amostra (prefixo + NAL), alterada no lugar
 *   len  o tamanho dela
 *
 * Devolve: o tamanho a decodificar -- `len` quando nao ha corte ou ele passa
 * do fim. */
static int corta_amostra(uint8_t *buf, int len) {
    if (corte_alvo <= 4 || corte_alvo >= len) return len;
    int n = corte_alvo - 4;
    buf[0] = n >> 24; buf[1] = n >> 16; buf[2] = n >> 8; buf[3] = n;
    return corte_alvo;
}
static double base_tarja_desvio = -1;
static uint8_t *img_base = NULL;  /* luma da base, so leitura nos workers */
static int janela_resp  = 64;  /* JANELA_RESP: linhas medidas a partir da base */
static _Thread_local double tri_bloc = -1, tri_tarja = -1;
/* Os numeros do croma, nao so o veredito. Sem eles o modo `trinca` so diz
 * "passou/reprovou" e nao da para ver QUAL criterio derrubou o candidato --
 * que e exatamente a informacao de que a etapa seguinte precisa. */
static _Thread_local double cr_dentro = -1, cr_p99 = -1;

/* Veredito dos criterios. Precisa da linha de base ja medida.
 *
 * Sem argumentos: le a captura da thread e o estado da base.
 *
 * Devolve: 1 quando o candidato passa em TODOS os criterios; 0 em qualquer
 * reprovacao, inclusive sem captura ou sem base medida.
 */
static int trinca_ok(void) {
    if (!cap_buf || cap_w <= 0 || base_fronteira < 0) return 0;
    /* 0. NAO ESTRAGUE O QUE JA ESTA BOM.
     *
     * Num slice CABAC tudo antes do primeiro erro esta correto, entao um flip
     * num byte que so e lido depois da linha N nao pode mexer em nada acima de
     * N. Candidato que mexe ou deslocou o estado do CABAC mais cedo do que a
     * janela diz, ou o decodificador reconstruiu outra coisa -- em qualquer dos
     * dois casos ele esta apagando imagem boa para "avancar".
     *
     * E exato: memcmp, sem calibracao e sem limiar. So existe em alvo que TEM
     * imagem boa antes do travamento, que e o caso do frame 13 (linhas 0 a 879
     * sao imagem de verdade) e nao e o caso do IDR 3047, borrado quase desde o
     * topo. INTACTO_ATE=<linha> liga. */
    if (intacto_ate > 0 && img_base &&
        memcmp(cap_buf, img_base, (size_t)cap_w * intacto_ate) != 0) return 0;
    /* Guia alternativo: a TARJA em vez da fronteira. Em alvo com tarja o estado
     * de chegada e desvio zero, e o caminho ate la e monotono -- a fronteira
     * nao e (ver o comentario do tarja_baixo_desvio). Com TARJA_DESCE=1 o criterio 1
     * passa a ser "a tarja ficou mais uniforme", e a fronteira sai do juiz. */
    if (tarja_desce) {
        double td = tarja_baixo_desvio(cap_buf, cap_w, cap_h);
        tri_tarja = td;
        if (td < 0 || td >= base_tarja_desvio) return 0;
        if (intacto_ate > 0 && img_base) return 1;  /* a invariante exata ja julgou */
    }
    int f = fronteira_borrao(cap_buf, cap_w, cap_h, 160);
    tri_front = f;
    if (!tarja_desce && f <= base_fronteira) return 0;   /* 1. tem que DESCER */
    tri_bloc = blocagem_faixa(cap_buf, cap_w, base_fronteira, f);
    if (tri_bloc > 1.45) return 0;                  /* 2a. faixa liberada LIMPA na luma */
    /* 2b. e na COR. Janela FIXA de 64 linhas a partir da fronteira da base, nao
     * a faixa que cada candidato liberou: faixa estreita concentra o respingo e
     * faixa larga o dilui, entao medir "cada um na sua" nao compara. Com a
     * janela fixa a ordem bate com a do olho; com a propria, dois candidatos
     * trocam de lugar. E a mesma licao da blocagem, que eu tinha medido no
     * quadro inteiro e so discrimina na regiao onde os candidatos atuam. */
    /* Os criterios de croma so valem em quadro que TEM croma. O frame 13 mede
     * p99 = 1 e desvio 0,4 a 0,8 do topo a base -- na imagem boa e no borrao
     * igualmente -- porque e quadro escuro de saida de fade, quase
     * monocromatico. Ali o croma nao separa nada, e a faixa calibrada em
     * quadros claros (0,70 a 1,60) reprova ate a parte BOA do proprio quadro,
     * que mede 0,10. Criterio que reprova o alvo certo nao filtra: zera.
     * TETO_RESPINGO=0 e SEM_CROMA=1 desligam os dois. */
    int jr = base_fronteira + janela_resp;
    if (jr > cap_h) jr = cap_h;
    if (teto_respingo > 0) {
        tri_resp = croma_salto_p99(base_fronteira, jr);
        if (tri_resp < 0 || tri_resp > teto_respingo) return 0;
    }
    /* 2c. desvio dos planos de croma na MESMA janela, dentro da faixa dos
     * quadros intactos (armadilha 39). Desligado por padrao, e o motivo importa:
     * e uma porta de CHEGADA, nao de passagem. Na etapa 1 do IDR 3047 a base e
     * borrao puro -- dpV 2,21 -- e TODOS os candidatos dao dpV 9 a 10; com a
     * porta ligada nenhum passaria e a etapa 1 nao teria saida. Na etapa 2,
     * partindo do candidato escolhido, 30 dos 734 entram na faixa nos dois
     * planos. Serve para escolher entre sobreviventes e para saber quando
     * chegou, nao para filtrar cedo. CROMA_FAIXA=1 liga. */
    if (croma_faixa) {
        double du, dv; croma_desvio_plano(base_fronteira, jr, &du, &dv);
        if (du < 5.99 || du > 8.52 || dv < 3.40 || dv > 7.42) return 0;
    }
    int nt, mx, ln, lg; estrutura_borrao(cap_buf, cap_w, cap_h, f, &nt, &mx, &ln, &lg);
    tri_nt = nt; tri_mx = mx; tri_ln = ln; tri_lg = lg;
    /* 3. o borrao que SOBRA tem que continuar sendo borrao: COBERTURA, so.
     *
     * A versao anterior comparava densidade de trechos, comprimento medio e
     * maior trecho. Com a tolerancia certa nada disso existe -- o borrao e UM
     * trecho unico cobrindo 99% da area abaixo da fronteira, nos tres quadros
     * de calibracao. Os 181 trechos de "maior 19" que eu media, e a
     * "fragmentacao" que reprovava o candidato descartado pelo olho (92
     * trechos, maior 11), eram artefato da igualdade exata, nao propriedade da
     * imagem. Quem reprovou aquele candidato foi a blocagem, sozinha.
     *
     * Entao o que sobra aqui e um piso barato contra o caso em que a regiao de
     * baixo deixa de ser borrao e vira outra coisa. Nao e o criterio que
     * seleciona -- esse e o 2. */
    int area = cap_h - f;
    if (area > 64) {
        double cob = (double)ln / area;
        if (cob < 0.90) return 0;
    }
    /* area <= 64 e o desfecho: nao sobrou borrao. Nao ha o que exigir de
     * "intacto" -- quem julga ai sao a blocagem e o croma, ja medidos. */
    if (sem_croma) return 1;
    return croma_mb_na_faixa(160, 640);                    /* e o croma na faixa */
}

/* Comparador do qsort para double, usado no percentil do croma.
 *
 *   a, b  ponteiros para double
 *
 * Devolve: -1, 0 ou 1. */
static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

/* Versao por MACROBLOCO. A anterior media o desvio global da faixa, que mistura
 * "a cena tem muitas cores" com "a cor esta coerente" -- ela varia 33% entre
 * quadros bons (6,29 a 8,41) e por isso a faixa saia larga demais.
 *
 * O croma e definido POR MACROBLOCO: uma predicao por MB mais um CBP que diz se
 * ha residuo DC apenas ou DC+AC. Medido em 94.080 macroblocos de 16 quadros
 * intactos, duas estatisticas separam bem e as duas sao de DUAS PONTAS:
 *
 *                        dentro do MB      p99 entre vizinhos
 *   imagem real ....... 0,91 a 1,33        8,48 a 14,31
 *   borrao ............ 0,33               3,69
 *   lixo .............. 1,78 a 2,51        27,12 a 33,59
 *
 * Borrao fica abaixo porque repetir linha achata a cor; lixo fica acima porque
 * estoura. Ver a armadilha 39 e o CRITERIOS.md.
 *
 * CROMA_DEBUG=1 imprime os valores medidos, para conferir contra a medicao
 * feita por fora -- foi a falta disso que me deixou cego na primeira versao.
 *
 *   y0, y1  a faixa a julgar, [y0, y1), em linhas do quadro
 *
 * Devolve: 1 quando a variacao dentro do macrobloco e o salto entre macroblocos
 * vizinhos ficam na faixa calibrada; 0 fora dela E tambem quando nao da para
 * medir. Os dois casos dao 0, entao um zero nao distingue "reprovou" de "nao
 * mediu" -- quem precisa da diferenca tem que olhar cap_w antes.
 */
static int croma_mb_na_faixa(int y0, int y1) {
    if (!cap_u || !cap_v || cap_w <= 0 || cap_h < y1) return 0;
    int cw = cap_w / 2, nmx = cap_w / 16;
    int nmy = (y1 - y0) / 16;
    if (nmy < 4 || nmx < 4) return 0;
    double soma_dentro = 0; int nblocos = 0;
    double *dif = malloc((size_t)nmy * nmx * sizeof(double));
    int ndif = 0;
    for (int my = 0; my < nmy; my++) {
        double ant = -1;
        for (int mx = 0; mx < nmx; mx++) {
            double s = 0, s2 = 0;
            int by = (y0 / 16 + my) * 8, bx = mx * 8;
            for (int j = 0; j < 8; j++)
                for (int i = 0; i < 8; i++) {
                    double u = cap_u[(size_t)(by + j) * cw + bx + i];
                    s += u; s2 += u * u;
                }
            double m = s / 64.0, var = s2 / 64.0 - m * m;
            soma_dentro += var > 0 ? sqrt(var) : 0; nblocos++;
            if (ant >= 0) dif[ndif++] = fabs(m - ant);
            ant = m;
        }
    }
    if (nblocos < 100 || ndif < 100) { free(dif); return 0; }
    double dentro = soma_dentro / nblocos;
    qsort(dif, ndif, sizeof(double), cmp_double);
    double p99 = dif[(int)(ndif * 0.99)];
    free(dif);
    cr_dentro = dentro; cr_p99 = p99;
    if (getenv("CROMA_DEBUG"))
        fprintf(stderr, "[croma] dentro_MB=%.2f  p99_vizinho=%.2f  (%d blocos)\n",
                dentro, p99, nblocos);
    return dentro >= 0.70 && dentro <= 1.60 && p99 >= 7.0 && p99 <= 18.0;
}



/* Diz se as trocas de uma combinacao criaram uma sequencia proibida no NAL.
 *
 *   novo   a amostra com as trocas aplicadas (prefixo AVCC de 4 bytes + NAL)
 *   orig   a mesma amostra sem as trocas
 *   len    tamanho da amostra
 *   comb   posicoes das trocas, em bits a partir do byte `ini_k`
 *   k      quantas trocas
 *
 * Proibida: 00 00 0x com x < 3 dentro do NAL. So conta a que nao existia em
 * `orig`: os 11 quadros com sequencia no arquivo cru (tools/escapes/proibidas.py) nao
 * podem reprovar toda troca feita neles.
 *
 * Devolve: 1 se alguma troca criou sequencia proibida; 0 se nao.
 */
static int cria_proibida(const uint8_t *novo, const uint8_t *orig, int len,
                         const int *comb, int k) {
    for (int q = 0; q < k; q++) {
        int b = ini_k + comb[q] / 8;
        for (int i = b - 2; i <= b; i++) {
            if (i < 4 || i + 2 >= len) continue;
            if (novo[i] == 0 && novo[i + 1] == 0 && novo[i + 2] < 3
                && !(orig[i] == 0 && orig[i + 1] == 0 && orig[i + 2] < 3))
                return 1;
        }
    }
    return 0;
}
