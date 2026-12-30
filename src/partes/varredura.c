/* varredura.c -- parte do reparador.c: a enumeracao em paralelo (varre_par) e os pares de bits.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- enumeracao exaustiva paralela ----
 * Cada worker tem decoder proprio (_Thread_local) e sua copia mutavel do NAL,
 * passada via o parametro `alt` que ja existia: nada compartilhado e escrito,
 * `arq` fica so-leitura. Os candidatos saem de um contador atomico, e nao de
 * blocos fixos, porque o custo varia muito com a posicao do bit -- um flip no
 * inicio faz o decoder abortar cedo, no fim faz percorrer o frame inteiro.
 *
 * Determinismo: no fim as solucoes sao ordenadas pelo indice do candidato, que
 * e a mesma ordem da varredura sequencial. O resultado e identico para qualquer
 * numero de threads, por construcao e nao por sorte de escalonamento. */

typedef struct { int idx, off, bit; double m; } Sol;

typedef struct {
    int ancora, alvo, ini;
    int quebra, primeiro, metrica;
    Sol *sol; int n, cap;
    int total;
} Worker;

static _Atomic int prox_cand;
static _Atomic int menor_aceito;
static int n_cand;

/* ============================ OS WORKERS ============================
 *
 * Os nove seguem o mesmo esqueleto, e a reescrita do item 7 vai unifica-lo:
 *
 *   1. aloca buffers PROPRIOS -- copia do NAL e cap_buf. Nada compartilhado.
 *   2. puxa o proximo indice de um contador atomico, ate acabar.
 *   3. aplica o flip na copia, decodifica a cadeia desde a ancora, pontua,
 *      e devolve a copia ao estado anterior.
 *
 * Todos recebem `void *p` e devolvem NULL: a assinatura e imposta pelo
 * pthread_create, nao pelo problema. Alguns leem a tarefa de uma struct em `p`,
 * outros de variaveis globais preenchidas antes do disparo -- a diferenca esta
 * anotada em cada um.
 *
 * O determinismo NAO vem de sorte de escalonamento: os candidatos sao numerados
 * na ordem sequencial, distribuidos por contador atomico e a saida e ordenada
 * pelo indice no fim. Ver a secao 7 do AGENTS.md, e nao mexer nisso sem provar
 * com THREADS=1.
 * ==================================================================== */

/* Varre 1 bit por candidato numa faixa, para o modo `unico` e o `varre_par`.
 *
 *   p  ignorado; a tarefa vem de `prox_cand` e das globais da varredura
 *
 * Pontua: aceita ou rejeita segundo o criterio de `decodifica`, e opcionalmente
 * mede a blocagem. Suporta parada antecipada pela regra do menor indice --
 * achar em k para de puxar indices >= k, mas termina os menores que ja estao em
 * voo. Nunca "a primeira que chegar": ha quadros com milhares de solucoes e a
 * escolha por chegada pegaria bit errado.
 *
 *   p  ignorado; a tarefa vem do contador atomico e das globais da varredura
 *
 * Devolve: NULL sempre. A assinatura e imposta pelo pthread_create.
 */
static void *worker_varre(void *p) {
    Worker *w = p;
    int len = ix[w->alvo].size;
    uint8_t *copia = malloc(len);
    memcpy(copia, arq + ix[w->alvo].off, len);
    if (w->metrica) cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        int k = atomic_fetch_add(&prox_cand, 1);
        if (k >= n_cand) break;
        /* Regra do menor indice: com parada antecipada, so interessa candidato
         * anterior ao melhor ja achado. Garante o mesmo resultado da varredura
         * sequencial, independente do escalonamento. */
        if (w->primeiro && k >= atomic_load(&menor_aceito)) break;
        int off = w->ini + k / 8, bit = k % 8;
        copia[off] ^= (1 << bit);
        int r = decodifica(w->ancora, w->alvo, copia, len, NULL);
        int aceita = w->quebra ? (r != 0) : (r == 0);
        double m = (aceita && w->metrica && r == 0) ? blocagem(cap_buf, cap_w, cap_h) : 0;
        copia[off] ^= (1 << bit);
        if (aceita) {
            w->total++;
            if (w->n < w->cap) {
                w->sol[w->n].idx = k; w->sol[w->n].off = off;
                w->sol[w->n].bit = bit; w->sol[w->n].m = m; w->n++;
            }
            if (w->primeiro) {
                int cur = atomic_load(&menor_aceito);
                while (k < cur && !atomic_compare_exchange_weak(&menor_aceito, &cur, k)) { }
            }
        }
    }
    free(copia);
    if (cap_buf) { free(cap_buf); cap_buf = NULL; }
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Comparador do qsort: ordena solucoes pelo indice do candidato.
 *
 *   a, b  ponteiros para Sol
 *
 * Devolve: -1, 0 ou 1. A ordem do INDICE, e nao a de chegada, e o que torna a
 * saida paralela identica a sequencial -- ver a regra do menor indice na secao
 * 7 do AGENTS.md. */
