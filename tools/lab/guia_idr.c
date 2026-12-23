/* guia_idr.c -- conserta bits de um IDR em zona densa guiado por uma imagem estimada.
 *
 * REPROVADO em 2026-12-23 no IDR integro 2333, com guia quase perfeito: ver
 * docs/INVESTIGACOES.md, "consertar o IDR 2304 guiado por uma imagem". O decodificador
 * de slice I serve para outras coisas (pixel a pixel igual ao FFmpeg no 2333).
 *
 * Hipotese: em zona densa (~3,5% dos bits trocados) a sintaxe nao diz
 * qual troca e a certa, mas uma imagem parecida com a verdadeira diz, bloco a bloco.
 * O programa decodifica o slice I (I4x4 e I16x16, CABAC, sem 8x8), abre um ramo para
 * cada bit que pode estar trocado e fica com os B melhores ramos por
 *     nota = log P(guia | imagem do ramo) + log P(trocas do ramo)
 * comparados sempre no mesmo bloco. O 2^-bits do CABAC e o 2^bits do dado recebido se
 * cancelam: nao ha premio por ler mais ou menos bits.
 *
 * Regras que so o lixo quebra, e que matam o ramo: mb_qp_delta != 0 (o QP e constante
 * nos IDRs integros, IDRS.md 10b), I_PCM, modo de predicao sem vizinho, end_of_slice
 * antes da hora.
 *
 * uso: guia_idr confere <rbsp> <bit0> <qp> <saida.yuv>
 *        decodifica o slice inteiro sem trocas e grava a imagem (1920x1088 I420)
 *      guia_idr busca <rbsp> <bit0> <qp> <guia.yuv> <verdade.txt> <bit_ini> <n_mb> <B> <sigma> <p>
 *        rbsp       bytes do RBSP (sem escapes), do byte de cabecalho NAL em diante
 *        bit0       1o bit do slice data (depois do alinhamento)
 *        guia.yuv   1920x1088 I420
 *        verdade    bits (posicao no RBSP) trocados de proposito, um por linha; so para
 *                   medir, a busca nao usa ('-' = nenhum)
 *        bit_ini    a partir deste bit pode haver troca; antes dele le direto
 *        n_mb       quantos MBs decodificar a partir do MB em que bit_ini e lido
 *        B sigma p  largura do feixe, desvio do guia em niveis, taxa de troca
 *      guia_idr ajuste <rbsp> <bit0> <qp> <guia.yuv>
 *        despeja a sintaxe real e os custos no guia, para o guia_ajuste.py
 *
 * PG=<arquivo> liga o que o guia diz da sintaxe (modos, tipo, cbp), com os 18 parametros
 * do guia_ajuste.py; sem PG, so os pixels pontuam.
 *
 * Os contextos iniciais vem do guia_ctx.h, gerado por guia_idr.py. Compilar:
 *   gcc -O3 -march=native -fopenmp -o guia_idr.exe tools/lab/guia_idr.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../anchor/tabelas_cabac.h"
#include "guia_ctx.h"      /* CTX_MN[N_CTX][2] e os deslocamentos C_* */

#define W 120
#define H 68
typedef unsigned char u8;
static u8 *dado; static long nbits;
static int QP, QPC;
static u8 *gY, *gU, *gV;

static const u8 ZX[16]={0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3}, ZY[16]={0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3};
static const u8 SCAN[16]={0,1,4,8,5,2,3,6,9,12,13,10,7,11,14,15};
static const int NORM[6][3]={{10,16,13},{11,18,14},{13,20,16},{14,23,18},{16,25,20},{18,29,23}};
static const u8 QPCT[52]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,29,30,31,32,32,33,34,34,35,35,36,36,37,37,37,38,38,38,39,39,39,39};

/* a linha de cima, inteira: so muda no fim do MB, entao os ramos do mesmo MB a dividem */
typedef struct { u8 tY[W*16+8], tU[W*8], tV[W*8]; signed char tm[W*4]; unsigned tcbf[W]; u8 ti4[W], tcbp[W], tcipr[W]; } Lin;
typedef struct {
    int rng, off; long pos;                /* motor aritmetico */
    u8 st[N_CTX], mps[N_CTX];
    Lin *q;
    u8 lY[17], lU[9], lV[9];               /* coluna da esquerda; [0] = canto */
    signed char lm[4]; unsigned lcbf; u8 li4, lcbp, lcipr;   /* lm: modo I4x4, -1 = nao I4x4 */
    int mb; u8 i4, i16, cipr, cbp; unsigned cbf; signed char modo[16];   /* MB corrente */
    int dc[16], cdc[2][4];
    u8 Y[17][21], C[2][9][9];
    double nota; int no, morto, verdade;   /* no: ultima troca, na arvore de trocas */
} S;

