/* rede_juiz.h -- a rede do juiz_forte.py em C, para a busca. Incluir depois do simbolos.h.
 *
 * O arquivo de pesos (juiz_forte.py rede) traz, para cada um dos NGRUPO grupos de simbolo: a media e o desvio das NENT entradas e NREDE redes de
 * NENT x 96 x 48 x 1, tudo float32 (com NATIV, ver campos_rede.h, mais NATIV entradas no fim). A saida e o logito do simbolos.h mais a media das redes. Diferente do `segue` do juiz_forte.py, aqui a rede nao
 * aprende no caminho: seriam pesos proprios por hipotese. */
#define NGRUPO 10
#define NREDE 3
#define NENT (89 + NATIV)
#define N1 96
#define N2 48
typedef struct { float w1[NENT][N1], w2[N1][N2], w3[N2], b1[N1], b2[N2], b3; } Rede;
typedef struct { float m[NENT], s[NENT]; Rede r[NREDE]; } Grupo;
static Grupo *redes; static float ganho_mb[H*W], custo_mb[H*W];        /* de cada MB lido: ganho do juiz e bits no CABAC */
/* Le os pesos. Devolve 0 se o arquivo nao serve. */
static int le_redes(const char *f) { long n; redes = (Grupo *)le(f, &n); return n == NGRUPO*(long)sizeof *redes; }
/* O grupo do simbolo, na ordem de GRUPOS do juiz_forte.py */
static int grupo(int cls, int t) { static const int g[NCLASSE] = { 7, 8, 9, 6, 2, 3, 4, 5, 0 }; return cls == 8 && t >= 3 ? 1 : g[cls]; }
static float roda(const Rede *r, const float *x) {
    float a[N1], b[N2], z = r->b3; memcpy(a, r->b1, sizeof a); memcpy(b, r->b2, sizeof b);
    for (int i = 0; i < NENT; i++) { float v = x[i]; const float *w = r->w1[i]; for (int j = 0; j < N1; j++) a[j] += v*w[j]; }
    for (int i = 0; i < N1; i++) if (a[i] > 0) { float v = a[i]; const float *w = r->w2[i]; for (int j = 0; j < N2; j++) b[j] += v*w[j]; }
    for (int i = 0; i < N2; i++) if (b[i] > 0) z += b[i]*r->w3[i];
    return z;
}
static float soma_rede[MAXEV];                      /* o ganho da rede no ultimo MB ate cada simbolo, ele incluido */
/* O ganho da rede no MB que pontua() acabou de ver com quer_fx, em bits. Usa o ganho dos MBs ja fechados. Comeca no simbolo `de`, com `total`
 * ja ganho ate ele: duas leituras iguais ate ali tem o mesmo ganho ate ali. */
