/* campos_rede.h -- o que a rede do juiz_forte.py ve de cada simbolo, alem do que o simbolos.h ja sabia. Incluido por ele.
 *
 * A novidade e a borda: o residuo do bloco tem de continuar o que ja se montou acima e a esquerda. Para cada coeficiente, quanto a borda ainda
 * pede dele, DESCONTADOS os coeficientes do bloco ja lidos; em luma e em cor, que os contextos do simbolos.h nao olham.
 *
 * Os NF campos de uma linha: 0 o valor lido (a resposta), 1 classe, 2 tipo de bloco, 3 contexto, 4 MB, 5 e 6 logito do CABAC e do juiz, 7 posicao,
 * 8 chance do CABAC, 10 a 13 quanto a borda pede (4 hipoteses de continuidade), 14 a 17 o mesmo sem sinal, 18 a 21 quanto o sinal + melhora a borda,
 * 22 a 27 tamanho e energia da borda, 28 a 30 niveis ja lidos, 31 a 41 vizinhos, 42 a 47 o MB, 48 a 71 o que cada contexto diz.
 * Com NATIV=12, mais 12: o que os quadros P e B que vem depois gastam ali (atividade.c): 72 a 76 no MB, a esquerda, a direita, acima e abaixo;
 * 77 parte intra; 78 luma; 79 cor; 80 o bloco do simbolo (no cbp, o 8x8); 81 os 4 blocos em volta dele; 82 quantos quadros; 83 a cena toda.
 * Nada pode depender do que vem depois do simbolo: o `simbolos mede causal` confere campo a campo, luma e cor. */
#ifndef NATIV
#define NATIV 0                                     /* campos de atividade, so em IDR: compilar com -DNATIV=12 */
#endif
#define NF (72 + NATIV)                             /* campos por simbolo; ver o topo */
static float (*fx)[NF]; static int quer_fx;                      /* uma linha por simbolo do MB, se quer_fx */
typedef struct { int n, bx[20], by[20]; float alvo[4][20]; int tem; } Borda;  /* pontos da borda interna do bloco e o residuo que cada hipotese espera ali */
/* borda de um bloco B x B no plano R (pronto) com previsao P. Hipoteses: 0 o residuo do vizinho; 1 continuar o ponto vizinho; 2 seguir a reta dos 2 vizinhos; 3 media de 0 e 1 */
static void faz_borda(const uint8_t *R, const uint8_t *P, int l, int X, int Y, int B, Borda *o) {
    o->n = 0; o->tem = (X > 0) | (Y > 0) << 1; R += Y*l + X; P += Y*l + X;
    #define PONTO(x, y, d) { int k = o->n++; o->bx[k] = x; o->by[k] = y; float p = P[(y)*l + (x)], r1 = R[(y)*l + (x) - (d)], p1 = P[(y)*l + (x) - (d)], r2 = R[(y)*l + (x) - 2*(d)]; o->alvo[0][k] = r1 - p1; o->alvo[1][k] = r1 - p; o->alvo[2][k] = 2*r1 - r2 - p; o->alvo[3][k] = ((r1 - p1) + (r1 - p))/2; }
    if (Y > 1) for (int i = 0; i < B; i++) PONTO(i, 0, l)
    if (X > 1) for (int i = 0; i < B; i++) PONTO(0, i, 1)
}
static float base4(int r, int x, int y) { return DC4[r >> 2][y]*DC4[r & 3][x]; }
static float base2(int r, int x, int y) { return (r & 1 && x > 3 ? -1.f : 1.f)*(r & 2 && y > 3 ? -1.f : 1.f); }
/* quanto o resto da borda pede do coeficiente r, em niveis: minimos quadrados num so. am = pontos por nivel */
static void pede(const Borda *o, int r, float am, float (*fb)(int, int, int), float *g) {
    float e = 1e-3f, s[4] = {0}; for (int k = 0; k < o->n; k++) { float f = fb(r, o->bx[k], o->by[k])*am; e += f*f; for (int h = 0; h < 4; h++) s[h] += f*o->alvo[h][k]; }
    for (int h = 0; h < 4; h++) g[h] = s[h]/e; g[4] = e;
}
static void desconta(Borda *o, int r, float niv, float am, float (*fb)(int, int, int)) { for (int k = 0; k < o->n; k++) { float f = fb(r, o->bx[k], o->by[k])*am*niv; for (int h = 0; h < 4; h++) o->alvo[h][k] -= f; } }
#if NATIV
static float ativ[H*W][31], ativ_cena;              /* saida do atividade.c; zeros se ninguem a le */
static float em4(int x, int y) { return x < 0 || y < 0 || x >= W*4 || y >= H*4 ? 0 : ativ[(y >> 2)*W + (x >> 2)][4 + 4*(y & 3) + (x & 3)]; }
/* os NATIV campos do simbolo: o MB, o tipo t e o bloco b dele, e q8 = qual bit de luma do cbp (-1 se nao e) */
static void poe_ativ(float *f, int mb, int t, int b, int q8) {
    const float *a = ativ[mb]; int mx = mb % W, X = mx*4, Y = mb/W*4; f[0] = a[0]; f[1] = mx ? ativ[mb-1][0] : 0; f[2] = mx < W-1 ? ativ[mb+1][0] : 0; f[3] = mb >= W ? ativ[mb-W][0] : 0; f[4] = mb < W*(H-1) ? ativ[mb+W][0] : 0;
    f[5] = a[1]; f[6] = a[2]; f[7] = a[3]; f[8] = a[2]; f[9] = 0; f[10] = log1pf(a[30]); f[11] = ativ_cena;
    if (q8 >= 0) { int x = X + 2*(q8 & 1), y = Y + 2*(q8 >> 1); f[8] = (em4(x, y) + em4(x+1, y) + em4(x, y+1) + em4(x+1, y+1))/4; }
    else if (t < 3 && b >= 1 && b <= 16) { int x = X + ZBX[b-1], y = Y + ZBY[b-1]; f[8] = em4(x, y); f[9] = (em4(x-1, y) + em4(x+1, y) + em4(x, y-1) + em4(x, y+1))/4; }
    else if (t == 3) f[8] = a[28 + b - 17]; else if (t == 4) { f[8] = a[20 + b - 19]; f[9] = a[28 + ((b - 19) >> 2)]; }
}
#endif
static inline float aperta(float v) { return v > 0 ? log1pf(v) : -log1pf(-v); }
/* Os dois DC de cor, ja lidos quando chegam os AC: pontos que cada um dos 4 blocos ganha */
static float dcc[2][4];
static void soma_dc(void) {
    memset(dcc, 0, sizeof dcc); for (int p = 0; p < 2; p++) if (mt.tem >> (17 + p) & 1) { int *c = mt.c[17 + p]; float n = (float)(((16*NORMA[mqpc % 6][0]) << (mqpc/6)) >> 5)/64; dcc[p][0] = (c[0]+c[1]+c[2]+c[3])*n; dcc[p][1] = (c[0]-c[1]+c[2]-c[3])*n; dcc[p][2] = (c[0]+c[1]-c[2]-c[3])*n; dcc[p][3] = (c[0]-c[1]-c[2]+c[3])*n; }
}
