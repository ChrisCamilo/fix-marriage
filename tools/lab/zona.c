/* zona.c -- todas as combinacoes de trocas em bits suspeitos de um trecho ruim, num P ou B cujo resto esta limpo.
 *
 * A prova e o proprio quadro: so uma leitura certa (ou quase igual a ela) atravessa os milhares de bytes limpos depois do trecho e fecha os
 * 8.160 MBs com o bit de parada no lugar. Nao olha a imagem: serve mesmo com as referencias quebradas.
 *
 * uso: zona <rbsp> <bit0> <qp> <B> <cabac_init_idc> <n0> <n1> <zona> <suspeitos> <min> <max> [parte partes] [fora]
 *        zona       o 1o bit limpo do RBSP
 *        suspeitos  arquivo com um byte por bit, de 0 a zona-1: 1 = pode estar trocado
 *        min max    quantas trocas, no minimo e no maximo
 *        parte partes  so essa parte do trabalho, para cortar em corridas curtas
 *        fora       quantas trocas, alem dessas, podem cair em bit nao suspeito (padrao 0)
 * saida: "FECHA k: bits"; "k n" = leituras com k trocas; "vivas" = quantas ainda liam 0, 100, 1.000 MBs depois do trecho;
 *        "longe" = o MB mais distante a que se chegou sem fechar
 *
 * A busca e uma arvore: cada troca vem depois da anterior e antes de a leitura morrer, e o que e comum a varias se le uma vez so. Numero de
 * fios: OMP_NUM_THREADS.
 * Compilar (o zona.py faz): gcc -O3 -march=native -fopenmp -w -o zona.exe tools/lab/zona.c */
#define POR_FIO __thread
#include "leitor_pb.h"
#include <omp.h>
#define MAXK 24
static u8 *sus; static long zona; static int kmin, kmax, fmax_;
static __thread int bits[MAXK + 4]; static __thread long long conta[MAXK + 4], vivas[3]; static __thread int longe;

/* O quadro acabou certo: 8.160 MBs, o bit de parada em seguida e so zeros depois. */
static int fechou(const P *s) {
    if (s->morto || s->mb != W*H || s->pos > nbits || nbits - s->pos > 7) return 0;
    P q = *s; q.pos = s->pos - 1; if (!rd(&q)) return 0;
    while (q.pos < nbits) if (rd(&q)) return 0;
    return 1;
}
#define TROCA(x) (dado[(x) >> 3] ^= 128 >> ((x) & 7))
/* Le de g (comeco de um MB) ate morrer ou fechar, com k trocas ja feitas, f delas fora dos suspeitos, a ultima em bits[k-1]; e abre um ramo
 * em cada bit seguinte que ainda pode ser trocado. so: nao abre ramos. Devolve nada. */
static void abre(P *g, long x, int k, int f, int so) {
    P g0; int passou = -1;
    while (!g->morto && g->mb < W*H) {
        if (k < kmin && g->pos >= zona) return;     /* faltam trocas e ja nao ha onde fazer */
        int abrir = !so && x < zona && (k - f < kmax || f < fmax_);
        if (abrir) copia(&g0, g);
        le_mb(g); if (g->pos > nbits + 9) g->morto = 1;
        if (abrir) for (; x < g->pos && x < zona; x++) {
            int fora = !sus[x]; if (fora ? f >= fmax_ : k - f >= kmax) continue;
            P h; copia(&h, &g0); bits[k] = x; TROCA(x); abre(&h, x + 1, k + 1, f + fora, 0); TROCA(x);
        }
        if (passou < 0 && !g->morto && g->pos >= zona) passou = g->mb;
    }
    if (k < kmin) return;
    conta[k]++; if (passou >= 0) { vivas[0]++; vivas[1] += g->mb >= passou + 100; vivas[2] += g->mb >= passou + 1000; }
    if (fechou(g)) {
        #pragma omp critical
        { printf("FECHA %d:", k); for (int i = 0; i < k; i++) printf(" %d", bits[i]); printf("\n"); fflush(stdout); }
    } else if (g->mb > longe) longe = g->mb;
}

