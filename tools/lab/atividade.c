/* atividade.c -- onde os quadros P e B que vem depois de um IDR gastam bits: o desenho da cena, de graca, para o juiz do IDR (campos_rede.h).
 *
 * uso: atividade <saida> <ate MB> <rbsp>,<bit0>,<qp>,<B>,<modelo>,<n0>,<n1> ...      um argumento por quadro
 *      Cada quadro e lido pela sintaxe (leitor_pb.h). So conta o que chega vivo ao MB `ate`; os outros sao ignorados inteiros.
 *      saida  float32, 31 por MB, a media nos quadros contados: 0 log2(1 + bits), 1 e intra, 2 e 3 log(1 + soma dos niveis) em luma e em cor, 4 a 19 o
 *             mesmo por bloco 4x4 de luma (linha a linha), 20 a 27 por bloco AC de cor (4 de Cb, 4 de Cr), 28 e 29 DC de Cb e de Cr, 30 quantos quadros
 * Compilar: gcc -O2 -march=native -w -o atividade.exe tools/lab/atividade.c -lm */
#include <math.h>
static int soma[32], onde;
#define CONTA_BLOCO(t)
#define CONTA_SIG(ns, ultimo)
#define CONTA_NIVEL(v) (soma[onde] += (v))
#define CONTA_TIPO(tam, dir, intra, lis, np)
static const int QX[16] = {0,1,0,1,2,3,2,3,0,1,0,1,2,3,2,3}, QY[16] = {0,0,1,1,0,0,1,1,2,2,3,3,2,2,3,3};
#define GUARDA_BLOCO(t, k) (onde = (t) == 0 ? 30 : (t) < 3 ? 4*QY[k] + QX[k] : (t) == 3 ? 24 + (k) : 16 + (k))
#define GUARDA_POS(i)
#define GUARDA_NIVEL(v)
#define GUARDA_I4(k, r)
#define GUARDA_I16(m)
#define GUARDA_CIPR(m)
#include "leitor_pb.h"
#define NA 31
static float A[W*H][NA], B[W*H][NA];
int main(int c, char **v) {
    int ate = atoi(v[2]), n = 0; HABITO = regras(0);
    for (int i = 3; i < c; i++) {
        char f[400]; long m, bit0; if (sscanf(v[i], "%399[^,],%ld,%d,%d,%d,%d,%d", f, &bit0, &QP, &TB, &MODELO, &NR[0], &NR[1]) != 7) return 1;
        dado = le(f, &m); while (m && !dado[m-1]) m--; nbits = 8*m; P s; inicia(&s, bit0); memset(B, 0, sizeof B);
        while (s.mb < ate) { int mb = s.mb; long p = s.pos; memset(soma, 0, sizeof soma); e_tam = 0; le_mb(&s); if (s.morto || s.pos > nbits) break;
            float *a = B[mb]; int l = soma[30], k = 0; for (int j = 0; j < 16; j++) { l += soma[j]; a[4 + j] = log1pf(soma[j]); } for (int j = 16; j < 26; j++) { k += soma[j]; a[4 + j] = log1pf(soma[j]); }
            a[0] = log2f(1 + s.pos - p); a[1] = s.esq.intra; a[2] = log1pf(l); a[3] = log1pf(k); }
        free(dado); if (s.mb < ate) continue;
        n++; for (int mb = 0; mb < ate; mb++) for (int j = 0; j < 30; j++) A[mb][j] += B[mb][j];
    }
    for (int mb = 0; mb < ate; mb++) { for (int j = 0; j < 30 && n; j++) A[mb][j] /= n; } for (int mb = 0; mb < W*H; mb++) A[mb][30] = n;
    FILE *o = fopen(v[1], "wb"); fwrite(A, sizeof A, 1, o); fclose(o); printf("%d quadros\n", n); return 0;
}
