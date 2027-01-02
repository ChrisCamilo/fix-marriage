/* simbolos.c -- o juiz de simbolos (simbolos.h) num quadro P: mede, prova e da nota a leituras.
 *
 * uso: simbolos mede <refs> <rbsp> <bit0> <qp> <n0> <pesos> <mb_fim> [causal|sorteia]
 *        le ate mb_fim aprendendo em ordem. Saida: por MB, "mb bits ganho"; no fim, por classe de simbolo, a conta das fileiras 44 (IDR: 20) em
 *        diante: simbolos, bits no CABAC e ganho
 *        causal   muda coeficientes ao acaso, remonta o MB e confere que nenhuma previsao anterior muda. Sai com 1 se alguma mudar
 *        sorteia  controle: troca cada valor por um sorteado pela chance do CABAC. O ganho tem de ficar abaixo de zero
 *      simbolos nota <refs> <rbsp> <bit0> <qp> <n0> <pesos> <entrada> <saida>
 *        entrada  int32: o MB onde as hipoteses comecam (ate ele o modelo aprende, no RBSP dado); depois, por hipotese: quantas trocas,
 *                 quantos MBs ela ja andou, quantas leituras do MB seguinte; as trocas (bits do RBSP); e 12 bits por leitura (-1 = nada)
 *        saida    float32 por leitura: ganho em bits (-99 se a leitura morre), bits lidos (-1)
 *        O caminho de cada hipotese se refaz sem ensinar o modelo.
 *        Com REDE=arquivo (rede_juiz.h) e PRIMEIRAS=k no ambiente, a entrada traz, depois das leituras de cada hipotese, um float32 por leitura (o
 *        resto da nota dela, em bits) e a saida um 3o float32: o ganho da rede, so nas k de maior resto + 0,6 x ganho; nas outras, -99.
 *      simbolos busca <refs> <rbsp> <bit0> <qp> <n0> <pesos> <entrada> <saida> <suspeitos> <custo> <custo_fora> <leituras> <k>
 *        enumera ele mesmo as leituras do MB seguinte de cada hipotese, como o `busca` do feixe_bloco.c pela chave, mas com uma leitura por conjunto
 *        e blocos de ate 400 bits. A ordem e pela nota parcial (ver `guiada`); CEGA=1 volta a por numero de trocas, como o feixe_bloco.c. Entrada: como a do `nota`, sem as leituras; no lugar da conta, o piso da fila, em
 *        milesimos de bit: a hipotese para de ler quando o melhor comeco da fila cai abaixo dele (0 = sem piso; so na guiada). So as k melhores pelo ganho rapido e o custo
 *        passam pela rede (REDE no ambiente) e saem. CUSTOS=arquivo: float32 por bit do RBSP, o custo da troca de cada um, no lugar dos dois. GUIA_REDE=1: a fila e as k melhores vao
 *        pelo ganho da rede, nao pelo rapido. Saida por hipotese: int32 quantas; e por leitura int32 t[12] (contados do comeco do MB) e
 *        bits, float32 ganho rapido, ganho da rede e custo
 *      No `mede`, REDE=arquivo acrescenta o ganho da rede a linha de cada MB.
 * No ambiente, so para o `mede`: FATIA_I=1 o quadro e um IDR (refs e pesos nao se usam, mas tem de vir); ANTES=arquivo,bit0,qp;... aprende
 *   antes com esses quadros; GUIA=arquivo a luma (1920 x 1080, no comeco do arquivo) de um quadro parecido vira mais contextos.
 *   ATIV=arquivo, compilado com -DNATIV=12: a saida do atividade.c para este quadro (tambem no `nota` e no `busca`).
 *   TIRA=arquivo grava os campos de cada simbolo para a rede (campos_rede.h, NF float32 por simbolo).
 * refs, bit0, qp, n0 e pesos: como no feixe_bloco.c. Quem usa e o busca_chave.py, que tambem compila:
 *   gcc -O3 -march=native -ffast-math -w -o simbolos.exe tools/lab/simbolos.c -lm */
