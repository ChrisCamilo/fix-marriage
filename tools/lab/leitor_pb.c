/* leitor_pb.c -- 1, 2 ou 3 trocas de bit num quadro P ou B, julgadas so pela sintaxe (leitor_pb.h).
 *
 * uso: leitor_pb confere <lista>
 *        lista  uma linha por quadro: id arquivo.rbsp bit0 qp B(0/1) cabac_init_idc n0 n1
 *               (python tools/lab/guia_pb.py lista)
 *        saida  id B mb pos nbits maior_mvd maior_nivel mbs_com_dqp fim
 *               fim = 1 se leu os 8.160 MBs e o bit de parada esta no lugar, so com zeros depois
 *               HABITO=1 (ambiente) liga as regras do codificador: o que era 1 tem de seguir 1
 *      leitor_pb busca <rbsp> <bit0> <qp> <B> <modelo> <n0> <n1> <trocas> <u0> <u1> [amostra]
 *        trocas   de 1 a 6 (1 = so a primeira passada)
 *        u0 u1    o 1o bit trocado fica em [u0, u1) do RBSP; u1 = 0 vai ate onde a leitura morre,
 *                 e u0 < 0 conta bits para tras desse ponto
 *        ZONA=n (ambiente): nenhuma troca do bit n em diante, para dano que acaba num lugar sabido
 *        amostra  quantos 1os bits abrir, espacados na faixa (padrao: todos); com 3 trocas, dos
 *                 2os bits se abre 1 em PASSO2 (ambiente, padrao 1): mede o ritmo
 *
 * Cada troca a mais fica entre a anterior e o ponto em que aquele caminho morre: a busca e
 * completa para aquele numero de trocas, porque nenhuma troca depois da morte muda o que ja foi
 * lido. O estado se copia no comeco de cada MB, entao um candidato custa so o que vem depois.
 *
 * "FECHA k: bits" = le os 8.160 MBs e o bit de parada cai no lugar. "LONGE k: bits mb pos" =
 * nao fecha, mas passa do MB LONGE (ambiente, padrao 8160, isto e, so o que chega sem fechar).
 * HABITO=0 (ambiente) desliga as regras do codificador; REGRAS=n liga so algumas (leitor_pb.h).
 * Troca e no RBSP: os 03 de escape nao entram, nem se confere se a troca cria 00 00 0x.
 *
 * Compilar: gcc -O3 -march=native -fopenmp -o leitor_pb.exe tools/lab/leitor_pb.c */
#include "leitor_pb.h"
#include <omp.h>

static P *ck; static int d, longe = W*H, passo2 = 1; static long bit0, zona = 1L << 30;
static __thread long long feitas; static __thread int topo;

