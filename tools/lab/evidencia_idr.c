/* evidencia_idr.c -- o evidencia_pb.c para IDR: verdade e lixo por MB, e o banco do juiz.
 *
 * A mesma pergunta e as mesmas saidas do evidencia_pb.c, com o leitor de slice I do guia_idr.c, que ja da
 * a imagem sem filtro de blocos: nao precisa do FFmpeg nem de referencia. Despeja, por MB de cena
 * (fileiras 8 a 59), as caracteristicas da verdade e do lixo: a leitura depois de 1 bit trocado, ate 40
 * MBs ou ate ela morrer pelas regras (habito e faixa, guia_idr.c). O juiz_evidencia.c mediu isto antes,
 * sem pesar o lugar da troca e so nos IDRs do filme.
 *
 * Uso: evidencia_idr <rbsp> <bit0> <qp> <id> <trocas> <semente> [<distancia> <casos> <candidatos>]
 *   Com os tres ultimos, o banco do juiz: em cada caso planta erros a essa distancia media, em bits, de um
 *   ponto sorteado em diante, e testa trocas de 1 bit dali ate onde a leitura morre: a que desfaz o 1o erro
 *   e outras sorteadas. MAXN=n (padrao 20000) recusa o caso em que a leitura vive mais bits que isso.
 * Saida: a do evidencia_pb.c, com as NC colunas daqui (NOMES_I do evidencia_pb.py). "M id vividos mortes".
 *   No banco, binario, NC float32 por linha: os erros (-2, caso, n, 0, ate NC-4 posicoes no RBSP), um
 *   candidato (-1, caso, troca, certo, MBs, morte, 2o erro, janela, id, MB onde para, o ponto) e seus MBs.
 *   gcc -O2 -march=native -fopenmp -o $SB/evidencia_idr.exe tools/lab/evidencia_idr.c -lm */
