/* aac_tamanhos.c -- o tamanho de cada pacote de audio, lido do proprio audio.
 *
 * A tabela de tamanhos do audio (stsz) caiu num bloco danificado do moov: 3.770 das 5.390
 * entradas. Sem o tamanho certo o pacote e cortado no lugar errado, e som intacto se perde. Mas
 * o AAC diz sozinho onde cada pacote acaba: o menor corte que ainda decodifica e o tamanho dele.
 *
 * Em cada chunk (inicio e fim vem do stco, que esta intacto) escolhe-se a sequencia de tamanhos de
 * menor custo que soma exatamente o espaco do chunk, por programacao dinamica, juntando:
 *   - o AAC acabar ali (PREMIO), e a falta disso em bytes limpos (FALTA);
 *   - os bits que diferem da tabela do arquivo (caro na parte limpa dela, barato na ruim);
 *   - a distancia do tamanho tipico.
 *
 * Uso (da raiz), ~3 s:
 *   gcc -O2 -fopenmp -o $SB/aac_tamanhos.exe tools/arquivo/aac_tamanhos.c \
 *       $(pkg-config --cflags --libs libavcodec libavutil)
 *   $SB/aac_tamanhos.exe "$MP4" > data/medidas/audio_tamanhos.txt
 *   $SB/aac_tamanhos.exe "$MP4" controle     estraga a parte limpa da tabela como a ruim (3,5% dos
 *                                            bits) e conta quantos tamanhos volta a acertar
 *
 * Saida: uma linha por pacote, `chunk tamanho prova`. prova: 2 = o AAC acaba ali e os bytes estao
 * fora de bloco ruim; 1 = o AAC acaba ali, em bloco ruim; 0 = estimado pela tabela e pela soma.
 * Le o MP4 cru: o patches.txt nao toca no audio nem no moov. So le, nunca escreve nele.
 */
#include <libavcodec/avcodec.h>
#include <math.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CHUNKS = 345, PACOTES = 5390, SMIN = 700, SMAX = 1000 };
#define STSZ 38168L                        /* 1a entrada do stsz do audio */
#define STCO_A 59744L                      /* 1a entrada do stco do audio */
#define STCO_V 18529L                      /* idem, do video: cada chunk de audio acaba no de video */
#define COMECO 0x21                        /* 1o byte dos 1.129 pacotes conferidos na parte limpa */
#define TIPICO 846.4                       /* media da parte limpa da tabela */
#define PREMIO 7.0                         /* o AAC acabar por acaso num tamanho dado: < 1 em mil */
#define FALTA 12.0                         /* pacote em bytes limpos que nao decodifica */
#define BIT_RUIM 3.3                       /* -log da chance de um bit trocado, com 3,5% */
#define BIT_LIMPO 12.0

static unsigned char *d;
static long n;
static unsigned tab[PACOTES];
static char tab_ruim[PACOTES];

static unsigned u32(long o) { return (unsigned)d[o] << 24 | d[o+1] << 16 | d[o+2] << 8 | d[o+3]; }

/* Quantos bytes de [a, b) caem em bloco ruim. Copia do mapa de tools/medidas/blocos_ruins.py. */
static long ruins(long a, long b) {
    static const long R[3][4] = {{0, 75501568, 36864, 16384}, {77463552, 81641472, 4096, 32768}, {81641472, 111230976, 4096, 16384}};
    long t = 0;
    for (int i = 0; i < 3; i++) {
        long x = a > R[i][0] ? a : R[i][0], y = b < R[i][1] ? b : R[i][1];
        for (long k = R[i][2] - 49152 + (x < y ? x / 49152 * 49152 : 0); x < y && k < y; k += 49152) {
            long u = x > k ? x : k, v = y < k + R[i][3] ? y : k + R[i][3];
            if (u < v) t += v - u;
        }
    }
    return t;
}

