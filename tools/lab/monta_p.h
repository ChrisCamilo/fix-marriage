/* monta_p.h -- monta a imagem de um MB de slice P a partir da sintaxe que o leitor_pb.h acabou de ler.
 *
 * Inclui o leitor_pb.h, com os ganchos GUARDA_* preenchidos (os CONTA_*, se houver, vem antes). Cobre o que o quadro 13 usa, e o leitor mata o resto: particoes
 * ate 8x8, P pulado, I4x4, I16x16, croma 4:2:0, peso explicito, matrizes planas. Norma 8.3 (intra), 8.4.2 (inter), 8.5 (residuo).
 *
 * NAO faz o filtro de borda. Com QP + deslocamento abaixo de 16 a norma manda nao filtrar nada (alfa = 0), e e esse o
 * caso do quadro 13 (QP 10, deslocamento -2); o feixe.py confere no cabecalho. Conferido contra o FFmpeg, ponto a ponto, nas
 * fileiras 0 a 53 do quadro 13.
 *
 * Com SIMBOLOS definido antes, guarda tambem cada simbolo lido (ev) e a previsao antes do residuo (mprev), para o simbolos.h.
 *
 * Onde difere do FFmpeg: nivel absurdo, que estoura os 16 bits das contas dele. So o lixo tem. Aqui as contas sao de 32. */
#include <stdint.h>
#include <string.h>

/* O que um MB trouxe: niveis por bloco, ja na posicao raster 4x4, e os modos intra. Blocos: 0 DC do I16x16, 1 a 16 luma,
 * 17 e 18 DC de croma, 19 a 26 AC de croma. So valem os blocos com o bit aceso em `tem`. */
static __thread struct { unsigned tem; int c[27][16]; signed char i4[16]; int i16, cipr; } mt;
static __thread int mt_b, mt_t, mt_n, mt_p[16];
static const uint8_t ZIGZAG[16] = { 0,1,4,8,5,2,3,6,9,12,13,10,7,11,14,15 };
#ifdef SIMBOLOS
/* Os simbolos do MB, na ordem lida: contexto (400 = sinal), valor, o mais provavel, bloco e tipo dele, posicao do coeficiente, quantos nao
 * zero ja se conhecem no bloco, chance do menos provavel no CABAC, e o maior e o ultimo nivel lidos no bloco */
#define MAXEV 6000
typedef struct { short c; uint8_t v, m, b, t, pos, ns; float pl; int maior, ult; } Ev;
static __thread Ev ev[MAXEV]; static __thread int nev, ev_maior, ev_ult;
static __thread int ev_pede, evp[MAXEV];           /* ate que bit do arquivo cada simbolo depende: trocar dali em diante nao o muda */
static inline void anota(int c, int v, float pl, int m) {
    if (nev == MAXEV) return;
    evp[nev] = ev_pede; ev[nev++] = (Ev){ c, v, m, mt_b, mt_t, c >= 258 && mt_n ? mt_p[mt_n - 1] : mt_n, mt_n, pl, ev_maior, ev_ult };
}
#define ANOTA anota
#define ZERA_NIVEIS ev_maior = ev_ult = 0
#define VE_NIVEL(v) (ev_ult = abs(v), ev_maior = ev_ult > ev_maior ? ev_ult : ev_maior)
#define GUARDA_PREV(x, y, n) for (int i_ = 0; i_ < (n); i_++) memcpy(mprev + ((y) + i_)*MLUMA + (x), mim.p[0] + ((y) + i_)*MLUMA + (x), n);
#else
#define ZERA_NIVEIS (void)0
#define VE_NIVEL(v) (void)0
#define GUARDA_PREV(x, y, n)
#endif
#define GUARDA_BLOCO(t, k) (ZERA_NIVEIS, mt_t = (t), mt_n = 0, mt_b = (t) == 0 ? 0 : (t) < 3 ? 1 + (k) : (t) == 3 ? 17 + (k) : 19 + (k))
#define GUARDA_POS(i) { if (!mt_n) { mt.tem |= 1u << mt_b; memset(mt.c[mt_b], 0, sizeof mt.c[0]); } mt_p[mt_n++] = (i); }
#define GUARDA_NIVEL(v) { VE_NIVEL(v); int p_ = mt_p[--mt_n]; mt.c[mt_b][mt_t == 3 ? p_ : ZIGZAG[p_ + (mt_t == 1 || mt_t == 4)]] = (v); }
#define GUARDA_I4(k, r) mt.i4[k] = (r)
#define GUARDA_I16(m) mt.i16 = (m)
#define GUARDA_CIPR(m) mt.cipr = (m)
#include "leitor_pb.h"

