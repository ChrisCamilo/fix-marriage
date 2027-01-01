/* leitor_pb.h -- leitor de slices P, B e I em CABAC, so a sintaxe, com estado copiavel por MB.
 *
 * Nao reconstroi imagem (isso e o monta_p.h, pelos ganchos GUARDA_*): no CABAC, o que se le depende so do que ja foi lido no
 * proprio slice (nem a referencia nem o modo direto mudam a leitura). Cobre o que o filme
 * usa: Main, progressivo, 4:2:0, sem transformada 8x8; todos os tipos de MB de P e B e os
 * intra dentro deles. Ordem e contextos: norma 7.3.5 e 9.3.3.1, conferidos nos P e B integros
 * (guia_pb.py confere).
 *
 * A leitura morre (s->morto) com: ref_idx alem das referencias ativas, I_PCM, nivel de
 * coeficiente ou vetor impossivel, fim de slice fora de hora. E, com as regras ligadas (HABITO), com o que o
 * codificador do filme nunca fez nos 982 quadros P e B que se leem inteiros (2,85 milhoes de MBs
 * nao pulados, 0 excecoes de cada uma):
 *   - mb_qp_delta != 0;                                    [R_DQ; abaixo R_VAZIO, R_DIRETO, R_MENOR com R_SUBDIR, R_VETOR]
 *   - bit de CBP aceso sem nenhum coeficiente: 8x8 de luma (3,15 milhoes), AC do I16x16
 *     (51 mil), DC de croma (1,03 milhao), AC de croma (147 mil);
 *   - MB direto de B sem residuo (984 mil): ele escreve pulado;
 *   - em 8x8, sub-bloco menor que 8x8 ou direto (6,8 mil);
 *   - em P, vetor acima de 144 pixels ou bloco mais de 32 pixels fora da imagem. O vetor inteiro
 *     so se calcula em P (em B o direto depende de outro quadro); conferido com os 389.396 que o
 *     FFmpeg exporta em 2334-2358 e 3320-3347: iguais. Em B vale so a diferenca, no dobro disso. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "../anchor/tabelas_cabac.h"
#include "leitor_pb_ctx.h"
#include "guia_ctx.h"
#define W 120
#define H 68
typedef unsigned char u8;
#ifndef POR_FIO
#define POR_FIO                                     /* __thread: cada fio com a sua copia do RBSP, para trocar bits nela (zona.c) */
#endif
static POR_FIO u8 *dado; static long nbits;
static int QP, TB, MODELO, NR[2];                   /* TB: 1 = slice B; 2 = slice I, com os contextos do guia_ctx.h */
/* regras do codificador ligadas, um bit cada: outro codificador pode quebrar umas e seguir as outras */
enum { R_DQ = 1, R_VAZIO = 2, R_DIRETO = 4, R_MENOR = 8, R_SUBDIR = 16, R_VETOR = 32, R_TODAS = 63 };
static int HABITO = R_TODAS;
/* HABITO=0 (ambiente) desliga todas; senao valem as de REGRAS (ambiente, soma dos bits; padrao: todas) */
static int regras(int padrao) { const char *h = getenv("HABITO"), *r = getenv("REGRAS"); if (h ? !atoi(h) : !padrao) return 0; return r ? atoi(r) : R_TODAS; }

/* O que um MB deixa para o da direita e o de baixo: blocos da ultima fileira/coluna */
typedef struct { u8 aqui, skip, direto, intra, i16, cbp, cipr; u8 ref[2][2]; u8 mvd[2][4][2]; unsigned cbf; } Viz;
/* Vetor de um bloco 8x8 num slice P: r = referencia, -1 = intra, -2 = nao existe */
typedef struct { signed char r; short x, y; } V;
typedef struct {
    int rng, off; long pos; u8 st[P_N], mps[P_N];
    Viz cima[W], esq; int mb, dq; u8 morto;
    /* so em P, e so copiado em P: vetores da fileira de cima, da esquerda e do canto de cima a esquerda */
    V vc[W][2], ve[2], vd;
} P;
static inline void copia(P *d, const P *s) { memcpy(d, s, TB ? offsetof(P, vc) : sizeof *s); }
/* trocas pedidas, em ordem crescente */
#ifndef MAXT
#define MAXT 6
#endif
typedef struct { long t[MAXT]; int n; } T;
static __thread const T *tr;
static __thread int e_mvd, e_niv, e_dq;             /* maiores valores lidos no MB: para medir */
static __thread V e_v[4], e_sk; static __thread int e_tam, e_cbp;    /* vetores do MB P, o do pulado, a particao (-1 pulado, -2 intra) e o cbp: idem */

