/* guia_busca.h -- a busca em feixe do guia_idr.c (incluido por ele).
 *
 * Um passo do MB (NPAS por MB) por vez, para todos os ramos. Em cada passo, por niveis:
 * 0 trocas novas, 1, 2, ... ate MAXT. A nota do bloco nunca e positiva, entao um ramo com
 * k trocas novas vale no maximo nota + k*log(p/(1-p)): quem ja nao alcanca o B-esimo
 * melhor do nivel anterior nao abre mais. MAXENS limita as tentativas
 * por nivel: acima dele os niveis seguintes nao abrem, sem aviso. */
#define MAXENS 40000000L
typedef struct { float nota; int pai, verdade; T t; } Cand;
typedef struct { int pai; T t; long fim; } Exp;       /* tentativa que ainda pode levar mais uma troca */
typedef struct { long t; int pai; } No;
static No *arv; static long narv, carv;
static u8 *ehv;                /* 1 nos bits trocados de proposito: so para medir */
static int cmpf(const void *a, const void *b) { float x = *(const float*)a, y = *(const float*)b; return x < y ? 1 : x > y ? -1 : 0; }

/* 1 se o ramo acertou todas as trocas ate o bit que ja leu */
static int certo(int antes, long p0, long p1, const T *t) {
    if (!antes) return 0;
    for (long p = p0; p < p1; p++) { int f = 0; for (int i = 0; i < t->n; i++) f |= t->t[i] == p; if (f != ehv[p]) return 0; }
    return 1;
}
/* o B-esimo melhor de n notas (ou -inf se n < B) */
static float corte(const Cand *c, size_t n, int B) {
    if (n < (size_t)B) return -INFINITY;
    size_t k = n > 400000 ? n / 400000 + 1 : 1, m = 0; float *v = malloc((n / k + 1) * sizeof *v);
    for (size_t i = 0; i < n; i += k) v[m++] = c[i].nota;
    qsort(v, m, sizeof *v, cmpf); size_t j = B / k; float r = v[j < m ? j : m-1]; free(v); return r;
}
#define JUNTA(V, N, C, L, NL) do { if ((N) + (NL) > (C)) { while ((N) + (NL) > (C)) (C) *= 2; V = realloc(V, (C) * sizeof *V); } memcpy(V + (N), L, (NL) * sizeof *V); (N) += (NL); } while (0)

