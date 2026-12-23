/* juiz_evidencia.c -- quanta evidencia a sintaxe e os pixels de cada MB dao contra o lixo, num IDR integro.
 *
 * Pergunta: um juiz que separe a leitura certa do lixo cedo o bastante consertaria a zona densa do
 * 2304 (3,5% dos bits trocados)? Para isso ele precisa de H(0,035) = 0,219 bits de evidencia por bit
 * lido: e o limite de Shannon, nao depende da busca. Este programa despeja, por MB de cena (fileiras
 * 9 a 59), as caracteristicas da verdade e do lixo: a leitura depois de 1 bit trocado, so nos MBs que
 * sobrevivem as regras de hoje (habito e faixa) e que diferem da verdade. O juiz_evidencia.py mede.
 *
 * Uso: juiz_evidencia <rbsp> <bit0> <qp> <id> <trocas> <semente> > f_<id>.txt
 *   rbsp, bit0 e qp como no guia_idr confere (os do pares_idr.py servem).
 * Linha: V|L id mb distancia bits i4 i16 cipr cbpL cbpC npred blk nz abs big max last one bordaY
 *        bordaC tex dmed med 0 clip  (distancia: MBs desde o da troca; -1 na verdade)
 *   gcc -O2 -fopenmp -o $SB/juiz_evidencia.exe tools/lab/juiz_evidencia.c -lm
 */
