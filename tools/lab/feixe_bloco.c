/* feixe_bloco.c -- todas as leituras de UM bloco de um quadro P com ate k trocas de bit, com a nota do juiz
 *                  de imagem e sintaxe. E o motor do feixe.py, que avanca bloco a bloco.
 *
 * uso: feixe_bloco pos <rbsp> <bit0> <qp> <n0> <mb_fim>
 *        imprime o bit do RBSP em que comeca cada MB, um por linha, ate mb_fim ou ate a leitura morrer
 *      feixe_bloco busca <pacotes> <rbsp> <redes> <molde> <bit0> <qp> <n0> <mb> <j> <ini> <fim> <trocas> <saida> [senha] [parte partes]
 *        pacotes  o que o FFmpeg recebe, do IDR ao quadro alvo: int32 tamanho + bytes (Annex B), por pacote
 *        rbsp     o RBSP do quadro alvo, ja com as trocas da hipotese
 *        redes    as 3 redes do juiz (feito fora daqui; fica em logs/lab/feixe13)
 *        molde    40x72 float32: a continuacao da estampa da parede, para a janela de 3 MBs
 *        bit0     bit do RBSP onde comeca o slice data; qp e n0: o QP e as referencias ativas do slice
 *        mb j     o 1o MB da janela de 3 e qual deles se le (0 a 2)
 *        ini fim  o bloco comeca no bit ini; as trocas e a leitura dele ficam antes de fim
 *        trocas   de 0 a este numero de trocas (ate 5); a busca e completa
 *        saida    registros de 28 bytes: int32 t[5] (posicao da troca - ini; -1 = nao ha), int32 bits lidos,
 *                 float32 nota
 *        senha    prefixo de arquivo: quem primeiro cria <senha><impressao> faz a conta; outro processo com a
 *                 mesma impressao sai na hora com codigo 7 (feixe.py copia a resposta); - = sem senha
 *        parte    de 0 a partes-1: so um pedaco do trabalho, repartido pela 2a troca; as partes somadas dao tudo
 *        imprime  leituras_validas impressao
 *        codigos  0 certo; 3 a hipotese morre antes do bloco; 7 repetida; outros: falha do congelamento
 *
 * Impressao: o estado no comeco do bloco -- CABAC, contextos, vizinhos ainda uteis e os pontos ja lidos ao lado
 * e acima. Mesma impressao, mesmos filhos: no bloco 86 do quadro 13, 10 de 60 repetidas, todas com filhos
 * identicos e nenhuma a mais (RASTREIO, 2026-12-29).
 *
 * Como e rapido: o FFmpeg roda numa fibra e e congelado no fim da fileira de cima, com pilha e heap guardados;
 * cada leitura parte dali. Isso depende da avcodec-62.dll desta maquina (prende()): com outra, sai com 6.
 * O que uma leitura altera tem de ser reposto antes da outra, senao as notas seguintes saem erradas: ate 2026-12-30
 * sobravam contadores do FFmpeg e a imagem da fileira de cima, e 15% das notas do bloco 118 do quadro 13 erravam.
 * Agora se repoe a imagem, e as leituras saem em lotes conferidos contra a foto (fecha_lote()).
 *
 * Compilar (o feixe.py compila sozinho): gcc -O3 -march=native -ffast-math -w -o feixe_bloco.exe
 *   tools/lab/feixe_bloco.c $(pkg-config --cflags --libs libavcodec libavutil) -lm */
#include <windows.h>
#include <stdint.h>
#include <libavcodec/avcodec.h>

/* contas de sintaxe do MB, preenchidas pelo leitor: blocos com residuo, coeficientes, os que acabam o bloco,
 * soma dos niveis, niveis acima de 2, tipo */
static __thread int conta[8];
#define CONTA_BLOCO(t) conta[0]++
#define CONTA_SIG(ns, ultimo) (conta[1] += (ns), conta[2] += (ultimo))
#define CONTA_NIVEL(v) (conta[3] += (v), conta[4] += (v) > 2)
#define CONTA_TIPO(tam, dir, intra, lis, np) (conta[5] = (intra) ? 4 : (tam))
#include "leitor_pb.h"

