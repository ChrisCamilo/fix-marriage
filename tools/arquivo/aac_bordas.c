/* aac_bordas.c -- o som que resta nos pacotes de audio cortados pela entrada de um bloco ruim.
 *
 * Quando o dano comeca no meio do pacote, os bytes de antes estao limpos, e o AAC guarda neles
 * primeiro o canal 1 (quase sempre a soma dos dois, M/S), dos graves para os agudos. A ferramenta
 * fica com esse comeco e completa o pacote ate ele fechar: zeros (que o Huffman le como silencio
 * nas faixas que faltam), um canal 2 vazio se ele nao chegou, e o END.
 *
 * O comeco e dado do arquivo; o que falta sai mudo ou quase. E reconstrucao, nao reparo.
 *
 * Uso (da raiz), segundos:
 *   gcc -O2 -fopenmp -o $SB/aac_bordas.exe tools/arquivo/aac_bordas.c \
 *       $(pkg-config --cflags --libs libavcodec libavutil) -lm
 *   $SB/aac_bordas.exe "$MP4" > data/medidas/audio_bordas.txt
 *   $SB/aac_bordas.exe "$MP4" controle     corta pacotes bons nos mesmos lugares e mede o ruido
 *                                          contra o pacote inteiro, ao lado do silencio de hoje
 *
 * Saida: uma linha por pacote aproveitado, `pacote bits zeros cauda`: os primeiros `bits` do pacote,
 * depois `zeros` bits 0, depois a cauda escrita em bits. Le data/medidas/audio_tamanhos.txt.
 */
#define main main_tamanhos
#include "aac_tamanhos.c"
#undef main

typedef struct { unsigned char b[1700]; int n; } Bits;         /* pacote em montagem: n bits em b */
typedef struct { int bits, zeros; char cauda[200]; } Corte;    /* bits = 0: nao deu */

static long pos[PACOTES];
static int tam_[PACOTES], prova_[PACOTES];

static void poe(Bits *w, const char *s) { for (; *s; s++, w->n++) if (*s == '1') w->b[w->n/8] |= 128 >> w->n%8; }

static unsigned pega(const unsigned char *b, int o, int k) {
    unsigned v = 0;
    for (; k--; o++) v = v*2 + (b[o/8] >> (7 - o%8) & 1);
    return v;
}

/* Decodifica b depois de a (que pode ser NULL). 1 se os dois abrem; o som de b, dois canais, em o. */
static int toca(const unsigned char *a, int na, const unsigned char *b, int nb, float *o) {
    AVCodecContext *c = abre(); AVFrame *f = av_frame_alloc(); AVPacket *k = av_packet_alloc();
    int ok = 1;
    for (int i = a ? 0 : 1; i < 2 && ok; i++) {
        if (av_new_packet(k, i ? nb : na) < 0) exit(1);
        memcpy(k->data, i ? b : a, i ? nb : na);
        ok = avcodec_send_packet(c, k) >= 0 && avcodec_receive_frame(c, f) >= 0 && f->nb_samples == 1024 && f->ch_layout.nb_channels == 2;
        av_packet_unref(k);
    }
    if (ok && o) for (int h = 0; h < 2; h++) memcpy(o + h*1024, f->data[h], 4096);
    av_frame_free(&f); av_packet_free(&k); avcodec_free_context(&c);
    return ok;
}

/* O pacote que o corte descreve, a partir dos bytes g. */
static void monta(const unsigned char *g, const Corte *t, Bits *w) {
    memset(w, 0, sizeof *w);
    memcpy(w->b, g, (t->bits + 7)/8);
    if (t->bits%8) w->b[t->bits/8] &= 0xFF << (8 - t->bits%8);
    w->n = t->bits + t->zeros; poe(w, t->cauda);
}

/* 1 se o pacote assim completado decodifica e cabe em `cabe` bits, o espaco dele no arquivo. */
static int fecha(const unsigned char *g, int cabe, Corte *t, int bits, int zeros, const char *cauda) {
    Bits w; t->bits = bits; t->zeros = zeros; strcpy(t->cauda, cauda);
    if (bits + zeros + (int)strlen(cauda) > cabe) { t->bits = 0; return 0; }
    monta(g, t, &w);
    if (toca(NULL, 0, w.b, (w.n + 7)/8, NULL)) return 1;
    t->bits = 0; return 0;
}

/* O maior aproveitamento dos primeiros `limpos` bits de g. Tenta, nesta ordem: o som todo ja estava
 * antes do dano (so o enchimento se perdeu); o canal 2 comecou; so o canal 1, com um canal 2 vazio. */
static int aproveita(const unsigned char *g, int cabe, int limpos, Corte *t) {
    t->bits = 0;
    if (limpos < 200 || !pega(g, 7, 1)) return 0;              /* so o par com janela comum */
    int curta = pega(g, 9, 2) == 2, faixas = curta ? pega(g, 12, 4) : pega(g, 12, 6), junta = pega(g, 16, 7), grupos = 1;
    char vazio[200]; int o = sprintf(vazio, "00111100");       /* global_gain 60 */
    if (curta) for (int i = 0; i < 7; i++) grupos += !(junta >> i & 1);
    for (int i = 0; i < grupos && faixas; i++) {               /* uma secao sem som por grupo */
        int resto = faixas, esc = curta ? 7 : 31, nb = curta ? 3 : 5;
        o += sprintf(vazio + o, "0000");
        for (;;) { int v = resto < esc ? resto : esc; for (int q = nb; q--;) vazio[o++] = '0' + (v >> q & 1); resto -= v; if (v < esc) break; }
    }
    sprintf(vazio + o, "000111");                              /* sem pulse, TNS, gain; END */
    for (int b = limpos - 3; b > limpos - 1700 && b > 400; b--) if (pega(g, b, 3) >= 6 && fecha(g, cabe, t, b, 0, "111")) return 1;
    for (int b = limpos; b >= 200 && b > limpos - 2400; b -= 8) {
        for (int z = b == limpos ? 0 : 1100; z < 1100; z++) if (fecha(g, cabe, t, b, z, "111")) return 2;
        for (int z = 0; z < (b == limpos ? 1100 : 8); z++) if (fecha(g, cabe, t, b, z, vazio)) return 3;
    }
    return 0;
}