#define MLUMA 1920                                  /* pontos por linha, luma e croma */
#define MCROMA 960
#define MALTO 1088                                  /* linhas codificadas; o filme mostra 1080 */
#define MTAM (MLUMA*MALTO*3/2)                      /* bytes de um quadro: Y, U e V seguidos */
typedef struct { uint8_t *p[3]; } Quadro;
#ifdef SIMBOLOS
static uint8_t mprev[MLUMA*MALTO], cprev[2][MCROMA*MALTO/2];      /* a luma e as cores previstas, antes do residuo */
#endif
static Quadro mim, mref[3];                         /* o quadro que se monta e as referencias, na ordem da lista 0 */
static int mpeso[3][3][2], mlog[2];                 /* [referencia][Y U V][peso, soma] e os denominadores (log2) de luma e croma */
static int mqp, mqpc;                               /* QP de luma e de croma */

/* Aponta os 3 planos de um quadro para o buffer b. */
static Quadro planos(uint8_t *b) { return (Quadro){ { b, b + MLUMA*MALTO, b + MLUMA*MALTO*5/4 } }; }
static inline int m255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline int mlim(int v, int a) { return v < 0 ? 0 : v > a ? a : v; }

/* ---- inter ---- */

/* Os pontos (x-a..x+w+b-1, y-a..y+h+b-1) do plano s, de L x A pontos, repetindo a borda fora dele.
 *   t      espaco para 24 x 24, usado so perto da borda
 *   passo  saida: pontos por linha do que se devolve
 * Devolve o endereco do ponto (x, y). */
static const uint8_t *busca_ref(const uint8_t *s, int L, int A, int x, int y, int w, int h, int a, int b, uint8_t *t, int *passo) {
    if (x >= a && y >= a && x + w + b <= L && y + h + b <= A) { *passo = L; return s + y*L + x; }
    for (int i = 0; i < h + a + b; i++) for (int k = 0; k < w + a + b; k++) t[i*24 + k] = s[mlim(y - a + i, A - 1)*L + mlim(x - a + k, L - 1)];
    *passo = 24; return t + a*24 + a;
}
#define TAP6(p, e) ((p)[-2*(e)] - 5*(p)[-(e)] + 20*(p)[0] + 20*(p)[e] - 5*(p)[2*(e)] + (p)[3*(e)])

/* Luma de w x w pontos com vetor de quarto de ponto (dx, dy): s no ponto inteiro, com l pontos por linha; saida em d, 16 por linha. */
static inline __attribute__((always_inline)) void luma_q(const uint8_t *s, int l, int dx, int dy, int w, uint8_t *d) {
    uint8_t a[256], b[256]; int na = 0, nb = 0;
    #define CADA for (int i = 0; i < w; i++) for (int k = 0; k < w; k++)
    if (!dx && !dy) { CADA d[i*16 + k] = s[i*l + k]; return; }
    if (dx == 2 && dy || dy == 2 && dx) {            /* o centro, e a media com o meio ponto mais perto */
        short t[21*16];
        for (int i = 0; i < w + 5; i++) { const uint8_t *q = s + (i - 2)*l; for (int k = 0; k < w; k++) t[i*16 + k] = TAP6(q + k, 1); }
        CADA { short *q = t + (i + 2)*16 + k; a[i*16 + k] = m255((TAP6(q, 16) + 512) >> 10); } na = 1;
        if (dx == 2 && dy != 2) { const uint8_t *q = s + (dy == 3)*l; CADA b[i*16 + k] = m255((TAP6(q + i*l + k, 1) + 16) >> 5); nb = 1; }
        else if (dy == 2 && dx != 2) { const uint8_t *q = s + (dx == 3); CADA b[i*16 + k] = m255((TAP6(q + i*l + k, l) + 16) >> 5); nb = 1; }
    } else {
        if (dx) { const uint8_t *q = s + (dy == 3)*l; CADA a[i*16 + k] = m255((TAP6(q + i*l + k, 1) + 16) >> 5); na = 1; }
        if (dy) { const uint8_t *q = s + (dx == 3); CADA b[i*16 + k] = m255((TAP6(q + i*l + k, l) + 16) >> 5); nb = 1; }
        if (!dy && dx != 2) { const uint8_t *q = s + (dx == 3); CADA b[i*16 + k] = q[i*l + k]; nb = 1; }
        if (!dx && dy != 2) { const uint8_t *q = s + (dy == 3)*l; CADA a[i*16 + k] = q[i*l + k]; na = 1; }
    }
    if (na && nb) CADA d[i*16 + k] = (a[i*16 + k] + b[i*16 + k] + 1) >> 1; else memcpy(d, na ? a : b, 256);
}