static int cmp_sol(const void *a, const void *b) {
    int x = ((const Sol *)a)->idx, y = ((const Sol *)b)->idx;
    return (x > y) - (x < y);
}

/* Varre [ini,fim) em paralelo. `quebra`: aceita quem QUEBRA o decode em vez de
 * quem fecha. `primeiro`: para no menor indice aceito. `metrica`: calcula a
 * blocagem da imagem de cada aceito. Devolve o total aceito e preenche `saida`
 * ordenada por indice, que e a ordem da varredura sequencial. */
static int varre_par(int ancora, int alvo, int ini, int fim,
                     int quebra, int primeiro, int metrica,
                     Sol *saida, int max_saida, int nthr) {
    if (fim <= ini) return 0;
    n_cand = (fim - ini) * 8;
    atomic_store(&prox_cand, 0);
    atomic_store(&menor_aceito, n_cand);

    int cap = primeiro ? 64 : (max_saida < 4096 ? 4096 : max_saida);
    Worker *w = calloc(nthr, sizeof *w);
    pthread_t *th = calloc(nthr, sizeof *th);
    for (int i = 0; i < nthr; i++) {
        w[i].ancora = ancora; w[i].alvo = alvo; w[i].ini = ini;
        w[i].quebra = quebra; w[i].primeiro = primeiro; w[i].metrica = metrica;
        w[i].cap = cap; w[i].sol = malloc((size_t)cap * sizeof(Sol));
        pthread_create(&th[i], NULL, worker_varre, &w[i]);
    }
    int total = 0, nsol = 0;
    for (int i = 0; i < nthr; i++) {
        pthread_join(th[i], NULL);
        total += w[i].total; nsol += w[i].n;
    }
    Sol *todas = malloc((size_t)(nsol ? nsol : 1) * sizeof(Sol));
    int k = 0;
    for (int i = 0; i < nthr; i++)
        for (int j = 0; j < w[i].n; j++) todas[k++] = w[i].sol[j];
    qsort(todas, nsol, sizeof(Sol), cmp_sol);
    for (int i = 0; i < nsol && i < max_saida; i++) saida[i] = todas[i];
    if (primeiro && nsol > 1) total = 1;      /* so o menor indice conta */
    free(todas);
    for (int i = 0; i < nthr; i++) free(w[i].sol);
    free(w); free(th);
    return total;
}

static int conta_solucoes_par(int ancora, int alvo, int ini, int fim,
                              int *offs, int *bits, int max, int *guardados,
                              int nthr) {
    if (fim <= ini) return 0;
    int cap = (fim - ini) * 8;
    Sol *s = malloc((size_t)cap * sizeof(Sol));
    int total = varre_par(ancora, alvo, ini, fim, 0, 0, 0, s, cap, nthr);
    int n = total < cap ? total : cap;
    for (int i = 0; i < n; i++)
        if (*guardados < max) {
            offs[*guardados] = s[i].off; bits[*guardados] = s[i].bit; (*guardados)++;
        }
    free(s);
    return total;
}

/* ---- modo varre2: pares de bits ----
 * So faz sentido depois que o de 1 bit devolve zero: ai o dano e multiplo e a
 * busca linear nao alcanca. O custo e quadratico, entao vale apenas para NAL
 * pequeno -- o frame 3443 tem 261 bytes, que sao 2 milhoes de pares; um IDR de
 * 220 mil bytes seriam 10^12, que e o "programa de meses" a evitar.
 *
 * Determinismo: cada par recebe um indice unico k, distribuido por contador
 * atomico, e a saida sai ordenada por esse indice. Mesma regra da varredura de
 * 1 bit. */
static int alvo2;
static int n_bits2;
static _Atomic long prox_par;
static long n_pares;
static _Atomic int achados2;
typedef struct { int a, b; } Par;
static Par pares[4096];
static _Atomic int n_pares_achados;

/* Varre PARES de bits, para o modo `varre2`.
 *
 *   p  ignorado; a tarefa vem de `prox_par` e de `pares`
 *
 * Pontua: aceita ou rejeita. Os pares vem pre-gerados num vetor global de teto
 * FIXO (4096) -- faixa maior que isso trunca em silencio.
 *
 *   p  ignorado; a tarefa vem de `prox_par` e do vetor `pares`
 *
 * Devolve: NULL sempre.
 */