#define NSINT 12                /* contas por MB em le_conta() */
#define FNV0 1469598103934665603ull
#define FNV  1099511628211ull

/* Le um MB e guarda as contas de sintaxe que o juiz usa.
 *   s      estado do leitor, avancado de um MB
 *   o      saida, NSINT inteiros: bits, conta[0..5], maior mvd, maior nivel, dqp, cbp, particao
 * Devolve nada; se a leitura morre, s->morto fica ligado. */
static void le_conta(P *s, int *o) {
    memset(conta, 0, sizeof conta); conta[5] = 5; e_mvd = e_niv = e_dq = e_cbp = 0; e_tam = -1;
    long p = s->pos; le_mb(s);
    o[0] = s->pos - p; memcpy(o + 1, conta, 24); o[7] = e_mvd; o[8] = e_niv; o[9] = e_dq; o[10] = e_cbp; o[11] = e_tam;
}

/* ---- o decodificador congelado ---- */

enum { PREPARA = 0, LENDO = 1, ERRO = 2, FAIXA = 3, ACABOU = 4, FIM_SLICE = 5 };
typedef struct { char *a, *copia; size_t n; } Bloco;    /* pedaco do heap e a copia dele */
static Bloco heap[200000], muda[200000]; static int nheap, nmuda;    /* muda: os trechos de 1 KB repostos antes de cada leitura */
static void *volta_a[12];                               /* enderecos de volta na hora de congelar */
static void *principal, *fibra_dec; static int estado, ultimo_pacote, fileira, col0;
static const uint8_t *Yp, *Up, *Vp; static int passoY, passoC;       /* a imagem que o FFmpeg esta escrevendo */
static char *topo, *fundo, *pilha; static size_t npilha;
static AVCodecContext *cx; static uint8_t *pacotes; static long npacotes;
static uint8_t *copias[8]; static int ncopias; static long byte0;    /* onde os bits do quadro moram no heap */

/* Para a fibra do decodificador e volta ao programa.
 *   e      o motivo (enum acima)
 * Devolve nada: so continua se alguem retomar a fibra. */
static void para(int e) { estado = e; SwitchToFiber(principal); }

/* Log do libavcodec: o 1o erro acaba a leitura. Parametros de av_log_set_callback; devolve nada. */
static void ao_errar(void *a, int nivel, const char *f, va_list v) { (void)a; (void)f; (void)v; if (nivel <= AV_LOG_ERROR && estado == LENDO) para(ERRO); }

/* draw_horiz_band: congela no fim da fileira de cima e, depois, para quando a fileira alvo sai.
 * Parametros do AVCodecContext.draw_horiz_band; devolve nada. */
static void ao_sair_faixa(AVCodecContext *c, const AVFrame *q, int off[AV_NUM_DATA_POINTERS], int y, int t, int h) {
    static int feito = 0; (void)c; (void)off; (void)t;
    if (!ultimo_pacote) return;
    if (estado == LENDO) para(FAIXA);
    if (estado == PREPARA && y + h >= fileira*16 - 24 && !feito) {
        char aqui; feito = 1; CaptureStackBackTrace(0, 12, volta_a, 0);
        Yp = q->data[0]; Up = q->data[1]; Vp = q->data[2]; passoY = q->linesize[0]; passoC = q->linesize[1];
        fundo = &aqui; para(LENDO);
    }
}

/* O slice pode acabar sem erro: a volta do decode_slice e desviada para ca, antes de o FFmpeg soltar memoria. */
void acabou_slice(void) { para(FIM_SLICE); }
void desvio(void);
__asm__(".globl desvio\ndesvio:\n andq $-16,%rsp\n subq $32,%rsp\n call acabou_slice\n int3\n");