/* Um decodificador AAC-LC 48 kHz estereo (a configuracao do esds: 11 90) que nao tolera erro. */
static AVCodecContext *abre(void) {
    AVCodecContext *c = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_AAC));
    c->extradata = av_mallocz(2 + AV_INPUT_BUFFER_PADDING_SIZE);
    c->extradata[0] = 0x11; c->extradata[1] = 0x90; c->extradata_size = 2;
    c->thread_count = 1; c->err_recognition = AV_EF_EXPLODE;
    if (avcodec_open2(c, c->codec, NULL) < 0) { fprintf(stderr, "[!] AAC nao abre\n"); exit(1); }
    return c;
}

/* 1 se os L bytes em p decodificam como um pacote inteiro (1.024 amostras), sem o anterior. */
static int le(AVCodecContext *c, AVFrame *f, AVPacket *k, long p, int L) {
    if (av_new_packet(k, L) < 0) exit(1);
    memcpy(k->data, d + p, L);
    avcodec_flush_buffers(c);
    int r = avcodec_send_packet(c, k);
    if (r >= 0) r = avcodec_receive_frame(c, f);
    int ok = r >= 0 && f->nb_samples == 1024;
    av_frame_unref(f); av_packet_unref(k);
    return ok;
}

/* L[x] = tamanho do pacote que comeca no byte x do chunk (o menor corte que decodifica), 0 se nada.
 * So tenta onde ha COMECO, e com um decodificador novo a cada posicao: decodificar lixo com um so
 * deixava nele um estado que o flush nao limpa, e dali em diante os pacotes bons eram recusados. */
static void mede(AVFrame *f, AVPacket *k, long ini, int T, short *L) {
    for (int x = 0; x < T; x++) {
        int hi = T - x < SMAX + 1 ? T - x : SMAX + 1, lo = 0;
        L[x] = 0;
        if (hi < SMIN || d[ini + x] != COMECO) continue;
        AVCodecContext *c = abre();
        if (le(c, f, k, ini + x, hi)) {
            while (hi - lo > 1) { int m = (hi + lo) / 2; if (le(c, f, k, ini + x, m)) hi = m; else lo = m; }
            L[x] = hi;
        }
        avcodec_free_context(&c);
    }
}