static int fim_certo(const P *s) {
    if (s->morto || s->mb != W*H || s->pos > nbits || nbits - s->pos > 7) return 0;
    const T *t = tr; P q = *s; q.pos = s->pos - 1; tr = t; if (!rd(&q)) return 0;
    while (q.pos < nbits) if (rd(&q)) return 0;
    return 1;
}
static inline void anda(P *w) { while (!w->morto && w->mb < W*H) { le_mb(w); if (w->pos > nbits + 9) w->morto = 1; } }
static void parte(P *w, long u, const T *t) {
    tr = t; if (u < bit0 + 9) { inicia(w, bit0); return; }
    int a = 0, b = d; while (a < b) { int m = (a + b + 1) / 2; if (ck[m].pos <= u) a = m; else b = m - 1; }
    copia(w, &ck[a]);
}
static void diz(const P *w, const T *t) {
    if (w->mb > topo) topo = w->mb;
    int f = fim_certo(w); if (!f && w->mb < longe) return;
    #pragma omp critical
    { printf("%s %d:", f ? "FECHA" : "LONGE", t->n); for (int i = 0; i < t->n; i++) printf(" %ld", t->t[i]); if (!f) printf(" | %d %ld", w->mb, w->pos); printf("\n"); fflush(stdout); }
}
/* le desde g com as trocas t; se ainda ha trocas a fazer, tenta cada bit lido depois da ultima */
static void abre(P *g, const T *t, int faltam) {
    if (!faltam) { tr = t; anda(g); feitas++; diz(g, t); return; }
    T n = *t; n.n++; long x = t->t[t->n-1] + 1; P g0;
    while (!g->morto && g->mb < W*H) {
        copia(&g0, g); tr = t; le_mb(g); if (g->pos > nbits + 9) g->morto = 1;
        for (; x < g->pos && x < nbits && x < zona; x++) {
            if (faltam > 1 && x % passo2) continue;
            n.t[n.n-1] = x; P w; if (x < bit0 + 9) parte(&w, x, &n); else copia(&w, &g0); abre(&w, &n, faltam-1);
        }
    }
    diz(g, t);
}
static int confere(const char *fn) {
    char (*l)[400] = malloc(20000*400); int n = 0; FILE *f = fopen(fn, "r"); if (!f) { perror(fn); return 1; }
    while (n < 20000 && fgets(l[n], 400, f)) n++;
    fclose(f); HABITO = regras(0);
    for (int i = 0; i < n; i++) {
        int id; char a[300]; if (sscanf(l[i], "%d %299s %ld %d %d %d %d %d", &id, a, &bit0, &QP, &TB, &MODELO, &NR[0], &NR[1]) != 8) continue;
        long t; dado = le(a, &t); while (t && !dado[t-1]) t--; nbits = 8*t; P s; inicia(&s, bit0); int mv = 0, nv = 0, dq = 0;
        while (s.mb < W*H) { le_mb(&s); if (s.morto) break; if (e_mvd > mv) mv = e_mvd; if (e_niv > nv) nv = e_niv; dq += e_dq > 0; }
        printf("%d %d %d %ld %ld %d %d %d %d\n", id, TB, s.mb, s.pos, nbits, mv, nv, dq, fim_certo(&s)); free(dado);
    }
    return 0;
}
int main(int c, char **v) {
    if (c == 3 && !strcmp(v[1], "confere")) return confere(v[2]);
    if (c < 12 || strcmp(v[1], "busca")) { fprintf(stderr, "uso: leitor_pb confere <lista> | busca <rbsp> <bit0> <qp> <B> <modelo> <n0> <n1> <trocas> <u0> <u1> [amostra]\n"); return 1; }
    long n; dado = le(v[2], &n); while (n && !dado[n-1]) n--; nbits = 8*n; bit0 = atol(v[3]); QP = atoi(v[4]); TB = atoi(v[5]); MODELO = atoi(v[6]); NR[0] = atoi(v[7]); NR[1] = atoi(v[8]);
    HABITO = regras(1);
    int k = atoi(v[9]); long u0 = atol(v[10]), u1 = atol(v[11]); if (getenv("LONGE")) longe = atoi(getenv("LONGE")); if (getenv("PASSO2")) passo2 = atoi(getenv("PASSO2"));
    if (getenv("ZONA")) zona = atol(getenv("ZONA"));
    if (k < 1 || k > MAXT) { fprintf(stderr, "trocas: 1 a %d\n", MAXT); return 1; }
    P s; inicia(&s, bit0); ck = malloc(sizeof(P)*(W*H+1));
    for (;;) { d = s.mb; ck[d] = s; if (d == W*H) break; le_mb(&s); if (s.morto || s.pos > nbits + 9) break; }
    if (d == W*H) { printf("INTEIRO: bit %ld de %ld, fim %d\n", s.pos, nbits, fim_certo(&s)); return 0; }
    long m = s.pos < nbits ? s.pos : nbits; if (!u1 || u1 > m) u1 = m; if (u1 > zona) u1 = zona; if (u0 < 0) u0 += m; if (u0 < bit0) u0 = bit0;
    long N = u1 - u0; if (N <= 0) { printf("faixa vazia\n"); return 0; }
    long am = c > 12 ? atol(v[12]) : N; if (am > N) am = N;
    printf("morre MB %d bit %ld de %ld | 1o bit em [%ld, %ld), %ld abertos\n", d, s.pos, nbits, u0, u1, am);
    long long f = 0; int b = 0; double t0 = omp_get_wtime();
    #pragma omp parallel for schedule(dynamic, 1) reduction(+:f) reduction(max:b)
    for (long i = 0; i < am; i++) { long u = u0 + (long)((i + .5)*N/am); T t = {{u}, 1}; P w; feitas = 0; topo = 0; parte(&w, u, &t); abre(&w, &t, k-1); f += feitas; if (topo > b) b = topo; tr = NULL; }
    double dt = omp_get_wtime() - t0; printf("%d trocas: %lld em %.1f s (%.0f/s), melhor MB %d\n", k, f, dt, f/dt, b);
    return 0;
}