#ifndef MAXT
#define MAXT 12                                     /* trocas por MB na busca; num IDR, com MBs de 1.000 bits, compilar com -DMAXT=40 -DLONGO=2000 -DCARO=80 */
#endif
#define SIMBOLOS
#include <limits.h>
#include "monta_p.h"
#include "simbolos.h"
#include "rede_juiz.h"

static P s; static Modos md; static signed char modo[16];

/* Le e monta o MB de s; os vizinhos so mudam no guarda_modos(). Devolve 0 se a leitura morre. */
static int proximo(void) { int mb = s.mb; nev = 0; limpa_mb(); le_mb(&s); return !s.morto && monta(mb, &md, modo); }
/* A leitura de s morreu: deixa pronto o que se leu antes, para a nota. O residuo so se monta com tipo e vetores ja lidos; se a montagem falha, ficam so os
 * simbolos de antes dele. Devolve 0 se nao sobrou simbolo. */
static int metade(int mb) { int r = 0; while (r < nev && ev[r].c < 88) r++; if (r < nev && !monta(mb, &md, modo)) nev = r; return nev > 0; }
/* O que o leitor ainda lembra do ultimo bloco com residuo entra nos campos dos simbolos sem bloco. Tem de ser o do MB anterior, como no treino, e nao o
 * da ultima leitura tentada (ate 2027-01-01 era, e a nota da rede dependia da ordem das leituras). resta() guarda; volta() poe o leitor em q com ele. */
typedef struct { int b, t, n, p[16], maior, ult; } Resto; static Resto r0, raqui;
static void resta(Resto *r) { *r = (Resto){ mt_b, mt_t, mt_n, { 0 }, ev_maior, ev_ult }; memcpy(r->p, mt_p, sizeof r->p); }
static void volta(const P *q, const Resto *r) { s = *q; mt_b = r->b; mt_t = r->t; mt_n = r->n; memcpy(mt_p, r->p, sizeof mt_p); ev_maior = r->maior; ev_ult = r->ult; }
/* Fecha o MB: vizinhos, nota (aprendendo ou nao), bits. Devolve o ganho. */
static float fecha(int mb, long p, int aprende) { guarda_modos(&md, mb, modo); float g = pontua(mb, aprende); ganho_mb[mb] = g; custo_mb[mb] = custo_cabac();
#if NATIV
    guarda_liso(mb);
#endif
    guarda_mb(mb, s.pos - p); return g; }

static long prova[3][2];                            /* [residuo, nivel, sinal][igual, muda] */
/* A prova de causalidade no MB que acabou de se ler, antes do fecha(): 6 alteracoes sorteadas. Repoe tudo. Devolve nada. */
static void causal(int mb) {
    static float A[MAXEV], (*B)[NF]; if (!B) B = malloc(MAXEV*sizeof *B); quer_fx = 1; signed char m2[16]; typeof(mt) guarda = mt; pontua(mb, 0); memcpy(A, prev_ev, sizeof A); memcpy(B, fx, nev*sizeof *B);
    for (int rep = 0; rep < 6 && nev; rep++) {
        int i = rand() % nev, que, b = ev[i].b, t = ev[i].t, c = ev[i].c, ruim = 0; if (c < 88 || t == 0) continue;
        int *v = &mt.c[b][t == 3 ? mn(ev[i].pos, 3) : ZIGZAG[mn(ev[i].pos + (t == 1 || t == 4), 15)]];
        if (c == 400) { que = 2; *v = -*v; } else if (c >= 258 && c < 283) { que = 1; *v += *v > 0 ? 3 : -3; }
        else if (c < 108) { que = 0; if (!(mt.tem >> b & 1)) { mt.tem |= 1u << b; memset(mt.c[b], 0, 64); } for (int j = t != 3; j < (t == 3 ? 4 : 16); j++) mt.c[b][j] = rand() % 9 - 4; } else continue;
        if (monta(mb, &md, m2)) { pontua(mb, 0); for (int j = 0; j <= i; j++) { ruim |= prev_ev[j] != A[j]; for (int z = 1; z < NF; z++) ruim |= fx[j][z] != B[j][z] && !(j == i && z >= 18 && z < 24); }      /* 18 a 23 usam o proprio nivel, que o sinal ja sabe */ prova[que][ruim]++; }
        mt = guarda;
    }
    monta(mb, &md, m2); quer_fx = 0;
}

