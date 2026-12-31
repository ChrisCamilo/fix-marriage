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
 * No ambiente, so para o `mede`: FATIA_I=1 o quadro e um IDR (refs e pesos nao se usam, mas tem de vir); ANTES=arquivo,bit0,qp;... aprende
 *   antes com esses quadros; GUIA=arquivo a luma (1920 x 1080, no comeco do arquivo) de um quadro parecido vira mais contextos.
 *   TIRA=arquivo grava os campos de cada simbolo para a rede (campos_rede.h, NF float32 por simbolo).
 * refs, bit0, qp, n0 e pesos: como no feixe_bloco.c. Quem usa e o busca_chave.py, que tambem compila:
 *   gcc -O3 -march=native -ffast-math -w -o simbolos.exe tools/lab/simbolos.c -lm */
#define MAXT 12
#define SIMBOLOS
#include "monta_p.h"
#include "simbolos.h"

static P s; static Modos md; static signed char modo[16];

/* Le e monta o MB de s; os vizinhos so mudam no guarda_modos(). Devolve 0 se a leitura morre. */
static int proximo(void) { int mb = s.mb; nev = 0; limpa_mb(); le_mb(&s); return !s.morto && monta(mb, &md, modo); }
/* Fecha o MB: vizinhos, nota (aprendendo ou nao), bits. Devolve o ganho. */
static float fecha(int mb, long p, int aprende) { guarda_modos(&md, mb, modo); float g = pontua(mb, aprende); guarda_mb(mb, s.pos - p); return g; }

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

/* Os modos do uso. Devolve 0; 1 se a prova falha ou o trecho bom morre; 2 se a entrada nao serve. */
int main(int c, char **v) {
    int mede = c > 8 && !strcmp(v[1], "mede"), nota = c > 9 && !strcmp(v[1], "nota"); long n; if (!mede && !nota) { fprintf(stderr, "uso: ver o topo do simbolos.c\n"); return 2; }
    dado = le(v[3], &n); nbits = 8*n; QP = atoi(v[5]); MODELO = 0; TB = getenv("FATIA_I") ? 2 : 0; NR[0] = atoi(v[6]); if (NR[0] != 3 || !prepara(v[2], v[7])) { fprintf(stderr, "referencias ou pesos fora do previsto\n"); return 2; }
    if (getenv("GUIA")) { long g; u8 *a = le(getenv("GUIA"), &g); guia_img = malloc(MLUMA*MALTO); for (int y = 0; y < MALTO; y++) memcpy(guia_img + y*MLUMA, a + mlim(y, 1079)*MLUMA, MLUMA); }
    memset(&md, 2, sizeof md); inicia(&s, atol(v[4]));
    if (getenv("ANTES")) {                          /* aprende antes com outros quadros: arquivo,bit0,qp;... */
        P s1 = s; u8 *d1 = dado; long n1 = nbits; int q1 = QP; char *l = strdup(getenv("ANTES"));
        for (char *x = strtok(l, ";"); x; x = strtok(0, ";")) { char f[400]; long b0; int q, ate = 8160; sscanf(x, "%399[^,],%ld,%d,%d", f, &b0, &q, &ate); long m; dado = le(f, &m); nbits = 8*m; QP = mqp = q; mqpc = q + 1; memset(&md, 2, sizeof md); inicia(&s, b0);
            while (s.mb < ate) { int mb = s.mb; long p = s.pos; if (!proximo()) break; fecha(mb, p, 1); } fprintf(stderr, "antes %s ate %d\n", f + strlen(f) - 9, s.mb); }
        s = s1; dado = d1; nbits = n1; QP = mqp = q1; mqpc = QP + 1; memset(&md, 2, sizeof md);
    }
    if (mede) { fx = malloc(MAXEV*sizeof *fx); FILE *fo = getenv("TIRA") ? fopen(getenv("TIRA"), "wb") : 0;
        int fim = atoi(v[8]), cau = c > 9 && !strcmp(v[9], "causal"), sor = c > 9 && !strcmp(v[9], "sorteia");
        while (s.mb < fim) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1;
            if (sor) for (int i = 0; i < nev; i++) ev[i].v = rand()/(RAND_MAX + 1.f) < (ev[i].c == 400 ? .5f : ev[i].m ? 1 - ev[i].pl : ev[i].pl);
            if (cau && mb > 2000) causal(mb);
            if (mb == (TB ? 20 : 44)*W) { memset(ganho_classe, 0, sizeof ganho_classe); memset(conta_classe, 0, sizeof conta_classe); memset(bits_classe, 0, sizeof bits_classe); }
            quer_fx = fo != 0; float g = fecha(mb, p, 1); quer_fx = 0; if (fo) fwrite(fx, sizeof fx[0], nev, fo); printf("%d %ld %.3f\n", mb, s.pos - p, g); }
        if (cau) { printf("causal %ld %ld\n", prova[0][0] + prova[1][0] + prova[2][0], prova[0][1] + prova[1][1] + prova[2][1]); return prova[0][1] + prova[1][1] + prova[2][1] > 0; }
        for (int i = 0; i < NCLASSE; i++) fprintf(stderr, "%-12s %7ld simbolos %7.0f bits, ganho %7.1f (%.1f%%)\n", CLASSE[i], conta_classe[i], bits_classe[i], ganho_classe[i], 100*ganho_classe[i]/bits_classe[i]);
        return 0;
    }
    long ne; int *e = (int *)le(v[8], &ne), *fim = e + ne/4; FILE *o = fopen(v[9], "wb"); if (!o) return 2;
    for (int mb0 = *e++; s.mb < mb0; ) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1; fecha(mb, p, 1); }
    P s0 = s; Modos md0 = md;
    while (e < fim) {
        int nt = e[0], nb = e[1], nl = e[2], *m = e + 3, *l = m + nt; for (int i = 0; i < nt; i++) dado[m[i] >> 3] ^= 128 >> (m[i] & 7);
        s = s0; md = md0; while (nb--) { int mb = s.mb; long p = s.pos; if (!proximo()) return 1; fecha(mb, p, 0); }
        P aqui = s; T t;
        for (int i = 0; i < nl; i++, l += 12) {
            for (t.n = 0; t.n < 12 && l[t.n] >= 0; t.n++) t.t[t.n] = l[t.n];
            tr = &t; s = aqui; float g[2] = { -99, -1 }; if (proximo()) { g[0] = pontua(aqui.mb, 0); g[1] = s.pos - aqui.pos; } fwrite(g, 4, 2, o); }
        tr = 0; for (int i = 0; i < nt; i++) dado[m[i] >> 3] ^= 128 >> (m[i] & 7); e = l;
    }
    return fclose(o) ? 2 : 0;
}