/* trocas pedidas para o passo corrente: posicoes absolutas, em ordem */
#define MAXT 6
typedef struct { long t[MAXT]; int n; } T;
static __thread const T *tr; static __thread int ensaio; static __thread Lin *novo;
static inline int rd(S *s) {
    int b = s->pos < nbits ? (dado[s->pos >> 3] >> (7 - (s->pos & 7))) & 1 : 0;
    if (tr) for (int i = 0; i < tr->n; i++) if (tr->t[i] == s->pos) b ^= 1;
    s->pos++; return b;
}
static __thread int quer; static __thread float lpc;   /* log-prob do codec nos bins do passo */
static inline int bin(S *s, int c) {
    int e = s->st[c], r = rLPS_table_64x4[e][(s->rng >> 6) & 3], v; float rt = s->rng;
    s->rng -= r;
    if (quer) lpc += logf((s->off >= s->rng ? r : s->rng) / rt);
    if (s->off >= s->rng) { v = !s->mps[c]; s->off -= s->rng; s->rng = r; if (!e) s->mps[c] ^= 1; s->st[c] = AC_next_state_LPS_64[e]; }
    else { v = s->mps[c]; s->st[c] = AC_next_state_MPS_64[e]; }
    while (s->rng < 256) { s->rng <<= 1; s->off = (s->off << 1) | rd(s); }
    return v;
}
static inline int byp(S *s) { s->off = (s->off << 1) | rd(s); if (s->off >= s->rng) { s->off -= s->rng; return 1; } return 0; }
static inline int term(S *s) { s->rng -= 2; if (s->off >= s->rng) return 1; while (s->rng < 256) { s->rng <<= 1; s->off = (s->off << 1) | rd(s); } return 0; }

/* Ganchos para quem mede a sintaxe (juiz_evidencia.c): vazios aqui, sem custo. */
#ifndef CONTA_BLOCO
#define CONTA_BLOCO()
#define CONTA_SIG(ns, ultimo)
#define CONTA_NIVEL(v)
#endif
/* tipos de bloco: 0 DC16, 1 AC16, 2 luma 4x4, 3 DC croma, 4 AC croma */
static const int NC[5]={16,15,16,4,15}, INI[5]={0,1,0,0,1}, C2M[5]={4,4,4,3,4};
static int bloco(S *s, int t, int inc, int *c) {
    int n = NC[t], sig[16], ns = 0; memset(c, 0, 16 * sizeof(int));
    if (!bin(s, C_BCBP[t] + inc)) return 0;
    CONTA_BLOCO();
    int i; for (i = 0; i < n - 1; i++) {
        if (bin(s, C_MAP[t] + i + INI[t])) { sig[ns++] = i; if (bin(s, C_LAST[t] + i + INI[t])) break; }
    }
    if (i == n - 1) sig[ns++] = n - 1;
    CONTA_SIG(ns, sig[ns-1]);
    int c1 = 1, c2 = 0;
    while (ns--) {
        int v = 1;
        if (bin(s, C_ONE[t] + c1)) {
            int k = 0;
            if (bin(s, C_ABS[t] + c2)) {
                int it = 0, l = 1; while (l && it < 12) { l = bin(s, C_ABS[t] + c2); it++; }
                k = it;
                if (l) { int e = 0, a = 0; while (byp(s)) { a += 1 << e; if (++e > 15) { s->morto = 1; return 1; } } int z = 0; while (e--) if (byp(s)) z |= 1 << e; k = 13 + a + z; }
            }
            v = 2 + k; if (c2 < C2M[t]) c2++; c1 = 0;
        } else if (c1) { if (c1 < 4) c1++; }
        c[sig[ns]] = byp(s) ? -v : v; CONTA_NIVEL(v);
    }
    return 1;
}
static void idct(int *d, int *r) {
    int t[16];
    for (int i = 0; i < 4; i++) { int *x = d + 4*i, a = x[0]+x[2], b = x[0]-x[2], c = (x[1]>>1)-x[3], e = x[1]+(x[3]>>1); t[4*i]=a+e; t[4*i+1]=b+c; t[4*i+2]=b-c; t[4*i+3]=a-e; }
    for (int i = 0; i < 4; i++) { int a = t[i]+t[8+i], b = t[i]-t[8+i], c = (t[4+i]>>1)-t[12+i], e = t[4+i]+(t[12+i]>>1); r[i]=(a+e+32)>>6; r[4+i]=(b+c+32)>>6; r[8+i]=(b-c+32)>>6; r[12+i]=(a-e+32)>>6; }
}
static inline int norma(int qp, int p) { int x = p & 3, y = p >> 2; return NORM[qp % 6][(x & 1) && (y & 1) ? 1 : (x & 1) || (y & 1) ? 2 : 0]; }
static inline u8 clp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* A ancora do brilho (IDRS.md 10c): predicao + residuo antes do corte em 0-255. O video usa luma
 * 9-236 e croma 42-193, e nos 7 IDRs integros nada sai de 0-255 por mais de 2 niveis; o lixo sai.
 * So vale com faixa = 1 (o idr_pares liga). */