static float pontua_rede_de(int mb, int de, float total) {
    static const int viz[3] = { 1, W, W - 1 }; float q[4];
    for (int k = 0; k < 3; k++) { int o = mb - viz[k]; float v = o < 0 ? 0 : ganho_mb[o]/(custo_mb[o] + 8); q[k] = v > 1 ? 1 : v < -1 ? -1 : v; } q[3] = log1pf(mb ? custo_mb[mb - 1] : 0);
    for (int i = de; i < nev; i++) {
        const float *f = fx[i]; float x[NENT] = { f[5], f[6] }, d = 0; memcpy(x + 2, f + 10, 62*sizeof *x); memcpy(x + 64, q, sizeof q); x[68 + mn((int)f[7], 15)] = 1; x[84 + mn((int)f[2], 4)] = 1; if (NATIV) memcpy(x + 89, f + 72, NATIV*sizeof *x);
        const Grupo *g = redes + grupo((int)f[1], (int)f[2]); for (int j = 0; j < NENT; j++) { float v = (x[j] - g->m[j])/g->s[j]; x[j] = v > 6 ? 6 : v < -6 ? -6 : v; }
        for (int k = 0; k < NREDE; k++) d += roda(g->r + k, x);
        float z = f[6] + d/NREDE, pc = f[8] < 1e-4f ? 1e-4f : f[8] > .9999f ? .9999f : f[8], s = f[0] ? 1 : -1; total += (-log1pf(expf(-s*z)) + log1pf(expf(-s*logito(pc))))/log(2); soma_rede[i] = total;
    }
    return total;
}
static float pontua_rede(int mb) { return pontua_rede_de(mb, 0, 0); }
/* Bits que o MB atual gastou no CABAC, pela chance de cada simbolo */
static float custo_cabac(void) { float t = 0; for (int i = 0; i < nev; i++) { float p = ev[i].c == 400 ? .5f : ev[i].m ? 1 - ev[i].pl : ev[i].pl; p = p < 1e-4f ? 1e-4f : p > .9999f ? .9999f : p; t -= log2f(ev[i].v ? p : 1 - p); } return t; }
#if NATIV
/* O bloco liso de um IDR repete a sintaxe do vizinho da esquerda. Medido em 58 IDRs (fileiras 8 a 11): com o vizinho liso (ate 40 simbolos) e a atividade
 * do MB abaixo de 0,3, e igual em 97%; de 0,3 a 1, em 67%; acima, em 21%. A rede ve simbolo a simbolo e paga essa repeticao de novo a cada MB.
 * A outra forma e alternar: a mesma sintaxe com todos os sinais trocados (a borda da tarja, corrigida para um lado e para o outro). Comeca pouco, mas
 * quem ja alternava segue alternando em 95%. */
static struct { unsigned h, n; int q, alt; } liso[H*W];       /* de cada MB fechado: a sintaxe resumida, a mesma com os sinais trocados, quantos simbolos (0: mais de 80) e se ele alternou */
static unsigned sintaxe(int troca) { unsigned h = 2166136261u; for (int i = 0; i < nev; i++) h = (h ^ ((ev[i].v ^ (troca && ev[i].c == 400)) + 1))*16777619u; return h; }
static void guarda_liso(int mb) { if (nev > 80) { liso[mb].q = liso[mb].alt = 0; return; } unsigned h = sintaxe(0), n = sintaxe(1); liso[mb].alt = mb % W && liso[mb - 1].q && liso[mb - 1].n == h && h != n; liso[mb].h = h; liso[mb].n = n; liso[mb].q = nev; }
/* O ganho do MB que ev tem, com a rede (g, em bits) e a repeticao misturadas. Sem atividade ou na coluna 0, e g. */
static float com_liso(int mb, float g) {
    const float *a = ativ[mb]; if (!a[30] || !(mb % W)) return g;
    unsigned h = sintaxe(0); int q = liso[mb - 1].q, igual = q && liso[mb - 1].h == h, troca = q && !igual && liso[mb - 1].n == h; float c = custo_cabac(), r, t = 0;
    if (q && liso[mb - 1].alt) { r = a[0] < .3f ? .95f : a[0] < 1 ? .67f : .3f; t = troca ? r - .01f : igual ? .01f : 0; }
    else if (q && q <= 40) { r = a[0] < .3f ? .97f : a[0] < 1 ? .67f : .21f; t = igual ? r : troca ? .005f : 0; }
    else {                                          /* vizinho com desenho: as sintaxes lisas mais comuns, e quanto valem juntas */
        static const char *const s[3] = { "1010011000111000", "100011000", "10010000" }; r = a[0] < .3f ? .2f : a[0] < 1 ? .05f : .005f;
        for (int k = 0; k < 3; k++) { int n = strlen(s[k]), i = 0; if (n == nev) { while (i < n && ev[i].v == s[k][i] - 48) i++; if (i == n) t = r/3; } }
        if (troca && a[0] < 1) t = .03f;
    }
    float x = g + log2f(1 - r), y = t ? c + log2f(t) : -1e9f; return x > y ? x + log2f(1 + exp2f(y - x)) : y + log2f(1 + exp2f(x - y));
}
#else
#define com_liso(mb, g) (g)
#endif
