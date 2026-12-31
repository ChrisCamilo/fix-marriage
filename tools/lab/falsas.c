/* falsas.c -- os exemplos do treina_juiz.py: leituras erradas de 3 MBs seguidos, e a sintaxe de cada um.
 *
 * uso: falsas <rbsp> <bit0> <qp> <n0> verdade <mb>
 *        le o quadro ate mb e imprime a sintaxe dos 3 MBs dali: 36 numeros
 *      falsas <rbsp> <bit0> <qp> <n0> sorteia <mb> <ini> <fim> <semente> <quantas>
 *        sorteia conjuntos de 5 trocas entre os bits ini e fim (sem ele) e guarda os que leem os 3 MBs sem morrer e sem passar de fim.
 *        Uma linha por conjunto: as 5 trocas, em ordem, e os 36 numeros. Desiste em 20 milhoes de sorteios
 * sintaxe de um MB, como no le_conta() do feixe_bloco.c: bits, blocos, coeficientes, ultimos, soma dos niveis, niveis > 2, particao,
 *   maior mvd, maior nivel, dqp, cbp, tamanho
 * O sorteio e o rand() do Windows, de 15 bits: noutro sistema os exemplos saem outros.
 * Compilar (o treina_juiz.py faz): gcc -O3 -march=native -w -o falsas.exe tools/lab/falsas.c */
static __thread int conta[8];
#define CONTA_BLOCO(t) conta[0]++
#define CONTA_SIG(ns, ultimo) (conta[1] += (ns), conta[2] += (ultimo))
#define CONTA_NIVEL(v) (conta[3] += (v), conta[4] += (v) > 2)
#define CONTA_TIPO(tam, dir, intra, lis, np) (conta[5] = (intra) ? 4 : (tam))
#include "leitor_pb.h"

/* Le um MB e poe a sintaxe dele em o (12 inteiros). Devolve nada; se a leitura morre, w->morto fica ligado. */
static void le_conta(P *w, int *o) {
    memset(conta, 0, sizeof conta); conta[5] = 5; e_mvd = e_niv = e_dq = e_cbp = 0; e_tam = -1;
    long p = w->pos; le_mb(w);
    o[0] = w->pos - p; memcpy(o + 1, conta, 24); o[7] = e_mvd; o[8] = e_niv; o[9] = e_dq; o[10] = e_cbp; o[11] = e_tam;
}
/* Imprime n inteiros. Devolve nada. */
static void imprime(const int *o, int n) { for (int i = 0; i < n; i++) printf("%d ", o[i]); }
static int crescente(const void *a, const void *b) { long x = *(long *)a, y = *(long *)b; return (x > y) - (x < y); }

/* Os modos do uso. Devolve 0; 1 se o uso nao serve ou o quadro morre antes do MB pedido. */
int main(int c, char **v) {
    int verdade = c > 6 && !strcmp(v[5], "verdade"); if (!verdade && (c < 11 || strcmp(v[5], "sorteia"))) { fprintf(stderr, "uso: ver o topo do falsas.c\n"); return 1; }
    long n; dado = le(v[1], &n); while (n && !dado[n - 1]) n--; nbits = 8*n;
    QP = atoi(v[3]); TB = MODELO = 0; NR[0] = atoi(v[4]); NR[1] = 0; P s; tr = NULL; inicia(&s, atol(v[2])); int mb = atoi(v[6]), o[3][12];
    while (s.mb < mb) { le_mb(&s); if (s.morto) return 1; }
    if (verdade) { for (int i = 0; i < 3; i++) le_conta(&s, o[i]); imprime(o[0], 36); return 0; }
    long ini = atol(v[7]), fim = atol(v[8]); srand(atoi(v[9])); int quantas = atoi(v[10]);
    for (long k = 0, tenta = 0; k < quantas && tenta < 20000000; tenta++) {
        T t; t.n = 5;
        for (int i = 0; i < 5; ) { long x = ini + ((((long)rand() << 15) | rand()) & 0x3fffffff)%(fim - ini); int j = 0; while (j < i && t.t[j] != x) j++; if (j == i) t.t[i++] = x; }
        qsort(t.t, 5, sizeof *t.t, crescente);
        P w = s; tr = &t; for (int i = 0; i < 3 && !w.morto; i++) le_conta(&w, o[i]); tr = NULL; if (w.morto || w.pos > fim) continue;
        for (int i = 0; i < 5; i++) printf("%ld ", t.t[i]); imprime(o[0], 36); printf("\n"); k++;
    }
    return 0;
}