/* A fibra: manda os pacotes ao FFmpeg; o congelamento acontece dentro do ultimo. Parametro sem uso; nao volta. */
static void WINAPI decodifica(void *x) {
    char base; (void)x; topo = &base; long p = 0; AVPacket *k = av_packet_alloc(); AVFrame *f = av_frame_alloc();
    while (p < npacotes) {
        int n = *(int *)(pacotes + p); p += 4; ultimo_pacote = p + n >= npacotes;
        av_new_packet(k, n); memcpy(k->data, pacotes + p, n); p += n; avcodec_send_packet(cx, k); av_packet_unref(k);
        while (!ultimo_pacote && !avcodec_receive_frame(cx, f)) av_frame_unref(f);
    }
    for (;;) para(ACABOU);
}

/* Memoria fora do heap, para a foto nao se fotografar.
 *   n      bytes
 * Devolve o ponteiro; sai com 9 se nao houver memoria. */
static void *reserva(size_t n) { void *p = VirtualAlloc(0, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!p) { fprintf(stderr, "sem memoria\n"); exit(9); } return p; }

/* Guarda o heap e a pilha da fibra, e acha as copias dos bits do quadro que o FFmpeg fez.
 *   padrao np   bytes do RBSP em volta do bloco: onde eles aparecem no heap, ha uma copia a trocar
 * Devolve nada; ncopias = 0 se nao achou. */
static void fotografa(const uint8_t *padrao, int np) {
    HANDLE h = GetProcessHeap(); PROCESS_HEAP_ENTRY e; e.lpData = 0; size_t total = 0;
    while (HeapWalk(h, &e)) if (e.wFlags & PROCESS_HEAP_ENTRY_BUSY) {
        if (e.cbData > 600000 || !e.cbData) continue;
        heap[nheap].a = e.lpData; heap[nheap++].n = e.cbData; total += e.cbData;
    }
    char *g = reserva(total + 64);
    for (int i = 0; i < nheap; i++) { heap[i].copia = g; memcpy(g, heap[i].a, heap[i].n); g += heap[i].n; }
    for (int i = 0; i < nheap; i++) for (size_t k = 0; k + np <= heap[i].n; k++)
        if (heap[i].a[k] == (char)padrao[0] && !memcmp(heap[i].a + k, padrao, np) && ncopias < 8) copias[ncopias++] = (uint8_t *)heap[i].a + k;
    char *lo = (char *)(((uintptr_t)fundo - 3000) & ~7ull);
    fundo = lo + 3000; npilha = topo + 64 - lo; pilha = reserva(npilha); memcpy(pilha, lo, npilha);
}

/* Aprende que trechos do heap a ultima leitura alterou, para le_imagem() so repor esses.
 * Devolve quantos trechos novos apareceram. */
static int aprende(void) {
    int novos = 0;
    for (int i = 0; i < nheap; i++) if ((void *)heap[i].a != principal && (heap[i].n > 5000 || (void *)heap[i].a == fibra_dec))
        for (size_t k = 0; k < heap[i].n; k += 1024) {
            int m = heap[i].n - k < 1024 ? heap[i].n - k : 1024;
            if (memcmp(heap[i].a + k, heap[i].copia + k, m)) {
                int j = 0; while (j < nmuda && muda[j].a != heap[i].a + k) j++;
                if (j == nmuda) { muda[nmuda++] = (Bloco){ heap[i].a + k, heap[i].copia + k, m }; novos++; }
            }
        }
    return novos;
}

/* Poe o trecho de 1 KB do byte k do bloco i do heap na lista dos repostos, se existir e ainda nao estiver la. */
static void poe(int i, long k) {
    if (k < 0 || k >= (long)heap[i].n) return;
    for (int j = 0; j < nmuda; j++) if (muda[j].a == heap[i].a + k) return;
    muda[nmuda++] = (Bloco){ heap[i].a + k, heap[i].copia + k, heap[i].n - k < 1024 ? heap[i].n - k : 1024 };
}

/* Repoe tambem o que ainda nao mudou, mas pode mudar e voltar entre duas conferencias, sem deixar rastro: os blocos do
 * heap de ate 100 KB inteiros (1,2 MB) e, nos maiores, 8 KB em volta de cada trecho ja aprendido. Devolve nada. */