/* Preve um quadrado de w x w (8 ou 16) no ponto (x, y) da luma, e a croma dele, com o vetor v; escreve em mim. */
static void preve_inter(int x, int y, int w, V v) {
    uint8_t t[24*24], d[256]; int l; Quadro *r = &mref[v.r];
    const uint8_t *s = busca_ref(r->p[0], MLUMA, MALTO, x + (v.x >> 2), y + (v.y >> 2), w, w, 2, 3, t, &l);
    if (w == 16) luma_q(s, l, v.x & 3, v.y & 3, 16, d); else luma_q(s, l, v.x & 3, v.y & 3, 8, d);
    int *q = mpeso[v.r][0], g = mlog[0], m = g ? 1 << (g - 1) : 0; uint8_t *o = mim.p[0] + y*MLUMA + x;
    for (int i = 0; i < w; i++) for (int k = 0; k < w; k++) o[i*MLUMA + k] = m255(((d[i*16 + k]*q[0] + m) >> g) + q[1]);
    x /= 2; y /= 2; w /= 2; int dx = v.x & 7, dy = v.y & 7; g = mlog[1]; m = g ? 1 << (g - 1) : 0;
    for (int p = 1; p < 3; p++) {
        s = busca_ref(r->p[p], MCROMA, MALTO/2, x + (v.x >> 3), y + (v.y >> 3), w, w, 0, 1, t, &l); q = mpeso[v.r][p]; o = mim.p[p] + y*MCROMA + x;
        for (int i = 0; i < w; i++) for (int k = 0; k < w; k++) { const uint8_t *z = s + i*l + k;
            int e = ((8 - dx)*(8 - dy)*z[0] + dx*(8 - dy)*z[1] + (8 - dx)*dy*z[l] + dx*dy*z[l + 1] + 32) >> 6;
            o[i*MCROMA + k] = m255(((e*q[0] + m) >> g) + q[1]); }
    }
}

/* ---- residuo ---- */

static const uint8_t NORMA[6][3] = { {10,16,13}, {11,18,14}, {13,20,16}, {14,23,18}, {16,25,20}, {18,29,23} };

/* Soma ao bloco 4x4 em o, de l pontos por linha, o residuo dos niveis c (posicao raster) no QP q.
 *   dc     NULL: o DC vem de c; senao, o DC ja escalado */
static void residuo4(uint8_t *o, int l, const int *c, int q, const int *dc) {
    int d[16], e = q/6; const uint8_t *n = NORMA[q % 6];
    for (int i = 0; i < 16; i++) { int y = i >> 2, x = i & 3; d[i] = c ? c[i]*n[x & y & 1 ? 1 : (x | y) & 1 ? 2 : 0] << e : 0; }
    if (dc) d[0] = *dc;
    for (int i = 0; i < 4; i++) { int *p = d + 4*i, a = p[0] + p[2], b = p[0] - p[2], f = (p[1] >> 1) - p[3], g = p[1] + (p[3] >> 1); p[0] = a + g; p[1] = b + f; p[2] = b - f; p[3] = a - g; }
    for (int i = 0; i < 4; i++) { int *p = d + i, a = p[0] + p[8], b = p[0] - p[8], f = (p[4] >> 1) - p[12], g = p[4] + (p[12] >> 1), r[4] = { a + g, b + f, b - f, a - g };
        for (int k = 0; k < 4; k++) o[k*l + i] = m255(o[k*l + i] + ((r[k] + 32) >> 6)); }
}

