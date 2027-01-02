/* simbolos.h -- o juiz de simbolos: quanto uma leitura e mais previsivel do que o CABAC achava.
 *
 * A cada simbolo do MB (tipo, vetor, cbp, bloco com residuo, mapa, ultimo, nivel, sinal), varios contextos dizem a chance dele: os vizinhos,
 * a DCT da previsao, o salto na borda com o que ja foi lido, o brilho, o tamanho dos MBs ao lado. Duas misturas logisticas juntam tudo
 * (a ideia dos compressores PAQ). A nota e a soma de log2(chance do modelo / chance do CABAC), em bits: leitura certa ganha, porque o
 * filme e previsivel; lixo sai como o CABAC sorteia, e em media perde.
 *
 * So usa o que veio ANTES do simbolo. Isso se prova, nao se supoe: a 1a versao consultava a imagem do bloco intra ja com o residuo e
 * dava o dobro do ganho. O `simbolos mede causal` muda um coeficiente, remonta o MB e exige as previsoes anteriores iguais.
 *
 * Aprende em ordem, no proprio quadro. Incluir depois do monta_p.h com SIMBOLOS definido. Uma thread so. */
#include <math.h>
#define NCT 16                                      /* contextos por simbolo, no maximo */
#define TAB (1 << 22)                               /* casas da tabela de contextos (32 MB) */
#define NCLASSE 9
typedef struct { float p; unsigned short n, k; } Casa;                  /* chance do 1, quantas vezes se viu, conferencia do hash */
static float soma_ev[MAXEV];                       /* o ganho do ultimo MB ate cada simbolo, ele incluido */
static Casa *tab; static float prev_ev[MAXEV];                          /* a chance que o modelo deu ao 1 em cada simbolo do ultimo MB */
static float peso_m[16][NCT + 2], peso_b[16*32][NCT + 2];               /* pesos por classe, e por classe e posicao */
static const int LIMITE = 200; static const float TAXA = .002f, TAXA_B = .003f, K0 = 6, K1 = 1.6f;      /* afinados nas fileiras 0 a 43 */
/* o que se sabe dos blocos ja lidos: nao zeros de luma e croma, niveis, bits e cbp de cada MB. Indice 0 = borda da imagem */
static uint8_t nzl[4*H + 1][4*W + 1], nzc[2][2*H + 1][2*W + 1], mcbp[H + 1][W + 2]; static signed char niv[4*H][4*W][16]; static short mbb[H + 1][W + 2];
static float DC4[4][4]; static double ganho_classe[NCLASSE], bits_classe[NCLASSE]; static long conta_classe[NCLASSE];
static const char *CLASSE[NCLASSE] = { "tipo", "vetor", "cbp", "tem residuo", "mapa", "ultimo", "nivel > 1", "nivel", "sinal" };

