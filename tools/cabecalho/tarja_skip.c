/* tarja_skip.c -- quanto custa fazer a tarja de cima de um P ou B sair toda pulada.
 *
 * Os 960 primeiros MBs (8 fileiras) da cena sao a tarja preta, e num P ou B sao
 * pulados. Com o cabecalho certo (QP, n0, n1) isso sai quase de graca; com ele
 * errado, so a forca de trocas. E o que o cabecalho_chave.py usa para escolher.
 *
 *   tarja_skip <rbsp> <bit0> <n0> <n1> <suspeitos> <qp> <cabac_init> <teto> <B>
 *     bit0       1o bit do CABAC      suspeitos  um byte por bit do rbsp, 0 ou 1
 *     teto       nao procura alem deste custo        B  1 num quadro B, 0 num P
 *
 * Saida: "custo fim troca troca ...", a lista de trocas mais barata, ou nada se
 * nenhuma cabe no teto. Custo de uma troca, em bits: 1,83 num suspeito e 9,5 fora.
 *
 *   gcc -O3 -march=native -w -Itools/lab -o tarja_skip.exe tools/cabecalho/tarja_skip.c
 */
#define POR_FIO
#include "leitor_pb.h"
#define TARJA 960
#define CUSTO(y) (sus[y] ? 1.83 : 9.5)
static u8 *sus;
static double melhor;
static int melhores[16], nmelhor = -1, postas[16];
static long fim;

static void vira(long y) { dado[y >> 3] ^= 128 >> (y & 7); }

/* Desce pela tarja a partir do MB em que g esta, com k trocas ja postas que
 * custaram c; x e o primeiro bit que ainda se pode trocar. Grava o melhor. */
static void anda(P g, long x, int k, double c)
{
    P a;
    while (g.mb < TARJA) {
        copia(&a, &g); le_mb(&g);
        int ok = !g.morto && g.esq.skip;
        if (k < 12)
            for (long y = x > a.pos ? x : a.pos; y < g.pos; y++) {
                double d = c + CUSTO(y);
                if (d >= melhor) continue;
                vira(y); postas[k] = y; anda(a, y + 1, k + 1, d); vira(y);
            }
        if (!ok) return;
        x = x > g.pos ? x : g.pos;
    }
    if (c < melhor) { melhor = c; nmelhor = k; memcpy(melhores, postas, sizeof postas); fim = g.pos; }
}

int main(int c, char **v)
{
    long n, m, b0 = atol(v[2]);
    u8 *d0 = le(v[1], &n);
    nbits = 8*n; dado = calloc(n + 64, 1); memcpy(dado, d0, n);
    NR[0] = atoi(v[3]); NR[1] = atoi(v[4]); sus = le(v[5], &m);
    QP = atoi(v[6]); MODELO = atoi(v[7]); melhor = atof(v[8]); TB = atoi(v[9]); HABITO = regras(1);
    /* os 9 bits que abrem o CABAC entram de uma vez: ate 2 trocas neles, antes de comecar */
    for (int i = -1; i < 9; i++)
        for (int j = i + 1; j < (i < 0 ? 1 : 10); j++) {
            int t[2], k = 0;
            double q = 0;
            if (i >= 0) t[k++] = i;
            if (i >= 0 && j < 9) t[k++] = j;
            for (int z = 0; z < k; z++) { q += CUSTO(b0 + t[z]); postas[z] = b0 + t[z]; }
            if (q >= melhor) continue;
            for (int z = 0; z < k; z++) vira(b0 + t[z]);
            P g; inicia(&g, b0); anda(g, b0 + 9, k, q);
            for (int z = 0; z < k; z++) vira(b0 + t[z]);
        }
    if (nmelhor < 0) return 0;
    printf("%.2f %ld", melhor, fim);
    for (int i = 0; i < nmelhor; i++) printf(" %d", melhores[i]);
    puts("");
    return 0;
}