static int faixa; static __thread int fora;
/* habito = 1 (o idr_pares liga): o codificador nunca acende um bit de CBP sem nenhum coeficiente --
 * 8x8 de luma, AC do I16x16, DC e AC de croma. 0 excecoes nos 7 IDRs integros e nos 982 P e B que
 * se leem inteiros (leitor_pb.h). So o lixo faz. */
static int habito;
#define LUMA_MIN (-10)
#define LUMA_MAX 250
#define CROMA_MIN 20
#define CROMA_MAX 220
static double SIG2, TETO; static double LP, LQ;
static inline double lk(int a, int g) { double d = a - g; d = d * d * SIG2; return d < TETO ? -d : -TETO; }

/* Predicao I4x4 do bloco (bx,by) em s->Y (borda na linha/coluna 0). Devolve 0 se falta vizinho. */
static int pred4(S *s, int k, int m, u8 *p) {
    int bx = ZX[k]*4, by = ZY[k]*4, mx = s->mb % W, my = s->mb / W;
    int L = bx > 0 || mx > 0, U = by > 0 || my > 0;
    int q[13]; /* q[0..3]=esq de baixo p/ cima, q[4]=canto, q[5..12]=cima e cima-direita */
    for (int i = 0; i < 4; i++) q[3-i] = s->Y[by+1+i][bx];
    q[4] = s->Y[by][bx];
    for (int i = 0; i < 4; i++) q[5+i] = s->Y[by][bx+1+i];
    int R = U && !(k==3||k==7||k==11||k==13||k==15) && !(k==5 && (my == 0 || mx == W-1));
    for (int i = 0; i < 4; i++) q[9+i] = R ? s->Y[by][bx+5+i] : q[8];
#define F3(a,b,c) (((a)+2*(b)+(c)+2)>>2)
#define F2(a,b) (((a)+(b)+1)>>1)
    int *t = q + 5; int l[4] = {q[3],q[2],q[1],q[0]};
    if (m == 0) { if (!U) return 0; for (int i=0;i<16;i++) p[i]=t[i&3]; }
    else if (m == 1) { if (!L) return 0; for (int i=0;i<16;i++) p[i]=l[i>>2]; }
    else if (m == 2) { int v = 128; if (L&&U) v=(t[0]+t[1]+t[2]+t[3]+l[0]+l[1]+l[2]+l[3]+4)>>3; else if (L) v=(l[0]+l[1]+l[2]+l[3]+2)>>2; else if (U) v=(t[0]+t[1]+t[2]+t[3]+2)>>2; memset(p,v,16); }
    else if (m == 3) { if (!U) return 0; for (int y=0;y<4;y++) for (int x=0;x<4;x++) p[4*y+x] = x+y==6 ? (t[6]+3*t[7]+2)>>2 : F3(t[x+y],t[x+y+1],t[x+y+2]); }
    else if (m == 7) { if (!U) return 0; for (int y=0;y<4;y++) for (int x=0;x<4;x++) { int i=x+(y>>1); p[4*y+x] = y&1 ? F3(t[i],t[i+1],t[i+2]) : F2(t[i],t[i+1]); } }
    else if (m == 8) { if (!L) return 0; for (int y=0;y<4;y++) for (int x=0;x<4;x++) { int z=x+2*y,i=y+(x>>1); p[4*y+x] = z>5 ? l[3] : z==5 ? (l[2]+3*l[3]+2)>>2 : z&1 ? F3(l[i],l[i+1],l[i+2]) : F2(l[i],l[i+1]); } }
    else { if (!L || !U) return 0;
        for (int y=0;y<4;y++) for (int x=0;x<4;x++) { int v;
            if (m == 4) v = F3(q[4+x-y-1],q[4+x-y],q[4+x-y+1]);
            else if (m == 5) { int z=2*x-y; if (z>=0) { int i=4+x-(y>>1); v = z&1 ? F3(q[i-1],q[i],q[i+1]) : F2(q[i],q[i+1]); } else if (z==-1) v=F3(q[3],q[4],q[5]); else v=F3(q[4-y],q[4-y+1],q[4-y+2]); }
            else { int z=2*y-x; if (z>=0) { int i=4-(y-(x>>1)); v = z&1 ? F3(q[i-1],q[i],q[i+1]) : F2(q[i],q[i-1]); } else if (z==-1) v=F3(q[3],q[4],q[5]); else v=F3(q[4+x],q[4+x-1],q[4+x-2]); }
            p[4*y+x]=v; } }
    return 1;
}
/* Predicao de bloco inteiro: n=16 luma (P=linha de 21) ou n=8 croma. modo na numeracao de luma: 0 V 1 H 2 DC 3 plano */
static int plano(const u8 *b, int ls, int n, int mx, int my, int m, u8 *p) {
#define B(y,x) b[(y)*ls+(x)]
    int L = mx > 0, U = my > 0;
    if (m == 0) { if (!U) return 0; for (int y=0;y<n;y++) for (int x=0;x<n;x++) p[y*n+x]=B(0,x+1); }
    else if (m == 1) { if (!L) return 0; for (int y=0;y<n;y++) memset(p+y*n,B(y+1,0),n); }
    else if (m == 3) { if (!L||!U) return 0; int hh=0,v=0,c=n/2;
        for (int i=1;i<=c;i++) { hh+=i*(B(0,c+i)-B(0,c-i)); v+=i*(B(c+i,0)-B(c-i,0)); }
        int bb = n==16?(5*hh+32)>>6:(34*hh+32)>>6, cc = n==16?(5*v+32)>>6:(34*v+32)>>6, a=16*(B(n,0)+B(0,n));
        for (int y=0;y<n;y++) for (int x=0;x<n;x++) p[y*n+x]=clp((a+bb*(x-c+1)+cc*(y-c+1)+16)>>5); }
    else if (n == 16) { int v=0; for (int i=1;i<=16;i++) v+=(U?B(0,i):0)+(L?B(i,0):0); v = L&&U?(v+16)>>5:L||U?(v+8)>>4:128; memset(p,v,256); }
    else for (int k=0;k<4;k++) { int x0=(k&1)*4,y0=(k>>1)*4,t=0,l=0,v; for (int i=1;i<=4;i++) { t+=U?B(0,x0+i):0; l+=L?B(y0+i,0):0; }
        if (k==0||k==3) v = L&&U?(t+l+4)>>3:L?(l+2)>>2:U?(t+2)>>2:128;
        else if (k==1) v = U?(t+2)>>2:L?(l+2)>>2:128; else v = L?(l+2)>>2:U?(t+2)>>2:128;
        for (int y=0;y<4;y++) memset(p+(y0+y)*8+x0,v,4); }
    return 1;
}

