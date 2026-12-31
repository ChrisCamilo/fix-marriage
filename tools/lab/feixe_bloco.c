/* feixe_bloco.c -- todas as leituras de UM bloco de um quadro P com ate k trocas de bit, com a nota do juiz
 *                  de imagem e sintaxe. E o motor do feixe.py, que avanca bloco a bloco.
 *
 * uso: feixe_bloco pos <rbsp> <bit0> <qp> <n0> <mb_fim>
 *        imprime o bit do RBSP em que comeca cada MB, um por linha, ate mb_fim ou ate a leitura morrer
 *      feixe_bloco imagem <refs> <rbsp> <bit0> <qp> <n0> <pesos> <mb_fim> <linha0> <linhas> <saida>
 *        monta o quadro alvo ate mb_fim (sem ele) ou ate a leitura morrer, grava essas linhas de luma e imprime quantos
 *        MBs montou; o que nao se montou fica em 0
 *      feixe_bloco busca <refs> <rbsp> <redes> <molde> <bit0> <qp> <n0> <pesos> <mb> <j> <ini> <fim> <trocas> <saida> [senha] [parte partes] [peneira preco] [suspeitos cs cf leituras custo]
 *        refs     as 3 referencias, na ordem da lista 0: Y, U e V de 1920x1088, seguidas (feixe.py)
 *        rbsp     o RBSP do quadro alvo, ja com as trocas da hipotese
 *        redes    as 3 redes do juiz (o treina_juiz.py as faz; ficam em logs/lab/feixe13)
 *        molde    40x72 float32: a continuacao da estampa da parede, para a janela de 3 MBs
 *        bit0     bit do RBSP onde comeca o slice data; qp e n0: o QP e as referencias ativas do slice
 *        pesos    do cabecalho, com virgula: denominadores de luma e croma (log2) e, por referencia, peso e soma de Y, U e V
 *        mb j     o 1o MB da janela de 3 e qual deles se le (0 a 2)
 *        ini fim  o bloco comeca no bit ini; as trocas e a leitura dele ficam antes de fim
 *        trocas   de 0 a este numero de trocas (ate 5); a busca e completa
 *        saida    registros de 28 bytes: int32 t[5] (posicao da troca - ini; -1 = nao ha), int32 bits lidos,
 *                 float32 nota
 *        senha    prefixo de arquivo: quem primeiro cria <senha><impressao> faz a conta; outro processo com a
 *                 mesma impressao sai na hora com codigo 7 (feixe.py copia a resposta); - = sem senha
 *        parte    de 0 a partes-1: so um pedaco do trabalho, repartido pela 2a troca; as partes somadas dao tudo
 *        peneira  em %: a 1a rede da nota a todas as leituras e so as melhores, essa parte ou 1000 se for menos, passam pelas
 *                 outras duas e saem; as demais nao saem. 0 = todas passam pelas tres. preco: o que cada troca soma a nota
 *                 na hora de peneirar (negativo)
 *        suspeitos  um byte por bit do RBSP (e folga depois): 1 = a chave da memoria diz que ele pode estar trocado
 *                 (tools/medidas/chave_flash.py). Com ele `trocas` nao vale: testa conjuntos de ate 12 trocas do mais provavel para o
 *                 menos, em faixas de custo. cs cf: custo da troca em bit suspeito e fora; para em `leituras`, no custo `custo` ou
 *                 em 40 tentativas por leitura pedida.
 *                 A saida passa a 56 bytes por registro: int32 t[12]. O busca_chave.py e quem usa
 *        LISTA=arquivo no ambiente, com a chave: so as leituras dele (int32 t[12] cada, contados de ini, -1 = nada), na ordem; a que nao serve
 *                 sai com nota -99
 *        imprime  leituras_validas impressao
 *        codigos  0 certo; 2 arquivo ruim; 3 a hipotese morre antes do bloco; 7 repetida
 *
 * Impressao: o estado no comeco do bloco -- CABAC, contextos, vizinhos ainda uteis e os pontos ja lidos ao lado
 * e acima. Mesma impressao, mesmos filhos: no bloco 86 do quadro 13, 10 de 60 repetidas, todas com filhos
 * identicos e nenhuma a mais (RASTREIO, 2026-12-29).
 *
 * Quem monta a imagem e o monta_p.h, so o bloco que se le. Ate 2026-12-30 era o FFmpeg, congelado no fim da fileira de
 * cima e com a memoria reposta a cada leitura: gastava 80 a 100 us por imagem e dependia da avcodec-62.dll. As notas sao as
 * mesmas nas 40.887 leituras do confere_feixe.py. O FFmpeg so faz as referencias, antes, no feixe.py.
 *
 * Compilar (o feixe.py compila sozinho): gcc -O3 -march=native -ffast-math -w -o feixe_bloco.exe
 *   tools/lab/feixe_bloco.c -lm */