static int busca(S *s, int argc, char **argv) {
    if (argc < 12) { fprintf(stderr, "uso: guia_idr busca <rbsp> <bit0> <qp> <guia> <verdade> <bit_ini> <n_mb> <B> <sigma> <p>\n"); return 1; }
    long n; gY = le(argv[5], &n); gU = gY + W*H*256; gV = gU + W*H*64;
    ehv = calloc(1, nbits + 4096); long tot = 0, ini = atol(argv[7]);
    if (strcmp(argv[6], "-")) { FILE *f = fopen(argv[6], "r"); long x; while (fscanf(f, "%ld", &x) == 1) { ehv[x] = 1; tot++; } fclose(f); }
    int nmb = atoi(argv[8]), B = atoi(argv[9]); double sg = atof(argv[10]), p = atof(argv[11]);
    SIG2 = 1 / (2*sg*sg); TETO = 6; LP = log(p); LQ = log(1-p); double PT = LP - LQ;
    if (usa_guia) tabelas_guia();
    /* ate o MB em que o 1o bit suspeito seria lido, direto */
    static S g; static Lin l0; for (;;) { g = *s; l0 = *s->q; g.q = &l0; int e; for (e = 0; e < NPAS; e++) { passo(&g, e); if (g.morto || g.pos > ini) break; } if (e < NPAS) break; Lin *q = s->q; *q = l0; *s = g; s->q = q; }
    s->nota = 0; s->verdade = 1;
    printf("comeca no MB %d, bit %ld; %ld trocas de proposito\n", s->mb, s->pos, tot);
    S *a = malloc(sizeof(S)*B), *b = malloc(sizeof(S)*B); Lin *la = malloc(sizeof(Lin)*B), *lb = malloc(sizeof(Lin)*B);
    a[0] = *s; la[0] = *s->q; a[0].q = &la[0]; int na = 1, mb0 = s->mb, perdeu = -1;
    size_t cap = 1 << 16, cx = 1 << 16, cy = 1 << 16; Cand *cd = malloc(cap*sizeof *cd); Exp *ex = malloc(cx*sizeof *ex), *ey = malloc(cy*sizeof *ey);
    carv = 1 << 20; arv = malloc(carv*sizeof *arv);
    for (int m = 0; m < nmb && na; m++) {
        for (int e = 0; e < NPAS; e++) {
            size_t nc = 0, nx = 0, ny; float cor = -INFINITY;
            for (int k = 0; k <= MAXT; k++) {
                /* as tentativas do nivel k: cada uma do nivel anterior com mais uma troca num bit que ela leu depois da ultima */
                long tent = 0; ny = 0; size_t nf = k ? nx : (size_t)na;
                if (k) { for (size_t i = 0; i < nx; i++) { long u = ex[i].t.n ? ex[i].t.t[ex[i].t.n-1] + 1 : a[ex[i].pai].pos; if (u < ini) u = ini; if (ex[i].fim > u) tent += ex[i].fim - u; } if (!tent || tent > MAXENS) break; }
                double lim = cor - PT;                   /* so guarda para expandir quem ainda pode entrar com mais uma */
                #pragma omp parallel
                {
                    size_t lc = 0, lcap = 4096, lx = 0, lxc = 4096; Cand *l = malloc(lcap*sizeof *l); Exp *z = malloc(lxc*sizeof *z); S w;
                    #pragma omp for schedule(dynamic, 8)
                    for (size_t i = 0; i < nf; i++) {
                        T t; int pai; long u, fim;
                        if (k) { t = ex[i].t; pai = ex[i].pai; u = t.n ? t.t[t.n-1] + 1 : a[pai].pos; if (u < ini) u = ini; fim = ex[i].fim; t.n++; }
                        else { memset(&t, 0, sizeof t); pai = i; u = 0; fim = 1; }
                        double teto = a[pai].nota + k*PT;
                        for (; u < fim; u++) {
                            if (k) t.t[k-1] = u;
                            w = a[pai]; tr = &t; ensaio = 1; passo(&w, e); ensaio = 0; tr = NULL;
                            if (!w.morto) { double nt = w.nota + k*PT + (w.pos - a[pai].pos)*LQ;
                                if (nt > cor) { if (lc == lcap) l = realloc(l, (lcap *= 2)*sizeof *l); l[lc].nota = nt; l[lc].pai = pai; l[lc].t = t; l[lc].verdade = certo(a[pai].verdade, a[pai].pos, w.pos, &t); lc++; } }
                            if (k < MAXT && teto > lim && w.pos > (k ? u+1 : a[pai].pos) && w.pos > ini) { if (lx == lxc) z = realloc(z, (lxc *= 2)*sizeof *z); z[lx].pai = pai; z[lx].t = t; z[lx].fim = w.pos > a[pai].pos + 300 ? a[pai].pos + 300 : w.pos; lx++; }
                        }
                    }
                    #pragma omp critical
                    { JUNTA(cd, nc, cap, l, lc); JUNTA(ey, ny, cy, z, lx); }
                    free(l); free(z);
                }
                cor = corte(cd, nc, B); size_t j = 0;
                for (size_t i = 0; i < ny; i++) if (a[ey[i].pai].nota + (k+1)*PT > cor) ey[j++] = ey[i];
                { Exp *t = ex; ex = ey; ey = t; size_t c = cx; cx = cy; cy = c; } nx = j;
            }
            size_t j = 0; for (size_t i = 0; i < nc; i++) if (cd[i].nota >= cor && j < (size_t)B) cd[j++] = cd[i];
            int nb = j;
            if (narv + (long)nb*MAXT > carv) { while (narv + (long)nb*MAXT > carv) carv *= 2; arv = realloc(arv, carv*sizeof *arv); }
            for (int i = 0; i < nb; i++) { int no = a[cd[i].pai].no; for (int k = 0; k < cd[i].t.n; k++) { arv[narv].t = cd[i].t.t[k]; arv[narv].pai = no; no = narv++; } b[i].no = no; }
            #pragma omp parallel for schedule(static)
            for (int i = 0; i < nb; i++) {
                int no = b[i].no; b[i] = a[cd[i].pai]; tr = &cd[i].t; novo = e == NPAS-1 ? &lb[i] : NULL; passo(&b[i], e); tr = NULL; novo = NULL;
                b[i].no = no; b[i].nota = cd[i].nota; b[i].verdade = cd[i].verdade;
            }
            { S *t = a; a = b; b = t; } na = nb; if (e == NPAS-1) { Lin *t = la; la = lb; lb = t; }
            if (perdeu < 0) { int v = 0; for (int i = 0; i < na; i++) v |= a[i].verdade; if (!v) { perdeu = m; printf("A VERDADE SAIU DO FEIXE no MB %d (o %do), passo %d\n", mb0+m, m, e); } }
            if (!na) { printf("todos os ramos morreram no MB %d\n", mb0+m); break; }
        }
        if (!na) break;
        int best = 0, rk = -1; double nv = -1e300; for (int i = 1; i < na; i++) if (a[i].nota > a[best].nota) best = i;
        for (int i = 0; i < na; i++) if (a[i].verdade && a[i].nota > nv) nv = a[i].nota;
        if (nv > -1e299) { rk = 0; for (int i = 0; i < na; i++) rk += a[i].nota > nv; }
        if (m % 5 == 4 || m == nmb-1 || getenv("TUDO")) { int nt = 0; for (int x = a[best].no; x >= 0; x = arv[x].pai) nt++; printf("MB %d (%d): bit %ld, melhor nota %.0f com %d trocas; a verdade e a %d\n", a[best].mb-1, m+1, a[best].pos, a[best].nota, nt, rk < 0 ? -1 : rk+1); fflush(stdout); }
        if (perdeu >= 0 && m > perdeu + 10) break;
    }
    if (na) {
        int best = 0, nt = 0, ok = 0; for (int i = 1; i < na; i++) if (a[i].nota > a[best].nota) best = i;
        long lidos = 0; for (int x = a[best].no; x >= 0; x = arv[x].pai) { nt++; ok += ehv[arv[x].t]; fprintf(stderr, "%ld\n", arv[x].t); } for (long q = ini; q < a[best].pos; q++) lidos += ehv[q];
        printf("RESULTADO: %s; o melhor ramo tem %d trocas, %d certas, de %ld verdadeiras no trecho lido (bits %ld-%ld)\n", a[best].verdade ? "TODAS CERTAS" : "errado", nt, ok, lidos, ini, a[best].pos);
    }
    return 0;
}