/* Le as referencias e os pesos. Devolve 0 se faltar arquivo. */
static int prepara(const char *refs, const char *pesos) {
    int z[20] = {0}, k = 0; char *f; for (const char *p = pesos; k < 20; p = f + 1) { z[k++] = strtol(p, &f, 10); if (*f != ',') break; }
    long n; uint8_t *r = le(refs, &n); if (n < 3L*MTAM || k != 20) return 0;
    mlog[0] = z[0]; mlog[1] = z[1]; memcpy(mpeso, z + 2, sizeof mpeso); for (int i = 0; i < 3; i++) mref[i] = planos(r + i*(long)MTAM);
    mim = planos(calloc(MTAM, 1)); mqp = QP; mqpc = QP + 1; inicia_modelo(); return 1;      /* QP de croma: ver o feixe_bloco.c */
}

/* As k leituras de maior nota, para a rede. nota: uma por leitura. Devolve a nota de corte. */
static int menor(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x < y) - (x > y); }
static float corte(const float *nota, int n, int k) { if (n <= k) return -1e9f; float *o = malloc(n*sizeof *o); memcpy(o, nota, n*sizeof *o); qsort(o, n, sizeof *o, menor); float c = o[k - 1]; free(o); return c; }

/* ---- a busca cega (CEGA=1): as leituras do MB de `aqui` com o custo das trocas em faixas crescentes ---- */
typedef struct { int n, t[MAXT], bits; float g, rede, custo; } Lida;      /* rede: so com a fila guiada por ela */
#ifndef LONGO
#define LONGO 400                                   /* bits de um MB, no maximo */
#endif
#ifndef CARO
#define CARO 16                                     /* custo das trocas de um MB, no maximo */
#endif
#define TETO 40                                     /* tentativas por leitura pedida, como no feixe_bloco.c */
static P aqui; static T tb; static Lida *lida; static long nlida, tenta, max_l; static float *cst, c_sus, f_de, f_ate;      /* cst: custo da troca de cada bit */
/* Uma vez por conjunto: le, da a nota se ele esta na faixa, e segue com mais uma troca ate o fim da leitura. */
static void escolhe(int d, float custo) {
    if (tenta >= TETO*max_l) return;
    int dentro = custo > f_de && custo <= f_ate, desce = d < MAXT && nlida < max_l && custo + c_sus <= f_ate; if (!dentro && !desce) return;
    tb.n = d; tr = &tb; volta(&aqui, &raqui); int ok = proximo(); long l = s.pos;
    if (dentro) { tenta++; if (ok && l <= aqui.pos + LONGO && !(d && tb.t[d - 1] >= l)) { Lida *q = lida + nlida++; q->n = d; memcpy(q->t, tb.t, sizeof q->t); q->bits = l - aqui.pos; q->custo = custo; q->g = pontua(aqui.mb, 0); } }
    if (!desce) return;
    if (l > aqui.pos + LONGO) l = aqui.pos + LONGO;
    for (long t = d ? tb.t[d - 1] + 1 : aqui.pos; t < l && nlida < max_l; t++) { float c = custo + cst[t]; if (c <= f_ate) { tb.t[d] = t; escolhe(d + 1, c); } }
}
/* ---- a lista guiada: os comecos mais promissores primeiro ----
 * Uma leitura e a mesma com mais uma troca no bit t sao iguais ate t, e a nota de um simbolo so depende dos anteriores: o ganho ate t e exato.
 * Vale tambem para a mae que morre adiante (`metade`). Ate 2027-01-01 a nota desse comeco era um chute, -0,15 bit por bit, e a certa quase nao se abria
 * quando a 1a troca vinha longe: as maes dela morrem quase sempre. PROVA=1 confere que as notas parciais batem.
 * A fila guarda (leitura, t) com `peso` (0,6) do ganho ate t menos o custo; cada conjunto entra uma vez, com as trocas em ordem. Com GUIA_REDE o ganho e o da rede,
 * que so se calcula da ultima troca em diante: o de antes veio da mae. */