/* Os np tamanhos do chunk em t[], pela sequencia de menor custo que soma T. Devolve 0 se nao ha. */
static int escolhe(long ini, int T, const short *L, const unsigned *raw, const char *ruim, int np, int *t) {
    double *C = malloc((np + 1) * (T + 1) * sizeof *C);
    short *de = calloc((np + 1) * (T + 1), sizeof *de);
    long *ac = malloc((T + 1) * sizeof *ac);       /* bytes ruins acumulados */
    ac[0] = 0;
    for (int x = 0; x < T; x++) ac[x+1] = ac[x] + ruins(ini + x, ini + x + 1);
    for (int i = 0; i < (np + 1) * (T + 1); i++) C[i] = 1e18;
    C[0] = 0;
    for (int j = 0; j < np; j++) {
        double *a = C + j * (T + 1), *b = a + T + 1, custo[SMAX + 1];
        for (int s = SMIN; s <= SMAX; s++)
            custo[s] = __builtin_popcount(s ^ raw[j]) * (ruim[j] ? BIT_RUIM : BIT_LIMPO) + fabs(s - TIPICO) / 8;
        for (int x = 0; x < T; x++) if (a[x] < 1e17)
            for (int s = SMIN; s <= SMAX && x + s <= T; s++) {
                double v = a[x] + custo[s] + (L[x] == s ? -PREMIO : ac[x+s] == ac[x] ? FALTA : 0);
                if (v < b[x+s]) { b[x+s] = v; de[(j + 1) * (T + 1) + x + s] = s; }
            }
    }
    int ok = C[np * (T + 1) + T] < 1e17;
    for (int j = np, x = T; ok && j > 0; j--) { t[j-1] = de[j * (T + 1) + x]; x -= t[j-1]; }
    free(C); free(de); free(ac);
    return ok;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: aac_tamanhos <mp4> [controle]\n"); return 2; }
    int controle = argc > 2 && !strcmp(argv[2], "controle");
    av_log_set_level(AV_LOG_QUIET);
    _setmode(_fileno(stdout), _O_BINARY);        /* a lista e versionada: LF, nao CRLF */
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); d = malloc(n);
    if (fread(d, 1, n, f) != (size_t)n) return 1;
    fclose(f);

    static unsigned certo[PACOTES];
    unsigned long long sorte = 20261223;
    for (int i = 0; i < PACOTES; i++) {
        certo[i] = tab[i] = u32(STSZ + 4L * i);
        tab_ruim[i] = ruins(STSZ + 4L * i, STSZ + 4L * i + 4) > 0;
        if (controle && !tab_ruim[i])
            for (int b = 0; b < 32; b++) {
                sorte = sorte * 6364136223846793005ULL + 1442695040888963407ULL;
                if ((sorte >> 33) % 1000 < 35) tab[i] ^= 1u << b;
            }
    }
    long ini[CHUNKS]; int T[CHUNKS], np[CHUNKS], k0[CHUNKS + 1];
    k0[0] = 0;
    for (int i = 0; i < CHUNKS; i++) {
        ini[i] = u32(STCO_A + 4L * i);
        T[i] = (i + 1 < CHUNKS ? (long)u32(STCO_V + 4L * (i + 1)) : n) - ini[i];
        np[i] = (int)lround(T[i] / TIPICO); k0[i+1] = k0[i] + np[i];
    }
    if (k0[CHUNKS] != PACOTES) { fprintf(stderr, "[!] %d pacotes, esperava %d\n", k0[CHUNKS], PACOTES); return 1; }

    static int tam[PACOTES], prova[PACOTES];
    int falhas = 0;
    #pragma omp parallel reduction(+:falhas)
    {
        AVFrame *fr = av_frame_alloc(); AVPacket *k = av_packet_alloc();
        #pragma omp for schedule(dynamic)
        for (int i = 0; i < CHUNKS; i++) {
            const char *rr = tab_ruim + k0[i];
            char todos[64]; memset(todos, 1, sizeof todos);
            if (controle) { if (rr[0] || rr[np[i]-1]) continue; rr = todos; }
            short *L = malloc((T[i] + 1) * sizeof *L);
            mede(fr, k, ini[i], T[i], L);
            if (!escolhe(ini[i], T[i], L, tab + k0[i], rr, np[i], tam + k0[i])) falhas++;
            for (int j = 0, x = 0; j < np[i]; x += tam[k0[i] + j++])
                prova[k0[i]+j] = L[x] != tam[k0[i]+j] ? 0 : ruins(ini[i] + x, ini[i] + x + tam[k0[i]+j]) ? 1 : 2;
            free(L);
        }
        av_frame_free(&fr); av_packet_free(&k);
    }
    if (falhas) { fprintf(stderr, "[!] %d chunks sem sequencia que feche\n", falhas); return 1; }

    int q[3] = {0}, bom[3] = {0};
    if (!controle) printf("# O tamanho de cada pacote de audio, lido do proprio AAC (tools/arquivo/aac_tamanhos.c).\n"
                          "# chunk tamanho prova -- 2: o AAC acaba ali, em bytes limpos; 1: idem, em bloco ruim; 0: estimado.\n");
    for (int i = 0; i < CHUNKS; i++) for (int j = k0[i]; j < k0[i+1]; j++) {
        if (controle && !tam[j]) continue;
        q[prova[j]]++; bom[prova[j]] += (unsigned)tam[j] == certo[j];
        if (!controle) printf("%d %d %d\n", i, tam[j], prova[j]);
    }
    if (controle) printf("tamanhos certos com a tabela estragada: prova 2: %d de %d | prova 1: %d de %d | estimados: %d de %d\n", bom[2], q[2], bom[1], q[1], bom[0], q[0]);
    else fprintf(stderr, "[+] %d pacotes: %d lidos em bytes limpos, %d lidos em bloco ruim, %d estimados\n", PACOTES, q[2], q[1], q[0]);
    return 0;
}