static int ordem(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: aac_bordas <mp4> [controle]\n"); return 2; }
    int controle = argc > 2 && !strcmp(argv[2], "controle");
    av_log_set_level(AV_LOG_QUIET); _setmode(_fileno(stdout), _O_BINARY);
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); d = malloc(n);
    if (fread(d, 1, n, f) != (size_t)n) return 1;
    fclose(f);
    f = fopen("data/medidas/audio_tamanhos.txt", "r");
    if (!f) { perror("data/medidas/audio_tamanhos.txt"); return 1; }
    char l[200]; int k = 0, ch = -1, c; long x = 0;
    while (fgets(l, sizeof l, f)) if (l[0] != '#' && k < PACOTES && sscanf(l, "%d %d %d", &c, &tam_[k], &prova_[k]) == 3) {
        if (c != ch) { ch = c; x = u32(STCO_A + 4L*c); }
        pos[k++] = x; x += tam_[k-1];
    }
    fclose(f);
    if (k != PACOTES) { fprintf(stderr, "[!] lista de tamanhos incompleta\n"); return 1; }

    int alvo[400], limpo[400], na = 0;
    for (int i = 1; i < PACOTES && na < 400; i++) if (!prova_[i] && prova_[i-1]) {
        int b = 0; while (b < tam_[i] && !ruins(pos[i] + b, pos[i] + b + 1)) b++;
        if (b && b < tam_[i]) { alvo[na] = i; limpo[na++] = b; }
    }
    static Corte t[400]; static int tipo[400];
    if (!controle) {
        #pragma omp parallel for schedule(dynamic)
        for (int i = 0; i < na; i++) tipo[i] = aproveita(d + pos[alvo[i]], tam_[alvo[i]]*8, limpo[i]*8, &t[i]);
        int q[4] = {0};
        printf("# O comeco limpo dos pacotes de audio cortados pelo dano (tools/arquivo/aac_bordas.c).\n# pacote bits zeros cauda -- os primeiros bits do pacote, zeros, e a cauda em bits.\n");
        for (int i = 0; i < na; i++) { q[tipo[i]]++; if (tipo[i]) printf("%d %d %d %s\n", alvo[i], t[i].bits, t[i].zeros, t[i].cauda); }
        fprintf(stderr, "[+] %d pacotes de borda: %d inteiros, %d com parte do canal 2, %d so com o canal 1, %d sem aproveitamento\n", na, q[1], q[2], q[3], q[0]);
        return 0;
    }
    /* controle: cada corte real aplicado a 6 pacotes bons espalhados */
    static const unsigned char SIL[8] = {0x21, 0x10, 0x04, 0x60, 0x8c, 0x1c};
    static double A[2400], S[2400]; int m = 0, pior = 0, q[4] = {0};
    #pragma omp parallel for schedule(dynamic)
    for (int i = 0; i < na*6; i++) {
        int p = 60 + (int)((i*2654435761u) % (PACOTES - 100));
        while (prova_[p] != 2 || prova_[p-1] != 2) p++;
        float o[2048], s[2048], e[2048]; const unsigned char *a = d + pos[p-1], *g = d + pos[p]; Corte r; Bits w;
        if (p > PACOTES - 20 || !toca(a, tam_[p-1], g, tam_[p], o) || !toca(a, tam_[p-1], SIL, 8, s)) continue;
        int tp = aproveita(g, tam_[p]*8, limpo[i/6]*8, &r); double en = 1e-9, zs = 1e-9, ze = 1e-9;
        if (!tp) memcpy(e, s, sizeof e);
        else { monta(g, &r, &w); if (!toca(a, tam_[p-1], w.b, (w.n + 7)/8, e)) continue; }
        for (int j = 0; j < 2048; j++) { en += o[j]*o[j]; zs += (o[j]-s[j])*(o[j]-s[j]); ze += (o[j]-e[j])*(o[j]-e[j]); }
        #pragma omp critical
        { S[m] = 10*log10(en/zs); A[m] = 10*log10(en/ze); pior += tp && A[m] < S[m] - 0.5; m++; q[tp]++; }
    }
    qsort(A, m, sizeof *A, ordem); qsort(S, m, sizeof *S, ordem);
    printf("controle: %d cortes; inteiro %d, canal 2 parcial %d, so canal 1 %d, nada %d\nsinal/ruido em dB, mediana (pior decimo): com silencio %.1f (%.1f), aproveitado %.1f (%.1f); pioraram %d\n",
           m, q[1], q[2], q[3], q[0], S[m/2], S[m/10], A[m/2], A[m/10], pior);
    return 0;
}
