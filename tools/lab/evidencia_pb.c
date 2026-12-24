/* evidencia_pb.c -- quanta evidencia a sintaxe e a imagem de cada MB dao contra o lixo, num P ou B integro.
 *
 * O juiz_evidencia.c para P e B: a mesma pergunta e a mesma regua (0,219 bits por bit lido em dano de
 * 3,5%). A sintaxe vem do leitor_pb.h; a imagem, do FFmpeg, com as referencias integras, sem ocultacao
 * e sem filtro de blocos no quadro medido. Despeja, por MB de cena (fileiras 8 a 59), as caracteristicas
 * da verdade e do lixo: a leitura depois de 1 bit trocado, ate 40 MBs ou ate ela morrer pelas regras.
 * As referencias integras sao o caso favoravel: no filme quase nenhum quadro quebrado as tem.
 *
 * Uso: evidencia_pb <refs.bin> <rbsp> <bit0> <qp> <B> <cabac_init_idc> <n0> <n1> <id> <trocas> <semente>
 *   refs.bin  os quadros que o alvo precisa, em ordem de decodificacao: tamanho (4 bytes, little endian)
 *             e o quadro em Annex B; o primeiro leva SPS e PPS. O evidencia_pb.py monta.
 *   REGRAS=n  as regras do codificador que matam o lixo (leitor_pb.h)
 * Com mais <distancia> <casos> <candidatos>: o banco do juiz (juiz_pb.py). Em cada caso planta erros a
 * essa distancia media, em bits, de um ponto sorteado em diante, e testa trocas de 1 bit dali ate onde a
 * leitura morre: a que desfaz o 1o erro e outras sorteadas. Todas lidas desde o MB do ponto, ate 200 MBs.
 * PIXELS=<arquivo>, sem o banco: grava tambem os pixels, para o pixels_pb.py. Para cada MB de lixo (1 em cada
 *   UM_EM, padrao 1), dois registros: o do lixo e o da verdade no mesmo MB. Registro: NC float32 (os da linha) e
 *   NPIX bytes: brilho 24x24 do quadro e das duas referencias, U e V 12x12 do quadro. O MB esta no canto de
 *   baixo a direita, com 8 pixels (4 na cor) ja lidos em cima e a esquerda; o que vem depois dele nao entra.
 * OCULTA=n: liga a ocultacao de erro do FFmpeg nas referencias, para quando elas vem quebradas; no alvo, nunca.
 * Linha: V|L id mb distancia bits e as caracteristicas na ordem de NOMES do evidencia_pb.py;
 *        "M id vividos mortes" no fim: MBs de lixo lidos e quantas leituras morreram.
 *        No banco, binario, NC float32 por linha: um candidato (-1, caso, troca, certo, MBs, morte, 2o erro,
 *        janela, id, MB onde para, o ponto; posicoes em bits desde o ponto) e depois seus MBs (id, mb, ordem,
 *        bits e o resto). Com PIXELS=1, cada linha leva mais 576 bytes, o brilho 24x24 do MB. Antes dos candidatos, os erros do caso: (-2, caso, n, 0, ate 30 posicoes no RBSP).
 *   gcc -O2 -march=native -fopenmp -o $SB/evidencia_pb.exe tools/lab/evidencia_pb.c \
 *       $(pkg-config --cflags --libs libavcodec libavutil) -lm */
#include <libavcodec/avcodec.h>
#include <math.h>
#include <fcntl.h>
#include <io.h>
#include <omp.h>
static __thread int F_blk, F_nz, F_abs, F_big, F_um, F_last, F_tam, F_dir, F_lis;
#define CONTA_BLOCO(t) F_blk++
#define CONTA_SIG(ns, ultimo) (F_nz += (ns), F_last += (ultimo))
#define CONTA_NIVEL(v) (F_abs += (v), F_big += (v) > 2, F_um += (v) == 1)
#define CONTA_TIPO(tam, dir, intra, lis, np) (F_tam = (intra) ? 4 : (tam), F_dir = (dir), F_lis = (lis)[0] | (lis)[1] << 2 | (lis)[2] << 4 | (lis)[3] << 6)
#include "leitor_pb.h"
#define LW1 1920
#define LH1 1080
#define INI 960
#define FIM 7200
#define MAXR 8
#define NC 34                                          /* colunas de um MB: id, mb, distancia, bits e 30 caracteristicas */
typedef struct { u8 *p[3]; } Img;                     /* luma e croma, sem folga entre linhas */
static Img nova(void) { Img i; i.p[0] = calloc(1, LW1*LH1*3/2); i.p[1] = i.p[0] + LW1*LH1; i.p[2] = i.p[1] + LW1*LH1/4; return i; }
static u8 *rq[MAXR]; static int rn[MAXR], nr; static Img ref[2]; static P *ck;