#define CONTA_BLOCO() F_blk++
#define CONTA_SIG(ns, ultimo) (F_nz += (ns), F_last += (ultimo))
#define CONTA_NIVEL(v) (F_abs += (v), F_big += (v) > 2, F_um += (v) == 1, F_max = (v) > F_max ? (v) : F_max)
static __thread int F_blk, F_nz, F_abs, F_big, F_um, F_max, F_last;
#define main main_guia
#include "guia_idr.c"
#undef main
#include <fcntl.h>
#include <io.h>
#include <omp.h>
#define INI 960
#define FIM 7200
#define NC 26                                          /* id, mb, distancia, bits e 22 caracteristicas */
static S *ck; static Lin *cl; static __thread int pv[16];
typedef struct { long pos; unsigned esq, cima; int e4, c4; } Antes;   /* o que o MB muda e a medida precisa */
static Antes antes(const S *s) { int x = s->mb % W; return (Antes){s->pos, s->lcbf, s->q->tcbf[x], s->li4, s->q->ti4[x]}; }
static void um_mb(S *s) {
    F_blk = F_nz = F_abs = F_big = F_um = F_max = F_last = 0;
    for (int e = 0; e < NPAS && !s->morto; e++) {
        if (e >= 1 && e <= 16 && s->i4) { int m = s->mb, k = e-1, x = ZX[k], y = ZY[k], L = m%W > 0, U = m >= W;
            int a = x ? s->modo[4*y+x-1] : L ? (s->li4 ? s->lm[y] : 2) : -9, b = y ? s->modo[4*y-4+x] : U ? (s->q->ti4[m%W] ? s->q->tm[m%W*4+x] : 2) : -9;
            pv[k] = a == -9 || b == -9 ? 2 : a < b ? a : b; }
        passo(s, e); if (s->pos > nbits + 9) s->morto = 1; }
}
/* s: depois do MB (as bordas dele ainda sao as dos vizinhos); a: o que havia antes. So MB com fileira de cima */
static void mede_mb(float *o, int id, const S *s, const Antes *a, int dist) {
    int m = s->mb - 1, L = m % W > 0, np = 0, pa = __builtin_popcount(s->cbf), pc = __builtin_popcount(a->cima), pe = L ? __builtin_popcount(a->esq) : pc, clip = 0, n = L ? 32 : 16;
    double bl = 0, bt = 0, il = 0, it = 0, tex = 0, med = 0, viz = 0, bc = 0, ic = 0, dc = 0;
    if (s->i4) for (int k = 0; k < 16; k++) np += s->modo[4*ZY[k]+ZX[k]] == pv[k];
#define A(i, j) s->Y[i][j]
    for (int i = 1; i <= 16; i++) { if (L) { bl += abs(A(i,1) - A(i,0)); viz += A(i,0); il += abs(A(i,2) - A(i,1)) + abs(A(i,16) - A(i,15)); }
        bt += abs(A(1,i) - A(0,i)); viz += A(0,i); it += abs(A(2,i) - A(1,i)) + abs(A(16,i) - A(15,i));
        for (int j = 1; j <= 16; j++) { med += A(i,j); clip += A(i,j) <= 1 || A(i,j) >= 254; if (j > 1) tex += abs(A(i,j) - A(i,j-1)); if (i > 1) tex += abs(A(i,j) - A(i-1,j)); } }
    for (int c = 0; c < 2; c++) { double u = 0, v = 0;
        for (int i = 1; i <= 8; i++) { if (L) { bc += abs(s->C[c][i][1] - s->C[c][i][0]); ic += abs(s->C[c][i][2] - s->C[c][i][1]); v += s->C[c][i][0]; }
            bc += abs(s->C[c][1][i] - s->C[c][0][i]); ic += abs(s->C[c][2][i] - s->C[c][1][i]); v += s->C[c][0][i]; for (int j = 1; j <= 8; j++) u += s->C[c][i][j]; }
        dc += fabs(u/64 - v/(n/2)); }
    const double r[NC] = {id, m, dist, s->pos - a->pos,
        s->i4, s->i4 ? -1 : s->i16, s->cipr, s->cbp & 15, s->cbp >> 4, np, F_blk, F_nz, F_abs, F_big, F_um, F_max, F_last, pa - (pe + pc)/2, (L && a->e4) + a->c4,
        (bl + bt - (il + it)/2)/n, (bl + bt + 1)/((il + it)/2 + 1), (bc - ic)/n, tex/480, fabs(med/256 - viz/n), dc, clip};
    for (int i = 0; i < NC; i++) o[i] = r[i];
}
static int escreve(char *o, char q, int id, const S *s, const Antes *a, int dist) {
    float r[NC]; mede_mb(r, id, s, a, dist); int n = sprintf(o, "%c", q); for (int i = 0; i < NC; i++) n += sprintf(o + n, " %.7g", r[i]);
    return n + sprintf(o + n, "\n");
}
static unsigned long long sorte(unsigned long long *z) { *z ^= *z << 13; *z ^= *z >> 7; *z ^= *z << 17; return *z; }
/* o banco do juiz: o do evidencia_pb.c, com o mesmo sorteio */
static int banco(int id, long nb, long g, int casos, int NCAND, unsigned long long z) {
    static int e[1<<20]; long lo = ck[INI].pos, hi = ck[FIM-300].pos, maxn = getenv("MAXN") ? atol(getenv("MAXN")) : 20000; u8 *bom = malloc(nb); memcpy(bom, dado, nb);
    z = z*0x9E3779B97F4A7C15ULL + id*7919ULL + g; for (int i = 0; i < 20; i++) sorte(&z);
    _setmode(_fileno(stdout), _O_BINARY); int k = 0, longos = 0;
    for (int tent = 0; k < casos && tent < 20*casos; tent++) {
        memcpy(dado, bom, nb); long s0 = lo + sorte(&z) % (hi - lo), x = s0 - 1; int ne = 0;
        for (;;) { x += 1 + (long)(log(1 - (sorte(&z) >> 11)/9007199254740992.0)/log(1 - 1./g)); if (x >= nbits - 100 || ne >= 1<<20) break; dado[x >> 3] ^= 128 >> (x & 7); e[ne++] = x; }
        if (ne < 2) continue;
        int k0 = INI; while (ck[k0+1].pos <= s0) k0++;
        S b = ck[k0]; Lin l0 = cl[k0]; b.q = &l0; tr = NULL; while (!b.morto && b.mb < W*H) um_mb(&b);
        long N = b.pos - s0; if (N >= maxn || b.mb == W*H) { longos++; continue; } if (N < 20 || e[0] >= b.pos) continue;
        k++; int nc = N < NCAND ? N : NCAND, cb = NC - 4; long *u = malloc(nc*sizeof *u); char *ja = calloc(N, 1); u[0] = e[0]; ja[e[0]-s0] = 1;
        if (nc == N) for (int i = 1, j = 0; i < nc; j++) { if (!ja[j]) u[i++] = s0 + j; } else for (int i = 1; i < nc;) { long j = sorte(&z) % N; if (!ja[j]) { ja[j] = 1; u[i++] = s0 + j; } }
        for (int i = 0; i < ne && e[i] < s0 + 200000; i += cb) { float r[NC] = {-2, k, ne - i < cb ? ne - i : cb}; for (int j = i; j < ne && j < i + cb; j++) r[4+j-i] = e[j]; fwrite(r, sizeof r, 1, stdout); }
        #pragma omp parallel
        { float *o = malloc(201*NC*sizeof *o); S w; Lin l;
          #pragma omp for schedule(dynamic, 2)
          for (int i = 0; i < nc; i++) { memset(o, 0, NC*sizeof *o);
            T t = {{u[i]}, 1}; w = ck[k0]; l = cl[k0]; w.q = &l; int n = 0, pm = 0; tr = &t;
            for (;;) { Antes a = antes(&w); pm = w.mb; um_mb(&w); if (w.morto || w.mb >= FIM) break; if (n < 200) { mede_mb(o + (n+1)*NC, id, &w, &a, n); n++; } } tr = NULL;
            const float h[11] = {-1, k, u[i]-s0, !i, n, w.pos-s0, e[1]-s0, N, id, w.morto ? pm : w.mb, s0}; memcpy(o, h, sizeof h);
            #pragma omp critical
            fwrite(o, sizeof(float), (n+1)*NC, stdout); }
          free(o); }
        free(u); free(ja);
    }
    if (longos || k < casos) fprintf(stderr, "%d casos, %d recusados porque a leitura vive demais", k, longos);
    return 0;
}
int main(int c, char **v) {
    if (c < 7) { fprintf(stderr, "uso: evidencia_idr <rbsp> <bit0> <qp> <id> <trocas> <semente> [<distancia> <casos> <candidatos>]\n"); return 1; }
    long n; dado = le(v[1], &n); long nb = n; while (nb && !dado[nb-1]) nb--; nbits = 8*nb; long b0 = atol(v[2]); QP = atoi(v[3]); { int q = QP + CHROMA_OFF; QPC = QPCT[q<0?0:q>51?51:q]; }
    int id = atoi(v[4]), NF = atoi(v[5]); unsigned long long r = atoll(v[6]); habito = 1; faixa = !getenv("FAIXA") || atoi(getenv("FAIXA"));
    static char buf[1<<20]; setvbuf(stdout, buf, _IOFBF, sizeof buf); ck = malloc(sizeof(S)*(W*H+1)); cl = malloc(sizeof(Lin)*(W*H+1)); S s; inicia(&s, b0);
    for (;;) { int k = s.mb; ck[k] = s; cl[k] = *s.q; ck[k].q = &cl[k]; if (k == W*H) break; Antes a = antes(&s); um_mb(&s); if (s.morto) { fprintf(stderr, "verdade de %d morreu no MB %d\n", id, k); return 1; }
        if (c <= 9 && k >= INI && k < FIM) { char b[600]; escreve(b, 'V', id, &s, &a, -1); fputs(b, stdout); } }
    if (c > 9) return banco(id, nb, atol(v[7]), atoi(v[8]), atoi(v[9]), r);
    long lo = ck[INI].pos, hi = ck[FIM].pos, vivos = 0, mortes = 0;
    #pragma omp parallel reduction(+:vivos,mortes)
    { char *lin = malloc(40*600); S w; Lin l;
      #pragma omp for schedule(dynamic, 16)
      for (int f = 0; f < NF; f++) {
        unsigned long long z = r + 0x9E3779B97F4A7C15ULL*(f + 1); z ^= z >> 31; z *= 0xBF58476D1CE4E5B9ULL; z ^= z >> 29; long x = lo + (long)(z % (unsigned long long)(hi - lo));
        int k = INI, b = FIM; while (b - k > 1) { int h = (k + b)/2; if (ck[h].pos <= x) k = h; else b = h; }
        T t = {{x}, 1}; w = ck[k]; l = cl[k]; w.q = &l; tr = &t; int o2 = 0;
        for (int d = 0; d < 40 && w.mb < FIM; d++) { Antes a = antes(&w); um_mb(&w); if (w.morto) { mortes++; break; } vivos++;
            const S *g = &ck[w.mb];                    /* a verdade no fim deste MB */
            if (g->pos != w.pos || g->rng != w.rng || g->off != w.off || memcmp(g->Y, w.Y, sizeof w.Y) || memcmp(g->C, w.C, sizeof w.C)) o2 += escreve(lin + o2, 'L', id, &w, &a, d); }
        tr = NULL;
        #pragma omp critical
        fwrite(lin, 1, o2, stdout);
      } free(lin); }
    printf("M %d %ld %ld\n", id, vivos, mortes);
    return 0;
}