typedef struct { float z; int pai, t; } No;
typedef struct { int n, t[MAXT], viva; float g, custo; } Pai;
static No *mon; static long nmon, cmon; static Pai *pai; static long npai; static double dif_max; static long n_dif; static int guia_rede; static float peso = .6f, piso_;      /* peso do ganho na fila (PESO no ambiente) e o piso da hipotese */
static void poe(No x) { if (nmon == cmon) mon = realloc(mon, (cmon = cmon ? 2*cmon : 1 << 16)*sizeof *mon); long i = nmon++; for (; i && mon[(i - 1) >> 1].z < x.z; i = (i - 1) >> 1) mon[i] = mon[(i - 1) >> 1]; mon[i] = x; }
static No tira(void) { No r = mon[0], x = mon[--nmon]; long i = 0, f; while ((f = 2*i + 1) < nmon) { if (f + 1 < nmon && mon[f + 1].z > mon[f].z) f++; if (mon[f].z <= x.z) break; mon[i] = mon[f]; i = f; } mon[i] = x; return r; }
/* Num IDR, na cena, o salto entre o MB e o da esquerda (linhas 8 a 15; 4 a 7 em cor) tem teto, e menor quanto menos simbolos o MB tem. Em 34.784 MBs de 78
 * IDRs bons o maior foi de 10, 14, 19, 28 e 58 em luma e de 3, 5, 8, 16 e 14 em cor, com ate 20, 40, 80, 200 e mais simbolos. O teto aqui tem folga. */
static int emenda(int mb) {
    if (TB != 2 || mb < 8*W || !(mb % W)) return 1;
    int X = mb % W*16, Y = mb/W*16, d = 0, c[2] = { 0 }, n = nev <= 20 ? 0 : nev <= 40 ? 1 : nev <= 80 ? 2 : nev <= 200 ? 3 : 4; static const int tl[5] = { 12, 18, 24, 36, 75 }, tc[5] = { 5, 7, 10, 20, 20 };
    for (int j = 8; j < 16; j++) { uint8_t *q = mim.p[0] + (Y + j)*MLUMA + X; d += q[0] - q[-1]; }
    for (int p = 0; p < 2; p++) for (int j = 4; j < 8; j++) { uint8_t *q = mim.p[p + 1] + (Y/2 + j)*MCROMA + X/2; c[p] += q[0] - q[-1]; }
    return abs(d) <= 8*tl[n] && abs(c[0]) <= 4*tc[n] && abs(c[1]) <= 4*tc[n];
}
/* Num IDR, as 2 primeiras linhas da fileira 8 (a 1a em cor) ainda sao tarja: pretas em 78 IDRs bons, com desvio de ate 9 em luma e 7 em cor em 9.360 MBs;
 * com QP ate 12, de ate 4 e 4 em 2.640 MBs, e 4 e 6 com 13 e 14.
 * Devolve o ultimo bit que ainda pode mudar a 1a parte que fugiu do preto no MB lido (trocar depois dele nao a conserta), ou LONG_MAX se nenhuma fugiu.
 *   ok   1: o MB se leu inteiro. 0: so valem os blocos que acabaram antes da morte */