#define CONTA_BLOCO() F_blk++
#define CONTA_SIG(ns, ultimo) (F_nz += (ns), F_last += (ultimo))
#define CONTA_NIVEL(v) (F_abs += (v), F_big += (v) > 1, F_one += (v) == 1, F_max = (v) > F_max ? (v) : F_max)
static __thread int F_blk, F_nz, F_abs, F_big, F_max, F_last, F_one;
#define main main_guia
#include "guia_idr.c"
#undef main
#include <omp.h>
static S *ck; static Lin *cl; static int pv[16];
static void um_mb(S *s) {
    F_blk = F_nz = F_abs = F_big = F_max = F_last = F_one = 0;
    for (int e = 0; e < NPAS && !s->morto; e++) {
        if (e >= 1 && e <= 16 && s->i4) { int m = s->mb, k = e-1, x = ZX[k], y = ZY[k], L = m%W > 0, U = m >= W;
            int a = x ? s->modo[4*y+x-1] : L ? (s->li4 ? s->lm[y] : 2) : -9, b = y ? s->modo[4*y-4+x] : U ? (s->q->ti4[m%W] ? s->q->tm[m%W*4+x] : 2) : -9;
            pv[k] = a == -9 || b == -9 ? 2 : a < b ? a : b; }
        passo(s, e); if (s->pos > nbits + 16) s->morto = 1; }
}
static int escreve(char *o, char r, int id, const S *s, int dist, long bits) {
    int m = s->mb - 1, L = m%W > 0, U = m >= W, npred = 0; double bl = 0, il = 0, bt = 0, it = 0, cb = 0, ci = 0, tex = 0, viz = 0, med = 0; int clip = 0;
    if (s->i4) for (int k = 0; k < 16; k++) npred += s->modo[4*ZY[k]+ZX[k]] == pv[k];
    for (int i = 1; i <= 16; i++) { if (L) { bl += abs(s->Y[i][1]-s->Y[i][0]); viz += s->Y[i][0]; } il += abs(s->Y[i][2]-s->Y[i][1]) + abs(s->Y[i][16]-s->Y[i][15]);
        if (U) { bt += abs(s->Y[1][i]-s->Y[0][i]); viz += s->Y[0][i]; } it += abs(s->Y[2][i]-s->Y[1][i]) + abs(s->Y[16][i]-s->Y[15][i]);
        for (int j = 1; j <= 16; j++) { med += s->Y[i][j]; clip += s->Y[i][j] == 0 || s->Y[i][j] == 255; if (j > 1) tex += abs(s->Y[i][j]-s->Y[i][j-1]); } }
    for (int c = 0; c < 2; c++) for (int i = 1; i <= 8; i++) { if (L) cb += abs(s->C[c][i][1]-s->C[c][i][0]); if (U) cb += abs(s->C[c][1][i]-s->C[c][0][i]); ci += abs(s->C[c][i][2]-s->C[c][i][1]) + abs(s->C[c][2][i]-s->C[c][1][i]); }
    int nviz = 16*(L+U); med /= 256; viz = nviz ? viz/nviz : med;
    return sprintf(o, "%c %d %d %d %ld %d %d %d %d %d %d %d %d %d %d %d %d %d %.3f %.3f %.3f %.3f %.2f %.2f %d\n", r, id, m, dist, bits,
        s->i4, s->i4 ? -1 : s->i16, s->cipr, __builtin_popcount(s->cbp & 15), s->cbp >> 4, npred,
        F_blk, F_nz, F_abs, F_big, F_max, F_last, F_one,
        (bl+bt+1)/((il+it)*(L+U)/2.0/2+1), (cb+1)/(ci*(L+U)/2.0/2+1), tex/240, fabs(med-viz), med, 0.0, clip);
}
int main(int c, char **v) {
    (void)c; long n; dado = le(v[1], &n); nbits = 8*n; long b0 = atol(v[2]); QP = atoi(v[3]); { int q = QP + CHROMA_OFF; QPC = QPCT[q<0?0:q>51?51:q]; }
    int id = atoi(v[4]), NF = atoi(v[5]); habito = 1; faixa = 1;
    ck = malloc(sizeof(S)*(W*H+1)); cl = malloc(sizeof(Lin)*(W*H+1)); S s; inicia(&s, b0);
    static char buf[1<<20]; FILE *o = stdout; setvbuf(o, buf, _IOFBF, sizeof buf);
    for (;;) { int k = s.mb; ck[k] = s; cl[k] = *s.q; ck[k].q = &cl[k]; if (k == W*H) break; long p0 = s.pos; um_mb(&s); if (s.morto) { fprintf(stderr, "verdade morreu no MB %d\n", k); return 1; }
        if (k >= 960 && k < 7200) { char b[512]; fwrite(b, 1, escreve(b, 'V', id, &s, -1, s.pos - p0), o); } }
    long lo = ck[960].pos, hi = ck[7200].pos; unsigned long long r = atoll(v[6]);
    #pragma omp parallel
    { static __thread char lin[1<<16];
      #pragma omp for schedule(dynamic, 64)
      for (int f = 0; f < NF; f++) {
        unsigned long long z = r + 0x9E3779B97F4A7C15ULL * (f + 1); z ^= z >> 31; z *= 0xBF58476D1CE4E5B9ULL; z ^= z >> 29;
        long pos = lo + (long)(z % (unsigned long long)(hi - lo)); int k = 960; { int a = 960, b = 7200; while (b - a > 1) { int m = (a+b)/2; if (ck[m].pos <= pos) a = m; else b = m; } k = a; }
        S w = ck[k]; Lin l = cl[k]; w.q = &l; T t = {{pos}, 1}; tr = &t; int o2 = 0;
        for (int d = 0; d < 40 && w.mb < 7200; d++) { long p0 = w.pos; um_mb(&w); if (w.morto) break;
            const S *a = &ck[w.mb];   /* verdade no fim deste MB */
            int igual = a->pos == w.pos && a->rng == w.rng && a->off == w.off && a->cbp == w.cbp && a->i4 == w.i4 && !memcmp(a->Y, w.Y, sizeof w.Y);
            if (igual) continue;
            char tmp[512]; int nn = escreve(tmp, 'L', id, &w, d, w.pos - p0);
            if (o2 + nn < (int)sizeof lin) { memcpy(lin + o2, tmp, nn); o2 += nn; } }
        tr = NULL;
        #pragma omp critical
        fwrite(lin, 1, o2, o);
      } }
    return 0;
}