/* ---- o que o guia diz da sintaxe ----
 * Custo (SATD) de cada modo, predito e comparado no proprio guia. O codificador escolhe
 * o modo barato, entao P(modo | guia) = softmax(-(custo + mu*[nao e o previsto]) / (t0 + t1*menor)).
 * Os parametros PG saem do ajuste em outro trecho (guia_ajuste.py). */
static float (*k4)[16][9], (*k16)[4], (*kc)[4]; static int usa_guia;
static double PG[24];
static int had(const int *d) { int t[16], n = 0; for (int i=0;i<4;i++) { const int *x=d+4*i; int a=x[0]+x[1],b=x[0]-x[1],c=x[2]+x[3],e=x[2]-x[3]; t[4*i]=a+c;t[4*i+1]=a-c;t[4*i+2]=b+e;t[4*i+3]=b-e; }
    for (int i=0;i<4;i++) { int a=t[i]+t[4+i],b=t[i]-t[4+i],c=t[8+i]+t[12+i],e=t[8+i]-t[12+i]; n+=abs(a+c)+abs(a-c)+abs(b+e)+abs(b-e); } return n; }
static int satd(const u8 *p, int lp, const u8 *g, int lg, int n) { int t=0,d[16]; for (int y=0;y<n;y+=4) for (int x=0;x<n;x+=4) { for (int i=0;i<4;i++) for (int j=0;j<4;j++) d[4*i+j]=p[(y+i)*lp+x+j]-g[(y+i)*lg+x+j]; t+=had(d); } return t; }
static void tabelas_guia(void) {
    k4 = malloc(W*H*sizeof *k4); k16 = malloc(W*H*sizeof *k16); kc = malloc(W*H*sizeof *kc);
    #pragma omp parallel for
    for (int m = 0; m < W*H; m++) { static __thread S s; int mx=m%W,my=m/W; u8 p[256]; s.mb=m;
        for (int y=0;y<17;y++) for (int x=0;x<21;x++) { int Y0=my*16+y-1,X0=mx*16+x-1; s.Y[y][x] = Y0<0||X0<0||X0>=W*16 ? 0 : gY[Y0*W*16+X0]; }
        for (int k=0;k<16;k++) for (int q=0;q<9;q++) k4[m][k][q] = pred4(&s,k,q,p) ? satd(p,4,&s.Y[4*ZY[k]+1][4*ZX[k]+1],21,4) : 1e9f;
        for (int q=0;q<4;q++) k16[m][q] = plano(&s.Y[0][0],21,16,mx,my,q,p) ? satd(p,16,&s.Y[1][1],21,16) : 1e9f;
        static const u8 M[4]={2,1,0,3}; for (int q=0;q<4;q++) kc[m][q]=0;
        for (int c=0;c<2;c++) { const u8 *g=c?gV:gU; for (int y=0;y<9;y++) for (int x=0;x<9;x++) { int Y0=my*8+y-1,X0=mx*8+x-1; s.C[c][y][x]=Y0<0||X0<0?0:g[Y0*W*8+X0]; }
            for (int q=0;q<4;q++) kc[m][q] += plano(&s.C[c][0][0],9,8,mx,my,M[q],p) ? satd(p,8,&s.C[c][1][1],9,8) : 1e9f; } }
}
static double lsoft(const float *k, int n, int m, int pr, const double *P) {
    double mn=1e9, z=0, t; for (int i=0;i<n;i++) if (k[i]<mn) mn=k[i]; t=1/(P[0]+P[1]*mn);
    for (int i=0;i<n;i++) if (k[i]<1e8) z+=exp(-(k[i]+(i!=pr)*P[2]-mn)*t);
    return -(k[m]+(m!=pr)*P[2]-mn)*t - log(z);
}
static double lsig(double x) { return x > 0 ? -log1p(exp(-x)) : x - log1p(exp(x)); }
static double lgi4(int mb) { double a=0; for (int k=0;k<16;k++) { float mn=1e9; for (int q=0;q<9;q++) if (k4[mb][k][q]<mn) mn=k4[mb][k][q]; a+=mn; }
    float b=1e9; for (int q=0;q<4;q++) if (k16[mb][q]<b) b=k16[mb][q]; return PG[9]+PG[10]*log(1+a)+PG[11]*log(1+b); }