static void alarga(void) {
    int n = nmuda;
    for (int i = 0; i < nheap; i++) if ((void *)heap[i].a != principal && heap[i].n > 5000) {
        if (heap[i].n <= 100000) { for (long k = 0; k < (long)heap[i].n; k += 1024) poe(i, k); continue; }
        for (int j = 0; j < n; j++) if (muda[j].a >= heap[i].a && muda[j].a < heap[i].a + heap[i].n) for (int v = -8; v <= 8; v++) poe(i, muda[j].a - heap[i].a + v*1024L);
    }
}

/* A imagem da fileira alvo e das 32 linhas acima, que o filtro de borda altera: grande demais para a foto do heap.
 *   guarda  1 tira a copia; 0 repoe
 * Devolve nada. */
static void faixa(int guarda) {
    static uint8_t *copia[3];
    for (int p = 0; p < 3; p++) {
        int s = p > 0, passo = p ? passoC : passoY; size_t n = (48 >> s)*(size_t)passo;
        uint8_t *a = (uint8_t *)(p == 0 ? Yp : p == 1 ? Up : Vp) + ((fileira*16 - 32) >> s)*(long)passo;
        if (guarda) { copia[p] = reserva(n); memcpy(copia[p], a, n); } else memcpy(a, copia[p], n);
    }
}

/* Le a fileira alvo no FFmpeg, a partir do ponto congelado, com n trocas.
 *   n t    as trocas, em bits do RBSP
 * Devolve nada: a imagem fica em Yp, Up e Vp. Sai com 8 se o decodificador escapou do congelamento. */
static void le_imagem(int n, const long *t) {
    for (int i = 0; i < nmuda; i++) memcpy(muda[i].a, muda[i].copia, muda[i].n);
    faixa(0);
    memcpy(fundo - 3000, pilha, npilha);
    for (int b = 0; b < ncopias; b++) for (int i = 0; i < n; i++) copias[b][(t[i] >> 3) - byte0] ^= 128 >> (t[i] & 7);
    estado = LENDO; SwitchToFiber(fibra_dec);
    if (estado == ACABOU) { fprintf(stderr, "escapou\n"); ExitProcess(8); }
    for (int b = 0; b < ncopias; b++) for (int i = 0; i < n; i++) copias[b][(t[i] >> 3) - byte0] ^= 128 >> (t[i] & 7);
}

/* Desvia a volta do decode_slice para acabou_slice(). O 4o endereco da pilha e o certo nesta avcodec-62.dll:
 * os de 1 a 3 voltam antes de ler.
 * Devolve 4, ou -1 se nao achou ou se a leitura escapa (outra DLL). */