#include <windows.h>
#include <math.h>

/* contas de sintaxe do MB, preenchidas pelo leitor: blocos com residuo, coeficientes, os que acabam o bloco,
 * soma dos niveis, niveis acima de 2, tipo */
static __thread int conta[8];
#define CONTA_BLOCO(t) conta[0]++
#define CONTA_SIG(ns, ultimo) (conta[1] += (ns), conta[2] += (ultimo))
#define CONTA_NIVEL(v) (conta[3] += (v), conta[4] += (v) > 2)
#define CONTA_TIPO(tam, dir, intra, lis, np) (conta[5] = (intra) ? 4 : (tam))
#define MAXT 12                 /* trocas por bloco na busca pela chave; na busca completa sao ate 5 */
#include "monta_p.h"

#define NSINT 12                /* contas por MB em le_conta() */
#define FNV0 1469598103934665603ull
#define FNV  1099511628211ull

/* Le um MB e guarda as contas de sintaxe que o juiz usa.
 *   s      estado do leitor, avancado de um MB
 *   o      saida, NSINT inteiros: bits, conta[0..5], maior mvd, maior nivel, dqp, cbp, particao
 * Devolve nada; se a leitura morre, s->morto fica ligado. */
static void le_conta(P *s, int *o) {
    memset(conta, 0, sizeof conta); conta[5] = 5; limpa_mb(); e_mvd = e_niv = e_dq = e_cbp = 0; e_tam = -1;
    long p = s->pos; le_mb(s);
    o[0] = s->pos - p; memcpy(o + 1, conta, 24); o[7] = e_mvd; o[8] = e_niv; o[9] = e_dq; o[10] = e_cbp; o[11] = e_tam;
}

/* ---- os quadros ---- */

static int fileira, col0; static const uint8_t *Yp, *Up, *Vp;        /* a fileira alvo, a 1a coluna da janela e os planos do quadro */
static Modos modos;

/* Memoria zerada.
 *   n      bytes
 * Devolve o ponteiro; sai com 9 se nao houver memoria. */
static void *reserva(size_t n) { void *p = VirtualAlloc(0, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!p) { fprintf(stderr, "sem memoria\n"); exit(9); } return p; }

/* Abre um arquivo na memoria, so para ler: processos juntos dividem a mesma copia.
 *   n      o tamanho que tem de ter
 * Devolve o endereco, ou NULL. */
static uint8_t *mapeia(const char *nome, long n) {
    HANDLE f = CreateFileA(nome, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE || GetFileSize(f, 0) != n) return NULL;
    HANDLE m = CreateFileMappingA(f, 0, PAGE_READONLY, 0, 0, 0); return m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
}

/* Prepara as referencias, os pesos e o quadro a montar.
 *   refs   arquivo das referencias
 *   pesos  o texto descrito no uso
 * Devolve 1, ou 0 se algo falta. */