static AVCodecContext *abre(void) {
    AVCodecContext *c = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_H264));
    c->thread_count = 1; c->error_concealment = 0; c->flags |= AV_CODEC_FLAG_OUTPUT_CORRUPT;
    if (avcodec_open2(c, c->codec, NULL) < 0) { fprintf(stderr, "[!] h264 nao abre\n"); exit(1); }
    return c;
}
static void guarda(const AVFrame *f, Img *o) { for (int k = 0; k < 3; k++) for (int y = 0; y < (k ? LH1/2 : LH1); y++) memcpy(o->p[k] + y*(k ? LW1/2 : LW1), f->data[k] + y*f->linesize[k], k ? LW1/2 : LW1); }
/* decodifica as referencias e o alvo (Annex B); poe em o a imagem do alvo e, se r, as duas ultimas referencias. 0 = sem imagem */
static int decodifica(AVCodecContext *c, const u8 *alvo, int n, Img *o, Img *r) {
    AVPacket *k = av_packet_alloc(); AVFrame *f = av_frame_alloc(); int ok = 0; avcodec_flush_buffers(c); const int oc = getenv("OCULTA") ? FF_EC_GUESS_MVS | FF_EC_DEBLOCK : 0;
    for (int i = 0; i <= nr + 1; i++) {
        if (i <= nr) { int m = i < nr ? rn[i] : n; av_new_packet(k, m); memcpy(k->data, i < nr ? rq[i] : alvo, m); k->pts = i; c->skip_loop_filter = i < nr ? AVDISCARD_DEFAULT : AVDISCARD_ALL; c->error_concealment = i < nr ? oc : 0; avcodec_send_packet(c, k); av_packet_unref(k); }
        else avcodec_send_packet(c, NULL);
        while (avcodec_receive_frame(c, f) >= 0) { if (f->pts == nr) { guarda(f, o); ok = 1; } else if (r && f->pts >= nr - 2) guarda(f, &r[f->pts - (nr - 2)]); av_frame_unref(f); }
    }
    av_packet_free(&k); av_frame_free(&f); return ok;
}
/* o quadro com o bit x trocado, em Annex B, com os 03 de escape postos de novo */
static int monta(u8 *o, long nb, long x) {
    int n = 0, z = 0; o[n++] = 0; o[n++] = 0; o[n++] = 0; o[n++] = 1;
    for (long i = 0; i < nb; i++) { u8 b = dado[i] ^ (x >> 3 == i ? 128 >> (x & 7) : 0); if (z >= 2 && b <= 3) { o[n++] = 3; z = 0; } o[n++] = b; z = b ? 0 : z + 1; }
    return n;
}
static void um_mb(P *s) { F_blk = F_nz = F_abs = F_big = F_um = F_last = F_dir = F_lis = 0; F_tam = -1; le_mb(s); if (s->pos > nbits + 9) s->morto = 1; }
static double dif(const Img *a, const Img *b, int x, int y) { long d = 0; for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) d += abs(a->p[0][(y+i)*LW1+x+j] - b->p[0][(y+i)*LW1+x+j]); return d/256.; }
/* s: depois do MB; a: antes dele (os vizinhos) */
static void mede_mb(float *o, int id, const P *s, const P *a, const Img *im, int dist) {
    int m = s->mb - 1, mx = m % W, x = mx*16, y = m/W*16, L = mx > 0; const Viz *v = &s->esq, *e = &a->esq, *c = &a->cima[mx];
    int pc = __builtin_popcount(c->cbf), pe = L ? __builtin_popcount(e->cbf) : pc, pa = __builtin_popcount(v->cbf);
    double bl = 0, il = 0, bt = 0, it = 0, bc = 0, ic = 0, tex = 0, med = 0, viz = 0; int clip = 0;
    const u8 *Y = im->p[0] + y*LW1 + x;
#define A(i, j) Y[(i)*LW1 + (j)]
    for (int i = 0; i < 16; i++) { if (L) { bl += abs(A(i,0) - A(i,-1)); viz += A(i,-1); } il += abs(A(i,1) - A(i,0)) + (L ? abs(A(i,-1) - A(i,-2)) : 0);
        bt += abs(A(0,i) - A(-1,i)); viz += A(-1,i); it += abs(A(1,i) - A(0,i)) + abs(A(-1,i) - A(-2,i));
        for (int j = 0; j < 16; j++) { med += A(i,j); clip += A(i,j) <= 1 || A(i,j) >= 254; if (j) tex += abs(A(i,j) - A(i,j-1)); if (i) tex += abs(A(i,j) - A(i-1,j)); } }
    for (int k = 1; k < 3; k++) { const u8 *C = im->p[k] + y/2*(LW1/2) + x/2; for (int i = 0; i < 8; i++) { if (L) bc += abs(C[i*960] - C[i*960-1]); bc += abs(C[i] - C[i-960]); ic += abs(C[i*960+1] - C[i*960]) + abs(C[i+960] - C[i]); } }
    double borda = L ? (bl + bt - (il + it)/2)/32 : (bt - it/2)/16, croma = (bc - ic)/(L ? 32 : 16), d0 = dif(im, &ref[0], x, y), d1 = dif(im, &ref[1], x, y), dm = d0 < d1 ? d0 : d1;
    double de = 0, dc = dif(im, &ref[0], x, y-16), t = dif(im, &ref[1], x, y-16); if (t < dc) dc = t;
    if (L) { de = dif(im, &ref[0], x-16, y); t = dif(im, &ref[1], x-16, y); if (t < de) de = t; } else de = dc;
    int dv = 0, dl = 0; if (!TB && !v->intra) { for (int i = 0; i < 4; i++) { int k = abs(e_v[i].x - e_sk.x) + abs(e_v[i].y - e_sk.y); if (k > dv) dv = k; k = L && a->ve[0].r >= 0 ? abs(e_v[i].x - a->ve[0].x) + abs(e_v[i].y - a->ve[0].y) : 0; if (k > dl) dl = k; } }
    const double r[NC] = {id, m, dist, s->pos - a->pos,
        v->skip, F_dir, v->intra, v->i16, F_tam, F_lis, v->cbp & 15, v->cbp >> 4, v->cipr, F_blk, F_nz, F_abs, F_big, F_um, F_last, e_niv, e_mvd, dv, dl,
        pa - (pe + pc)/2, (L && e->skip) + c->skip, (L && e->intra) + c->intra, borda, croma, tex/480, fabs(med/256 - viz/(L ? 32 : 16)), clip, dm, dm - (de + dc)/2, fabs(d0 - d1)};
    for (int i = 0; i < NC; i++) o[i] = r[i];
}
#define NPIX (3*24*24 + 2*12*12)
static float (*verd)[NC];                              /* as medidas da verdade, por MB */
static void brilho(u8 *o, const Img *im, int m) {
    int x = m % W * 16 - 8, y = m / W * 16 - 8;
    for (int i = 0; i < 24; i++) for (int j = 0; j < 24; j++) *o++ = im->p[0][(y+i)*LW1 + (x+j < 0 ? 0 : x+j)];
}
static void pixels(u8 *o, const Img *im, int m) {
    int x = m % W * 16 - 8, y = m / W * 16 - 8; brilho(o, im, m); brilho(o + 576, &ref[0], m); brilho(o + 2*576, &ref[1], m); o += 3*576;
    for (int k = 1; k < 3; k++) for (int i = 0; i < 12; i++) for (int j = 0; j < 12; j++) *o++ = im->p[k][(y/2+i)*(LW1/2) + (x/2+j < 0 ? 0 : x/2+j)];
}
static int escreve(char *o, char q, int id, const P *s, const P *a, const Img *im, int dist) {
    float r[NC]; mede_mb(r, id, s, a, im, dist); int n = sprintf(o, "%c", q); for (int i = 0; i < NC; i++) n += sprintf(o + n, " %.7g", r[i]);
    return n + sprintf(o + n, "\n");
}
static unsigned long long sorte(unsigned long long *z) { *z ^= *z << 13; *z ^= *z >> 7; *z ^= *z << 17; return *z; }
/* o banco do juiz: ver o cabecalho. ck tem a leitura integra */
static int banco(int id, long nb, long g, int casos, int NCAND, unsigned long long z) {
    static int e[1<<16]; long lo = ck[INI].pos, hi = ck[FIM-300].pos; u8 *bom = malloc(nb); memcpy(bom, dado, nb); z = z*0x9E3779B97F4A7C15ULL + id*7919ULL + g; for (int i = 0; i < 20; i++) sorte(&z);
    const int NL = NC + (getenv("PIXELS") ? 576/4 : 0); _setmode(_fileno(stdout), _O_BINARY);
    for (int k = 0, tent = 0; k < casos && tent < 20*casos; tent++) {
        memcpy(dado, bom, nb); long s0 = lo + sorte(&z) % (hi - lo), x = s0 - 1; int ne = 0;
        for (;;) { x += 1 + (long)(log(1 - (sorte(&z) >> 11)/9007199254740992.0)/log(1 - 1./g)); if (x >= nbits - 100 || ne >= 1<<16) break; dado[x >> 3] ^= 128 >> (x & 7); e[ne++] = x; }
        if (ne < 2) continue;
        int k0 = INI; while (ck[k0+1].pos <= s0) k0++;
        P b = ck[k0]; tr = NULL; while (!b.morto && b.mb < W*H) um_mb(&b);
        long N = b.pos - s0; if (N < 20 || N >= 2500 || e[0] >= b.pos || b.mb == W*H) continue;
        k++; int nc = N < NCAND ? N : NCAND; long *u = malloc(nc*sizeof *u); char *ja = calloc(N, 1); u[0] = e[0]; ja[e[0]-s0] = 1;
        if (nc == N) for (int i = 1, j = 0; i < nc; j++) { if (!ja[j]) u[i++] = s0 + j; } else for (int i = 1; i < nc;) { long j = sorte(&z) % N; if (!ja[j]) { ja[j] = 1; u[i++] = s0 + j; } }
        for (int i = 0; i < ne; i += 30) { float r[NC+576/4] = {-2, k, ne - i < 30 ? ne - i : 30}; for (int j = i; j < ne && j < i + 30; j++) r[4+j-i] = e[j]; fwrite(r, sizeof(float), NL, stdout); }
        #pragma omp parallel
        { AVCodecContext *cc = abre(); Img im = nova(); u8 *nal = malloc(2*nb + 64); float *o = malloc(201*NL*sizeof *o); P w, a;
          #pragma omp for schedule(dynamic, 2)
          for (int i = 0; i < nc; i++) { memset(o, 0, NL*sizeof *o); if (!decodifica(cc, nal, monta(nal, nb, u[i]), &im, NULL)) continue;
            T t = {{u[i]}, 1}; w = ck[k0]; int n = 0; for (;;) { a = w; tr = &t; um_mb(&w); if (w.morto || w.mb >= FIM) break; if (n < 200) { float *l = o + (n+1)*NL; mede_mb(l, id, &w, &a, &im, n); if (NL > NC) brilho((u8 *)(l + NC), &im, w.mb - 1); n++; } } tr = NULL;
            const float h[11] = {-1, k, u[i]-s0, !i, n, w.pos-s0, e[1]-s0, N, id, w.morto ? a.mb : w.mb, s0}; memcpy(o, h, sizeof h);
            #pragma omp critical
            fwrite(o, sizeof(float), (n+1)*NL, stdout); }
          avcodec_free_context(&cc); free(im.p[0]); free(nal); free(o); }
        free(u); free(ja);
    }
    return 0;
}
int main(int c, char **v) {
    if (c < 12) { fprintf(stderr, "uso: evidencia_pb <refs.bin> <rbsp> <bit0> <qp> <B> <cabac_init_idc> <n0> <n1> <id> <trocas> <semente>\n"); return 1; }
    av_log_set_level(AV_LOG_QUIET); long n, m; u8 *q = le(v[1], &m); for (long i = 0; i < m && nr < MAXR; nr++) { memcpy(&rn[nr], q + i, 4); rq[nr] = q + i + 4; i += 4 + rn[nr]; }
    dado = le(v[2], &n); long nb = n; while (nb && !dado[nb-1]) nb--; nbits = 8*nb; long b0 = atol(v[3]); QP = atoi(v[4]); TB = atoi(v[5]); MODELO = atoi(v[6]); NR[0] = atoi(v[7]); NR[1] = atoi(v[8]);
    HABITO = regras(1); int id = atoi(v[9]), NF = atoi(v[10]); unsigned long long r = atoll(v[11]);
    ref[0] = nova(); ref[1] = nova(); Img bom = nova(); AVCodecContext *cx = abre(); u8 *al = malloc(2*nb + 64); int na = monta(al, nb, -1);
    if (!decodifica(cx, al, na, &bom, ref)) { fprintf(stderr, "alvo %d sem imagem\n", id); return 1; }
    if (nr < 2) memcpy(ref[0].p[0], ref[1].p[0], LW1*LH1*3/2);
    static char buf[1<<20]; setvbuf(stdout, buf, _IOFBF, sizeof buf); ck = malloc(sizeof(P)*(W*H+1)); verd = malloc(W*H*sizeof *verd); P s; inicia(&s, b0);
    for (;;) { ck[s.mb] = s; if (s.mb == W*H) break; int k = s.mb; um_mb(&s); if (s.morto) { fprintf(stderr, "verdade de %d morreu no MB %d\n", id, k); return 1; }
        if (k >= INI && k < FIM) { char b[600]; escreve(b, 'V', id, &s, &ck[k], &bom, -1); if (c <= 14) fputs(b, stdout); mede_mb(verd[k], id, &s, &ck[k], &bom, -1); } }
    if (c > 14) return banco(id, nb, atol(v[12]), atoi(v[13]), atoi(v[14]), r);
    FILE *px = getenv("PIXELS") ? fopen(getenv("PIXELS"), "wb") : NULL; int um = getenv("UM_EM") ? atoi(getenv("UM_EM")) : 1;
    long lo = ck[INI].pos, hi = ck[FIM].pos, vivos = 0, mortes = 0, falhas = 0;
    #pragma omp parallel reduction(+:vivos,mortes,falhas)
    { AVCodecContext *cc = abre(); Img im = nova(); u8 *nal = malloc(2*nb + 64); char *lin = malloc(40*600); P *w = malloc(sizeof(P)), *a = malloc(sizeof(P));
      #pragma omp for schedule(dynamic, 4)
      for (int f = 0; f < NF; f++) {
        unsigned long long z = r + 0x9E3779B97F4A7C15ULL*(f + 1); z ^= z >> 31; z *= 0xBF58476D1CE4E5B9ULL; z ^= z >> 29; long x = lo + (long)(z % (unsigned long long)(hi - lo));
        int k = INI, b = FIM; while (b - k > 1) { int h = (k + b)/2; if (ck[h].pos <= x) k = h; else b = h; }
        if (!decodifica(cc, nal, monta(nal, nb, x), &im, NULL)) { falhas++; continue; }
        T t = {{x}, 1}; *w = ck[k]; int o2 = 0; lin[0] = 0;
        for (int d = 0; d < 40 && w->mb < FIM; d++) { *a = *w; tr = &t; um_mb(w); if (w->morto) { mortes++; break; } vivos++;
            const P *g = &ck[w->mb]; int mx = (w->mb-1) % W, my = (w->mb-1)/W, ig = g->pos == w->pos && g->rng == w->rng && g->off == w->off;
            for (int i = 0; ig && i < 16; i++) ig = !memcmp(im.p[0] + (my*16+i)*LW1 + mx*16, bom.p[0] + (my*16+i)*LW1 + mx*16, 16);
            if (ig) continue;
            o2 += escreve(lin + o2, 'L', id, w, a, &im, d);
            if (px && (z = z*6364136223846793005ULL + 1442695040888963407ULL, (z >> 33) % um == 0)) {
                struct { float f[NC]; u8 p[NPIX]; } g2[2]; int m1 = w->mb - 1; mede_mb(g2[0].f, id, w, a, &im, d); pixels(g2[0].p, &im, m1);
                memcpy(g2[1].f, verd[m1], sizeof *verd); pixels(g2[1].p, &bom, m1);
                #pragma omp critical(px)
                fwrite(g2, sizeof g2, 1, px); } }
        tr = NULL;
        #pragma omp critical
        fwrite(lin, 1, o2, stdout);
      }
      #pragma omp critical
      { if (!decodifica(cc, al, na, &im, NULL) || memcmp(im.p[0], bom.p[0], LW1*LH1*3/2)) fprintf(stderr, "[!] %d: a verdade nao se repete depois do lixo\n", id); }
      avcodec_free_context(&cc); }
    if (px) fclose(px);
    printf("M %d %ld %ld\n", id, vivos, mortes); if (falhas) fprintf(stderr, "%d: %ld trocas sem imagem\n", id, falhas);
    return 0;
}