static double lgcb(const S *s, int b8) { double a=0; for (int k=4*b8;k<4*b8+4;k++) a+=k4[s->mb][k][s->modo[4*ZY[k]+ZX[k]]]; return PG[12]+PG[13]*log(1+a); }
static double lgcr(const S *s, int nivel) { double a=log(1+kc[s->mb][s->cipr]); return nivel ? PG[16]+PG[17]*a : PG[14]+PG[15]*a; }
#define GUIA(x) do { if (usa_guia) s->nota += (x) - lpc; } while (0)

static void comeca_mb(S *s) {
    int mx = s->mb % W;
    s->Y[0][0]=s->lY[0]; for (int i=0;i<16;i++) { s->Y[i+1][0]=s->lY[i+1]; s->Y[0][i+1]=s->q->tY[mx*16+i]; }
    for (int i=0;i<4;i++) s->Y[0][17+i]=s->q->tY[mx*16+16+i];
    for (int c=0;c<2;c++) { u8 *l=c?s->lV:s->lU,*t=c?s->q->tV:s->q->tU; for (int i=0;i<9;i++) s->C[c][i][0]=l[i]; for (int i=0;i<8;i++) s->C[c][0][i+1]=t[mx*8+i]; }
    s->i4=0; s->cbf=0; s->cbp=0; s->cipr=0;
}
#define NPAS 47
static u8 *oY,*oU,*oV;