static int prepara(const char *refs, const char *pesos) {
    int v[20], n = 0; char *f; for (const char *p = pesos; n < 20; p = f + 1) { v[n++] = strtol(p, &f, 10); if (*f != ',') break; }
    uint8_t *r = mapeia(refs, 3L*MTAM); if (n != 20 || !r) return 0;
    mlog[0] = v[0]; mlog[1] = v[1]; memcpy(mpeso, v + 2, sizeof mpeso); for (int i = 0; i < 3; i++) mref[i] = planos(r + i*(long)MTAM);
    mim = planos(reserva(MTAM)); Yp = mim.p[0]; Up = mim.p[1]; Vp = mim.p[2]; mqp = QP; mqpc = QP + 1; return QP < 18;   /* ate 28 o QP de croma e a soma; ate 17 nao ha filtro */
}

/* Le e monta o quadro ate o MB m.
 *   s      estado do leitor, avancado
 *   o      saida: as contas de le_conta() do ultimo MB
 * Devolve 1, ou 0 se a leitura morre antes. */
static int avanca(P *s, int m, int *o) {
    signed char modo[16];
    while (s->mb < m) { int mb = s->mb; le_conta(s, o); if (s->morto || !monta(mb, &modos, modo)) return 0; guarda_modos(&modos, mb, modo); }
    return 1;
}

/* ---- o juiz: media de 3 redes de convolucao, brilho e cor de 40x40 pixels, molde da parede e sintaxe ---- */

typedef struct { float a0[32][16], b0[16], a1[144][32], b1[32], c0[32][16], d0[16], c1[144][32], d1[32]; float *peso, wb[64], w2[64], *atalho, vi; } Rede;
static Rede rede[3]; static int nsint, nent, ncorte[9], corte[9][16]; static float molde[40][72];
static const int CONTA_DE[9] = { 0, 1, 2, 3, 4, 5, 6, 7, 10 };       /* que contas de le_conta() entram na rede */

/* Carrega as redes e o molde.
 *   fr fm  arquivos das redes e do molde
 * Devolve 1, ou 0 se o arquivo das redes estiver incompleto. */
static int carrega(const char *fr, const char *fm) {
    FILE *f = fopen(fr, "rb"); int g[2]; long nn = 0; if (!f) return 0;
    fread(g, 4, 2, f); nent = g[0]; nsint = g[1];
    for (int i = 0; i < 9; i++) { fread(ncorte + i, 4, 1, f); fread(corte[i], 4, ncorte[i], f); }
    for (int i = 0; i < 3; i++) {
        Rede *w = rede + i; w->peso = reserva(nent*256); w->atalho = reserva(nent*4);
        fread(w->a0, 4, ((char *)&w->peso - (char *)w->a0) >> 2, f); fread(w->peso, 256, nent, f);
        fread(w->wb, 4, 64, f); fread(w->w2, 4, 64, f); fread(w->atalho, 4, nent, f); nn = fread(&w->vi, 4, 1, f);
    }
    fclose(f); if (nn != 1 || !(f = fopen(fm, "rb"))) return 0;
    nn = fread(molde, 4, 2880, f); fclose(f); return nn == 2880;
}

/* Um retangulo de pontos, linhas i0..i1 e colunas j0..j1; vazio se i1 < i0. */
typedef struct { int i0, i1, j0, j1; } Caixa;

/* Onde x mudou desde a ultima chamada, e guarda x em `antes`.
 *   x antes l a   imagem l x l com a canais, e a copia da ultima
 * Devolve a menor caixa com tudo o que mudou. */
static Caixa mudou(const float *x, float *antes, int l, int a) {
    Caixa q = { l, -1, l, -1 };
    for (int i = 0; i < l; i++) if (memcmp(x + i*l*a, antes + i*l*a, 4*l*a)) {
        if (q.i1 < 0) q.i0 = i;
        q.i1 = i;
        for (int j = 0; j < l; j++) if (memcmp(x + (i*l + j)*a, antes + (i*l + j)*a, 4*a)) { if (j < q.j0) q.j0 = j; if (j > q.j1) q.j1 = j; }
    }
    memcpy(antes, x, 4*l*l*a); return q;
}