static int prende(void) {
    void **q = 0;
    for (char *x = pilha + 3000; x + 8 <= pilha + npilha; x += 8) if (*(void **)x == volta_a[4]) { q = (void **)x; break; }
    if (!q) return -1;
    *q = (void *)desvio;
    faixa(1); for (int r = 0; r < 3; r++) { le_imagem(0, 0); aprende(); }
    alarga();
    return estado == ACABOU ? -1 : 4;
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

/* A nota do MB j da janela, com a imagem que le_imagem() deixou: log da razao certa/falsa.
 *   j      0 a 2
 *   S      as contas de le_conta()
 * Depois da borda direita repete a ultima coluna, como no molde. A vizinhanca e a mesma em todas as leituras do bloco:
 * so se refaz a parte das redes que o bloco muda, e a nota sai igual ate o ultimo bit.
 * Devolve a nota; acima de zero, mais parecido com as leituras certas do treino. */
static float nota(int j, const int *S) {
    static float x[40*40*2], c[20*20*2], xa[40*40*2], ca[20*20*2];   /* e as da chamada anterior */
    static float y0[3][19*19*16], y1[3][9*9*32], z0[3][9*9*16], z1[3][4*4*32];
    static float ph[3][64], ps[3]; static int pl, vez;               /* a soma das linhas de y1 antes da pl, que nao mudam */
    static float hi[3][64], si[3];                                   /* e a soma da imagem inteira */
    int X0 = col0*16 - 12 + 16*j, Y0 = fileira*16 - 24, X[40], XC[20]; float m = 0;
    for (int k = 0; k < 40; k++) X[k] = X0 + k < 16*W ? X0 + k : 16*W - 1;
    for (int k = 0; k < 20; k++) XC[k] = X0/2 + k < 8*W ? X0/2 + k : 8*W - 1;
    for (int i = 0; i < 24; i++) for (int k = 0; k < 40; k++) m += Yp[(Y0 + i)*passoY + X[k]];
    m /= 960;
    for (int i = 0; i < 40; i++) for (int k = 0; k < 40; k++) {
        int o = (i*40 + k)*2; if (i >= 24 && k >= 28) { x[o] = x[o + 1] = 0; continue; }     /* o que ainda nao foi lido */
        float v = Yp[(Y0 + i)*passoY + X[k]]; x[o] = lim6((v - m)/2); x[o + 1] = lim6((v - molde[i][16*j + k])/2);
    }
    for (int p = 0; p < 2; p++) {
        const uint8_t *q = (p ? Vp : Up) + (fileira*8 - 12)*passoC; float s = 0;
        for (int i = 0; i < 12; i++) for (int k = 0; k < 20; k++) s += q[i*passoC + XC[k]];
        s /= 240;
        for (int i = 0; i < 20; i++) for (int k = 0; k < 20; k++) c[(i*20 + k)*2 + p] = i >= 12 && k >= 14 ? 0 : lim6(q[i*passoC + XC[k]] - s);
    }
    int f[9], b = nent - nsint;
    for (int i = 0; i < 9; i++) { int u = 0; while (u < ncorte[i] && corte[i][u] <= S[CONTA_DE[i]]) u++; f[i] = b + u; b += ncorte[i] + 1; }
    float r = 0; int refaz = 0;
    #define ENTRA(k, v) { float q_ = (v); if (q_ != 0) { const float *p_ = w->peso + (size_t)(k)*64; for (int t = 0; t < 64; t++) h[t] += q_*p_[t]; s += q_*w->atalho[k]; } }
    Caixa qx = mudou(x, xa, 40, 2), qc = mudou(c, ca, 20, 2);
    if (!vez) qx = (Caixa){ 0, 39, 0, 39 }, qc = (Caixa){ 0, 19, 0, 19 };
    for (int n = 0; n < 3; n++) {
        Rede *w = rede + n; float *h = hi[n], s; int l1;
        l1 = conv(y0[n], 19, 16, 3, w->a1[0], w->b1, 32, y1[n], conv(x, 40, 2, 4, w->a0[0], w->b0, 16, y0[n], qx)).i0;
        conv(z0[n], 9, 16, 3, w->c1[0], w->d1, 32, z1[n], conv(c, 20, 2, 4, w->c0[0], w->d0, 16, z0[n], qc));
        if (!n) refaz = vez < 2 || l1 < pl, pl = !vez ? 0 : refaz ? l1 : pl;       /* a 1a leitura muda tudo; a 2a mostra o que nao muda */
        if (refaz) { memcpy(h, w->wb, 256); s = w->vi; for (int k = 0; k < pl*288; k++) ENTRA(k, y1[n][k]) memcpy(ph[n], h, 256); ps[n] = s; }
        memcpy(h, ph[n], 256); s = ps[n];
        for (int k = pl*288; k < 2592; k++) ENTRA(k, y1[n][k])
        for (int k = 0; k < 512; k++) ENTRA(2592 + k, z1[n][k])
        si[n] = s;
    }
    for (int n = 0; n < 3; n++) {                                    /* laco a parte: junto, o compilador arredonda de outro jeito */
        Rede *w = rede + n; float h[64], s = si[n]; memcpy(h, hi[n], 256);
        for (int i = 0; i < 9; i++) ENTRA(f[i], 1.f)
        for (int t = 0; t < 64; t++) if (h[t] > 0) s += h[t]*w->w2[t];
        r += s;
    }
    if (vez < 2) vez++;
    return r/3;
}

/* ---- a busca ---- */

/* Soma n bytes de p ao hash h. Devolve o hash novo. */
static uint64_t soma(uint64_t h, const void *p, size_t n) { const uint8_t *q = p; while (n--) h = (h ^ *q++)*FNV; return h; }

/* Os n vizinhos de z, campo a campo: os bytes de preenchimento da struct sao lixo e escondem as repetidas (no bloco 86,
 * 9 de 10). Devolve o hash novo. */
static uint64_t soma_viz(uint64_t h, const Viz *z, int n) { for (; n--; z++) { h = soma(h, z, offsetof(Viz, mvd) + sizeof z->mvd); h = soma(h, &z->cbf, sizeof z->cbf); } return h; }

/* O mesmo para n vetores de z. Devolve o hash novo. */
static uint64_t soma_vet(uint64_t h, const V *z, int n) { for (; n--; z++) { int v[3] = { z->r, z->x, z->y }; h = soma(h, v, sizeof v); } return h; }

/* Impressao digital do estado no comeco do bloco (ver o topo do arquivo). Le a imagem sem troca nenhuma.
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
    le_imagem(0, 0); int nx = col0 + j - x0;
    for (int i = -24; i < 16; i++) h = soma(h, Yp + (fileira*16 + i)*passoY + x0*16, nx*16);
    for (int i = -12; i < 8; i++) { h = soma(h, Up + (fileira*8 + i)*passoC + x0*8, nx*8); h = soma(h, Vp + (fileira*8 + i)*passoC + x0*8, nx*8); }
    return h;
}

static P no_bloco; static T troca; static long ini, fim, validas, conta_parte; static int janela_j, parte, partes = 1; static FILE *saida;

/* Le o bloco com as n primeiras trocas de `troca`.
 *   n      quantas valem
 *   o      saida: as contas de le_conta()
 * Devolve o estado depois do bloco. */
static P le_com(int n, int *o) { P w = no_bloco; troca.n = n; tr = &troca; le_conta(&w, o); tr = NULL; return w; }

typedef struct { int n, o[NSINT], bits; long t[5]; float z; } Leitura;   /* trocas, contas de le_conta(), bits lidos, nota */
#define LOTE 512
static Leitura lote[LOTE]; static int nlote, cabem = 8;                 /* cabem: dobra a cada lote limpo, ate LOTE */

/* Da a nota de uma leitura do lote. Devolve nada. */
static void avalia(Leitura *q) { le_imagem(q->n, q->t); q->z = nota(janela_j, q->o); }

/* Confere se as leituras do lote alteraram memoria que ninguem repunha; se sim, passa a repor e refaz o lote, ate nada
 * novo aparecer. So entao grava. Devolve nada. */
static void fecha_lote(void) {
    if (!nlote) return;
    int limpo = 1;
    while (aprende()) { limpo = 0; for (int i = 0; i < nlote; i++) avalia(lote + i); }
    for (int i = 0; i < nlote; i++) {
        Leitura *q = lote + i; int r[6] = { -1, -1, -1, -1, -1, q->bits };
        for (int k = 0; k < q->n; k++) r[k] = q->t[k] - ini;
        fwrite(r, 4, 6, saida); fwrite(&q->z, 4, 1, saida);
    }
    nlote = 0; cabem = !limpo ? 8 : cabem < LOTE ? 2*cabem : LOTE;
}

/* Julga uma leitura e a poe no lote, se ela for valida: viva, dentro de fim, e com todas as trocas em bits lidos.
 *   n      quantas trocas
 * Devolve nada. */
static void julga(int n) {
    Leitura *q = lote + nlote; P w = le_com(n, q->o);
    if (w.morto || w.pos > fim || (n && troca.t[n - 1] >= w.pos)) return;
    q->n = n; q->bits = w.pos - no_bloco.pos; memcpy(q->t, troca.t, sizeof q->t); avalia(q); validas++;
    if (++nlote == cabem) fecha_lote();
}

/* Todas as escolhas de trocas em ordem crescente: cada uma fica entre a anterior e o fim da leitura que ela muda.
 *   d      quantas ja estao escolhidas
 *   n      quantas ao todo
 * So segue as da sua parte (ver o uso). Devolve nada. */
static void escolhe(int d, int n) {
    if (d == n) { julga(n); return; }
    int o[NSINT]; long l = le_com(d, o).pos; if (l > fim) l = fim;
    for (long t = d ? troca.t[d - 1] + 1 : ini; t < l; t++) { if (d == (n > 1) && conta_parte++ % partes != parte) continue; troca.t[d] = t; escolhe(d + 1, n); }
}

/* Os dois modos do uso. Devolve o codigo de saida descrito no topo. */
int main(int c, char **v) {
    int busca = c > 14 && !strcmp(v[1], "busca"); long n; P s;
    if (!busca && !(c > 6 && !strcmp(v[1], "pos"))) { fprintf(stderr, "uso: ver o topo do feixe_bloco.c\n"); return 1; }
    char **a = v + (busca ? 6 : 3);
    dado = le(v[busca ? 3 : 2], &n); while (n && !dado[n - 1]) n--;
    nbits = 8*n; QP = atoi(a[1]); TB = 0; MODELO = 0; NR[0] = atoi(a[2]); NR[1] = 0; tr = NULL; inicia(&s, atol(a[0]));
    if (!busca) { int m = atoi(a[3]); while (!s.morto && s.mb < m) { printf("%ld\n", s.pos); le_mb(&s); } return 0; }

    int mb = atoi(a[3]), k = atoi(a[7]); janela_j = atoi(a[4]); ini = atol(a[5]); fim = atol(a[6]); fileira = mb/W; col0 = mb%W;
    setvbuf(stderr, 0, _IONBF, 0);
    if (!carrega(v[4], v[5])) return 2;
    FILE *f = fopen(v[2], "rb"); if (!f) return 2;
    fseek(f, 0, 2); npacotes = ftell(f); rewind(f); pacotes = reserva(npacotes); fread(pacotes, 1, npacotes, f); fclose(f);
    static char tampao[1 << 16]; saida = fopen(a[8], "wb"); if (!saida) return 2;
    setvbuf(saida, tampao, _IOFBF, sizeof tampao); fflush(saida);
    while (s.mb < mb) { le_mb(&s); if (s.morto) return 3; }

    cx = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_H264)); cx->thread_count = 1; cx->error_concealment = 0;
    cx->flags |= AV_CODEC_FLAG_OUTPUT_CORRUPT | AV_CODEC_FLAG_LOW_DELAY; cx->slice_flags = SLICE_FLAG_CODED_ORDER;
    cx->draw_horiz_band = ao_sair_faixa; av_log_set_callback(ao_errar); avcodec_open2(cx, cx->codec, 0);
    principal = ConvertThreadToFiberEx(0, FIBER_FLAG_FLOAT_SWITCH);
    fibra_dec = CreateFiberEx(1 << 20, 2 << 20, FIBER_FLAG_FLOAT_SWITCH, decodifica, 0); SwitchToFiber(fibra_dec);
    if (estado != LENDO) { fprintf(stderr, "nao parou na fileira: %d\n", estado); return 4; }
    byte0 = ini/8 - 4; fotografa(dado + byte0, 70); if (!ncopias) { fprintf(stderr, "nao achei os bits\n"); return 5; }
    if (prende() < 0) { fprintf(stderr, "nao prendeu a volta: a avcodec mudou?\n"); return 6; }

    while (s.mb < mb + janela_j) { le_mb(&s); if (s.morto) return 3; }
    no_bloco = s; uint64_t h = impressao(&s, janela_j);
    if (c > 17) { parte = atoi(a[10]); partes = atoi(a[11]); }
    if (c > 15 && strcmp(a[9], "-")) {
        char nome[600]; snprintf(nome, sizeof nome, "%s%016llx", a[9], (unsigned long long)h);
        HANDLE q = CreateFileA(nome, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
        if (q == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS) { printf("0 %llu\n", (unsigned long long)h); fflush(stdout); ExitProcess(7); }
        CloseHandle(q);
    }
    for (int i = parte ? 1 : 0; i <= k; i++) escolhe(0, i);
    fecha_lote(); fclose(saida); printf("%ld %llu\n", validas, (unsigned long long)h); fflush(stdout); ExitProcess(0);
}