/* Um passo do MB: le a sintaxe dele, reconstroi e soma a nota do bloco. */
static void passo_sem_faixa(S *s, int e);
static inline void passo(S *s, int e) { fora = 0; passo_sem_faixa(s, e); if (fora && faixa) s->morto = 1; }
static void passo_sem_faixa(S *s, int e) {
    int mx = s->mb % W, my = s->mb / W, L = mx > 0, U = my > 0, c[16];
    quer = usa_guia && e <= 18; lpc = 0;
    if (e == 0) {
        comeca_mb(s);
        int inc = (L && !s->li4) + (U && !s->q->ti4[mx]);
        if (!bin(s, C_MBT + inc)) { s->i4 = 1; if (usa_guia) GUIA(lsig(lgi4(s->mb))); return; }
        if (usa_guia) { GUIA(lsig(-lgi4(s->mb))); lpc = 0; }
        if (term(s)) { s->morto = 1; return; }
        int ac = bin(s, C_MBT+4), cr = 0; if (bin(s, C_MBT+5)) cr = 1 + bin(s, C_MBT+6);
        lpc = 0;
        s->i16 = 2*bin(s, C_MBT+7); s->i16 += bin(s, C_MBT+8); s->cbp = cr*16 + (ac?15:0);
        if (usa_guia && k16[s->mb][s->i16] < 1e8) GUIA(lsoft(k16[s->mb], 4, s->i16, -1, PG+3));
        memset(s->modo, -1, 16);
    } else if (e <= 16) {
        if (!s->i4) return;
        int k = e-1, x = ZX[k], y = ZY[k], a, b;
#define MD(xx,yy) s->modo[(yy)*4+(xx)]
        a = x ? MD(x-1,y) : L ? (s->li4 ? s->lm[y] : 2) : -9; b = y ? MD(x,y-1) : U ? (s->q->ti4[mx] ? s->q->tm[mx*4+x] : 2) : -9;
        int pr = (a == -9 || b == -9) ? 2 : a < b ? a : b;
        int previsto = pr;
        if (!bin(s, C_IPR)) { int r = bin(s, C_IPR+1); r |= bin(s, C_IPR+1) << 1; r |= bin(s, C_IPR+1) << 2; pr = r < pr ? r : r+1; }
        MD(x,y) = pr;
        if (usa_guia && k4[s->mb][k][pr] < 1e8) GUIA(lsoft(k4[s->mb][k], 9, pr, previsto, PG));
        int Lx = x || L, Ux = y || U;
        if (((pr==0||pr==3||pr==7) && !Ux) || ((pr==1||pr==8) && !Lx) || ((pr>=4&&pr<=6) && !(Lx&&Ux))) s->morto = 1;
    } else if (e == 17) {
        int v = 0; if (bin(s, C_CIPR + (L && s->lcipr) + (U && s->q->tcipr[mx]))) { v = 1; if (bin(s, C_CIPR+3)) v = 2 + bin(s, C_CIPR+3); }
        s->cipr = v;                                   /* 0 DC 1 H 2 V 3 plano */
        if (usa_guia && kc[s->mb][v] < 1e8) GUIA(lsoft(kc[s->mb], 4, v, 0, PG+6));
        if ((v==1&&!L)||(v==2&&!U)||(v==3&&!(L&&U))) s->morto = 1;
    } else if (e == 18) {
        if (!s->i4) return;
        int ac = 0;
        for (int b8 = 0; b8 < 4; b8++) { int x=b8&1,y=b8>>1;
            int a = x ? !(ac & (1<<(2*y))) : L ? !(s->lcbp & (1<<(2*y+1))) : 0, b = y ? !(ac & (1<<x)) : U ? !(s->q->tcbp[mx] & (1<<(2+x))) : 0;
            ac |= bin(s, C_CBP0 + a + 2*b) << b8; }
        int a = L && s->lcbp > 15, b = U && s->q->tcbp[mx] > 15;
        if (bin(s, C_CBP1 + a + 2*b)) { a = L && (s->lcbp>>4)==2; b = U && (s->q->tcbp[mx]>>4)==2; ac += bin(s, C_CBP2 + a + 2*b) ? 32 : 16; }
        s->cbp = ac;
        if (usa_guia && !s->morto) { double z = 0; for (int i=0;i<4;i++) { double x = lgcb(s,i); z += lsig(ac>>i&1 ? x : -x); }
            double x = lgcr(s,0), y = lgcr(s,1); z += ac < 16 ? lsig(-x) : lsig(x) + lsig((ac>>4)==2 ? y : -y); GUIA(z); }
    } else if (e == 19) {
        if (s->i4 && !s->cbp) return;
        if (bin(s, C_DQ)) { s->morto = 1; return; }    /* QP constante: delta sempre 0 */
        if (s->i4) return;
        int inc = (L ? s->lcbf & 1 : 1) + 2*(U ? s->q->tcbf[mx] & 1 : 1);
        int tem = bloco(s, 0, inc, c); s->cbf |= tem;
        int m[16]={0}, f[16]; for (int i=0;i<16;i++) m[SCAN[i]]=c[i];
        for (int i=0;i<4;i++) { int *x=m+4*i,a=x[0]+x[1],b=x[0]-x[1],d=x[2]+x[3],g=x[2]-x[3]; f[4*i]=a+d; f[4*i+1]=a-d; f[4*i+2]=b-g; f[4*i+3]=b+g; }
        for (int i=0;i<4;i++) { int a=f[i]+f[4+i],b=f[i]-f[4+i],d=f[8+i]+f[12+i],g=f[8+i]-f[12+i]; m[i]=a+d; m[4+i]=a-d; m[8+i]=b-g; m[12+i]=b+g; }
        int ls = 16*NORM[QP%6][0], q = QP/6;
        for (int i=0;i<16;i++) s->dc[i] = q >= 6 ? (m[i]*ls) << (q-6) : (m[i]*ls + (1<<(5-q))) >> (6-q);
        u8 p[256]; if (!plano(&s->Y[0][0], 21, 16, mx, my, s->i16, p)) { s->morto = 1; return; }
        for (int y=0;y<16;y++) memcpy(&s->Y[y+1][1], p+16*y, 16);
    } else if (e <= 35) {
        int k = e-20, x = ZX[k], y = ZY[k], d[16]={0}, r[16], tem = 0; u8 p[16];
        if (s->cbp & (1 << (k>>2))) {
            int bit = 1+4*y+x;
            int a = x ? (s->cbf>>(bit-1))&1 : L ? (s->lcbf>>(1+4*y+3))&1 : 1, b = y ? (s->cbf>>(bit-4))&1 : U ? (s->q->tcbf[mx]>>(13+x))&1 : 1;
            tem = bloco(s, s->i4 ? 2 : 1, a+2*b, c); if (s->morto) return;
            s->cbf |= (unsigned)tem << bit;
            if (tem) for (int i = 0; i < (s->i4?16:15); i++) if (c[i]) { int z = SCAN[i+(s->i4?0:1)]; d[z] = (c[i]*norma(QP,z)) << (QP/6); }
        }
        if (s->i4) { if (!pred4(s, k, s->modo[4*y+x], p)) { s->morto = 1; return; } }
        else { for (int i=0;i<4;i++) memcpy(p+4*i, &s->Y[4*y+1+i][4*x+1], 4); d[0] = s->dc[4*y+x]; tem |= d[0] != 0; }
        if (tem) idct(d, r); else memset(r, 0, sizeof r);
        const u8 *g = gY ? gY + (my*16+4*y)*W*16 + mx*16+4*x : NULL; double n = 0;
        for (int i=0;i<4;i++) for (int j=0;j<4;j++) { int v = p[4*i+j]+r[4*i+j]; fora |= v < LUMA_MIN || v > LUMA_MAX; v = clp(v); s->Y[4*y+1+i][4*x+1+j]=v; if (g) n += lk(v, g[i*W*16+j]); }
        s->nota += n;
        static const unsigned L8[4] = {0x33u<<1, 0xCCu<<1, 0x3300u<<1, 0xCC00u<<1};    /* os 4 blocos de cada 8x8 no cbf */
        if (habito && (s->i4 ? (k&3) == 3 && (s->cbp >> (k>>2) & 1) && !(s->cbf & L8[k>>2]) : k == 15 && (s->cbp & 15) && !(s->cbf & 0x1FFFE))) { s->morto = 1; return; }
    } else if (e <= 37) {
        int cc = e-36; memset(s->cdc[cc], 0, 16);
        if (s->cbp > 15) { int bit = 17+cc, inc = (L ? (s->lcbf>>bit)&1 : 1) + 2*(U ? (s->q->tcbf[mx]>>bit)&1 : 1);
            if (bloco(s, 3, inc, c)) { if (s->morto) return; s->cbf |= 1u<<bit; int a=c[0]+c[1]+c[2]+c[3],b=c[0]-c[1]+c[2]-c[3],d=c[0]+c[1]-c[2]-c[3],g=c[0]-c[1]-c[2]+c[3];
                int ls=16*NORM[QPC%6][0], f[4]={a,b,d,g}; for (int i=0;i<4;i++) s->cdc[cc][i]=((f[i]*ls)<<(QPC/6))>>5; } }
        static const u8 M[4]={2,1,0,3}; u8 p[64];
        if (!plano(&s->C[cc][0][0], 9, 8, mx, my, M[s->cipr], p)) { s->morto = 1; return; }
        for (int y=0;y<8;y++) memcpy(&s->C[cc][y+1][1], p+8*y, 8);
        if (habito && e == 37 && (s->cbp>>4) == 1 && !(s->cbf >> 17 & 3)) { s->morto = 1; return; }
    } else if (e <= 45) {
        int cc = (e-38)>>2, k = (e-38)&3, x=k&1, y=k>>1, d[16]={0}, r[16], tem = 0;
        if ((s->cbp>>4) == 2) { int bs = 19+4*cc, bit = bs+k;
            int a = x ? (s->cbf>>(bit-1))&1 : L ? (s->lcbf>>(bit+1))&1 : 1, b = y ? (s->cbf>>(bit-2))&1 : U ? (s->q->tcbf[mx]>>(bit+2))&1 : 1;
            tem = bloco(s, 4, a+2*b, c); if (s->morto) return; s->cbf |= (unsigned)tem<<bit;
            if (tem) for (int i=0;i<15;i++) if (c[i]) { int z=SCAN[i+1]; d[z]=(c[i]*norma(QPC,z))<<(QPC/6); } }
        d[0]=s->cdc[cc][k]; if (tem||d[0]) idct(d,r); else memset(r,0,sizeof r);
        const u8 *gp = cc?gV:gU, *g = gp ? gp+(my*8+4*y)*W*8+mx*8+4*x : NULL; double n=0;
        for (int i=0;i<4;i++) for (int j=0;j<4;j++) { u8 *q=&s->C[cc][4*y+1+i][4*x+1+j]; int v = *q+r[4*i+j]; fora |= v < CROMA_MIN || v > CROMA_MAX; *q=clp(v); if (g) n+=lk(*q,g[i*W*8+j]); }
        s->nota += n;
    } else {
        if (habito && (s->cbp>>4) == 2 && !(s->cbf >> 19)) { s->morto = 1; return; }
        int fim = term(s); if (fim != (s->mb == W*H-1)) { s->morto = 1; return; }
        if (oY) { for (int i=0;i<16;i++) memcpy(oY+(my*16+i)*W*16+mx*16,&s->Y[i+1][1],16); for (int i=0;i<8;i++) { memcpy(oU+(my*8+i)*W*8+mx*8,&s->C[0][i+1][1],8); memcpy(oV+(my*8+i)*W*8+mx*8,&s->C[1][i+1][1],8); } }
        /* fecha o MB: a esquerda do proximo e a linha de cima da fileira de baixo */
        if (ensaio) return;
        if (novo) { *novo = *s->q; s->q = novo; }
        s->lY[0]=s->q->tY[mx*16+15]; s->lU[0]=s->q->tU[mx*8+7]; s->lV[0]=s->q->tV[mx*8+7];
        for (int i=0;i<16;i++) { s->lY[i+1]=s->Y[i+1][16]; s->q->tY[mx*16+i]=s->Y[16][i+1]; }
        for (int i=0;i<8;i++) { s->lU[i+1]=s->C[0][i+1][8]; s->lV[i+1]=s->C[1][i+1][8]; s->q->tU[mx*8+i]=s->C[0][8][i+1]; s->q->tV[mx*8+i]=s->C[1][8][i+1]; }
        for (int i=0;i<4;i++) { s->q->tm[mx*4+i]=s->modo[12+i]; s->lm[i]=s->modo[4*i+3]; }
        s->q->tcbf[mx]=s->lcbf=s->cbf; s->q->ti4[mx]=s->li4=s->i4; s->q->tcbp[mx]=s->lcbp=s->cbp; s->q->tcipr[mx]=s->lcipr=s->cipr;
        s->mb++;
    }
}
static void inicia(S *s, long bit0) {
    memset(s, 0, sizeof *s); s->q = calloc(1, sizeof(Lin)); s->no = -1; s->rng = 510; s->pos = bit0; for (int i=0;i<9;i++) s->off=(s->off<<1)|rd(s);
    for (int i=0;i<N_CTX;i++) { int q = ((CTX_MN[i][0]*QP)>>4)+CTX_MN[i][1]; if (q>=64) { q = q>126?126:q; s->st[i]=q-64; s->mps[i]=1; } else { q = q<1?1:q; s->st[i]=63-q; s->mps[i]=0; } }
}
static u8 *le(const char *fn, long *n) { FILE *f=fopen(fn,"rb"); if(!f){perror(fn);exit(1);} fseek(f,0,2); *n=ftell(f); rewind(f); u8*b=malloc(*n+16); if (fread(b,1,*n,f)!=(size_t)*n) exit(1); fclose(f); return b; }