/* Convolucao de passo 2 com ReLU, so onde a entrada mudou: y tem de ser a saida da chamada anterior.
 *   x l a   entrada l x l com a canais
 *   n w b   nucleo n x n, pesos [n*n*a][o] e vieses [o]
 *   o y     canais de saida e a saida
 *   q       a caixa da entrada que mudou
 * Devolve a caixa da saida que foi refeita. */
static Caixa conv(const float *x, int l, int a, int n, const float *w, const float *b, int o, float *y, Caixa q) {
    int L = (l - n)/2 + 1; Caixa r = { L, -1, L, -1 };
    if (q.i1 < 0) return r;
    r.i0 = q.i0 < n ? 0 : (q.i0 - n + 2)/2; r.j0 = q.j0 < n ? 0 : (q.j0 - n + 2)/2; r.i1 = q.i1/2 < L ? q.i1/2 : L - 1; r.j1 = q.j1/2 < L ? q.j1/2 : L - 1;
    for (int i = r.i0; i <= r.i1; i++) for (int j = r.j0; j <= r.j1; j++) {
        float *z = y + (i*L + j)*o; memcpy(z, b, 4*o); int k = 0;
        for (int u = 0; u < n; u++) for (int v = 0; v < n; v++) for (int c = 0; c < a; c++, k++) {
            float q = x[((2*i + u)*l + 2*j + v)*a + c];
            if (q != 0) { const float *p = w + k*o; for (int r = 0; r < o; r++) z[r] += q*p[r]; }
        }
        for (int r = 0; r < o; r++) z[r] = z[r] > 0 ? z[r] : 0;
    }
    return r;
}

/* Devolve v limitado a -6..6. */
static inline float lim6(float v) { return v < -6 ? -6 : v > 6 ? 6 : v; }

static float x[40*40*2], c[20*20*2];                     /* o que entra nas redes: brilho e molde, U e V */

/* Prepara a janela do MB j: tudo o que nao muda entre as leituras do bloco, e as medias, que saem so das fileiras de cima.
 * Depois da borda direita repete a ultima coluna, como no molde. Com j < 0, refaz so os pontos do bloco, de monta().
 * Devolve nada: fica em x e c. */
static void janela(int j) {
    static int X[40], XC[20], jj; static float m, s[2]; int novo = j >= 0; if (novo) jj = j;
    int X0 = col0*16 - 12 + 16*jj, Y0 = fileira*16 - 24;
    if (novo) {
        for (int k = 0; k < 40; k++) X[k] = X0 + k < 16*W ? X0 + k : 16*W - 1;
        for (int k = 0; k < 20; k++) XC[k] = X0/2 + k < 8*W ? X0/2 + k : 8*W - 1;
        m = 0; for (int i = 0; i < 24; i++) for (int k = 0; k < 40; k++) m += Yp[(Y0 + i)*MLUMA + X[k]];
        m /= 960;
        for (int p = 0; p < 2; p++) { const uint8_t *q = (p ? Vp : Up) + (fileira*8 - 12)*MCROMA; s[p] = 0; for (int i = 0; i < 12; i++) for (int k = 0; k < 20; k++) s[p] += q[i*MCROMA + XC[k]]; s[p] /= 240; }
    }
    for (int i = novo ? 0 : 24; i < 40; i++) for (int k = novo ? 0 : 12; k < (i < 24 ? 40 : 28); k++) {      /* a direita do bloco fica 0: ainda nao foi lido */
        int o = (i*40 + k)*2; float v = Yp[(Y0 + i)*MLUMA + X[k]]; x[o] = lim6((v - m)/2); x[o + 1] = lim6((v - molde[i][16*jj + k])/2);
    }
    for (int p = 0; p < 2; p++) { const uint8_t *q = (p ? Vp : Up) + (fileira*8 - 12)*MCROMA;
        for (int i = novo ? 0 : 12; i < 20; i++) for (int k = novo ? 0 : 6; k < (i < 12 ? 20 : 14); k++) c[(i*20 + k)*2 + p] = lim6(q[i*MCROMA + XC[k]] - s[p]); }
}