static long tarja(int mb, int ok) {
    if (ok && !emenda(mb)) return evp[nev - 1];
    if (TB != 2 || mb/W != 8) return LONG_MAX;
    int X = mb % W*16, Y = mb/W*16, ult = 0, tl = QP <= 12 ? 4 : QP <= 14 ? 5 : 10, tc = QP <= 12 ? 5 : QP <= 14 ? 7 : 8;
    for (int i = 0; i < nev && ev[i].c < 88; i++) ult = i;
    for (int k = 0; k < 16; k++) {
        int i = ult, vem = ok; for (int j = ult; j < nev; j++) if (ev[j].c >= 88) { if (ev[j].t < 3 && ev[j].b <= k + 1) i = j; else vem = 1; } if (i > ult) ult = i; if (!vem) return LONG_MAX;
        if (ZBY[k]) continue;
        for (int j = 0; j < 2; j++) for (int a = 0; a < 4; a++) if (abs(mim.p[0][(Y + j)*MLUMA + X + 4*ZBX[k] + a] - 16) > tl) return evp[ult];
    }
    if (ok) for (int c = 1; c < 3; c++) for (int a = 0; a < 8; a++) if (abs(mim.p[c][Y/2*MCROMA + X/2 + a] - 128) > tc) return evp[nev - 1];
    return LONG_MAX;
}
/* Le o conjunto p; se serve, guarda; e poe na fila as filhas dele. */
static void abre(int ip) {
    Pai p = pai[ip]; tb.n = p.n; memcpy(tb.t, p.t, sizeof p.t); tr = &tb; volta(&aqui, &raqui); tenta++; int mb = s.mb, ok = proximo(), i = 0, meia = ok || metade(mb); long l = s.pos, ult = p.n ? p.t[p.n - 1] : aqui.pos - 1; float g = 0, gr = 0; const float *soma = guia_rede ? soma_rede : soma_ev;
    if (meia) { quer_fx = guia_rede; g = pontua(aqui.mb, 0); quer_fx = 0; while (i < nev && evp[i] <= ult) i++; if (guia_rede) { int de = p.viva && !getenv("PROVA") ? i : 0; if (de) soma_rede[de - 1] = p.g; gr = pontua_rede_de(aqui.mb, de, de ? p.g : 0); } long f = tarja(aqui.mb, ok); if (ok && l <= aqui.pos + LONGO && ult < l && f == LONG_MAX) { Lida *q = lida + nlida++; q->n = p.n; memcpy(q->t, p.t, sizeof q->t); q->bits = l - aqui.pos; q->custo = p.custo; q->g = g; q->rede = com_liso(aqui.mb, gr); } if (f < l) l = f + 1; }
    if (l > aqui.pos + LONGO) l = aqui.pos + LONGO;
    pai[ip].viva = meia; if (meia && (!guia_rede || getenv("PROVA"))) { if (p.viva) { double d = fabs((i ? soma[i - 1] : 0) - p.g); if (d > dif_max) dif_max = d; n_dif++; } }
    if (p.n < MAXT) for (long t = ult + 1; t < l; t++) { float c = p.custo + cst[t], h; if (meia) { while (i < nev && evp[i] <= t) i++; h = i ? soma[i - 1] : 0; } else h = p.g - .15f*(t - ult); float z = peso*h - c/log(2); if (c <= CARO && z >= piso_) poe((No){ z, ip, t }); }
}
/* Abre os comecos em ordem ate ter max_l leituras, ou ate o melhor deles cair abaixo do piso. */
static void guiada(float piso) {
    static long cp; piso_ = piso; if (!cp) pai = malloc((cp = 4*max_l + 8)*sizeof *pai); nmon = npai = 0; pai[npai++] = (Pai){ 0 }; abre(0);
    while (nmon && mon[0].z >= piso && nlida < max_l && npai < cp - 1) { No x = tira(); Pai p = pai[x.pai]; p.t[p.n++] = x.t; p.custo += cst[x.t]; p.g = (x.z + p.custo/log(2))/peso; pai[npai++] = p; abre(npai - 1); }
    if (getenv("PROVA") && (dif_max > 1e-3 || !n_dif)) { fprintf(stderr, "a nota parcial difere em %g\n", dif_max); exit(1); }
}
/* A busca de uma hipotese ja andada ate `aqui`, com o piso dela. Grava as k melhores. */
static void busca(FILE *o, int k, float piso) {
    nlida = tenta = 0; if (!getenv("CEGA")) guiada(piso); else for (f_de = -1, f_ate = c_sus*1.01f; nlida < max_l && tenta < TETO*max_l && f_ate <= 16; f_ate += c_sus) { escolhe(0, 0); f_de = f_ate; }
    float *n = malloc((nlida + 1)*sizeof *n); for (int i = 0; i < nlida; i++) n[i] = peso*(guia_rede ? lida[i].rede : lida[i].g) - lida[i].custo/log(2);
    float c = corte(n, nlida, k); int m = 0; for (int i = 0; i < nlida; i++) m += n[i] >= c; fwrite(&m, 4, 1, o);
    for (int i = 0; i < nlida; i++) if (n[i] >= c) { Lida *q = lida + i; int r[MAXT + 1]; for (int j = 0; j < MAXT; j++) r[j] = j < q->n ? q->t[j] - aqui.pos : -1; r[MAXT] = q->bits; float g[3] = { q->g, q->rede, q->custo };
        tb.n = q->n; memcpy(tb.t, q->t, sizeof q->t); tr = &tb; volta(&aqui, &raqui); if (redes && !guia_rede && proximo()) { quer_fx = 1; pontua(aqui.mb, 0); quer_fx = 0; g[1] = pontua_rede(aqui.mb); } fwrite(r, 4, MAXT + 1, o); fwrite(g, 4, 3, o); }
    tr = 0; free(n);
}