static inline int rd(P *s) {
    int b = s->pos < nbits ? (dado[s->pos >> 3] >> (7 - (s->pos & 7))) & 1 : 0;
    if (tr) for (int i = 0; i < tr->n; i++) if (tr->t[i] == s->pos) b ^= 1;
    s->pos++; return b;
}
/* gancho do simbolos.h: ANOTA(contexto, valor lido, chance do menos provavel, o mais provavel) a cada simbolo; o sinal do coeficiente vai
 * como contexto 400. Sem ANOTA, nao custa nada */
static inline int bin(P *s, int c) {
    int e = s->st[c], r = rLPS_table_64x4[e][(s->rng >> 6) & 3], v;
#ifdef ANOTA
    int mais = s->mps[c]; float menos = (float)r/s->rng; ev_pede = s->pos;
#endif
    s->rng -= r;
    if (s->off >= s->rng) { v = !s->mps[c]; s->off -= s->rng; s->rng = r; if (!e) s->mps[c] ^= 1; s->st[c] = AC_next_state_LPS_64[e]; }
    else { v = s->mps[c]; s->st[c] = AC_next_state_MPS_64[e]; }
    while (s->rng < 256) { s->rng <<= 1; s->off = (s->off << 1) | rd(s); }
#ifdef ANOTA
    ANOTA(c, v, menos, mais);
#endif
    return v;
}
static inline int byp(P *s) { s->off = (s->off << 1) | rd(s); if (s->off >= s->rng) { s->off -= s->rng; return 1; } return 0; }
static inline int term(P *s) { s->rng -= 2; if (s->off >= s->rng) return 1; while (s->rng < 256) { s->rng <<= 1; s->off = (s->off << 1) | rd(s); } return 0; }
/* Exp-Golomb de ordem k em bypass; mata acima de 2^20 */
static int eg(P *s, int k) {
    int v = 0, b = 0; while (byp(s)) { v += 1 << k; if (++k > 20) { s->morto = 1; return 0; } }
    while (k--) if (byp(s)) b |= 1 << k;
    return v + b;
}
/* limites do codificador, medidos nos P integros, em quartos de pixel: batem exatos em varios quadros */
#define V_MAX 576                                   /* vetor: 144 pixels para cada lado */
#define V_FORA 128                                  /* bloco 8x8 fora da imagem (1920x1088): 32 pixels */
static inline int vetor_impossivel(int x, int y, int bx, int by) {      /* bx, by: canto do bloco 8x8, em pixels */
    return abs(x) > V_MAX || abs(y) > V_MAX || bx*4 + x < -V_FORA || by*4 + y < -V_FORA
        || bx*4 + x > (W*16-8)*4 + V_FORA || by*4 + y > (H*16-8)*4 + V_FORA;
}
/* ganchos para medir a sintaxe do MB (evidencia_pb.c); vazios, nao custam nada */
#ifndef CONTA_BLOCO
#define CONTA_BLOCO(t)
#define CONTA_SIG(ns, ultimo)
#define CONTA_NIVEL(v)
#define CONTA_TIPO(tam, dir, intra, lis, np)
#endif
/* ganchos para montar a imagem do MB (monta_p.h): coeficientes, modos intra. Vazios, nao custam nada */
#ifndef GUARDA_BLOCO
#define GUARDA_BLOCO(t, k)                          /* vem ai o bloco k (0 a 15; croma: componente, ou componente*4 + bloco) do tipo t */
#define GUARDA_POS(i)                               /* o coeficiente i, na ordem de leitura, nao e zero */
#define GUARDA_NIVEL(v)                             /* o nivel do ultimo que falta: vem de tras para a frente */
#define GUARDA_I4(k, r)                             /* bloco k do I4x4: r = -1, o modo previsto; senao rem_intra4x4_pred_mode */
#define GUARDA_I16(m)
#define GUARDA_CIPR(m)
#endif
/* tipos de bloco: 0 DC16, 1 AC16, 2 luma 4x4, 3 DC croma, 4 AC croma */
static const int NC[5]={16,15,16,4,15}, INI[5]={0,1,0,0,1}, C2M[5]={4,4,4,3,4};
static int bloco(P *s, int t, int inc) {
    if (!bin(s, P_BCBP[t] + inc)) return 0;
    int n = NC[t], ns = 0, i; for (i = 0; i < n - 1; i++) if (bin(s, P_MAP[t] + i + INI[t])) { ns++; GUARDA_POS(i); if (bin(s, P_LAST[t] + i + INI[t])) break; }
    if (i == n - 1) { ns++; GUARDA_POS(i); }
    CONTA_BLOCO(t); CONTA_SIG(ns, i);
    int c1 = 1, c2 = 0;
    while (ns--) {
        int v = 1;
        if (bin(s, P_ONE[t] + c1)) {
            int k = 0; if (bin(s, P_ABS[t] + c2)) { int l = 1; while (l && k < 12) { l = bin(s, P_ABS[t] + c2); k++; } if (l) { k = 13 + eg(s, 0); if (s->morto) return 1; } }
            v = 2 + k; if (c2 < C2M[t]) c2++; c1 = 0;
        } else if (c1 && c1 < 4) c1++;
        if (v > e_niv) e_niv = v;
        CONTA_NIVEL(v);
        int neg = byp(s); (void)neg;
#ifdef ANOTA
        ev_pede = s->pos; ANOTA(400, neg, .5f, 0);
#endif
        GUARDA_NIVEL(neg ? -v : v);
    }
    return 1;
}
static int mvd1(P *s, int k, int soma, int *val) {
    *val = 0; if (!bin(s, P_MV0 + 5*k + (soma < 3 ? 0 : soma > 32 ? 3 : 2))) return 0;
    int b = P_MV1 + 5*k, u = 0;
    if (bin(s, b)) { int l = 1; while (l && u < 7) { l = bin(s, b + (u == 0 ? 1 : u == 1 ? 2 : 3)); u++; } if (l) u = 8 + eg(s, 3); }
    int neg = byp(s); if (++u > e_mvd) e_mvd = u;
    *val = neg ? -u : u;
    if (u > 8192) s->morto = 1;                      /* vetor vai de -2048 a 2047,75: diferenca maxima 16384 quartos */
    if ((HABITO & R_VETOR) && u > 2*V_MAX) s->morto = 1;
    return u > 100 ? 100 : u;
}
static int refi(P *s, int inc, int n) {
    if (!bin(s, P_REF + inc)) return 0;
    int r = 1; if (bin(s, P_REF + 4)) { r = 2; while (bin(s, P_REF + 5)) if (++r > 31) break; }
    if (r >= n) s->morto = 1;
    return r;
}
/* predicao do vetor (norma 8.4.1.3): vizinhos A esquerda, B cima, C cima-direita, D cima-esquerda */
static inline int med3(int a, int b, int c) { return a > b ? (b > c ? b : a > c ? c : a) : (a > c ? a : b > c ? c : b); }
static V mediana(V a, V b, V c, V d, int ref) {
    if (c.r == -2) c = d;
    V v = a; v.r = ref; if (b.r == -2 && c.r == -2 && a.r != -2) return v;
    int n = (a.r == ref) + (b.r == ref) + (c.r == ref);
    if (n == 1) { v = a.r == ref ? a : b.r == ref ? b : c; return v; }
    v.x = med3(a.x, b.x, c.x); v.y = med3(a.y, b.y, c.y); return v;
}
/* mb_type intra dentro de P ou B: 0 = I4x4; senao I16x16 com o cbp em *cbp; -1 = I_PCM */
static int mb_intra(P *s, int c0, int *cbp) {
    if (!bin(s, c0)) return 0;
    if (term(s)) return -1;
    int ac = bin(s, P_MBT+8), cr = 0; if (bin(s, P_MBT+9)) cr = 1 + bin(s, P_MBT+9);
    int m = bin(s, P_MBT+10) << 1; m |= bin(s, P_MBT+10); (void)m; GUARDA_I16(m); *cbp = cr*16 + (ac ? 15 : 0); return 1;
}
/* listas usadas (bit 0 = L0, bit 1 = L1) por particao dos mb_type de B 4 a 21, 16x8 nos pares e 8x16 nos impares */
static const u8 BL[9][2]={{1,1},{2,2},{1,2},{2,1},{1,3},{2,3},{3,1},{3,2},{3,3}};
/* sub_mb_type de B 1 a 12: listas e forma (0 = 8x8, 1 = 8x4, 2 = 4x8, 3 = 4x4) */
static const u8 SBL[13]={0,1,2,3,1,1,2,2,3,3,1,2,3}, SBF[13]={0,0,0,0,1,2,1,2,1,2,3,3,3};