/* A soma das redes de..ate-1 para o que esta em x e c: log da razao certa/falsa, sem dividir por 3.
 *   g      0 ou 1: cada grupo de redes tem a sua memoria da leitura anterior
 *   S      as contas de le_conta()
 *   r      de onde a soma continua: 0, ou o que as redes 0 a de-1 deram
 * A vizinhanca e a mesma em todas as leituras do bloco: so se refaz a parte das redes que o bloco muda, e a nota sai igual
 * ate o ultimo bit. Devolve a soma. */
static float redes(int g, int de, int ate, const int *S, float r) {
    static float XA[2][40*40*2], CA[2][20*20*2];
    static float y0[3][19*19*16], y1[3][9*9*32], z0[3][9*9*16], z1[3][4*4*32];
    static float ph[3][64], ps[3]; static int PL[2], VEZ[2];         /* a soma das linhas de y1 antes da pl, que nao mudam */
    static float hi[3][64], si[3];                                   /* e a soma da imagem inteira */
    float *xa = XA[g], *ca = CA[g]; int pl = PL[g], vez = VEZ[g];
    int f[9], b = nent - nsint;
    for (int i = 0; i < 9; i++) { int u = 0; while (u < ncorte[i] && corte[i][u] <= S[CONTA_DE[i]]) u++; f[i] = b + u; b += ncorte[i] + 1; }
    int refaz = 0;
    #define ENTRA(k, v) { float q_ = (v); if (q_ != 0) { const float *p_ = w->peso + (size_t)(k)*64; for (int t = 0; t < 64; t++) h[t] += q_*p_[t]; s += q_*w->atalho[k]; } }
    Caixa qx = mudou(x, xa, 40, 2), qc = mudou(c, ca, 20, 2);
    if (!vez) qx = (Caixa){ 0, 39, 0, 39 }, qc = (Caixa){ 0, 19, 0, 19 };
    for (int n = de; n < ate; n++) {
        Rede *w = rede + n; float *h = hi[n], s; int l1;
        l1 = conv(y0[n], 19, 16, 3, w->a1[0], w->b1, 32, y1[n], conv(x, 40, 2, 4, w->a0[0], w->b0, 16, y0[n], qx)).i0;
        conv(z0[n], 9, 16, 3, w->c1[0], w->d1, 32, z1[n], conv(c, 20, 2, 4, w->c0[0], w->d0, 16, z0[n], qc));
        if (n == de) refaz = vez < 2 || l1 < pl, pl = !vez ? 0 : refaz ? l1 : pl;       /* a 1a leitura muda tudo; a 2a mostra o que nao muda */
        if (refaz) { memcpy(h, w->wb, 256); s = w->vi; for (int k = 0; k < pl*288; k++) ENTRA(k, y1[n][k]) memcpy(ph[n], h, 256); ps[n] = s; }
        memcpy(h, ph[n], 256); s = ps[n];
        for (int k = pl*288; k < 2592; k++) ENTRA(k, y1[n][k])
        for (int k = 0; k < 512; k++) ENTRA(2592 + k, z1[n][k])
        si[n] = s;
    }
    for (int n = de; n < ate; n++) {                                    /* laco a parte: junto, o compilador arredonda de outro jeito */
        Rede *w = rede + n; float h[64], s = si[n]; memcpy(h, hi[n], 256);
        for (int i = 0; i < 9; i++) ENTRA(f[i], 1.f)
        for (int t = 0; t < 64; t++) if (h[t] > 0) s += h[t]*w->w2[t];
        r += s;
    }
    PL[g] = pl; VEZ[g] = vez < 2 ? vez + 1 : 2;
    return r;
}

/* ---- a busca ---- */

/* Soma n bytes de p ao hash h. Devolve o hash novo. */
static uint64_t soma(uint64_t h, const void *p, size_t n) { const uint8_t *q = p; while (n--) h = (h ^ *q++)*FNV; return h; }