/* Os modos do uso. Devolve 0; 1 se a prova falha ou o trecho bom morre; 2 se a entrada nao serve. */
int main(int c, char **v) {
    int mede = c > 8 && !strcmp(v[1], "mede"), nota = c > 9 && !strcmp(v[1], "nota"), acha_ = c > 14 && !strcmp(v[1], "busca"); long n; if (!mede && !nota && !acha_) { fprintf(stderr, "uso: ver o topo do simbolos.c\n"); return 2; }
    dado = le(v[3], &n); nbits = 8*n; QP = atoi(v[5]); MODELO = 0; TB = getenv("FATIA_I") ? 2 : 0; NR[0] = atoi(v[6]); if (NR[0] != 3 || !prepara(v[2], v[7])) { fprintf(stderr, "referencias ou pesos fora do previsto\n"); return 2; }
    if (getenv("GUIA")) { long g; u8 *a = le(getenv("GUIA"), &g); guia_img = malloc(MLUMA*MALTO); for (int y = 0; y < MALTO; y++) memcpy(guia_img + y*MLUMA, a + mlim(y, 1079)*MLUMA, MLUMA); }
#if NATIV
    if (getenv("ATIV")) { long m; float *a = (float *)le(getenv("ATIV"), &m); if (m != sizeof ativ) { fprintf(stderr, "atividade fora do previsto\n"); return 2; } memcpy(ativ, a, sizeof ativ); free(a); for (int i = 960; i < 1680; i++) ativ_cena += ativ[i][0]/720; }
#endif
    fx = malloc(MAXEV*sizeof *fx); if (getenv("REDE") && !le_redes(getenv("REDE"))) { fprintf(stderr, "pesos da rede fora do previsto\n"); return 2; }
    memset(&md, 2, sizeof md); inicia(&s, atol(v[4]));
    if (getenv("ANTES")) {                          /* aprende antes com outros quadros: arquivo,bit0,qp;... */
        P s1 = s; u8 *d1 = dado; long n1 = nbits; int q1 = QP; char *l = strdup(getenv("ANTES"));
        for (char *x = strtok(l, ";"); x; x = strtok(0, ";")) { char f[400]; long b0; int q, ate = 8160; sscanf(x, "%399[^,],%ld,%d,%d", f, &b0, &q, &ate); long m; dado = le(f, &m); nbits = 8*m; QP = mqp = q; mqpc = q + 1; memset(&md, 2, sizeof md); inicia(&s, b0);
            while (s.mb < ate) { int mb = s.mb; long p = s.pos; if (!proximo()) break; fecha(mb, p, 1); } fprintf(stderr, "antes %s ate %d\n", f + strlen(f) - 9, s.mb); }
        s = s1; dado = d1; nbits = n1; QP = mqp = q1; mqpc = QP + 1; memset(&md, 2, sizeof md);
    }
    if (mede) { FILE *fo = getenv("TIRA") ? fopen(getenv("TIRA"), "wb") : 0;
        int fim = atoi(v[8]), cau = c > 9 && !strcmp(v[9], "causal"), sor = c > 9 && !strcmp(v[9], "sorteia");
        while (s.mb < fim) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1;
            if (sor) for (int i = 0; i < nev; i++) ev[i].v = rand()/(RAND_MAX + 1.f) < (ev[i].c == 400 ? .5f : ev[i].m ? 1 - ev[i].pl : ev[i].pl);
            if (cau && mb > 2000) causal(mb);
            if (mb == (TB ? 20 : 44)*W) { memset(ganho_classe, 0, sizeof ganho_classe); memset(conta_classe, 0, sizeof conta_classe); memset(bits_classe, 0, sizeof bits_classe); }
            quer_fx = fo || redes; float g = fecha(mb, p, 1); quer_fx = 0; if (fo) fwrite(fx, sizeof fx[0], nev, fo); printf("%d %ld %.3f", mb, s.pos - p, g); if (redes) printf(" %.3f", com_liso(mb, pontua_rede(mb))); puts(""); }
        if (cau) { printf("causal %ld %ld\n", prova[0][0] + prova[1][0] + prova[2][0], prova[0][1] + prova[1][1] + prova[2][1]); return prova[0][1] + prova[1][1] + prova[2][1] > 0; }
        for (int i = 0; i < NCLASSE; i++) fprintf(stderr, "%-12s %7ld simbolos %7.0f bits, ganho %7.1f (%.1f%%)\n", CLASSE[i], conta_classe[i], bits_classe[i], ganho_classe[i], 100*ganho_classe[i]/bits_classe[i]);
        return 0;
    }
    long ne; int *e = (int *)le(v[8], &ne), *fim = e + ne/4; FILE *o = fopen(v[9], "wb"); if (!o) return 2;
    for (int mb0 = *e++; s.mb < mb0; ) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1; fecha(mb, p, 1); }
    P s0 = s; resta(&r0); Modos md0 = md; if (acha_) { long m; u8 *sus = le(v[10], &m); if (m < nbits) return 2; c_sus = atof(v[11]); cst = malloc(nbits*sizeof *cst); for (long t = 0; t < nbits; t++) cst[t] = sus[t] ? c_sus : atof(v[12]);
        if (getenv("CUSTOS")) { cst = (float *)le(getenv("CUSTOS"), &m); if (m < 4*nbits) return 2; } guia_rede = redes && getenv("GUIA_REDE"); if (getenv("PESO")) peso = atof(getenv("PESO")); max_l = atol(v[13]); lida = malloc((max_l + 1)*sizeof *lida); }
    while (e < fim) {
        int nt = e[0], nb = e[1], nl = e[2], *m = e + 3, *l = m + nt; for (int i = 0; i < nt; i++) dado[m[i] >> 3] ^= 128 >> (m[i] & 7);
        volta(&s0, &r0); md = md0; while (nb--) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1; fecha(mb, p, 0); }
        aqui = s; resta(&raqui); if (acha_) { busca(o, atoi(v[14]), nl ? nl/1000.f : -1e9f); for (int i = 0; i < nt; i++) dado[m[i] >> 3] ^= 128 >> (m[i] & 7); e = l; continue; }
        T t; int *l0 = l; float *n1 = malloc((nl + 1)*2*sizeof *n1), *n2 = malloc((nl + 1)*sizeof *n2);
        for (int i = 0; i < nl; i++, l += 12) {
            for (t.n = 0; t.n < 12 && l[t.n] >= 0; t.n++) t.t[t.n] = l[t.n];
            tr = &t; volta(&aqui, &raqui); float g[2] = { -99, -1 }; if (proximo()) { g[0] = pontua(aqui.mb, 0); g[1] = s.pos - aqui.pos; } n1[2*i] = g[0]; n1[2*i + 1] = g[1]; if (!redes) fwrite(g, 4, 2, o); }
        if (redes) { const float *resto = (float *)l; l += nl; for (int i = 0; i < nl; i++) n2[i] = resto[i] + .6f*n1[2*i]; float c = corte(n2, nl, atoi(getenv("PRIMEIRAS")));
            for (int i = 0; i < nl; i++) { float g[3] = { n1[2*i], n1[2*i + 1], -99 }; int *q = l0 + 12*i;
                if (n2[i] >= c && g[1] >= 0) { for (t.n = 0; t.n < 12 && q[t.n] >= 0; t.n++) t.t[t.n] = q[t.n]; tr = &t; volta(&aqui, &raqui); if (proximo()) { quer_fx = 1; pontua(aqui.mb, 0); quer_fx = 0; g[2] = pontua_rede(aqui.mb); } } fwrite(g, 4, 3, o); } }
        free(n1); free(n2);
        tr = 0; for (int i = 0; i < nt; i++) dado[m[i] >> 3] ^= 128 >> (m[i] & 7); e = l;
    }
    return fclose(o) ? 2 : 0;
}