/* O uso do topo. Devolve 0; 1 se o uso nao serve. */
int main(int c, char **v) {
    if (c < 12) { fprintf(stderr, "uso: ver o topo do zona.c\n"); return 1; }
    long n; u8 *d0 = le(v[1], &n); while (n && !d0[n - 1]) n--; nbits = 8*n; long bit0 = atol(v[2]); QP = atoi(v[3]); TB = atoi(v[4]); MODELO = atoi(v[5]); NR[0] = atoi(v[6]); NR[1] = atoi(v[7]);
    zona = atol(v[8]); long m; sus = le(v[9], &m); kmin = atoi(v[10]); kmax = atoi(v[11]); int parte = c > 13 ? atoi(v[12]) : 0, partes = c > 13 ? atoi(v[13]) : 1; fmax_ = c > 14 ? atoi(v[14]) : 0;
    if (m < zona || kmax + fmax_ > MAXK || kmax < 3) { fprintf(stderr, "suspeitos ou trocas fora do previsto\n"); return 1; }
    HABITO = regras(1); long pode[4096]; int np = 0; for (long x = bit0; x < zona && np < 4096; x++) if (sus[x] || fmax_) pode[np++] = x;
    /* o trabalho se reparte pelas 3 primeiras trocas; com menos de 3 trocas, fica na parte 0 */
    int nt = 0, (*t)[3] = malloc(sizeof(int[3])*((long)np*np*np/6 + np*np + np + 1));
    for (int i = 0; i < np; i++) for (int j = i + 1; j < np; j++) for (int l = j + 1; l < np; l++) { t[nt][0] = i; t[nt][1] = j; t[nt++][2] = l; }
    long long C[MAXK + 4] = {0}, V3[3] = {0}; int L = 0; double t0 = omp_get_wtime();
    #pragma omp parallel
    {
        dado = malloc(n + 64); memset(dado, 0, n + 64); memcpy(dado, d0, n); P g;
        #pragma omp for schedule(dynamic, 1)
        for (int q = 0; q < nt; q++) {
            if (q % partes != parte) continue;
            int f = 0, ok = 1; long x[3]; for (int i = 0; i < 3; i++) { x[i] = pode[t[q][i]]; f += !sus[x[i]]; }
            if (f > fmax_) continue;
            inicia(&g, bit0);                       /* cada troca so vale se a leitura chegar viva a ela */
            for (int i = 0; i < 3 && ok; i++) {
                P a; for (;;) { copia(&a, &g); le_mb(&g); if (g.pos > x[i]) break; if (g.morto || g.mb == W*H) { ok = 0; break; } }
                if (ok) { bits[i] = x[i]; TROCA(x[i]); copia(&g, &a); } else { while (i--) TROCA(x[i]); break; }
            }
            if (!ok) continue;
            abre(&g, x[2] + 1, 3, f, 0); for (int i = 0; i < 3; i++) TROCA(x[i]);
        }
        #pragma omp single
        if (!parte && kmin < 3) { int a = kmax, b = fmax_; kmax = 2; fmax_ = 0; inicia(&g, bit0); abre(&g, bit0, 0, 0, 0); kmax = a; fmax_ = b; }
        #pragma omp critical
        { for (int i = 0; i < MAXK + 4; i++) C[i] += conta[i]; for (int i = 0; i < 3; i++) V3[i] += vivas[i]; if (longe > L) L = longe; }
    }
    long long tot = 0; for (int i = 0; i < MAXK + 4; i++) if (C[i]) { printf("%d %lld\n", i, C[i]); tot += C[i]; }
    double dt = omp_get_wtime() - t0; printf("vivas %lld %lld %lld\nlonge %d\ntotal %lld em %.1f s, %.0f por s\n", V3[0], V3[1], V3[2], L, tot, dt, tot/dt); return 0;
}