/* Os n vizinhos de z, campo a campo: os bytes de preenchimento da struct sao lixo e escondem as repetidas (no bloco 86,
 * 9 de 10). Devolve o hash novo. */
static uint64_t soma_viz(uint64_t h, const Viz *z, int n) { for (; n--; z++) { h = soma(h, z, offsetof(Viz, mvd) + sizeof z->mvd); h = soma(h, &z->cbf, sizeof z->cbf); } return h; }

/* O mesmo para n vetores de z. Devolve o hash novo. */
static uint64_t soma_vet(uint64_t h, const V *z, int n) { for (; n--; z++) { int v[3] = { z->r, z->x, z->y }; h = soma(h, v, sizeof v); } return h; }

/* Impressao digital do estado no comeco do bloco (ver o topo do arquivo).
 *   s      estado do leitor no comeco do bloco
 *   j      o bloco da janela
 * Devolve o hash de 64 bits. */
static uint64_t impressao(const P *s, int j) {
    uint64_t h = FNV0;
    int c1 = col0 + j - 1, x0 = col0 + j - 2; if (c1 < 0) c1 = 0; if (x0 < 0) x0 = 0;
    h = soma(h, &s->rng, sizeof s->rng); h = soma(h, &s->off, sizeof s->off); h = soma(h, &s->pos, sizeof s->pos);
    h = soma(h, s->st, sizeof s->st); h = soma(h, s->mps, sizeof s->mps); h = soma(h, &s->dq, sizeof s->dq);
    h = soma_viz(h, &s->esq, 1); h = soma_viz(h, s->cima + c1, W - c1);
    h = soma_vet(h, s->vc[c1], 2*(W - c1)); h = soma_vet(h, s->ve, 2); h = soma_vet(h, &s->vd, 1);
    h = soma(h, modos.esq, 4); int nx = col0 + j - x0;
    for (int i = -24; i < 16; i++) h = soma(h, Yp + (fileira*16 + i)*MLUMA + x0*16, nx*16);
    for (int i = -12; i < 8; i++) { h = soma(h, Up + (fileira*8 + i)*MCROMA + x0*8, nx*8); h = soma(h, Vp + (fileira*8 + i)*MCROMA + x0*8, nx*8); }
    return h;
}

static P no_bloco; static T troca; static long ini, fim, validas, conta_parte; static int janela_j, parte, partes = 1; static FILE *saida;

/* Le o bloco com as n primeiras trocas de `troca`.
 *   n      quantas valem
 *   o      saida: as contas de le_conta()
 * Devolve o estado depois do bloco. */
static P le_com(int n, int *o) { P w = no_bloco; troca.n = n; tr = &troca; le_conta(&w, o); tr = NULL; return w; }

typedef struct { int n, bits, t[MAXT]; float z; } Leitura;             /* trocas, bits lidos, onde (menos ini) e a nota */
static Leitura *fila; static long nfila, cabem; static float peneira, preco;    /* o que espera a peneira */
static uint8_t *suspeito; static float custo_sus, custo_fora, faixa_de, faixa_ate; static long max_leituras, tentativas;      /* a busca pela chave */
#define TETO 40                                                         /* tentativas por leitura pedida: ha hipotese em que quase tudo morre */
#define PASSAM 1000                                                     /* a peneira deixa passar pelo menos estas */

/* Grava uma leitura da busca pela chave, com MAXT trocas. Fica fora do escreve() de proposito: com as duas gravacoes numa funcao, o
 * compilador muda a ordem das somas das redes, e as notas da busca completa mudam no ultimo algarismo. Devolve nada. */
static __attribute__((noinline)) void escreve_chave(const Leitura *q) {
    int r[MAXT + 1]; memset(r, -1, sizeof r); r[MAXT] = q->bits; memcpy(r, q->t, 4*q->n); fwrite(r, 4, MAXT + 1, saida); fwrite(&q->z, 4, 1, saida);
}