/* Os 16 DC do I16x16, ja escalados, por bloco em ordem raster. */
static void dc_luma(int *d) {
    memset(d, 0, 64); if (!(mt.tem & 1)) return;
    int t[16], e = mqp/6, n = 16*NORMA[mqp % 6][0]; const int *c = mt.c[0];
    #define HAD(o, p, k) { int a_ = p[0] + p[k], b_ = p[0] - p[k], f_ = p[2*k] - p[3*k], g_ = p[2*k] + p[3*k]; o[0] = a_ + g_; o[k] = a_ - g_; o[2*k] = b_ - f_; o[3*k] = b_ + f_; }
    for (int i = 0; i < 4; i++) { const int *p = c + 4*i; int *o = t + 4*i; HAD(o, p, 1) }
    for (int i = 0; i < 4; i++) { const int *p = t + i; int *o = d + i; HAD(o, p, 4) }
    for (int i = 0; i < 16; i++) d[i] = e < 6 ? (d[i]*n + (1 << (5 - e))) >> (6 - e) : d[i]*n << (e - 6);
}

/* ---- intra ---- */

/* Preve o bloco 4x4 em o, com o modo m. ha: bit 0 esquerda, 1 cima, 2 canto, 3 cima-direita. Devolve 0 se falta vizinho. */
static int preve_i4(uint8_t *o, int l, int m, int ha) {
    int v[13]; static const uint8_t PEDE[9] = { 2, 1, 0, 2, 7, 7, 7, 2, 1 };
    if ((ha & PEDE[m]) != PEDE[m]) return 0;
    #define EL(i) v[3 - (i)]                         /* esquerda; EL(-1) e o canto */
    #define CI(i) v[5 + (i)]                         /* cima; CI(-1) e o canto */
    if (ha & 1) for (int i = 0; i < 4; i++) EL(i) = o[i*l - 1];
    if (ha & 4) v[4] = o[-l - 1];
    if (ha & 2) for (int i = 0; i < 8; i++) CI(i) = o[(i < 4 || ha & 8 ? i : 3) - l];
    #define M2(a, b) (((a) + (b) + 1) >> 1)
    #define M3(a, b, c) (((a) + 2*(b) + (c) + 2) >> 2)
    int dc = 128; if (m == 2 && ha & 3) { int s = 0; for (int i = 0; i < 4; i++) s += (ha & 1 ? EL(i) : 0) + (ha & 2 ? CI(i) : 0); dc = (ha & 3) == 3 ? (s + 4) >> 3 : (s + 2) >> 2; }
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { int r, z, a;
        switch (m) {
        case 0: r = CI(x); break;
        case 1: r = EL(y); break;
        case 2: r = dc; break;
        case 3: r = x + y == 6 ? M3(CI(6), CI(7), CI(7)) : M3(CI(x+y), CI(x+y+1), CI(x+y+2)); break;
        case 4: r = M3(v[3+x-y], v[4+x-y], v[5+x-y]); break;
        case 5: z = 2*x - y; a = x - (y >> 1); r = z >= 0 ? z & 1 ? M3(CI(a-2), CI(a-1), CI(a)) : M2(CI(a-1), CI(a)) : z == -1 ? M3(EL(0), v[4], CI(0)) : M3(EL(y-1), EL(y-2), EL(y-3)); break;
        case 6: z = 2*y - x; a = y - (x >> 1); r = z >= 0 ? z & 1 ? M3(EL(a-2), EL(a-1), EL(a)) : M2(EL(a-1), EL(a)) : z == -1 ? M3(EL(0), v[4], CI(0)) : M3(CI(x-1), CI(x-2), CI(x-3)); break;
        case 7: a = x + (y >> 1); r = y & 1 ? M3(CI(a), CI(a+1), CI(a+2)) : M2(CI(a), CI(a+1)); break;
        default: z = x + 2*y; a = y + (x >> 1); r = z > 5 ? EL(3) : z == 5 ? M3(EL(2), EL(3), EL(3)) : z & 1 ? M3(EL(a), EL(a+1), EL(a+2)) : M2(EL(a), EL(a+1)); }
        o[y*l + x] = r;
    }
    return 1;
}