/* Le um MB inteiro. s->morto = 1 se o lixo se denuncia. */
static void le_mb(P *s) {
    int mx = s->mb % W; Viz *C = s->mb >= W ? &s->cima[mx] : NULL, *E = mx ? &s->esq : NULL, m; memset(&m, 0, sizeof m); m.aqui = 1;
    int cbp = 0, dir = 0, i4 = 0, t = 0, dq = 0;
    u8 ref[2][4] = {{0}}, mvd[2][16][2]; memset(mvd, 0, sizeof mvd); e_mvd = e_niv = e_dq = 0;
    /* vetores (P): vizinhos do MB, o do MB pulado e os quatro 8x8 deste */
    static const V NADA = {-2,0,0}, INTRA = {-1,0,0}; V va[2], vb[2], vcd, vdd, u[4], sk = {0,0,0};
    if (!TB) {
        va[0] = E ? s->ve[0] : NADA; va[1] = E ? s->ve[1] : NADA; vb[0] = C ? s->vc[mx][0] : NADA; vb[1] = C ? s->vc[mx][1] : NADA;
        vcd = C && mx < W-1 ? s->vc[mx+1][0] : NADA; vdd = C && mx ? s->vd : NADA;
        if (E && C && (va[0].r || va[0].x || va[0].y) && (vb[0].r || vb[0].x || vb[0].y)) sk = mediana(va[0], vb[0], vcd, vdd, 0);
        for (int i = 0; i < 4; i++) u[i] = sk;
        e_sk = sk; e_tam = -1; e_cbp = 0;
    }
    if (TB != 2 && bin(s, (TB ? P_MBB+7 : P_MBT) + (E && !E->skip) + (C && !C->skip))) { m.skip = m.direto = 1; goto fim; }
    {
    int np = 0, lis[4] = {0}, forma[4] = {0}, tam = 0;   /* tam: 0 = 16x16, 1 = 16x8, 2 = 8x16, 3 = 8x8 */
    if (TB == 2) { m.intra = 1; e_tam = -2;
        if (bin(s, P_MBT + (E && E->i16) + (C && C->i16))) { if (term(s)) t = -1; else { int ac = bin(s, P_MBT+4), cr = 0; if (bin(s, P_MBT+5)) cr = 1 + bin(s, P_MBT+6);
            int q = bin(s, P_MBT+7) << 1; q |= bin(s, P_MBT+8); GUARDA_I16(q); cbp = cr*16 + (ac ? 15 : 0); t = 1; } }
    } else if (!TB) {
        if (bin(s, P_MBT+4)) { t = mb_intra(s, P_MBT+7, &cbp); m.intra = 1; }
        else { if (bin(s, P_MBT+5)) tam = bin(s, P_MBT+7) ? 1 : 2; else tam = bin(s, P_MBT+6) ? 3 : 0;
            np = tam == 3 ? 4 : tam ? 2 : 1; for (int i = 0; i < np; i++) lis[i] = 1;
            if (tam == 3) for (int i = 0; i < 4; i++) forma[i] = bin(s, P_SUBP+1) ? 0 : !bin(s, P_SUBP+3) ? 1 : bin(s, P_SUBP+4) ? 2 : 3;
            if ((HABITO & R_MENOR) && (forma[0] | forma[1] | forma[2] | forma[3])) { s->morto = 1; return; } }
    } else if (!bin(s, P_MBB + (E && !E->direto) + (C && !C->direto))) dir = 1;
    else if (!bin(s, P_MBB+4)) { np = 1; lis[0] = bin(s, P_MBB+6) ? 2 : 1; }
    else {
        int b = bin(s, P_MBB+5) << 3; b |= bin(s, P_MBB+6) << 2; b |= bin(s, P_MBB+6) << 1; b |= bin(s, P_MBB+6);
        if (b == 13) { t = mb_intra(s, P_MBB+6, &cbp); m.intra = 1; }
        else if (b == 15) { tam = 3; np = 4;
            for (int i = 0; i < 4; i++) { int q = 0;
                if (bin(s, P_SUBB)) { if (!bin(s, P_SUBB+1)) q = 1 + bin(s, P_SUBB+3);
                    else { q = 3; if (bin(s, P_SUBB+2)) { if (bin(s, P_SUBB+3)) { q = 11 + bin(s, P_SUBB+3); goto sub; } q += 4; }
                        q += 2*bin(s, P_SUBB+3); q += bin(s, P_SUBB+3); } }
sub:            lis[i] = SBL[q]; forma[i] = SBF[q]; if ((!q && (HABITO & R_SUBDIR)) || (q > 3 && (HABITO & R_MENOR))) { s->morto = 1; return; } } }
        else { int q = b < 8 ? b + 3 : b == 14 ? 11 : 0; if (!q) q = ((b << 1) | bin(s, P_MBB+6)) - 4;
            if (q == 3) { np = 1; lis[0] = 3; } else { tam = q & 1 ? 2 : 1; np = 2; lis[0] = BL[(q-4) >> 1][0]; lis[1] = BL[(q-4) >> 1][1]; } }
    }
    CONTA_TIPO(tam, dir, m.intra, lis, np);
    if (!TB) { e_tam = m.intra ? -2 : tam; if (m.intra) for (int i = 0; i < 4; i++) u[i] = INTRA; else for (int i = 0; i < 4; i++) u[i] = NADA; }
    if (m.intra) {
        if (t < 0) { s->morto = 1; return; }
        i4 = !t; m.i16 = t; if (i4) for (int k = 0; k < 16; k++) { int r = -1; if (!bin(s, P_IPR)) { r = bin(s, P_IPR+1); r |= bin(s, P_IPR+1) << 1; r |= bin(s, P_IPR+1) << 2; } (void)r; GUARDA_I4(k, r); }
        int v = 0; if (bin(s, P_CIPR + (E && E->cipr) + (C && C->cipr))) { v = 1; if (bin(s, P_CIPR+3)) v = 2 + bin(s, P_CIPR+3); }
        m.cipr = v; GUARDA_CIPR(v);
    } else if (!dir) {
        /* geometria: canto (em blocos 4x4) e tamanho de cada particao */
        static const u8 X[4][4]={{0},{0,0},{0,2},{0,2,0,2}}, Y[4][4]={{0},{0,2},{0,0},{0,0,2,2}}, LW[4]={4,4,2,2}, LH[4]={4,2,4,2};
        signed char rf[4] = {0};
        for (int l = 0; l <= TB; l++) if (NR[l] > 1) for (int i = 0; i < np; i++) if (lis[i] >> l & 1) {
            int x = X[tam][i] >> 1, y = Y[tam][i] >> 1;
            int a = x ? ref[l][2*y] : E ? E->ref[l][y] : 0, b = y ? ref[l][x] : C ? C->ref[l][x] : 0;
            int r = refi(s, a + 2*b, NR[l]); if (s->morto) return;
            if (!l) rf[i] = r;
            r = r > 0;
            for (int yy = y; yy < y + LH[tam]/2; yy++) for (int xx = x; xx < x + LW[tam]/2; xx++) ref[l][2*yy+xx] = r;
        }
        for (int l = 0; l <= TB; l++) for (int i = 0; i < np; i++) if (lis[i] >> l & 1) {
            int fo = forma[i], w = fo >= 2 ? 1 : LW[tam], h = fo == 1 || fo == 3 ? 1 : LH[tam];
            for (int y = Y[tam][i]; y < Y[tam][i] + LH[tam]; y += h) for (int x = X[tam][i]; x < X[tam][i] + LW[tam]; x += w) {
                V p; if (!TB) {                      /* o previsto; em 8x8 so vale sem sub-bloco menor (HABITO) */
                    int X8 = x >> 1, Y8 = y >> 1, ref = rf[i];
                    V A = X8 ? u[2*Y8] : va[Y8], B = Y8 ? u[X8] : vb[X8], D = X8 ? (Y8 ? u[0] : vb[0]) : Y8 ? va[0] : vdd, C1;
                    if (LW[tam] == 4) C1 = Y8 ? NADA : vcd; else if (Y8) C1 = X8 ? NADA : u[1]; else C1 = X8 ? vcd : vb[1];
                    V Cd = C1.r == -2 ? D : C1;
                    p = tam == 1 && !Y8 && B.r == ref ? B : tam == 1 && Y8 && A.r == ref ? A : tam == 2 && !X8 && A.r == ref ? A : tam == 2 && X8 && Cd.r == ref ? Cd : mediana(A, B, C1, D, ref);
                    p.r = ref; }
                u8 *a = x ? mvd[l][4*y+x-1] : E ? E->mvd[l][y] : NULL, *b = y ? mvd[l][4*y-4+x] : C ? C->mvd[l][x] : NULL; int v[2], dv[2];
                for (int k = 0; k < 2; k++) { v[k] = mvd1(s, k, (a ? a[k] : 0) + (b ? b[k] : 0), &dv[k]); if (s->morto) return; }
                if (!TB) { p.x += dv[0]; p.y += dv[1]; for (int yy = y>>1; yy < (y+h+1)>>1; yy++) for (int xx = x>>1; xx < (x+w+1)>>1; xx++) { u[2*yy+xx] = p; if ((HABITO & R_VETOR) && vetor_impossivel(p.x, p.y, mx*16 + xx*8, (s->mb/W)*16 + yy*8)) { s->morto = 1; return; } } }
                for (int yy = y; yy < y+h; yy++) for (int xx = x; xx < x+w; xx++) { mvd[l][4*yy+xx][0] = v[0]; mvd[l][4*yy+xx][1] = v[1]; }
            }
        }
    }
    if (!TB) memcpy(e_v, u, sizeof u);               /* ja aqui: quem da nota ao comeco de uma leitura que morre no residuo precisa deles */
    m.direto = dir;
    if (!m.i16) {
        for (int b8 = 0; b8 < 4; b8++) { int x = b8&1, y = b8>>1;
            int a = x ? !(cbp & (1<<(2*y))) : E ? !(E->cbp & (1<<(2*y+1))) : 0, b = y ? !(cbp & (1<<x)) : C ? !(C->cbp & (1<<(2+x))) : 0;
            cbp |= bin(s, P_CBP0 + a + 2*b) << b8; }
        if (bin(s, P_CBP1 + (E && E->cbp > 15) + 2*(C && C->cbp > 15))) cbp += bin(s, P_CBP2 + (E && (E->cbp>>4) == 2) + 2*(C && (C->cbp>>4) == 2)) ? 32 : 16;
    }
    m.cbp = cbp; e_cbp = cbp; if (!cbp && !m.i16) { if (dir && (HABITO & R_DIRETO)) { s->morto = 1; return; } goto fim; }
    if (bin(s, P_DQ + (s->dq != 0))) { dq = 1; if (bin(s, P_DQ+2)) { dq = 2; while (bin(s, P_DQ+3)) if (++dq > 104) break; } if (dq > e_dq) e_dq = dq; if ((HABITO & R_DQ) || dq > 52) { s->morto = 1; return; } }
    int f = m.intra;                                 /* vizinho que nao existe conta 1 em MB intra */
#define VE(bit) (E ? (E->cbf >> (bit)) & 1 : f)
#define VC(bit) (C ? (C->cbf >> (bit)) & 1 : f)
    unsigned ini = 0;
    if (m.i16) { GUARDA_BLOCO(0, 0); m.cbf |= bloco(s, 0, VE(0) + 2*VC(0)); }
    static const u8 ZX[16]={0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3}, ZY[16]={0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3};
    for (int k = 0; k < 16; k++) if (cbp >> (k>>2) & 1) { if (!(k & 3)) ini = m.cbf; int x = ZX[k], y = ZY[k], bit = 1+4*y+x; GUARDA_BLOCO(m.i16 ? 1 : 2, k);
        m.cbf |= (unsigned)bloco(s, m.i16 ? 1 : 2, (x ? (m.cbf >> (bit-1)) & 1 : VE(bit+3)) + 2*(y ? (m.cbf >> (bit-4)) & 1 : VC(bit+12))) << bit; if (s->morto) return;
        if ((HABITO & R_VAZIO) && (k & 3) == 3 && !m.i16 && m.cbf == ini) { s->morto = 1; return; } }
    if ((HABITO & R_VAZIO) && m.i16 && (cbp & 15) && !(m.cbf & 0x1FFFE)) { s->morto = 1; return; }
    if (cbp > 15) for (int bit = 17; bit < 19; bit++) { GUARDA_BLOCO(3, bit - 17); m.cbf |= (unsigned)bloco(s, 3, VE(bit) + 2*VC(bit)) << bit; }
    if ((HABITO & R_VAZIO) && cbp > 15 && cbp < 32 && !(m.cbf >> 17)) { s->morto = 1; return; }
    if (cbp > 31) for (int k = 0; k < 8; k++) { int x = k&1, y = (k>>1)&1, bit = 19+k; GUARDA_BLOCO(4, k);
        m.cbf |= (unsigned)bloco(s, 4, (x ? (m.cbf >> (bit-1)) & 1 : VE(bit+1)) + 2*(y ? (m.cbf >> (bit-2)) & 1 : VC(bit+2))) << bit; }
    if ((HABITO & R_VAZIO) && cbp > 31 && !(m.cbf >> 19)) s->morto = 1;
    if (s->morto) return;
    if (e_niv > 2063) { s->morto = 1; return; }
    }
fim:
    s->dq = dq;
    if (term(s) != (s->mb == W*H-1)) { s->morto = 1; return; }
    for (int l = 0; l < 2; l++) { for (int i = 0; i < 2; i++) m.ref[l][i] = ref[l][2+i]; for (int i = 0; i < 4; i++) memcpy(m.mvd[l][i], mvd[l][12+i], 2); }
    s->cima[mx] = m;
    for (int l = 0; l < 2; l++) { for (int i = 0; i < 2; i++) m.ref[l][i] = ref[l][2*i+1]; for (int i = 0; i < 4; i++) memcpy(m.mvd[l][i], mvd[l][4*i+3], 2); }
    s->esq = m; s->mb++;
    if (!TB) { memcpy(e_v, u, sizeof u); s->vd = vb[1]; s->ve[0] = u[1]; s->ve[1] = u[3]; s->vc[mx][0] = u[2]; s->vc[mx][1] = u[3]; }
}
static void inicia(P *s, long bit0) {
    memset(s, 0, sizeof *s); s->rng = 510; s->pos = bit0; for (int i=0;i<9;i++) s->off=(s->off<<1)|rd(s);
    for (int i=0;i<P_N;i++) { int j = i < 11 ? i : i < 66 ? 0 : i < 70 ? C_DQ+i-66 : i < 72 ? C_IPR+i-70 : i < 76 ? C_CIPR+i-72 : i < 80 ? C_CBP0+i-76 : i < 84 ? C_CBP1+i-80 : i < 88 ? C_CBP2+i-84 : i-88+C_BCBP[0];
        int q = TB == 2 ? ((CTX_MN[j][0]*QP)>>4)+CTX_MN[j][1] : ((P_MN[MODELO][i][0]*QP)>>4)+P_MN[MODELO][i][1]; if (q>=64) { q = q>126?126:q; s->st[i]=q-64; s->mps[i]=1; } else { q = q<1?1:q; s->st[i]=63-q; s->mps[i]=0; } }
}
static u8 *le(const char *fn, long *n) { FILE *f=fopen(fn,"rb"); if(!f){perror(fn);exit(1);} fseek(f,0,2); *n=ftell(f); rewind(f); u8*b=malloc(*n+16); if (fread(b,1,*n,f)!=(size_t)*n) exit(1); fclose(f); return b; }