/* Grava uma leitura no formato do uso. Devolve nada. */
static void escreve(const Leitura *q) {
    if (max_leituras) { escreve_chave(q); return; }
    int r[6] = { -1, -1, -1, -1, -1, q->bits }; memcpy(r, q->t, 4*q->n); fwrite(r, 4, 6, saida); fwrite(&q->z, 4, 1, saida);
}

/* Julga uma leitura, se ela for valida: viva, dentro de fim, e com todas as trocas em bits lidos. Sem peneira, grava; com
 * peneira, da so a nota da 1a rede e poe na fila.
 *   n      quantas trocas
 * Devolve nada. */
static void julga(int n) {
    int o[NSINT]; signed char modo[16]; P w = le_com(n, o); Leitura q = { n };
    if (w.morto || w.pos > fim || (n && troca.t[n - 1] >= w.pos) || !monta(no_bloco.mb, &modos, modo)) return;
    janela(-1); validas++; q.bits = w.pos - no_bloco.pos; for (int k = 0; k < n; k++) q.t[k] = troca.t[k] - ini;
    q.z = redes(0, 0, peneira > 0 ? 1 : 3, o, 0); if (peneira <= 0) { q.z /= 3; escreve(&q); return; }
    if (nfila == cabem) { cabem = cabem ? 2*cabem : 4096; fila = realloc(fila, cabem*sizeof *fila); if (!fila) { fprintf(stderr, "sem memoria\n"); exit(9); } }
    fila[nfila++] = q;
}

/* qsort: do maior para o menor. */
static int maior(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x < y) - (x > y); }

/* Passa a fila na peneira: as melhores ganham a nota das tres redes e saem, na ordem em que foram lidas. Devolve nada. */
static void peneira_fila(void) {
    long k = ceil(nfila*peneira/100); if (k < PASSAM) k = PASSAM;
    float corte_ = -INFINITY, *v; int o[NSINT]; signed char modo[16];
    if (k < nfila) { v = malloc(nfila*4); for (long i = 0; i < nfila; i++) v[i] = fila[i].z + fila[i].n*preco; qsort(v, nfila, 4, maior); corte_ = v[k - 1]; free(v); }
    for (Leitura *q = fila; q < fila + nfila; q++) {
        if (q->z + q->n*preco < corte_) continue;
        for (int i = 0; i < q->n; i++) troca.t[i] = ini + q->t[i];
        le_com(q->n, o); monta(no_bloco.mb, &modos, modo); janela(-1); q->z = redes(1, 1, 3, o, q->z)/3; escreve(q);
    }
}

/* Todas as escolhas de trocas em ordem crescente: cada uma fica entre a anterior e o fim da leitura que ela muda.
 *   d      quantas ja estao escolhidas
 *   n      quantas ao todo; -1 = pela chave da memoria: todo conjunto com custo na faixa (faixa_de, faixa_ate], ate max_leituras
 *   custo  quanto custam as ja escolhidas; so conta pela chave
 * Sem a chave, so segue as da sua parte (ver o uso). Devolve nada. */
static void escolhe(int d, int n, float custo) {
    int o[NSINT], chave = n < 0;
    if (chave ? custo > faixa_de && custo <= faixa_ate : d == n) { tentativas++; julga(d); }
    if (chave ? d == MAXT || validas >= max_leituras || tentativas >= TETO*max_leituras || custo + custo_sus > faixa_ate : d == n) return;
    long l = le_com(d, o).pos; if (l > fim) l = fim;
    for (long t = d ? troca.t[d - 1] + 1 : ini; t < l; t++) {
        float c = chave ? custo + (suspeito[t] ? custo_sus : custo_fora) : 0;
        if (chave ? c > faixa_ate : d == (n > 1) && conta_parte++ % partes != parte) continue;
        troca.t[d] = t; escolhe(d + 1, n, c);
    }
}