/* Reserva a tabela e zera o que se aprendeu. Devolve nada. */
static void inicia_modelo(void) {
    tab = calloc(TAB, sizeof *tab);
    for (int i = 0; i < NCT + 2; i++) { float w = i ? .25f/3 : .4f; for (int s = 0; s < 16; s++) peso_m[s][i] = w; for (int s = 0; s < 512; s++) peso_b[s][i] = w; }
    for (int u = 0; u < 4; u++) for (int x = 0; x < 4; x++) DC4[u][x] = (u ? sqrtf(.5f) : .5f)*cosf((2*x + 1)*u*3.14159265f/8);
}
static inline float logito(float p) { return logf(p/(1 - p)); }
static inline float chance(float x) { if (x > 12) x = 12; if (x < -12) x = -12; return 1/(1 + expf(-x)); }
/* Quantiza com sinal: 0 a 14, 7 = perto de zero */
static inline int qs(float v) { float a = fabsf(v); int q = a < .25f ? 0 : a < .6f ? 1 : a < 1.2f ? 2 : a < 2.2f ? 3 : a < 4 ? 4 : a < 8 ? 5 : 6; return v < 0 ? 7 - q : 7 + q; }
/* Quantiza uma contagem: 0 a 11 */
static inline int ql(int v) { return v < 5 ? v : v < 8 ? 5 : v < 12 ? 6 : v < 20 ? 7 : v < 36 ? 8 : v < 70 ? 9 : v < 140 ? 10 : 11; }
static inline int mn(int a, int b) { return a < b ? a : b; }
/* DCT 4x4 de a em o */
static void dct(const float *a, float *o) {
    float t[16];
    for (int y = 0; y < 4; y++) for (int u = 0; u < 4; u++) { t[y*4+u] = 0; for (int x = 0; x < 4; x++) t[y*4+u] += a[y*4+x]*DC4[u][x]; }
    for (int v = 0; v < 4; v++) for (int u = 0; u < 4; u++) { o[v*4+u] = 0; for (int y = 0; y < 4; y++) o[v*4+u] += t[y*4+u]*DC4[v][y]; }
}
static const uint8_t ZBX[16] = {0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3}, ZBY[16] = {0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3};      /* bloco k: coluna e linha */

/* O que se sabe de um bloco 4x4 de luma antes dos coeficientes dele: dp = DCT da previsao; ea = o residuo dos pontos vizinhos (em cima e a
 * esquerda) levado para dentro; eb = o salto entre os vizinhos prontos e a previsao; at = atividade; br = brilho */
typedef struct { float dp[16], ea[16], eb[16]; int at, br;
    float eg[16]; int temg, cg; } Sabe;             /* do guia: os niveis que ele preve, se ha guia, e quao mal ele casa (0 a 4) */
/* O guia, se houver: a luma de um quadro parecido. O deslocamento dele (gdx, gdy) sai so do que ja se montou acima e a esquerda do MB */
static uint8_t *guia_img; static int gdx, gdy, gmb = -1; static float gerr;
static void casa_guia(int mb) {
    if (gmb == mb) return;
    int X = mb % W*16, Y = mb/W*16, m = 1 << 30; const uint8_t *R = mim.p[0]; gmb = mb;
    for (int dy = -6; dy <= 6; dy++) for (int dx = -6; dx <= 6; dx++) { int s = 0, n = 0;
        #define VE_PONTO(x, y) { int x_ = x, y_ = y, u = x_ + dx, v = y_ + dy; if (x_ >= 0 && x_ < MLUMA && y_ >= 0 && u >= 0 && u < MLUMA && v >= 0 && v < MALTO) { s += abs(R[y_*MLUMA + x_] - guia_img[v*MLUMA + u]); n++; } }
        for (int i = 1; i <= 4; i++) { for (int k = -4; k < 20; k++) VE_PONTO(X + k, Y - i) for (int k = 0; k < 16; k++) VE_PONTO(X - i, Y + k) }
        if (n && (s = s*64/n + (abs(dx) + abs(dy))*2) < m) { m = s; gdx = dx; gdy = dy; gerr = s/64.f; } }
}
/* Preenche q para o bloco com canto no ponto (X, Y). So le mprev e o que ja se montou acima e a esquerda. Devolve nada. */
static void sabe(int X, int Y, Sabe *q) {
    const uint8_t *P = mprev + Y*MLUMA + X, *R = mim.p[0] + Y*MLUMA + X; float a[16], m = 0, g = 0;
    for (int i = 0; i < 16; i++) { a[i] = P[(i >> 2)*MLUMA + (i & 3)]; m += a[i]; } m /= 16;
    for (int i = 0; i < 16; i++) { a[i] -= m; g += fabsf(a[i]); } dct(a, q->dp); q->at = ql((int)(g/2)); q->br = (int)(m/8);
    q->temg = guia_img != 0; if (guia_img) { casa_guia(Y/16*W + X/16); float d = 0; int n = 0; float qp = .625f*powf(2, mqp/6.f);
        for (int i = 0; i < 4; i++) { if (Y) { d += R[i-MLUMA] - guia_img[mlim(Y-1+gdy,MALTO-1)*MLUMA + mlim(X+i+gdx,MLUMA-1)]; n++; } if (X) { d += R[i*MLUMA-1] - guia_img[mlim(Y+i+gdy,MALTO-1)*MLUMA + mlim(X-1+gdx,MLUMA-1)]; n++; } }
        d = n ? d/n*.5f : 0; float b[16]; for (int i = 0; i < 16; i++) b[i] = guia_img[mlim(Y+(i>>2)+gdy,MALTO-1)*MLUMA + mlim(X+(i&3)+gdx,MLUMA-1)] + d - P[(i >> 2)*MLUMA + (i & 3)];
        dct(b, q->eg); for (int i = 0; i < 16; i++) q->eg[i] /= qp; q->cg = gerr < 1 ? 0 : gerr < 2 ? 1 : gerr < 4 ? 2 : gerr < 8 ? 3 : 4; }
    float ta[4], la[4], tb[4], lb[4];
    for (int i = 0; i < 4; i++) { ta[i] = tb[i] = la[i] = lb[i] = 0;
        if (Y) { ta[i] = R[i - MLUMA] - (float)P[i - MLUMA]; tb[i] = R[i - MLUMA] - (float)P[i]; }
        if (X) { la[i] = R[i*MLUMA - 1] - (float)P[i*MLUMA - 1]; lb[i] = R[i*MLUMA - 1] - (float)P[i*MLUMA]; } }
    for (int v = 0; v < 4; v++) for (int u = 0; u < 4; u++) { float s = 0, r = 0;
        for (int i = 0; i < 4; i++) { s += ta[i]*DC4[u][i]*DC4[v][0]*2 + la[i]*DC4[v][i]*DC4[u][0]*2; r += tb[i]*DC4[u][i]*DC4[v][0]*2 + lb[i]*DC4[v][i]*DC4[u][0]*2; }
        q->ea[v*4+u] = s/2; q->eb[v*4+u] = r/2; }
}