static void *worker_par2(void *p) {
    (void)p;
    int alvo = alvo2, len = ix[alvo].size, anc = ancora_de(alvo);
    uint8_t *copia = malloc(len);
    cap_buf = malloc((size_t)1920 * 1088);
    for (;;) {
        long k = atomic_fetch_add(&prox_par, 1);
        if (k >= n_pares) break;
        /* k -> (i, j) com i < j, sem tabela: percorre triangular */
        long i = 0, resto = k;
        while (resto >= n_bits2 - i - 1) { resto -= n_bits2 - i - 1; i++; }
        long j = i + 1 + resto;
        memcpy(copia, arq + ix[alvo].off, len);
        copia[5 + i / 8] ^= (1 << (i % 8));
        copia[5 + j / 8] ^= (1 << (j % 8));
        if (decodifica(anc, alvo, copia, len, NULL) == 0) {
            int n = atomic_fetch_add(&n_pares_achados, 1);
            if (n < 4096) { pares[n].a = (int)i; pares[n].b = (int)j; }
        }
    }
    free(copia); free(cap_buf); cap_buf = NULL;
    if (ctx) { avcodec_free_context(&ctx); ctx = NULL; }
    return NULL;
}

/* Varredura exaustiva de k bits numa faixa. Nasceu dos 17 IDRs que nao produzem
 * imagem: todos morrem entre o byte 10 e o 12, ou seja o dano cabe em poucas
 * dezenas de bits. Varrer o NAL inteiro atras de 1 bit, como ja se fez tres
 * vezes nesse grupo, cobre 2 milhoes de posicoes irrelevantes e nenhuma
 * combinacao. Aqui a faixa e minuscula e a profundidade e que cresce.
 *
 * As combinacoes sao pre-geradas em ordem lexicografica num vetor, e os workers
 * puxam indice do contador atomico. A ordem do vetor E a ordem sequencial, entao
 * o resultado nao depende de escalonamento. */
static int   alvok, prof_k, ini_k, nbits_k;
/* Aceite alternativo: em vez de exigir decodificacao limpa do NAL inteiro,
 * aceita a combinacao que faz o quadro PRODUZIR IMAGEM. Nos 17 IDRs que
 * morrem no byte ~10, exigir NAL perfeito confunde duas perguntas: o
 * cabecalho e consertavel, e o corpo esta sao. Esta flag separa as duas. */
static int   aceita_imagem = 0;

/* cap_w > 0 NAO significa que existe imagem: o decoder emite quadro de
 * ocultacao cinza, campo constante 128, e isso e a armadilha 1. O aceite por
 * imagem exige campo nao constante -- amostra esparsa basta, porque o quadro
 * de ocultacao e uniforme byte a byte. */
static int  *combos_k;
static long  n_combos;
static _Atomic long prox_combo;
/* Sem teto fixo: o varre1 ja tinha esse bug e foi corrigido; aqui ficou. No
 * frame 11 a janela [5,200) achou 22.243 solucoes e o arquivo saiu com 4.096,
 * as primeiras por indice de combinacao -- ou seja, enviesadas para o comeco da
 * janela, que e exatamente onde menos se quer truncar. */
static int  *achk = NULL;
static long *achk_c = NULL;
static long  achk_cap = 0;
static _Atomic int n_achk;

static int *placar = NULL;      /* pontuacao por combinacao, modo avanco */
static int piso_tarja = 0;      /* PISO_TARJA=1: sem tarja 16 nao ha pontuacao */
static int piso_topo  = 0;      /* PISO_TOPO=1: tarja de CIMA uniforme */
static int piso_base  = 0;      /* PISO_BASE=1: tarja de BAIXO uniforme, valor livre */
static int consumo_t  = 0;      /* CONSUMO=n: quadro de conteudo real que fecha truncado em n bytes e atalho (veto) */
static int iguais     = 0;      /* IGUAIS=1: grava tambem quem empata com a base */
static int piso_croma = 0;      /* PISO_CROMA=1: desvio de croma dentro da faixa real */
static int piso_trinca = 0;     /* PISO_TRINCA=1: libera + limpa + borrao intacto */
static int permite_proibida = 0; /* PERMITE_PROIBIDA=1: aceita troca que cria 00 00 0x no NAL */
static int base_fronteira = -1; /* fronteira do borrao sem nenhum flip */
static int base_ntrechos = -1, base_maior = -1, base_linhas = -1, base_longos = -1;