/* Preve um quadrado n x n (16 de luma, 8 de croma) por linhas (0), colunas (1) ou plano (3). ha: como em preve_i4. Devolve 0 se falta vizinho. */
static int preve_n(uint8_t *o, int l, int n, int m, int ha) {
    int pede = m == 0 ? 2 : m == 1 ? 1 : 7; if ((ha & pede) != pede) return 0;
    if (m == 0) { for (int i = 0; i < n; i++) memcpy(o + i*l, o - l, n); return 1; }
    if (m == 1) { for (int i = 0; i < n; i++) memset(o + i*l, o[i*l - 1], n); return 1; }
    int h = 0, v = 0, k = n/2; for (int i = 1; i <= k; i++) { h += i*(o[k - 1 + i - l] - o[k - 1 - i - l]); v += i*(o[(k - 1 + i)*l - 1] - o[(k - 1 - i)*l - 1]); }
    int b = n == 16 ? (5*h + 32) >> 6 : (34*h + 32) >> 6, c = n == 16 ? (5*v + 32) >> 6 : (34*v + 32) >> 6, a = 16*(o[(n - 1)*l - 1] + o[n - 1 - l]);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) o[y*l + x] = m255((a + b*(x - k + 1) + c*(y - k + 1) + 16) >> 5);
    return 1;
}

/* ---- o MB ---- */

/* Modos I4x4 dos vizinhos: da fileira de cima, por bloco de 4 colunas, e da esquerda. 2 = vizinho que nao e I4x4. */
typedef struct { signed char cima[W*4], esq[4]; } Modos;

/* Monta em mim o MB `mb` que le_mb() acabou de ler (e_tam, e_v, mt), com os vizinhos ja montados.
 *   md     os modos dos vizinhos
 *   modo   saida: os 16 modos do MB em ordem raster, para guarda_modos()
 * Devolve 1, ou 0 se a predicao pede um vizinho que nao existe (o quadro nao se le assim). */