static int so_le; static Casa vazia;                /* so_le: nada se escreve na tabela */
/* A casa do contexto (a, b, c, d); se nunca se viu, nasce com a chance p. Devolve a casa (so_le: a `vazia`, se nao houver). */
static inline Casa *acha(unsigned a, unsigned b, unsigned c, unsigned d, float p) {
    unsigned h = (a*0x9E3779B1u) ^ (b*0x85EBCA77u + 0x1234567u); h = (h ^ h >> 15)*0xC2B2AE3Du; h ^= c*0x27D4EB2Fu; h = (h ^ h >> 13)*0x165667B1u; h ^= d*0x9E3779B1u; h = (h ^ h >> 16)*0x85EBCA6Bu; h ^= h >> 14;
    unsigned i = h & (TAB - 1); unsigned short k = (h >> 22 | 1) ^ (unsigned short)(a*31 + d*7);
    for (int j = 0; j < 4; j++) { Casa *s = tab + ((i + j) & (TAB - 1)); if (s->n && s->k == k) return s; if (!s->n) { if (so_le) { vazia.p = p; return &vazia; } s->k = k; s->p = p; return s; } }
    if (so_le) { vazia.p = p; return &vazia; }
    Casa *s = tab + i; s->k = k; s->n = 0; s->p = p; return s;
}

#include "campos_rede.h"

/* A nota do MB que le_mb() leu e monta() montou.
 *   mb       qual
 *   aprende  1: depois de prever cada simbolo, aprende com ele. 0: a tabela e os pesos nao mudam
 * Antes do MB seguinte, chamar guarda_mb(). Devolve o ganho sobre o CABAC, em bits. */
