/* idr_pares.c -- 1 e 2 trocas de bit num IDR, julgadas so pela sintaxe, com o leitor do guia_idr.c.
 *
 * O leitor guarda o estado no comeco de cada MB, entao um candidato custa so o que vem
 * depois do bit trocado. A leitura morre no que so o lixo faz (guia_idr.c): mb_qp_delta != 0,
 * I_PCM, modo sem vizinho, fim de slice fora de hora, e brilho ou cor fora da faixa do video
 * (FAIXA=0 desliga), e bloco marcado com dados que vem vazio (HABITO=0 desliga). "Fecha" = le os 8.160 MBs e
 * acaba no fim dos dados. "Chega" = le os 8.160 MBs e acaba antes (o IDR 0, integro, e
 * assim: o resto do NAL e enchimento). Nao olha imagem.
 *
 * uso: idr_pares <rbsp> <bit0> <qp> <janela> <amostra> [u0 u1]
 *        rbsp bit0 qp  do guia_idr.py rbsp
 *        janela        o 1o bit fica nos ultimos tantos bytes antes de onde a leitura morre
 *        amostra       quantos 1os bits abrem pares, espacados na janela (0 = nenhum): mede o
 *                      ritmo. O 2o bit e qualquer um dali ate onde aquele caminho morre
 *        u0 u1         em vez da janela, 1o bit em [u0, u1) do RBSP
 * Troca e no RBSP: os bytes 03 de escape nao entram, nem se confere se a troca cria 00 00 0x.
 *
 * Compilar: gcc -O3 -march=native -fopenmp -o idr_pares.exe tools/lab/idr_pares.c -lm
 * PORTA=mb,b0,b1 mostra tambem os pares em que m4 chega ao MB <mb>, tendo comecado a fileira 60
 *   entre os bits b0 e b1: a tarja de baixo no lugar dela, para IDR com mais dano no fim.
 *   Linha "PASSA 2: u v mb pos bit60 m4", m4 = 1o MB I4x4 da fileira 60 em diante, ou o MB
 *   em que a leitura parou (a tarja so tem I16x16): ate m4 a leitura parece tarja.
 * OMP_NUM_THREADS limita as threads. Corrida longa, que salva e retoma:
 * tools/buscas/pares_idr.py. */
#define main main_guia
#include "guia_idr.c"
#undef main
#include <omp.h>