#include "guia_busca.h"

int main(int argc, char **argv) {
    if (argc < 6) { fprintf(stderr, "uso: guia_idr confere|busca <rbsp> <bit0> <qp> ...\n"); return 1; }
    long n; dado = le(argv[2], &n); nbits = 8*n; long bit0 = atol(argv[3]); QP = atoi(argv[4]);
    { int q = QP + CHROMA_OFF; QPC = QPCT[q<0?0:q>51?51:q]; }
    static S s; inicia(&s, bit0);
    if (getenv("PG")) { FILE *f = fopen(getenv("PG"), "r"); for (int i=0;i<18;i++) if (fscanf(f, "%lf", PG+i) != 1) return 1; fclose(f); usa_guia = 1; }
    if (!strcmp(argv[1], "ajuste")) {   /* ajuste <rbsp> <bit0> <qp> <guia.yuv>: sintaxe real e custos, para o guia_ajuste.py */
        long z; gY = le(argv[5], &z); gU = gY+W*H*256; gV = gU+W*H*64; tabelas_guia(); double a4,a16;
        while (s.mb < W*H) { int m = s.mb; signed char mo[16]; int pv[16];
            for (int e=0;e<NPAS;e++) { if (e>=1&&e<=16&&s.i4) { int k=e-1,x=ZX[k],y=ZY[k],L=m%W>0,U=m>=W,a=x?s.modo[4*y+x-1]:L?(s.li4?s.lm[y]:2):-9,b=y?s.modo[4*y-4+x]:U?(s.q->ti4[m%W]?s.q->tm[m%W*4+x]:2):-9; pv[k]=a==-9||b==-9?2:a<b?a:b; }
                if (e==NPAS-1) { memcpy(mo,s.modo,16); int i4=s.i4,i16=s.i16,ci=s.cipr,cb=s.cbp; a4=0; for (int k=0;k<16;k++) { float mn=1e9; for (int q=0;q<9;q++) if (k4[m][k][q]<mn) mn=k4[m][k][q]; a4+=mn; } a16=1e9; for (int q=0;q<4;q++) if (k16[m][q]<a16) a16=k16[m][q];
                    printf("M %d %d %d %d %d %.0f %.0f",m,i4,i16,ci,cb,a4,a16); for (int q=0;q<4;q++) printf(" %.0f",k16[m][q]); for (int q=0;q<4;q++) printf(" %.0f",kc[m][q]); printf("\n");
                    if (i4) for (int k=0;k<16;k++) { printf("B %d %d %d %d",m,k,mo[4*ZY[k]+ZX[k]],pv[k]); for (int q=0;q<9;q++) printf(" %.0f",k4[m][k][q]); printf("\n"); } }
                passo(&s,e); if (s.morto) return 1; } }
        return 0;
    }
    if (!strcmp(argv[1], "confere")) {
        long t = W*H*256; oY = calloc(1, t*3/2); oU = oY+t; oV = oU+t/4;
        while (s.mb < W*H) { int m = s.mb; for (int e=0;e<NPAS;e++) { passo(&s,e); if (s.morto) { printf("morreu no MB %d passo %d, bit %ld\n", m, e, s.pos); goto fim; } } }
        printf("leu os %d MBs, %ld de %ld bits\n", s.mb, s.pos, nbits);
fim:;   FILE *f = fopen(argv[5], "wb"); fwrite(oY,1,t*3/2,f); fclose(f); return s.morto;
    }
    return busca(&s, argc, argv);
}
