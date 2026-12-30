/* borda.c -- parte do reparador.c: o modo borda: juiz de borda, de ritmo e do acaso.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- juiz de borda: o modo `borda` (docs/CRITERIOS.md, "Juiz de borda") ----
 *
 * Segundo estagio sobre a saida do `avanco`: o trinca_ok aprova sem julgar as
 * fileiras entre a linha intacta e a tarja, e 259 falsos do 2342 tinham ate a
 * grade de tipos de MB igual a verdadeira (armadilha 65). As medidas sao puras,
 * no juizes.c; aqui fica a politica: quem e a referencia, m_lo, o limiar, o
 * empate. Porte do tools/medidas/juiz_borda.py (commit 11eea46, removido no
 * porte). Desde o banco de dois bits (2026-12-03) julga pela corrida limpa, e
 * vale para quadro P e B. */
typedef struct {
    long off; int bit; int mb;     /* da lista: o bit e onde o avanco disse que ele para */
    int m_c;                        /* primeiro MB que o candidato muda no base */
    int estado;                     /* -1 medido; BORDA_SEM_EFEITO; BORDA_SEM_QUADRO */
    float *ex;                      /* excesso por MB, so dos medidos */
    int corrida, total;             /* blocos limpos a partir de m_lo; blocos de m_lo ao alcance */
    int v;
    int ritmo;                      /* RITMO_*: o nivel, ou o motivo de nao haver medida */
    int irmao, m0;                  /* o irmao que acompanha; o MB da base no byte do bit */
    double r_pre, E, r;             /* razao antes do bit; bytes do irmao de m0 a m1; r exato (NAN) */
    int limpo, alcance;             /* MBs limpos desde m_c; MBs de m_c ate parar */
    double e_limpo, e_alcance;      /* quantos errados chegariam ali por acaso (NAN: sem regua) */
    char nota[400];
} BordaCand;
static BordaCand *bcs = NULL;
static int n_bcs = 0;
static int borda_alvo = -1;
static const uint8_t *borda_base = NULL;  /* so-leitura nos workers */

/* Decodifica e mede cada candidato da lista: copia do NAL do alvo com o bit
 * trocado, modo limpo, primeiro MB que muda contra o base e o excesso por MB.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `bcs`
 *
 * Devolve: NULL sempre. Preenche estado, m_c e ex de cada candidato. Bit fora
 * do NAL do alvo vira SEM QUADRO com nota: a lista e de uma busca no alvo. */
static void *worker_borda(void *p) {
    (void)p;
    cap_buf = malloc((size_t)1920 * 1088);
    int t = borda_alvo, len = ix[t].size, nmb = 120 * 68;
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_bcs) break;
        BordaCand *c = &bcs[k];
        c->m_c = -1;
        long rel = c->off - ix[t].off;
        if (rel < 0 || rel >= len) {
            c->estado = BORDA_SEM_QUADRO;
            snprintf(c->nota, sizeof c->nota, "fora do NAL do alvo");
            continue;
        }
        uint8_t *copia = malloc(len);
        memcpy(copia, arq + ix[t].off, len);
        copia[rel] ^= (uint8_t)(1 << c->bit);
        decodifica(ancora_de(t), t, copia, len, NULL);
        free(copia);
        if (cap_w != 1920 || cap_h < 1080) { c->estado = BORDA_SEM_QUADRO; continue; }
        c->m_c = borda_primeiro_mb(borda_base, cap_buf, 1920, 1080);
        if (c->m_c >= nmb) { c->estado = BORDA_SEM_EFEITO; continue; }
        c->ex = malloc(sizeof(float) * nmb);
        borda_excesso(cap_buf, 1920, 1080, BORDA_TOPO, BORDA_FUNDO, c->ex);
        c->estado = -1;
    }
    free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Imagem de um quadro, decodificado do seu IDR ate ele, com o NAL do alvo
 * opcionalmente trocado.
 *
 *   t        indice do quadro
 *   alt      NAL substituto do quadro t, ou NULL
 *   alt_len  tamanho de alt
 *
 * Devolve: copia do plano Y (1920x1080, malloc), ou NULL se o quadro nao sai. */
