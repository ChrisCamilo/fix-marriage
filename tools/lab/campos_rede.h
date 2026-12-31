/* campos_rede.h -- o que a rede do juiz_forte.py ve de cada simbolo, alem do que o simbolos.h ja sabia. Incluido por ele.
 *
 * A novidade e a borda: o residuo do bloco tem de continuar o que ja se montou acima e a esquerda. Para cada coeficiente, quanto a borda ainda
 * pede dele, DESCONTADOS os coeficientes do bloco ja lidos; em luma e em cor, que os contextos do simbolos.h nao olham.
 *
 * Os NF campos de uma linha: 0 o valor lido (a resposta), 1 classe, 2 tipo de bloco, 3 contexto, 4 MB, 5 e 6 logito do CABAC e do juiz, 7 posicao,
 * 8 chance do CABAC, 10 a 13 quanto a borda pede (4 hipoteses de continuidade), 14 a 17 o mesmo sem sinal, 18 a 21 quanto o sinal + melhora a borda,
 * 22 a 27 tamanho e energia da borda, 28 a 30 niveis ja lidos, 31 a 41 vizinhos, 42 a 47 o MB, 48 a 71 o que cada contexto diz.
 * Nada pode depender do que vem depois do simbolo: o `simbolos mede causal` confere campo a campo, luma e cor. */
#define NF 72                                       /* campos por simbolo; ver o topo */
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
static inline float aperta(float v) { return v > 0 ? log1pf(v) : -log1pf(-v); }
/* Os dois DC de cor, ja lidos quando chegam os AC: pontos que cada um dos 4 blocos ganha */
static float dcc[2][4];
static void soma_dc(void) {
    memset(dcc, 0, sizeof dcc); for (int p = 0; p < 2; p++) if (mt.tem >> (17 + p) & 1) { int *c = mt.c[17 + p]; float n = (float)(((16*NORMA[mqpc % 6][0]) << (mqpc/6)) >> 5)/64; dcc[p][0] = (c[0]+c[1]+c[2]+c[3])*n; dcc[p][1] = (c[0]-c[1]+c[2]-c[3])*n; dcc[p][2] = (c[0]+c[1]-c[2]-c[3])*n; dcc[p][3] = (c[0]-c[1]-c[2]+c[3])*n; }
}