/* Os modos do uso. Devolve o codigo de saida descrito no topo. */
int main(int c, char **v) {
    const char *modo = c > 1 ? v[1] : ""; int busca = !strcmp(modo, "busca") && c > 15, imagem = !strcmp(modo, "imagem") && c > 11, o[NSINT]; long n; P s;
    if (!busca && !imagem && !(c > 6 && !strcmp(modo, "pos"))) { fprintf(stderr, "uso: ver o topo do feixe_bloco.c\n"); return 1; }
    char **a = v + (busca ? 6 : imagem ? 4 : 3);
    dado = le(v[busca || imagem ? 3 : 2], &n); while (n && !dado[n - 1]) n--;
    nbits = 8*n; QP = atoi(a[1]); TB = 0; MODELO = 0; NR[0] = atoi(a[2]); NR[1] = 0; tr = NULL; inicia(&s, atol(a[0]));
    if (!busca && !imagem) { int m = atoi(a[3]); while (!s.morto && s.mb < m) { printf("%ld\n", s.pos); le_mb(&s); } return 0; }
    if (NR[0] != 3 || !prepara(v[2], a[3])) { fprintf(stderr, "referencias, pesos ou QP fora do previsto\n"); return 2; }
    if (imagem) {
        int l0 = atoi(a[5]), l = atoi(a[6]); avanca(&s, atoi(a[4]), o); if (l0 < 0 || l0 + l > MALTO*3/2) return 2;      /* U e V vem logo depois das 1088 linhas */
        FILE *f = fopen(a[7], "wb"); if (!f || fwrite(Yp + l0*MLUMA, MLUMA, l, f) != l || fclose(f)) return 2;
        printf("%d\n", s.mb); return 0;
    }

    int mb = atoi(a[4]), k = atoi(a[8]); janela_j = atoi(a[5]); ini = atol(a[6]); fim = atol(a[7]); fileira = mb/W; col0 = mb%W;
    if (!carrega(v[4], v[5])) return 2;
    static char tampao[1 << 16]; saida = fopen(a[9], "wb"); if (!saida) return 2;
    setvbuf(saida, tampao, _IOFBF, sizeof tampao);
    if (!avanca(&s, mb + janela_j, o)) return 3;
    no_bloco = s; uint64_t h = impressao(&s, janela_j); janela(janela_j);
    if (c > 18) { parte = atoi(a[11]); partes = atoi(a[12]); }
    if (c > 20) { peneira = atof(a[13]); preco = atof(a[14]); }
    if (c > 16 && strcmp(a[10], "-")) {
        char nome[600]; snprintf(nome, sizeof nome, "%s%016llx", a[10], (unsigned long long)h);
        HANDLE q = CreateFileA(nome, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
        if (q == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS) { printf("0 %llu\n", (unsigned long long)h); return 7; }
        CloseHandle(q);
    }
    if (c > 25) {
        long m; suspeito = le(a[15], &m); if (m < fim) return 2;
        custo_sus = atof(a[16]); custo_fora = atof(a[17]); max_leituras = atol(a[18]); float maximo = atof(a[19]);
        if (getenv("LISTA")) { long nl; int *l = (int *)le(getenv("LISTA"), &nl); for (nl /= 48; nl--; l += 12) { int d = 0; for (; d < 12 && l[d] >= 0; d++) troca.t[d] = ini + l[d]; long antes = validas; julga(d); if (validas == antes) { Leitura q = { d }; q.z = -99; for (int i = 0; i < d; i++) q.t[i] = l[i]; escreve(&q); } } }
        else for (faixa_de = -1, faixa_ate = custo_sus*1.01f; validas < max_leituras && faixa_ate <= maximo; faixa_ate += custo_sus) { escolhe(0, -1, 0); faixa_de = faixa_ate; }
    } else for (int i = parte ? 1 : 0; i <= k; i++) escolhe(0, i, 0);
    if (peneira > 0) peneira_fila();
    if (fclose(saida)) return 2;
    printf("%ld %llu\n", validas, (unsigned long long)h); return 0;
}