static uint8_t *borda_imagem(int t, const uint8_t *alt, int alt_len) {
    if (!cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    decodifica(ancora_de(t), t, alt, alt_len, NULL);
    if (cap_w != 1920 || cap_h < 1080) return NULL;
    uint8_t *y = malloc((size_t)1920 * 1080);
    memcpy(y, cap_buf, (size_t)1920 * 1080);
    return y;
}

/* Ordem de impressao: veredito, depois a corrida (maior primeiro), depois a
 * ordem da lista.
 *
 *   a, b  ponteiros para indices em bcs
 *
 * Devolve: negativo, zero ou positivo, como o qsort quer. A ordem da lista
 * desempata, para a saida nao depender das threads. */
static int cmp_borda(const void *a, const void *b) {
    const BordaCand *x = &bcs[*(const int *)a], *y = &bcs[*(const int *)b];
    if (x->v != y->v) return x->v - y->v;
    if (x->corrida != y->corrida) return y->corrida - x->corrida;
    return *(const int *)a - *(const int *)b;
}

/* Ordem decrescente de avanco, para a regua do acaso.
 *
 *   a, b  ponteiros para indices em bcs
 *
 * Devolve: como o qsort quer; empate pela ordem da lista. cmp_limpo compara o
 * avanco limpo e cmp_alcance o total. */
static int cmp_limpo(const void *a, const void *b) {
    int i = *(const int *)a, j = *(const int *)b;
    return bcs[i].limpo != bcs[j].limpo ? bcs[j].limpo - bcs[i].limpo : i - j;
}
/* Ver cmp_limpo: o mesmo, pelo avanco total.
 *
 *   a, b  ponteiros para indices em bcs
 *
 * Devolve: como o qsort quer. */
static int cmp_alcance(const void *a, const void *b) {
    int i = *(const int *)a, j = *(const int *)b;
    return bcs[i].alcance != bcs[j].alcance ? bcs[j].alcance - bcs[i].alcance : i - j;
}

/* O juiz do acaso (LABORATORIO.md 2g): preenche e_limpo e e_alcance de cada
 * medido, com a cauda da propria lista como regua. O avanco conta desde m_c, o
 * primeiro MB que o candidato muda, e nao desde m_lo como a corrida: o trecho
 * antes do bit e comum a todos e nao e merito de ninguem.
 *
 *   idx   os medidos, indices em bcs, com corrida e total ja preenchidos
 *   nm    quantos
 *   m_lo  onde a corrida comeca a contar
 *
 * Devolve: 1 se ha regua; 0 se a lista e curta (os e_* ficam NAN). */
static int acaso_borda(const int *idx, int nm, int m_lo) {
    int *o = malloc(sizeof(int) * (nm + 1));
    double *x = malloc(sizeof(double) * (nm + 1));
    memcpy(o, idx, sizeof(int) * nm);
    for (int j = 0; j < nm; j++) {
        BordaCand *c = &bcs[idx[j]];
        int fim = m_lo + BORDA_BLOCO * c->corrida;
        if (fim > c->mb) fim = c->mb;
        c->limpo = c->corrida >= 0 && fim > c->m_c ? fim - c->m_c : 0;
        c->alcance = c->mb > c->m_c ? c->mb - c->m_c : 0;
    }
    qsort(o, nm, sizeof *o, cmp_limpo);
    for (int j = 0; j < nm; j++) x[j] = bcs[o[j]].limpo;
    for (int j = 0; j < nm; j++) bcs[o[j]].e_limpo = acaso_esperados(x, nm, j);
    qsort(o, nm, sizeof *o, cmp_alcance);
    for (int j = 0; j < nm; j++) x[j] = bcs[o[j]].alcance;
    for (int j = 0; j < nm; j++) bcs[o[j]].e_alcance = acaso_esperados(x, nm, j);
    free(o); free(x);
    return nm > ACASO_MIN_LISTA;
}

/* Percentil com interpolacao linear (o padrao do numpy, que calibrou o juiz).
 *
 *   v  valores, ORDENADOS
 *   n  quantos
 *   q  o percentil, de 0 a 100
 *
 * Devolve: o percentil; NAN se n == 0. */
static double percentil(const double *v, int n, double q) {
    if (n <= 0) return NAN;
    double pos = q / 100.0 * (n - 1);
    int i = (int)pos;
    return i + 1 < n ? v[i] + (pos - i) * (v[i + 1] - v[i]) : v[n - 1];
}

/* ---- juiz de ritmo dentro do `borda` (docs/planos/fechados/PLANO_JUIZ_RITMO.md) ----
 *
 * O falso rapido demais (armadilha 69) decodifica corridas de skip/direct que
 * copiam a referencia integra: a imagem sai limpa e a corrida o elege. O que o
 * denuncia e o ritmo: quantos bytes ele gasta de m0 (o MB onde esta o bit) a m1
 * (onde para), contra o que gasta um irmao integro que acompanha o alvo antes do
 * bit. Veto, nunca nota (armadilha 53): o avanco nao muda e a corrida continua
 * decidindo entre os que o ritmo nao reprova. As medidas puras e os numeros da
 * fase 0 estao no juizes.c. */

/* Um corte: o NAL do quadro t, com um bit opcionalmente trocado, truncado em k
 * bytes. O mb e a saida. */
typedef struct { int t; int k; long rel; int bit; int mb; } RitmoCorte;
static RitmoCorte *rc_lista = NULL;
static int rc_n = 0;

/* Decodifica o quadro t com o NAL truncado em k bytes (e um bit trocado), em
 * modo NORMAL mesmo dentro do `borda`, como o modo `corta` -- foi assim que a
 * fase 0 mediu. Com PREFIXO=, os quadros anteriores a t vem do prefixo
 * sintetico (o MB alcancado e o mesmo, a imagem nao, e aqui so o MB conta).
 *
 *   t    indice do quadro
 *   k    bytes do NAL que ficam (com o prefixo de 4); acima do tamanho, o NAL todo
 *   rel  byte do bit trocado no NAL, ou -1 para nenhum; fora de [0, k) nao troca
 *   bit  o bit, 0 a 7
 *
 * Devolve: o MB alcancado (mb_alcancado). */
static int ritmo_corte_mb(int t, int k, long rel, int bit) {
    int len = ix[t].size;
    if (k > len) k = len;
    uint8_t *buf = malloc(k);
    memcpy(buf, arq + ix[t].off, k);
    if (rel >= 0 && rel < k) buf[rel] ^= (uint8_t)(1 << bit);
    int n = k - 4;
    buf[0] = n >> 24; buf[1] = n >> 16; buf[2] = n >> 8; buf[3] = n;
    int salvo = limpo_suspenso;
    limpo_suspenso = 1;
    prefixo_agora = prefixo_ritmo;
    decodifica(ancora_de(t), t, buf, k, NULL);
    prefixo_agora = 0;
    limpo_suspenso = salvo;
    free(buf);
    return mb_alcancado();
}

/* Executa os cortes de rc_lista, distribuidos entre as threads.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `rc_lista`
 *
 * Devolve: NULL sempre. Preenche o mb de cada corte. */
static void *worker_ritmo(void *p) {
    (void)p;
    for (;;) {
        int i = atomic_fetch_add(&prox_cand, 1);
        if (i >= rc_n) break;
        RitmoCorte *c = &rc_lista[i];
        c->mb = ritmo_corte_mb(c->t, c->k, c->rel, c->bit);
    }
    free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Roda uma lista de cortes em paralelo. Cada corte e independente e o
 * resultado vai para a posicao dele: a saida nao depende das threads.
 *
 *   l  os cortes
 *   n  quantos
 *
 * Devolve: nada; preenche l[i].mb. */
static void ritmo_roda(RitmoCorte *l, int n) {
    if (n <= 0) return;
    rc_lista = l; rc_n = n;
    atomic_store(&prox_cand, 0);
    int nthr = quantas_threads();
    pthread_t *th = calloc(nthr, sizeof *th);
    for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_ritmo, NULL);
    for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
    free(th);
}

/* Curva bytes -> MB de um quadro: os cortes de `passo` em `passo` ate o fim e
 * o proprio fim (a tarja de baixo so aparece no ultimo byte). */
typedef struct { int t; int n; int *b; int *m; } RitmoCurva;

/* Acrescenta a uma lista os cortes de uma curva: passo, 2*passo, ... ate `fim`,
 * e o `fim`.
 *
 *   l      lista (realocada)
 *   n      quantos ja ha (atualizado)
 *   cap    capacidade (atualizada)
 *   t      quadro
 *   fim    ultimo corte (o tamanho do NAL, para a curva inteira)
 *   passo  distancia entre cortes
 *
 * Devolve: o indice do primeiro corte acrescentado. */
static int ritmo_pontos(RitmoCorte **l, int *n, int *cap, int t, int fim, int passo) {
    int ini = *n;
    for (int k = 5 + passo; ; k += passo) {
        if (k > fim) k = fim;
        if (*n == *cap) { *cap = *cap ? 2 * *cap : 1024; *l = realloc(*l, *cap * sizeof **l); }
        (*l)[(*n)++] = (RitmoCorte){ t, k, -1, 0, -1 };
        if (k == fim) break;
    }
    return ini;
}

/* Monta uma curva com os cortes ja rodados [ini, fim) de uma lista, e com pontos
 * extras opcionais (os cortes da base em cada b0), em ordem de byte.
 *
 *   c      destino
 *   l      a lista rodada
 *   ini    primeiro corte da curva
 *   fim    um depois do ultimo
 *   xb     bytes extras, ou NULL
 *   xm     MBs extras
 *   nx     quantos extras
 *
 * Devolve: nada; preenche c (b e m em malloc). */
static void ritmo_curva(RitmoCurva *c, const RitmoCorte *l, int ini, int fim,
                        const int *xb, const int *xm, int nx) {
    int n = fim - ini + nx;
    c->b = malloc(sizeof(int) * (n + 1)); c->m = malloc(sizeof(int) * (n + 1)); c->n = 0;
    for (int i = ini; i < fim; i++) { c->b[c->n] = l[i].k; c->m[c->n++] = l[i].mb; }
    for (int i = 0; i < nx; i++) { c->b[c->n] = xb[i]; c->m[c->n++] = xm[i]; }
    for (int i = 1; i < c->n; i++)               /* insercao: poucos pontos, quase ordenados */
        for (int j = i; j > 0 && c->b[j - 1] > c->b[j]; j--) {
            int tb = c->b[j]; c->b[j] = c->b[j - 1]; c->b[j - 1] = tb;
            int tm = c->m[j]; c->m[j] = c->m[j - 1]; c->m[j - 1] = tm;
        }
}

/* Bytes que uma curva gasta de m0 a m1.
 *
 *   c   a curva
 *   m0  MB inicial
 *   m1  MB final
 *
 * Devolve: a diferenca dos bytes interpolados; NAN se um dos dois nao e
 * alcancado. */
static double ritmo_gasto(const RitmoCurva *c, double m0, double m1) {
    if (m0 < 0) return NAN;
    return ritmo_bytes(c->b, c->m, c->n, m1) - ritmo_bytes(c->b, c->m, c->n, m0);
}

/* O r exato de um candidato, para os primeiros da saida: o menor corte em que
 * ele ainda alcanca m1 - 16, em tres rodadas de 16 pontos (resolucao de ~8
 * bytes), como a fase 0.
 *
 *   t    quadro
 *   rel  byte do bit no NAL (b0)
 *   bit  o bit
 *   m1   MB onde o candidato para
 *
 * Devolve: b1, ou -1 se nem o NAL inteiro alcanca. */
static int ritmo_b1(int t, long rel, int bit, int m1) {
    int lo = (int)rel, hi = ix[t].size;
    for (int it = 0; it < 3; it++) {
        int passo = (hi - lo) / 15, primeiro = -1, antes = lo;
        if (passo < 1) passo = 1;
        for (int k = lo; ; k += passo) {
            if (k > hi) k = hi;
            if (ritmo_corte_mb(t, k, rel, bit) >= m1 - 16) { primeiro = k; break; }
            antes = k;
            if (k == hi) break;
        }
        if (primeiro < 0) return -1;
        lo = antes; hi = primeiro;
        if (hi - lo <= 8) break;
    }
    return hi;
}

static int *rb_idx = NULL;      /* candidatos (indices em bcs) do r exato */
static int rb_n = 0;

/* Calcula o r exato dos candidatos de rb_idx, distribuidos entre as threads.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e de `rb_idx`
 *
 * Devolve: NULL sempre. Preenche o r de cada candidato. */
static void *worker_ritmo_exato(void *p) {
    (void)p;
    for (;;) {
        int i = atomic_fetch_add(&prox_cand, 1);
        if (i >= rb_n) break;
        BordaCand *c = &bcs[rb_idx[i]];
        long rel = c->off - ix[borda_alvo].off;
        int b1 = ritmo_b1(borda_alvo, rel, c->bit, c->mb);
        c->r = b1 < 0 || !(c->E > 0) ? NAN : (b1 - rel) / c->E;
    }
    free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* O juiz de ritmo sobre os candidatos medidos pela borda: escolhe os irmaos,
 * monta as curvas, acha o irmao que acompanha cada candidato e faz os dois
 * cortes de cada um. BORDA_SEM_RITMO=1 desliga tudo (a saida volta a do juiz
 * de borda sozinho). RITMO_IRMAO=n forca o irmao; RITMO_REPROVA e RITMO_DUVIDA
 * mudam os limiares (0,4 e 0,6); RITMO_PASSO muda o passo das curvas (250 em
 * quadro de ate 60 KB, 500 acima). PREFIXO=arquivo (tools/buscas/prefixo.py,
 * gerado para o ultimo quadro do GOP) poe os quadros sinteticos so nos cortes:
 * mesmo MB alcancado, sem decodificar o GOP inteiro a cada corte.
 *
 *   alvo  o quadro julgado
 *   anc   o IDR do GOP
 *   resumo  destino de uma linha de resumo para o cabecalho da saida
 *   nres    tamanho de resumo
 *
 * Devolve: 1 se o ritmo rodou, 0 se ficou desligado ou sem irmao. Preenche
 * ritmo, irmao, m0, r_pre e E de cada candidato medido. */
static int ritmo_borda(int alvo, int anc, char *resumo, int nres) {
    resumo[0] = 0;
    for (int k = 0; k < n_bcs; k++) { bcs[k].ritmo = RITMO_NAO_MEDIDO; bcs[k].irmao = -1; bcs[k].r = NAN;
                                      bcs[k].r_pre = NAN; bcs[k].E = NAN; bcs[k].m0 = -1; }
    if (getenv("BORDA_SEM_RITMO") && atoi(getenv("BORDA_SEM_RITMO"))) return 0;
    time_t t0 = time(NULL);
    double lim_r = getenv("RITMO_REPROVA") ? atof(getenv("RITMO_REPROVA")) : 0.4;
    double lim_d = getenv("RITMO_DUVIDA") ? atof(getenv("RITMO_DUVIDA")) : 0.6;
    int ref_alvo = (arq[ix[alvo].off + 4] >> 5) & 3, len = ix[alvo].size;
    int fim_gop = n_ix;
    for (int k = alvo + 1; k < n_ix; k++) if (ix[k].idr) { fim_gop = k; break; }

    /* Os irmaos: mesmo GOP, mesmo nal_ref_idc, os 6 mais perto do alvo na ordem
     * de decodificacao (na fase 0 o escolhido quase sempre era vizinho, e os B
     * do comeco do GOP gastam uma fracao dos do fim). Integro = 8160 no corte
     * do NAL inteiro, como no `mapa`. */
    const int MAX_IRMAOS = 6;
    int cand_i[64], nci = 0;
    if (getenv("RITMO_IRMAO")) cand_i[nci++] = atoi(getenv("RITMO_IRMAO"));
    else
        for (int d = 1; nci < 64 && (alvo - d > anc || alvo + d < fim_gop); d++)
            for (int s = -1; s <= 1; s += 2) {
                int k = alvo + s * d;
                if (k <= anc || k >= fim_gop || nci >= 64) continue;
                if (((arq[ix[k].off + 4] >> 5) & 3) == ref_alvo) cand_i[nci++] = k;
            }
    RitmoCorte *l = calloc(nci + 1, sizeof *l);
    for (int i = 0; i < nci; i++) l[i] = (RitmoCorte){ cand_i[i], ix[cand_i[i]].size, -1, 0, -1 };
    ritmo_roda(l, nci);
    int irm[8], ni = 0;
    for (int i = 0; i < nci && ni < MAX_IRMAOS; i++) if (l[i].mb >= 8160) irm[ni++] = cand_i[i];
    free(l);
    if (!ni) {
        printf("[!] ritmo: nenhum irmao integro do mesmo tipo no GOP %d: sem juiz de ritmo\n", anc);
        snprintf(resumo, nres, "# ritmo: sem irmao integro no GOP\n");
        for (int k = 0; k < n_bcs; k++) if (bcs[k].estado == -1) bcs[k].ritmo = RITMO_SEM_IRMAO;
        return 0;
    }

    /* As curvas: a de cada irmao inteira; a da base do alvo ate o maior b0, mais
     * o corte da base em cada b0 (que da o m0 do candidato). */
    int max_b0 = 0;
    for (int k = 0; k < n_bcs; k++) {
        long rel = bcs[k].off - ix[alvo].off;
        if (bcs[k].estado == -1 && rel > max_b0) max_b0 = (int)rel;
    }
    int n = 0, cap = 0, ini_i[8], fim_i[8], ini_b, fim_b, ini_m0;
    l = NULL;
    for (int i = 0; i < ni; i++) {
        int passo = getenv("RITMO_PASSO") ? atoi(getenv("RITMO_PASSO")) : ix[irm[i]].size < 60000 ? 250 : 500;
        ini_i[i] = ritmo_pontos(&l, &n, &cap, irm[i], ix[irm[i]].size, passo);
        fim_i[i] = n;
    }
    int passo_a = getenv("RITMO_PASSO") ? atoi(getenv("RITMO_PASSO")) : len < 60000 ? 250 : 500;
    ini_b = ritmo_pontos(&l, &n, &cap, alvo, max_b0 > 5 + passo_a ? max_b0 : 5 + passo_a, passo_a);
    fim_b = n;
    /* O corte da base em b0 so depende do byte: os candidatos do mesmo byte (ate
     * 8 bits) dividem um corte. No banco do laboratorio, 4.558 candidatos em 893
     * bytes (docs/LABORATORIO.md). A curva continua com um ponto por candidato. */
    ini_m0 = n;
    int nm0 = 0, *qual = malloc(sizeof(int) * (n_bcs + 1)), *corte_de = malloc(sizeof(int) * (len + 1));
    for (int i = 0; i <= len; i++) corte_de[i] = -1;
    for (int k = 0; k < n_bcs; k++) {
        if (bcs[k].estado != -1) continue;
        long rel = bcs[k].off - ix[alvo].off;
        int *ja = rel >= 0 && rel <= len ? &corte_de[rel] : NULL;
        if (!ja || *ja < 0) {
            if (n == cap) { cap = cap ? 2 * cap : 1024; l = realloc(l, cap * sizeof *l); }
            if (ja) *ja = n;
            l[n++] = (RitmoCorte){ alvo, (int)rel, -1, 0, -1 };
        }
        qual[nm0++] = ja ? *ja : n - 1;
    }
    free(corte_de);
    ritmo_roda(l, n);
    RitmoCurva cv[8], base;
    for (int i = 0; i < ni; i++) { cv[i].t = irm[i]; ritmo_curva(&cv[i], l, ini_i[i], fim_i[i], NULL, NULL, 0); }
    int *xb = malloc(sizeof(int) * (nm0 + 1)), *xm = malloc(sizeof(int) * (nm0 + 1));
    for (int i = 0; i < nm0; i++) { xb[i] = l[qual[i]].k; xm[i] = l[qual[i]].mb; }
    free(qual);
    base.t = alvo;
    ritmo_curva(&base, l, ini_b, fim_b, xb, xm, nm0);
    for (int k = 0, j = 0; k < n_bcs; k++) if (bcs[k].estado == -1) bcs[k].m0 = xm[j++];
    free(xb); free(xm);
    int n_curvas = n;
    free(l);

    /* Por candidato: o irmao que acompanha, E, e se da para medir. */
    l = NULL; n = 0; cap = 0;
    int *pos = malloc(sizeof(int) * (n_bcs + 1));
    for (int k = 0; k < n_bcs; k++) {
        BordaCand *c = &bcs[k];
        pos[k] = -1;
        if (c->estado != -1) continue;
        double pre_a = ritmo_gasto(&base, c->m0 - RITMO_PRE, c->m0), pre_s[8];
        for (int i = 0; i < ni; i++) pre_s[i] = ritmo_gasto(&cv[i], c->m0 - RITMO_PRE, c->m0);
        int e = ritmo_irmao(ni, pre_s, pre_a, 0.5 * RITMO_PRE, &c->r_pre);
        if (e >= 0) { c->irmao = irm[e]; c->E = ritmo_gasto(&cv[e], c->m0, c->mb); }
        c->ritmo = ritmo_medivel(c->mb - c->m0, c->E, c->r_pre);
        if (c->ritmo != RITMO_OK) continue;
        long rel = c->off - ix[alvo].off;
        if (n + 2 > cap) { cap = cap ? 2 * cap : 1024; l = realloc(l, cap * sizeof *l); }
        pos[k] = n;
        l[n++] = (RitmoCorte){ alvo, (int)(rel + lim_r * c->E), rel, c->bit, -1 };
        l[n++] = (RitmoCorte){ alvo, (int)(rel + lim_d * c->E), rel, c->bit, -1 };
    }
    /* Corte alem do NAL: o candidato alcanca m1 com o NAL inteiro, entao b1 cabe
     * no limiar por construcao -- conta como alcancou, sem decodificar. */
    int nd = 0;
    RitmoCorte *ld = malloc(sizeof *ld * (n + 1));
    int *map = malloc(sizeof(int) * (n + 1));
    for (int i = 0; i < n; i++) {
        if (l[i].k >= len) { l[i].mb = 8160; map[i] = -1; continue; }
        map[i] = nd; ld[nd++] = l[i];
    }
    ritmo_roda(ld, nd);
    for (int i = 0; i < n; i++) if (map[i] >= 0) l[i].mb = ld[map[i]].mb;
    int cont[8] = { 0 };
    for (int k = 0; k < n_bcs; k++) {
        BordaCand *c = &bcs[k];
        if (pos[k] >= 0) {
            int lim = c->mb - 16;
            c->ritmo = ritmo_nivel(l[pos[k]].mb >= lim, l[pos[k] + 1].mb >= lim);
        }
        if (c->estado == -1) cont[c->ritmo]++;
    }
    free(l); free(ld); free(map); free(pos);
    for (int i = 0; i < ni; i++) { free(cv[i].b); free(cv[i].m); }
    free(base.b); free(base.m);

    char lista[128] = "";
    for (int i = 0; i < ni; i++) {
        size_t u = strlen(lista);
        snprintf(lista + u, sizeof lista - u, "%s%d", i ? " " : "", irm[i]);
    }
    printf("[+] ritmo: irmaos integros %s, %d cortes de curva e %d de candidato [%.0fs] | reprova %d, duvida %d, "
           "ok %d, sem medida %d (curto %d, irmao liso %d, nao acompanha %d, sem irmao %d)\n",
           lista, n_curvas, nd, difftime(time(NULL), t0), cont[RITMO_REPROVA], cont[RITMO_DUVIDA], cont[RITMO_OK],
           cont[RITMO_CURTO] + cont[RITMO_LISO] + cont[RITMO_NAO_ACOMPANHA] + cont[RITMO_SEM_IRMAO],
           cont[RITMO_CURTO], cont[RITMO_LISO], cont[RITMO_NAO_ACOMPANHA], cont[RITMO_SEM_IRMAO]);
    snprintf(resumo, nres, "# ritmo: irmaos %s, limiares %.2f e %.2f; reprova %d, duvida %d, ok %d, sem medida %d\n",
             lista, lim_r, lim_d, cont[RITMO_REPROVA], cont[RITMO_DUVIDA], cont[RITMO_OK],
             cont[RITMO_CURTO] + cont[RITMO_LISO] + cont[RITMO_NAO_ACOMPANHA] + cont[RITMO_SEM_IRMAO]);
    return 1;
}

static int modo_borda(int argc, char **argv) {
    const double FOLGA = 2.0, PISO = 0.05;
    const int NMB = 120 * 68, MAX_TOPO = 50, EMPATE_DIF = 2, MIN_GEN = 5, POUCOS_GEN = 20, MIN_CORRIDA = 8;
    static const char *NOME[] = { "MELHOR", "EMPATE", "DUVIDA", "REPROVADO",
                                  "SEM MEDIDA", "SEM EFEITO", "SEM QUADRO" };
    int alvo = atoi(argv[5]);
    const char *f_lista = argv[6], *saida = argc > 7 ? argv[7] : NULL;
    if (alvo < 0 || alvo >= n_ix) { fprintf(stderr, "alvo fora do indice\n"); return 1; }
    modo_limpo = 1;
    int anc = ancora_de(alvo), ref = -1;
    /* A referencia e o ultimo quadro de referencia (nal_ref_idc > 0: os P e o
     * IDR; os B deste codificador nao sao referencia) antes do alvo no GOP. Num
     * quadro B ela e o ancora FUTURO de exibicao: so tira a borda que a cena ja
     * tem, e para isso qualquer quadro vizinho serve. */
    for (int k = alvo - 1; k >= anc; k--)
        if ((arq[ix[k].off + 4] >> 5) & 3) { ref = k; break; }
    if (ref < 0) { fprintf(stderr, "o quadro %d e o proprio IDR: nao ha referencia anterior\n", alvo); return 1; }
    uint8_t *base = borda_imagem(alvo, NULL, 0);
    if (!base) { fprintf(stderr, "o quadro %d nao sai do decodificador (GOP do IDR %d)\n", alvo, anc); return 1; }
    uint8_t *yref = borda_imagem(ref, NULL, 0);
    if (!yref) { fprintf(stderr, "a referencia %d nao sai do decodificador\n", ref); return 1; }
    float *exb = malloc(sizeof(float) * NMB), *exr = malloc(sizeof(float) * NMB);
    borda_excesso(base, 1920, 1080, BORDA_TOPO, BORDA_FUNDO, exb);
    borda_excesso(yref, 1920, 1080, BORDA_TOPO, BORDA_FUNDO, exr);
    free(yref);

    FILE *f = fopen(f_lista, "r");
    if (!f) { fprintf(stderr, "nao abriu %s\n", f_lista); return 1; }
    int cap = 1024; bcs = calloc(cap, sizeof *bcs);
    char linha[512];
    while (fgets(linha, sizeof linha, f)) {
        long o; int b;
        if (sscanf(linha, "%ld %d", &o, &b) != 2) continue;
        if (n_bcs == cap) { cap *= 2; bcs = realloc(bcs, cap * sizeof *bcs); memset(bcs + n_bcs, 0, (cap - n_bcs) * sizeof *bcs); }
        BordaCand *c = &bcs[n_bcs++];
        c->off = o; c->bit = b & 7; c->mb = NMB;
        const char *m = strstr(linha, " mb ");
        if (m) sscanf(m + 4, "%d", &c->mb);
    }
    fclose(f);
    int nthr = quantas_threads();
    printf("[+] quadro %c %d (IDR %d), referencia %d: %d candidatos, %d threads\n",
           (arq[ix[alvo].off + 4] >> 5) & 3 ? 'P' : 'B', alvo, anc, ref, n_bcs, nthr);

    borda_alvo = alvo; borda_base = base;
    atomic_store(&prox_cand, 0);
    pthread_t *th = calloc(nthr, sizeof *th);
    for (int i = 0; i < nthr; i++) pthread_create(&th[i], NULL, worker_borda, NULL);
    for (int i = 0; i < nthr; i++) pthread_join(th[i], NULL);
    free(th);

    int m_lo = NMB;
    for (int k = 0; k < n_bcs; k++) if (bcs[k].estado == -1 && bcs[k].m_c < m_lo) m_lo = bcs[k].m_c;
    if (m_lo >= NMB) { fprintf(stderr, "nenhum candidato muda a imagem do quadro\n"); return 1; }

    /* O limiar sai do proprio quadro: 2x o p99 dos blocos genuinos (fileiras
     * intactas acima de m_lo, no base). No banco, 1,5x e 2x deram a verdade em
     * primeiro em todos os casos; o p95 e o p99 puros cortavam a verdade cedo
     * demais. Com 8 genuinos (o 3373, dano no topo) ainda separou; abaixo de 5
     * nao ha limiar. */
    int ng = borda_blocos(exb, exr, BORDA_TOPO * 120, 120 * (m_lo / 120), BORDA_BLOCO, NULL);
    double *gen = malloc(sizeof(double) * (ng + 1));
    borda_blocos(exb, exr, BORDA_TOPO * 120, 120 * (m_lo / 120), BORDA_BLOCO, gen);
    qsort(gen, ng, sizeof *gen, cmp_double);
    double limiar = NAN;
    int emprestado = 0;
    /* Sem genuinos no proprio quadro (dano no topo: no 3372 m_lo caiu acima da
     * fileira 11), a mesma grandeza vem de dois quadros integros: a referencia
     * contra a referencia dela, na area medida inteira. E limiar EMPRESTADO, e
     * limiar nao se transfere entre quadros: forcado nos 34 casos do banco
     * (BORDA_GENUINO_REF=1), reprovou a verdade em 3 e zerou todos em 1 -- e
     * acertou o 3372, que sem ele ficava sem medida. Por isso os melhores saem
     * como DUVIDA, para o olho, e nunca como MELHOR. */
    int forca_ref = getenv("BORDA_GENUINO_REF") && atoi(getenv("BORDA_GENUINO_REF"));
    if (ng < MIN_GEN || forca_ref) {
        int rr = -1;
        for (int k = ref - 1; k >= anc; k--)
            if ((arq[ix[k].off + 4] >> 5) & 3) { rr = k; break; }
        uint8_t *yrr = rr >= 0 ? borda_imagem(rr, NULL, 0) : NULL;
        uint8_t *yr = yrr ? borda_imagem(ref, NULL, 0) : NULL;
        if (yr) {
            float *exrr = malloc(sizeof(float) * NMB), *exr2 = malloc(sizeof(float) * NMB);
            borda_excesso(yrr, 1920, 1080, BORDA_TOPO, BORDA_FUNDO, exrr);
            borda_excesso(yr, 1920, 1080, BORDA_TOPO, BORDA_FUNDO, exr2);
            int fim = 120 * (BORDA_FUNDO + 1);
            int n2 = borda_blocos(exr2, exrr, BORDA_TOPO * 120, fim, BORDA_BLOCO, NULL);
            double *g2 = malloc(sizeof(double) * (n2 + 1));
            borda_blocos(exr2, exrr, BORDA_TOPO * 120, fim, BORDA_BLOCO, g2);
            qsort(g2, n2, sizeof *g2, cmp_double);
            limiar = FOLGA * percentil(g2, n2, 99);
            if (limiar < PISO) limiar = PISO;
            printf("[!] m_lo %d (fileira %d) | limiar %.2f EMPRESTADO: 2x o p99 de %d blocos de %d contra %d (%d genuinos "
                   "no quadro). No banco errou a verdade em 4 de 34: os melhores saem como DUVIDA\n",
                   m_lo, m_lo / 120, limiar, n2, ref, rr, ng);
            emprestado = 1;
            free(g2); free(exrr); free(exr2);
        }
        free(yrr); free(yr);
        if (isnan(limiar))
            printf("[!] m_lo %d (fileira %d) | so %d blocos genuinos e a referencia %d nao tem referencia: sem limiar, sem veredito\n",
                   m_lo, m_lo / 120, ng, ref);
    } else {
        limiar = FOLGA * percentil(gen, ng, 99);
        if (limiar < PISO) limiar = PISO;
        printf("[+] m_lo %d (fileira %d) | limiar %.2f: 2x o p99 de %d blocos genuinos%s\n", m_lo, m_lo / 120,
               limiar, ng, ng < POUCOS_GEN ? " (poucos: limiar instavel, conferir no olho)" : "");
    }
    free(gen);

    /* BORDA_PERFIL=arquivo: o excesso por MB de cada candidato medido, em
     * binario, para recalibrar fora (o limiar e a corrida nasceram assim).
     * Cabecalho: "BPF2", n, e dois mapas de NMB floats (excesso do base e da
     * referencia). Por candidato: off (int64), bit, mb, m_c (int32) e o mapa. */
    const char *perfil = getenv("BORDA_PERFIL");
    if (perfil) {
        FILE *pf = fopen(perfil, "wb");
        if (!pf) { fprintf(stderr, "nao abriu %s\n", perfil); return 1; }
        int nmed = 0;
        for (int k = 0; k < n_bcs; k++) nmed += bcs[k].estado == -1;
        fwrite("BPF2", 1, 4, pf); fwrite(&nmed, 4, 1, pf);
        fwrite(exb, 4, NMB, pf); fwrite(exr, 4, NMB, pf);
        for (int k = 0; k < n_bcs; k++) {
            BordaCand *c = &bcs[k];
            if (c->estado != -1) continue;
            int64_t o = c->off; int32_t q[3] = { c->bit, c->mb, c->m_c };
            fwrite(&o, 8, 1, pf); fwrite(q, 4, 3, pf); fwrite(c->ex, 4, NMB, pf);
        }
        fclose(pf);
        printf("[+] perfil de %d candidatos em %s\n", nmed, perfil);
    }

    /* O juiz de ritmo, antes da escolha: quem ele reprova sai da disputa, e a
     * corrida decide entre os que sobram. Se rodasse depois, so veria o MELHOR
     * -- no 2359 a borda deu 2.203 REPROVADOS de 2.204 so por nao terem a
     * maior corrida. */
    char resumo_ritmo[300];
    int com_ritmo = ritmo_borda(alvo, anc, resumo_ritmo, sizeof resumo_ritmo);

    /* Veredito pela corrida, entre os medidos. */
    int *idx = malloc(sizeof(int) * (n_bcs + 1)), nm = 0;
    for (int k = 0; k < n_bcs; k++) if (bcs[k].estado == -1) idx[nm++] = k;
    int *cor = malloc(sizeof(int) * (nm + 1)), *ver = malloc(sizeof(int) * (nm + 1));
    for (int j = 0; j < nm; j++) {
        BordaCand *c = &bcs[idx[j]];
        c->total = (c->mb - m_lo + BORDA_BLOCO - 1) / BORDA_BLOCO;
        c->corrida = isnan(limiar) ? -1 : borda_corrida(c->ex, exr, m_lo, c->mb, BORDA_BLOCO, limiar);
        cor[j] = c->ritmo == RITMO_REPROVA ? -1 : c->corrida;   /* fora da disputa; a corrida fica na saida */
    }
    /* Piso: a ordem sozinha elegeria o menos sujo mesmo sem a verdade na lista
     * (o caso da regressao: tres bits que so estragam o 2342 integro). */
    borda_veredito(nm, cor, MIN_CORRIDA, ver);
    int maior = -1;
    for (int j = 0; j < nm; j++) if (cor[j] > maior) maior = cor[j];
    if (maior >= 0 && maior < MIN_CORRIDA)
        printf("[!] nenhum candidato fica limpo por uma fileira (%d blocos; a verdade teve no minimo 15 no banco): "
               "a verdade nao deve estar na lista\n", MIN_CORRIDA);
    int vetados = 0;
    for (int j = 0; j < nm; j++) vetados += bcs[idx[j]].ritmo == RITMO_REPROVA && bcs[idx[j]].corrida >= 0;
    if (maior < 0 && vetados)   /* nao elege o melhor dos rapidos */
        printf("[!] os %d candidatos com corrida foram reprovados pelo ritmo: a verdade nao deve estar na lista\n", vetados);
    for (int j = 0; j < nm; j++) bcs[idx[j]].v = ver[j];
    for (int j = 0; j < nm; j++) {
        BordaCand *x = &bcs[idx[j]];
        if (x->ritmo != RITMO_REPROVA || x->corrida < 0) continue;
        x->v = BORDA_REPROVADO;
        size_t u = strlen(x->nota);
        snprintf(x->nota + u, sizeof x->nota - u, "%sritmo: rapido demais", u ? "; " : "");
    }
    for (int k = 0; k < n_bcs; k++) if (bcs[k].estado != -1) { bcs[k].v = bcs[k].estado; bcs[k].corrida = -1; }

    /* Os MELHOR entre si: imagens a +-2 sao EMPATE (o bin bypass, armadilha
     * 66); mais diferentes, DUVIDA. Os dois vao para o olho. */
    int *topo = malloc(sizeof(int) * (nm + 1)), nt = 0;
    for (int j = 0; j < nm; j++) if (ver[j] == BORDA_MELHOR) topo[nt++] = idx[j];
    if (nt > MAX_TOPO) { printf("[!] %d melhores: o empate so e conferido entre os %d primeiros da lista\n", nt, MAX_TOPO); nt = MAX_TOPO; }
    uint8_t **img = calloc(nt + 1, sizeof *img);
    int len = ix[alvo].size;
    for (int a = 0; a < nt; a++) {
        BordaCand *c = &bcs[topo[a]];
        uint8_t *copia = malloc(len);
        memcpy(copia, arq + ix[alvo].off, len);
        copia[c->off - ix[alvo].off] ^= (uint8_t)(1 << c->bit);
        img[a] = borda_imagem(alvo, copia, len);
        free(copia);
    }
    for (int a = 0; a < nt; a++)
        for (int b = a + 1; b < nt; b++) {
            if (!img[a] || !img[b]) continue;
            int mx = 0; long ndif = 0;
            for (size_t i = 0; i < (size_t)1920 * 1080; i++) {
                int d = abs((int)img[a][i] - (int)img[b][i]);
                if (d) { ndif++; if (d > mx) mx = d; }
            }
            int rot = mx <= EMPATE_DIF ? BORDA_EMPATE : BORDA_DUVIDA;
            int par[2] = { topo[a], topo[b] };
            for (int s = 0; s < 2; s++) {
                BordaCand *x = &bcs[par[s]], *o = &bcs[par[1 - s]];
                if (x->v != BORDA_DUVIDA) x->v = rot;
                size_t u = strlen(x->nota);
                snprintf(x->nota + u, sizeof x->nota - u, "%s%s com %ld %d: %ld pixels, max +-%d",
                         u ? "; " : "", rot == BORDA_EMPATE ? "empate" : "duvida", o->off, o->bit, ndif, mx);
            }
        }
    for (int a = 0; a < nt; a++) free(img[a]);
    if (emprestado)
        for (int j = 0; j < nm; j++) {
            BordaCand *x = &bcs[idx[j]];
            if (x->v != BORDA_MELHOR) continue;
            x->v = BORDA_DUVIDA;
            size_t u = strlen(x->nota);
            snprintf(x->nota + u, sizeof x->nota - u, "%slimiar emprestado", u ? "; " : "");
        }
    /* Ritmo entre os dois limiares: ~1% dos trechos de B integros cai ali (fase
     * 0). Nao reprova, mas o MELHOR vai para o olho. */
    for (int j = 0; j < nm; j++) {
        BordaCand *x = &bcs[idx[j]];
        if (x->ritmo != RITMO_DUVIDA || (x->v != BORDA_MELHOR && x->v != BORDA_EMPATE)) continue;
        if (x->v == BORDA_MELHOR) x->v = BORDA_DUVIDA;
        size_t u = strlen(x->nota);
        snprintf(x->nota + u, sizeof x->nota - u, "%sritmo entre os dois limiares", u ? "; " : "");
    }

    /* O acaso: MELHOR que nao anda mais do que um caminho errado andaria vai para
     * o olho. Basta uma das duas medidas: o avanco limpo separa melhor, e o total
     * vale quando um bloco genuino de borda alta corta a corrida de todos.
     * BORDA_SEM_ACASO=1 desliga (a saida volta a de antes). */
    int com_acaso = 0;
    if (!isnan(limiar) && !(getenv("BORDA_SEM_ACASO") && atoi(getenv("BORDA_SEM_ACASO")))) {
        com_acaso = acaso_borda(idx, nm, m_lo);
        int longe = 0, pr = -1;
        for (int j = 0; com_acaso && j < nm; j++) {
            BordaCand *x = &bcs[idx[j]];
            if (x->v == BORDA_REPROVADO && x->ritmo != RITMO_REPROVA && x->e_alcance < ACASO_LIM_ALCANCE) {
                longe++;
                if (pr < 0 || x->alcance > bcs[pr].alcance) pr = idx[j];
            }
            if (x->v != BORDA_MELHOR || x->e_limpo < ACASO_LIM_LIMPO || x->e_alcance < ACASO_LIM_ALCANCE) continue;
            x->v = BORDA_DUVIDA;
            size_t u = strlen(x->nota);
            snprintf(x->nota + u, sizeof x->nota - u, "%savanco que o acaso explica", u ? "; " : "");
        }
        if (longe)
            printf("[!] %d reprovado(s) pela corrida andam mais do que o acaso explica; o que vai mais longe e "
                   "%ld %d (%d MBs): conferir\n", longe, bcs[pr].off, bcs[pr].bit, bcs[pr].alcance);
        if (!com_acaso)
            printf("[!] %d candidatos medidos: lista curta, sem regua do acaso; MELHOR aqui e so o melhor da lista\n", nm);
    }

    /* A folga: a maior corrida e a maior dos que nao a alcancam. */
    int melhor = -1, segundo = -1;
    for (int j = 0; j < nm; j++) if (cor[j] > melhor) melhor = cor[j];
    for (int j = 0; j < nm; j++) if (cor[j] < melhor && cor[j] > segundo) segundo = cor[j];
    int *ord = malloc(sizeof(int) * (n_bcs + 1)), cont[7] = { 0 };
    for (int k = 0; k < n_bcs; k++) { ord[k] = k; cont[bcs[k].v]++; }
    qsort(ord, n_bcs, sizeof *ord, cmp_borda);
    /* O r exato so para os 10 primeiros medidos da saida: ~48 cortes cada. */
    if (com_ritmo) {
        rb_idx = malloc(sizeof(int) * 10); rb_n = 0;
        for (int r = 0; r < n_bcs && rb_n < 10; r++) {
            int rt = bcs[ord[r]].ritmo;
            if (rt == RITMO_OK || rt == RITMO_DUVIDA || rt == RITMO_REPROVA) rb_idx[rb_n++] = ord[r];
        }
        atomic_store(&prox_cand, 0);
        int nthr2 = quantas_threads();
        pthread_t *th2 = calloc(nthr2, sizeof *th2);
        for (int i = 0; i < nthr2; i++) pthread_create(&th2[i], NULL, worker_ritmo_exato, NULL);
        for (int i = 0; i < nthr2; i++) pthread_join(th2[i], NULL);
        free(th2); free(rb_idx); rb_idx = NULL; rb_n = 0;
    }
    printf("[+]");
    for (int v = 0, pri = 1; v < 7; v++)
        if (cont[v]) { printf("%s %s %d", pri ? "" : ",", NOME[v], cont[v]); pri = 0; }
    if (melhor >= 0) printf(" | corrida da melhor %d blocos, a seguinte %d", melhor, segundo);
    printf("\n");
    FILE *g = saida ? fopen(saida, "w") : NULL;
    if (g) {
        if (isnan(limiar)) fprintf(g, "# borda %d: sem limiar, m_lo %d\n", alvo, m_lo);
        else fprintf(g, "# borda %d: melhor %d blocos limpos, seguinte %d, m_lo %d, limiar %.2f\n",
                     alvo, melhor, segundo, m_lo, limiar);
        if (com_ritmo) fputs(resumo_ritmo, g);
        if (com_acaso)
            fprintf(g, "# acaso: regua de %d candidatos; MELHOR pede limpo < %.0e ou alcance < %.0e\n",
                    nm, ACASO_LIM_LIMPO, ACASO_LIM_ALCANCE);
    }
    static const char *RNOME[] = { "ok", "duvida", "reprova", "curto", "irmao liso", "nao acompanha",
                                   "sem irmao", "-" };
    for (int r = 0; r < n_bcs; r++) {
        BordaCand *c = &bcs[ord[r]];
        char e[32];
        if (c->corrida < 0) snprintf(e, sizeof e, "-"); else snprintf(e, sizeof e, "%d/%d", c->corrida, c->total);
        char rt[96] = "";
        if (com_ritmo && c->ritmo != RITMO_NAO_MEDIDO) {
            int med = c->ritmo == RITMO_OK || c->ritmo == RITMO_DUVIDA || c->ritmo == RITMO_REPROVA;
            char rv[24] = "", iv[24] = "";
            if (!isnan(c->r)) snprintf(rv, sizeof rv, " r %.2f", c->r);
            if (med && c->irmao >= 0) snprintf(iv, sizeof iv, " irmao %d", c->irmao);
            snprintf(rt, sizeof rt, "  ritmo %s%s%s", RNOME[c->ritmo], rv, iv);
        }
        char ac[96] = "";
        if (com_acaso && c->estado == -1)
            snprintf(ac, sizeof ac, "  acaso limpo %d %.1e alcance %d %.1e", c->limpo, c->e_limpo, c->alcance, c->e_alcance);
        char l[800];
        snprintf(l, sizeof l, "%ld %d mb %d  m_c %d  limpo %s  %s%s%s%s%s%s", c->off, c->bit, c->mb, c->m_c, e,
                 NOME[c->v], rt, ac, c->nota[0] ? "  (" : "", c->nota, c->nota[0] ? ")" : "");
        if (r < 40) printf("%s\n", l);
        if (g) fprintf(g, "%s\n", l);
    }
    if (g) fclose(g);
    for (int k = 0; k < n_bcs; k++) free(bcs[k].ex);
    free(bcs); bcs = NULL; free(base); free(exb); free(exr); free(idx); free(cor); free(ver);
    free(topo); free(img); free(ord);
    return 0;
}