static float pontua(int mb, int aprende) {
    Borda bo; int bob = -1; float am = 1, (*fb)(int, int, int) = base4; if (quer_fx) soma_dc();      /* a borda do bloco atual, para o campos_rede.h */
    int mx = mb % W, my = mb/W, bat = -1, hist = 0, sinais = 0, n8 = 0; float total = 0; Sabe q; so_le = !aprende;
    int be = mx ? mbb[my + 1][mx] : 0, bc = my ? mbb[my][mx + 1] : 0, viz = ql((be + bc)/8), ce = mx ? mcbp[my + 1][mx] : 0, cc = my ? mcbp[my][mx + 1] : 0;      /* bits e cbp dos MBs ao lado */
    static uint8_t nz[27]; memset(nz, 0, sizeof nz); static const signed char zero[16];
    for (int p = 0; p < 2; p++) for (int k = 0; k < 4; k++) nzc[p][my*2 + (k >> 1) + 1][mx*2 + (k & 1) + 1] = 0;
    for (int k = 0; k < 16; k++) { nzl[my*4 + ZBY[k] + 1][mx*4 + ZBX[k] + 1] = 0; memset(niv[my*4 + ZBY[k]][mx*4 + ZBX[k]], 0, 16); }
    for (int b = 0; b < 27; b++) if (mt.tem >> b & 1) for (int i = 0; i < 16; i++) nz[b] += mt.c[b][i] != 0;
    for (int i = 0; i < nev; i++) {
        Ev *e = ev + i; int c = e->c, b = e->b, t = e->t, n = 0, cls, k = b - 1, bx = 0, by = 0, nl = 0, nu = 0; unsigned x[NCT];
        float pc = c == 400 ? .5f : e->m ? 1 - e->pl : e->pl;                                  /* a chance do 1 no CABAC */
        int res = c >= 88, luma = res && t < 3 && b >= 1 && b <= 16; const signed char *nL = 0, *nU = 0;
        if (luma) { bx = mx*4 + ZBX[k]; by = my*4 + ZBY[k];
            nl = bx ? nzl[by + 1][bx] : 0; nu = by ? nzl[by][bx + 1] : 0; nL = bx ? niv[by][bx - 1] : zero; nU = by ? niv[by - 1][bx] : zero;
            if (bat != b) { sabe(bx*4, by*4, &q); bat = b; hist = sinais = 0; } }
        else if (res && bat != b + 100*t) { bat = b + 100*t; hist = sinais = 0; }
        /* ps: posicao do coeficiente na ordem de leitura; r: a mesma em raster; pq: a chance do CABAC, quantizada */
        int ps = c >= 108 && c < 258 ? c - (c < 183 ? P_MAP[t] : P_LAST[t]) : e->pos + (c >= 258 && (t == 1 || t == 4)), r = luma ? ZIGZAG[mn(ps, 15)] : mn(ps, 15), pq = (int)(logito(pc)*2 + 20), nn = nl + nu;
        if (!res) { cls = c < 40 ? 0 : c < 76 ? 1 : 2;
            x[n++] = viz; x[n++] = 1000 + (ce & 15)*64 + (cc & 15); x[n++] = 3000 + (ce >> 4)*4 + (cc >> 4); x[n++] = 4000 + ql(be/4)*16 + ql(bc/4); x[n++] = 5000 + hist % 256; x[n++] = 6000 + pq; hist = hist*2 + e->v + 1; }
        else if (c < 108) { cls = 3; int a = nl, u = nu;
            if (t >= 3) { int p = t == 3 ? b - 17 : (b - 19) >> 2, w = t == 3 ? 0 : (b - 19) & 3, X = mx*2 + (w & 1), Y = my*2 + (w >> 1); a = X ? nzc[p][Y + 1][X] : 0; u = Y ? nzc[p][Y][X + 1] : 0; }
            x[n++] = a*17 + u; x[n++] = 1000 + viz; x[n++] = 2000 + b; x[n++] = 3000 + (luma ? q.at*32 + q.br : 0); x[n++] = 5000 + pq; x[n++] = 6000 + ql(a + u)*16 + viz;
            if (luma) { float m = 0; for (int j = 0; j < 16; j++) m += q.eb[j]*q.eb[j]; x[n++] = 7000 + q.at*16 + ql(a + u); x[n++] = 8000 + ql((int)m)*16 + ql(a + u); if (q.temg) { float z = 0; for (int j = 0; j < 16; j++) z += q.eg[j]*q.eg[j]; x[n++] = 9000 + ql((int)(z*2))*8 + q.cg; } } }
        else if (c < 258) { cls = c < 183 ? 4 : 5;
            x[n++] = mn(e->ns, 12)*32 + mn(nn, 31); x[n++] = 1000 + (luma ? mn(abs(nL[r]), 2)*3 + mn(abs(nU[r]), 2) : 0) + 16*mn(e->ns, 8); x[n++] = 2000 + hist % 128; x[n++] = 4000 + pq; x[n++] = 5000 + viz*32 + mn(e->ns, 8);
            if (luma) { int so = 0; for (int j = ps; j < 16; j++) so += (nL[ZIGZAG[j]] != 0) + (nU[ZIGZAG[j]] != 0);
                x[n++] = 6000 + abs(qs(q.dp[r]) - 7)*16 + q.at; x[n++] = 7000 + q.br*8 + mn(nn/4, 7); x[n++] = 8000 + abs(qs(q.ea[r]) - 7)*16 + abs(qs(q.eb[r]) - 7); x[n++] = 9000 + mn(so, 15)*16 + mn(e->ns, 8); if (q.temg) { x[n++] = 11000 + abs(qs(q.eg[r]*2) - 7)*8 + q.cg; float z = 0; for (int j = ps + 1; j < 16; j++) z += fabsf(q.eg[ZIGZAG[j]]); x[n++] = 12000 + ql((int)(z*2))*16 + abs(qs(q.eg[r]*2) - 7); } }
            hist = hist*2 + e->v; }
        else if (c < 400) { cls = c < 283 ? 6 : 7;
            x[n++] = ps*16 + mn(e->ns, 15); x[n++] = 1000 + mn(e->maior, 7)*8 + mn(e->ult, 7); x[n++] = 2000 + mn(nn, 31)*4 + (ps > 4); x[n++] = 3000 + pq; x[n++] = 4000 + viz*16 + ps;
            if (luma) { int s = 0; for (int j = 0; j < 16; j++) s += abs(nL[j]) + abs(nU[j]);
                x[n++] = 5000 + mn(abs(nL[r]), 4)*5 + mn(abs(nU[r]), 4); x[n++] = 6000 + abs(qs(q.dp[r]) - 7)*16 + q.at; x[n++] = 7000 + abs(qs(q.ea[r]) - 7)*8 + abs(qs(q.eb[r]) - 7); x[n++] = 8000 + q.br; x[n++] = 9000 + ql(s)*16 + mn(e->ns, 15); if (q.temg) { int g = (int)(fabsf(q.eg[r])*2 + .5f); x[n++] = 11000 + mn(g, 40)*8 + q.cg; x[n++] = 12000 + mn(g, 20)*16 + mn(e->ult, 15); } } }
        else { cls = 8; x[n++] = ps + 32*b*(t >= 3); x[n++] = 1000 + sinais % 27 + 32*ps;
            if (luma) { int dp = qs(q.dp[r]), ea = qs(q.ea[r]), eb = qs(q.eb[r]), mag = mn(abs(mt.c[b][r]), 4);
                x[n++] = 2000 + dp + 16*ps; x[n++] = 3000 + ea + 16*ps; x[n++] = 4000 + eb + 16*ps; x[n++] = 5000 + (nL[r] > 0) - (nL[r] < 0) + 1 + 3*((nU[r] > 0) - (nU[r] < 0) + 1) + 16*ps;
                x[n++] = 6000 + ea*16 + eb; x[n++] = 7000 + dp*16 + eb; x[n++] = 8000 + eb*8 + mag; x[n++] = 9000 + ea*8 + mag; x[n++] = 10000 + dp*8 + mag; if (q.temg) { int g = qs(q.eg[r]*2); x[n++] = 11000 + g*8 + q.cg; x[n++] = 12000 + g*8 + mag; x[n++] = 13000 + g*16 + eb; } }
            sinais = sinais*3 + e->v + 1; }
        /* as duas misturas, em logito: o CABAC e quanto cada contexto se afasta dele, pesado por quanto ja se viu */
        Casa *S[NCT]; float in[NCT + 1], *w = peso_m[cls], *w2 = peso_b[cls*32 + (c < 88 ? 0 : (luma ? 16 : 0) + (c < 108 ? mn(viz, 15) : mn(ps, 15)))], base = logito(pc < .001f ? .001f : pc > .999f ? .999f : pc), s = base*w[0], s2 = base*w2[0];
        in[0] = base;
        for (int j = 0; j < n; j++) { S[j] = acha(c, x[j], j, cls, pc); float p = S[j]->p; p = p < .002f ? .002f : p > .998f ? .998f : p; in[j + 1] = (logito(p) - base)*S[j]->n/(S[j]->n + K0); s += in[j + 1]*w[j + 1]*3; s2 += in[j + 1]*w2[j + 1]*3; }
        float pf = chance((s + s2)/2); pf = pf < .0008f ? .0008f : pf > .9992f ? .9992f : pf; prev_ev[i] = pf;
        float g = e->v ? log2f(pf/pc) : log2f((1 - pf)/(1 - pc)); total += g; soma_ev[i] = total; ganho_classe[cls] += g; conta_classe[cls]++; bits_classe[cls] -= e->v ? log2f(pc) : log2f(1 - pc);
        if (quer_fx) { float *f = fx[i]; memset(f, 0, sizeof fx[i]); f[0] = e->v; f[1] = cls; f[2] = t; f[3] = c; f[4] = mb; f[5] = base; f[6] = logito(pf); f[7] = ps; f[8] = pc;
#if NATIV
            poe_ativ(f + 72, mb, res ? t : 0, res ? b : 0, c >= P_CBP0 && c < P_CBP0 + 4 ? n8++ : -1);
#endif
            if (res) { int X = mx*16, Y = my*16, id = b + 100*t;
                if (bob != id) { bob = id; bo.n = 0; fb = base4;                       /* bloco novo: a borda dele */
                    if (t <= 2 && b >= 1) { faz_borda(mim.p[0], mprev, MLUMA, X + ZBX[b-1]*4, Y + ZBY[b-1]*4, 4, &bo); am = .625f*powf(2, mqp/6.f); }
                    else if (t == 3) { faz_borda(mim.p[b-16], cprev[b-17], MCROMA, X/2, Y/2, 8, &bo); fb = base2; am = (float)(((16*NORMA[mqpc % 6][0]) << (mqpc/6)) >> 5)/64; }
                    else if (t == 4) { int p = (b-19) >> 2, w = (b-19) & 3; faz_borda(mim.p[p+1], cprev[p], MCROMA, X/2 + (w & 1)*4, Y/2 + (w >> 1)*4, 4, &bo); am = .625f*powf(2, mqpc/6.f); for (int k = 0; k < bo.n; k++) for (int h = 0; h < 4; h++) bo.alvo[h][k] -= dcc[p][w]; } }
                int rr = t == 3 ? mn(ps, 3) : ZIGZAG[mn(ps, 15)]; float g[5] = {0}; if (bo.n && t) pede(&bo, rr, am, fb, g);
                int nivel = c == 400 ? abs(mt.c[b][rr]) : 0; for (int h = 0; h < 4; h++) { f[10+h] = aperta(g[h]); f[14+h] = fabsf(f[10+h]); if (nivel) f[18+h] = aperta(g[h]*nivel*g[4]/(am*am)); }
                f[22] = bo.n/16.f; f[23] = log1pf(nivel); float es[4] = {0}; for (int k = 0; k < bo.n; k++) for (int h = 0; h < 4; h++) es[h] += bo.alvo[h][k]*bo.alvo[h][k]; for (int h = 0; h < 4; h++) f[24+h] = bo.n ? log1pf(sqrtf(es[h]/bo.n)/am) : 0;
                f[28] = log1pf(e->ns); f[29] = log1pf(e->maior); f[30] = log1pf(e->ult);
                if (luma) { f[31] = aperta(q.dp[rr]/am); f[32] = aperta(q.ea[rr]/am); f[33] = aperta(q.eb[rr]/am); f[34] = aperta(nL[rr]); f[35] = aperta(nU[rr]); f[36] = q.at/11.f; f[37] = q.br/31.f; f[38] = log1pf(nl); f[39] = log1pf(nu); int s = 0; for (int j = 0; j < 16; j++) s += abs(nL[j]) + abs(nU[j]); f[40] = log1pf(s); }
                if (t == 4) { if (b > 22) f[41] = aperta(mt.tem >> (b-4) & 1 ? mt.c[b-4][rr] : 0); } if (t == 3 && b == 18) f[41] = aperta(mt.tem >> 17 & 1 ? mt.c[17][rr] : 0);
                if (c == 400 && bo.n && t) desconta(&bo, rr, mt.c[b][rr], am, fb); }                /* daqui em diante este coeficiente se conhece */
            f[42] = viz/11.f; f[43] = ql(be/4)/11.f; f[44] = ql(bc/4)/11.f; f[45] = mx/120.f; if (cls) { f[46] = e_tam == -2; f[47] = mt.i16 >= 0; }              /* na classe 0 isto e a resposta */
            for (int j = 0; j < n && j < 24; j++) f[48+j] = in[j+1]; }
        if (aprende) { float er = e->v - pf; w[0] += TAXA*er*base; w2[0] += TAXA_B*er*base;
            for (int j = 0; j < n; j++) { w[j + 1] += TAXA*er*in[j + 1]*3; w2[j + 1] += TAXA_B*er*in[j + 1]*3; S[j]->p += (e->v - S[j]->p)/(S[j]->n + K1); if (S[j]->n < LIMITE) S[j]->n++; } }
        /* o bloco acabou: passa a valer como vizinho dos proximos */
        int acabou = i + 1 == nev || ev[i + 1].b != b;
        if (t == 4 && res && acabou) nzc[(b - 19) >> 2][my*2 + ((b - 19 & 3) >> 1) + 1][mx*2 + (b - 19 & 1) + 1] = nz[b] + nz[17 + ((b - 19) >> 2)];
        if (luma && (acabou || ev[i + 1].t != t || ev[i + 1].c < 108)) { nzl[by + 1][bx + 1] = nz[b]; for (int j = 0; j < 16; j++) { int v = mt.tem >> b & 1 ? mt.c[b][j] : 0; niv[by][bx][j] = v > 127 ? 127 : v < -127 ? -127 : v; } }
    }
    for (int p = 0; p < 2; p++) for (int k = 0; k < 4; k++) nzc[p][my*2 + (k >> 1) + 1][mx*2 + (k & 1) + 1] = nz[19 + 4*p + k] + nz[17 + p];
    return total;
}

/* Depois de pontua(): guarda os bits gastos e o cbp do MB para os vizinhos. Devolve nada. */
static void guarda_mb(int mb, int bits) { mbb[mb/W + 1][mb % W + 1] = bits; mcbp[mb/W + 1][mb % W + 1] = e_cbp; }