static int monta(int mb, const Modos *md, signed char modo[16]) {
    static const uint8_t BX[16] = {0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3}, BY[16] = {0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3};
    int mx = mb % W, my = mb/W, x0 = mx*16, y0 = my*16, ha = !!mx | !!my << 1 | (mx && my) << 2, dc[16];
    uint8_t *o = mim.p[0] + y0*MLUMA + x0; memset(modo, 2, 16);
    if (e_tam != -2) {
        const V *v = e_v; int um = 1; for (int i = 1; i < 4; i++) um &= v[i].r == v->r && v[i].x == v->x && v[i].y == v->y;
        if (um) preve_inter(x0, y0, 16, *v); else for (int i = 0; i < 4; i++) preve_inter(x0 + 8*(i & 1), y0 + 8*(i >> 1), 8, v[i]);
        GUARDA_PREV(x0, y0, 16)
        for (int k = 0; k < 16; k++) if (mt.tem >> (1 + k) & 1) residuo4(o + BY[k]*4*MLUMA + BX[k]*4, MLUMA, mt.c[1 + k], mqp, 0);
    } else {
        if (mt.i16 < 0) for (int k = 0; k < 16; k++) {
            int x = BX[k], y = BY[k], a = x ? modo[4*y + x - 1] : mx ? md->esq[y] : -1, b = y ? modo[4*y - 4 + x] : my ? md->cima[mx*4 + x] : -1;
            int p = a < 0 || b < 0 ? 2 : a < b ? a : b, r = mt.i4[k], m = r < 0 ? p : r + (r >= p); uint8_t *q = o + y*4*MLUMA + x*4;
            int h = (x || mx) | (y || my) << 1 | ((x || mx) && (y || my)) << 2 | (y ? !(0xA888 >> k & 1) : my && (x < 3 || mx < W - 1)) << 3;
            modo[4*y + x] = m; if (!preve_i4(q, MLUMA, m, h)) return 0;
            GUARDA_PREV(x0 + x*4, y0 + y*4, 4)
            if (mt.tem >> (1 + k) & 1) residuo4(q, MLUMA, mt.c[1 + k], mqp, 0);
        } else {
            if (mt.i16 == 2) { int s = 0; for (int i = 0; i < 16; i++) s += (mx ? o[i*MLUMA - 1] : 0) + (my ? o[i - MLUMA] : 0);
                s = mx && my ? (s + 16) >> 5 : mx || my ? (s + 8) >> 4 : 128; for (int i = 0; i < 16; i++) memset(o + i*MLUMA, s, 16); }
            else if (!preve_n(o, MLUMA, 16, mt.i16, ha)) return 0;
            GUARDA_PREV(x0, y0, 16)
            dc_luma(dc);
            for (int k = 0; k < 16; k++) { int d = dc[BY[k]*4 + BX[k]], t = mt.tem >> (1 + k) & 1; if (d || t) residuo4(o + BY[k]*4*MLUMA + BX[k]*4, MLUMA, t ? mt.c[1 + k] : 0, mqp, &d); }
        }
        for (int p = 1; p < 3; p++) { uint8_t *q = mim.p[p] + y0/2*MCROMA + x0/2;
            if (mt.cipr) { if (!preve_n(q, MCROMA, 8, mt.cipr == 1 ? 1 : mt.cipr == 2 ? 0 : 3, ha)) return 0; continue; }
            int c[2] = {0}, e[2] = {0}, v[4]; for (int i = 0; i < 8; i++) { if (my) c[i >> 2] += q[i - MCROMA]; if (mx) e[i >> 2] += q[i*MCROMA - 1]; }
            for (int b = 0; b < 4; b++) { int x = b & 1, y = b >> 1, usa_c = my && (x == y || x || !mx), usa_e = mx && (x == y || y || !my);
                v[b] = usa_c && usa_e ? (c[x] + e[y] + 4) >> 3 : usa_c ? (c[x] + 2) >> 2 : usa_e ? (e[y] + 2) >> 2 : 128; }
            for (int i = 0; i < 8; i++) for (int k = 0; k < 8; k++) q[i*MCROMA + k] = v[(i >> 2)*2 + (k >> 2)];
        }
    }
#ifdef SIMBOLOS
    for (int p = 1; p < 3; p++) for (int i = 0; i < 8; i++) memcpy(cprev[p-1] + (y0/2 + i)*MCROMA + x0/2, mim.p[p] + (y0/2 + i)*MCROMA + x0/2, 8);
#endif
    if (mt.tem >> 17) for (int p = 0; p < 2; p++) {
        int d[4] = {0}, *c = mt.c[17 + p]; uint8_t *q = mim.p[p + 1] + y0/2*MCROMA + x0/2;
        if (mt.tem >> (17 + p) & 1) { int n = 16*NORMA[mqpc % 6][0], a = c[0] + c[1], b = c[0] - c[1], f = c[2] + c[3], g = c[2] - c[3], r[4] = { a + f, b + g, a - f, b - g };
            for (int i = 0; i < 4; i++) d[i] = (r[i]*n << (mqpc/6)) >> 5; }
        for (int b = 0; b < 4; b++) { int t = mt.tem >> (19 + 4*p + b) & 1; if (t || d[b]) residuo4(q + (b >> 1)*4*MCROMA + (b & 1)*4, MCROMA, t ? mt.c[19 + 4*p + b] : 0, mqpc, d + b); }
    }
    return 1;
}

/* Passa os modos do MB `mb` para os vizinhos. */
static void guarda_modos(Modos *md, int mb, const signed char modo[16]) { memcpy(md->cima + mb % W*4, modo + 12, 4); for (int i = 0; i < 4; i++) md->esq[i] = modo[4*i + 3]; }
/* Antes de cada le_mb(): esquece o MB anterior. */
static inline void limpa_mb(void) { mt.tem = 0; mt.i16 = -1; mt.cipr = 0; }