static S *ck; static Lin *cl; static int d; static long bit0;
static __thread long p60; static __thread int m4;   /* onde comeca a fileira 60; 1o MB I4x4 dali em diante */
/* 0 = morreu, 1 = chega, 2 = fecha */
static int anda(S *w) {
    p60 = -1; m4 = 0;
    while (w->mb < W*H) { if (w->mb == 60*W) p60 = w->pos; for (int e = 0; e < NPAS; e++) { passo(w, e); if (w->pos > nbits + 16) w->morto = 1; if (w->morto) return 0; } if (w->mb > 60*W && !m4 && w->li4) m4 = w->mb - 1; }
    return w->pos >= nbits - 16 ? 2 : 1;
}
/* o estado no ultimo MB que comeca antes do bit u; se u e dos 9 bits da partida, parte de novo com a troca */
static void parte(S *w, Lin *l, long u, const T *t) {
    tr = t;
    if (u < bit0 + 9) { inicia(w, bit0); *l = *w->q; free(w->q); w->q = l; return; }
    int a = 0, b = d; while (a < b) { int m = (a + b + 1) / 2; if (ck[m].pos <= u) a = m; else b = m - 1; }
    *w = ck[a]; *l = cl[a]; w->q = l;
}
int main(int c, char **v) {
    if (c < 6) { fprintf(stderr, "uso: idr_pares <rbsp> <bit0> <qp> <janela> <amostra> [u0 u1]\n"); return 1; }
    long n; dado = le(v[1], &n); nbits = 8*n; bit0 = atol(v[2]); QP = atoi(v[3]);
    { int q = QP + CHROMA_OFF; QPC = QPCT[q<0?0:q>51?51:q]; }
    faixa = !getenv("FAIXA") || atoi(getenv("FAIXA")); habito = !getenv("HABITO") || atoi(getenv("HABITO"));
    static S s; inicia(&s, bit0); ck = malloc(sizeof(S)*(W*H+1)); cl = malloc(sizeof(Lin)*(W*H+1));
    for (;;) { d = s.mb; ck[d] = s; cl[d] = *s.q; ck[d].q = &cl[d]; if (d == W*H) break; int e; for (e = 0; e < NPAS && !s.morto; e++) passo(&s, e); if (s.morto) break; }
    if (d == W*H) { printf("INTEIRO: bit %ld de %ld\n", s.pos, nbits); return 0; }
    long u0 = s.pos - 8*atol(v[4]), u1 = s.pos; if (u0 < bit0) u0 = bit0; if (c > 7) { u0 = atol(v[6]); u1 = atol(v[7]); }
    long N = u1 - u0, *fim = malloc((N+1)*sizeof *fim), fecha = 0; int melhor = 0; double t0 = omp_get_wtime();
    #pragma omp parallel for schedule(dynamic, 64) reduction(+:fecha) reduction(max:melhor)
    for (long i = 0; i < N; i++) { S w; Lin l; T t = {{u0+i}, 1}; parte(&w, &l, u0+i, &t); int r = anda(&w); if (r) { fecha += r == 2;
        #pragma omp critical
        printf("%s 1: %ld\n", r == 2 ? "FECHA" : "CHEGA", u0+i); } tr = NULL; fim[i] = w.pos; if (w.mb > melhor) melhor = w.mb; }
    double t1 = omp_get_wtime() - t0; long long p = 0, p3 = 0, p10 = 0;
    for (long i = 0; i < N; i++) { long g = fim[i] - (u0+i) - 1; if (g > 0) { p += g; if (u0+i >= s.pos-2400) p3 += g; if (u0+i >= s.pos-8000) p10 += g; } }
    printf("morre MB %d byte %ld de %ld bit %ld | 1 bit: %ld em %.1f s, fecha %ld, melhor MB %d | pares: %lld (300 B %lld, 1000 B %lld)\n", d, s.pos/8, n, s.pos, N, t1, fecha, melhor, p, p3, p10);
    int pm = 0; long pa = 0, pb = 0; if (getenv("PORTA")) sscanf(getenv("PORTA"), "%d,%ld,%ld", &pm, &pa, &pb);
    int am = atoi(v[5]), b2 = 0; long long f = 0; long f2 = 0; if (am > N) am = N; if (!am) return 0; t0 = omp_get_wtime();
    #pragma omp parallel for schedule(dynamic, 1) reduction(+:f,f2) reduction(max:b2)
    for (int k = 0; k < am; k++) {
        long u = u0 + (long)((k + .5)*N/am), x = u + 1; S g, g0; Lin lg, l0; T t = {{u}, 1}; parte(&g, &lg, u, &t);
        while (!g.morto && g.mb < W*H) {
            g0 = g; l0 = lg; g0.q = &l0; tr = &t; for (int e = 0; e < NPAS && !g.morto; e++) passo(&g, e);
            for (; x < g.pos; x++) { S w = g0; Lin l = l0; w.q = &l; T t2 = {{u, x}, 2}; tr = &t2; f++; if (x < bit0 + 9) parte(&w, &l, x, &t2);
                int r = anda(&w); if (r) { f2 += r == 2;
                    #pragma omp critical
                    printf("%s 2: %ld %ld\n", r == 2 ? "FECHA" : "CHEGA", u, x); }
                if (pm && p60 >= pa && p60 < pb && (m4 ? m4 : w.mb) >= pm) {
                    #pragma omp critical
                    printf("PASSA 2: %ld %ld %d %ld %ld %d\n", u, x, w.mb, w.pos, p60, m4 ? m4 : w.mb); }
                if (w.mb > b2) b2 = w.mb; }
        }
        tr = NULL;
    }
    double t2 = omp_get_wtime() - t0; printf("pares: %lld em %.1f s (%.0f/s), fecha %ld, melhor MB %d\n", f, t2, f/t2, f2, b2);
    return 0;
}
