/* reparador.c - conserta bits corrompidos em H.264 dentro de um MP4
 *
 * Principio de projeto: o MP4 ORIGINAL nunca e modificado. Todo conserto vira
 * uma linha num arquivo de patches (offset absoluto + bit). O MP4 reparado e
 * um artefato derivado, sempre reconstruivel.
 *
 * Compilar:
 *   gcc -O2 -o reparador.exe src/reparador.c src/juizes.c $(pkg-config --cflags --libs libavcodec libavutil)
 */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include "juizes.h"

#define MAXS 8192

typedef struct { long off; int size; int idr; } Amostra;
static Amostra ix[MAXS];
static int n_ix = 0;

static uint8_t *arq = NULL;      /* copia do MP4 em memoria, com patches */
static long arq_len = 0;

/* As partes do programa. E uma unidade de compilacao so: cada parte e colada aqui, e tudo segue `static`. Virar modulos
 * de verdade obrigaria a expor as globais que ligam cada modo ao seu worker (docs/planos/fechados/REFATORACAO.md).
 * A ordem importa: cada parte usa o que as de cima declaram. */
#include "partes/decodificador.c"   /* o log do libavcodec, o decodificador e a captura da imagem */
#include "partes/busca_1bit.c"      /* acha o byte culpado e testa um bit de cada vez, em sequencia */
#include "partes/varredura.c"       /* a enumeracao em paralelo (varre_par) e os pares de bits */
#include "partes/juiz_trinca.c"     /* o juiz de tres partes: croma, borrao, respingo e tarja */
#include "partes/trabalhadores.c"   /* a sessao do GOP e os workers dos modos de busca */
#include "partes/patches.c"         /* le e grava o patches.txt, e repinta a tarja */
#include "partes/modos_reparo.c"    /* modos que procuram e gravam conserto: repair, verify, idr, unico e outros */
#include "partes/modos_busca.c"     /* modos de varredura: corta, avanco, varrek, cresce e campo */
#include "partes/modos_medida.c"    /* modos que medem o filme: mapa, panorama, cortes, serie, trinca e outros */
#include "partes/borda.c"           /* o modo borda: juiz de borda, de ritmo e do acaso */
#include "partes/modos_saida.c"     /* modos que gravam quadro ou relatorio: dumpyuv, dump e report */

/* Le o MP4 e o indice, aplica os patches em memoria, interpreta as variaveis de
 * ambiente e despacha para o modo pedido.
 *
 *   argc, argv  <mp4> <index.txt> <patches.txt> <modo> [args do modo]
 *
 * Devolve: 0 no sucesso, 1 em erro de uso ou de abertura. O modo em si e uma
 * entrada da tabela MODOS, que valida o argc ANTES de chamar -- nome
 * desconhecido lista os modos em vez de rodar um relatorio em silencio.
 *
 * O MP4 NUNCA e reaberto para escrita: os patches sao aplicados por XOR sobre a
 * copia em memoria, e so o `repair` escreve, no patches.txt. */
int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr,
          "uso: %s <mp4> <index.txt> <patches.txt> [modo] [args]\n"
          "  modos:\n"
          "    repair <ini> <fim> [janela]   conserta os frames do intervalo\n"
          "    verify                        revalida cada patch, um a um\n"
          "    report                        estado de cada frame\n"
          "    idr [j1] [j2] [max]           diagnostica IDRs quebrados (nao grava):\n"
          "                                  1 bit no corte, 1 bit no inicio, 2 bits\n", argv[0]);
        return 1;
    }
    /* Sem buffer: corridas duram dezenas de minutos e a saida vai para arquivo,
     * onde stdout bufferiza em blocos. Sem isto o progresso so aparece no fim e
     * nao da para acompanhar nem estimar quanto falta. */
    setvbuf(stdout, NULL, _IONBF, 0);

    const char *f_mp4 = argv[1], *f_ix = argv[2], *f_pt = argv[3];
    arq_patches = f_pt;   /* o modo `repair` grava nele, e vira funcao propria */
    const char *modo = argc > 4 ? argv[4] : "report";

    FILE *f = fopen(f_mp4, "rb");
    fseek(f, 0, SEEK_END); arq_len = ftell(f); fseek(f, 0, SEEK_SET);
    arq = malloc(arq_len);
    if (fread(arq, 1, arq_len, f) != (size_t)arq_len) { perror("read"); return 1; }
    fclose(f);

    f = fopen(f_ix, "r");
    int i; long off; int size, idr;
    while (fscanf(f, "%d %ld %d %d", &i, &off, &size, &idr) == 4) {
        ix[n_ix].off = off; ix[n_ix].size = size; ix[n_ix].idr = idr; n_ix++;
    }
    fclose(f);
    fprintf(stderr, "[+] %d amostras no indice, %ld bytes de arquivo\n", n_ix, arq_len);

    monta_avcc(getenv("SPS") ? getenv("SPS")
               : "674d4029965200f0044fcb29010101400000fa40003a9821",
               getenv("PPS") ? getenv("PPS") : "68eb7352");
    av_log_set_callback(meu_log);
    if (getenv("VISUAL")) exigir_imagem = atoi(getenv("VISUAL"));
    if (getenv("ERROS_BASE")) erros_base = atoi(getenv("ERROS_BASE"));
    if (getenv("PISO_TARJA")) piso_tarja = atoi(getenv("PISO_TARJA"));
    if (getenv("PISO_TOPO")) piso_topo = atoi(getenv("PISO_TOPO"));
    if (getenv("PISO_BASE")) piso_base = atoi(getenv("PISO_BASE"));
    if (getenv("CONSUMO")) consumo_t = atoi(getenv("CONSUMO"));
    if (getenv("IGUAIS")) iguais = atoi(getenv("IGUAIS"));
    if (getenv("PERMITE_PROIBIDA")) permite_proibida = atoi(getenv("PERMITE_PROIBIDA"));
    if (getenv("PISO_CROMA")) { piso_croma = atoi(getenv("PISO_CROMA")); if (piso_croma) guardar_croma = 1; }
    if (getenv("TOL_COPIA")) juizes_tolerancia(atoi(getenv("TOL_COPIA")));
    if (getenv("TETO_RESPINGO")) teto_respingo = atoi(getenv("TETO_RESPINGO"));
    if (getenv("JANELA_RESP")) janela_resp = atoi(getenv("JANELA_RESP"));
    if (getenv("CROMA_FAIXA")) croma_faixa = atoi(getenv("CROMA_FAIXA"));
    if (getenv("INTACTO_ATE")) intacto_ate = atoi(getenv("INTACTO_ATE"));
    if (getenv("SEM_CROMA")) sem_croma = atoi(getenv("SEM_CROMA"));
    if (getenv("TARJA_DESCE")) tarja_desce = atoi(getenv("TARJA_DESCE"));
    if (getenv("PONTUA_CONSUMO")) pontua_consumo = atoi(getenv("PONTUA_CONSUMO"));
    if (getenv("CORTE_ALVO")) corte_alvo = atoi(getenv("CORTE_ALVO"));
    if (getenv("PISO_TRINCA")) { piso_trinca = atoi(getenv("PISO_TRINCA")); if (piso_trinca) guardar_croma = 1; }
    if (getenv("TRACO")) { traco = atoi(getenv("TRACO")); if (traco) av_log_set_level(AV_LOG_DEBUG); }
    if (getenv("FOLGA")) folga_lookahead = atoi(getenv("FOLGA"));
    if (getenv("ACEITA_OCULTO")) aceita_oculto = atoi(getenv("ACEITA_OCULTO"));
    fprintf(stderr, "[+] criterio: sintatico%s\n",
            exigir_imagem ? " + imagem (propagacao)" : " apenas (VISUAL=0)");
    carrega_patches(f_pt);


/* Tabela de modos. Substitui a cadeia de 24 else-if, e traz duas coisas
 * que a cadeia nao tinha: o argc minimo de cada modo, validado ANTES de
 * despachar, e o texto de uso ao lado da implementacao.
 *
 * A cadeia antiga terminava num else SEM comparacao, que era o modo
 * `report`. Erro de digitacao no nome rodava um relatorio do filme inteiro
 * em silencio -- 3.445 decodificacoes -- em vez de dizer "modo
 * desconhecido". Ver docs/planos/fechados/REFATORACAO.md, secao 3. */
typedef struct { const char *nome; int min_args; const char *uso;
                 int (*executa)(int, char **); } Modo;
static const Modo MODOS[] = {
    { "repair", 7, "<ini> <fim> [janela]", modo_repair },
    { "verify", 5, "", modo_verify },
    { "idr", 5, "[j1] [j2] [max]", modo_idr },
    { "unico", 5, "[jc] [ji] [max]", modo_unico },
    { "oraculo", 5, "[n_amostras] [n_flips]", modo_oraculo },
    { "vizinho", 7, "<alvo> <ref> [janela] [passos]", modo_vizinho },
    { "recupera", 6, "<alvo> [janela] [passos]", modo_recupera },
    { "ranking", 5, "", modo_ranking },
    { "varre2", 6, "<alvo> [saida]", modo_varre2 },
    { "corta", 6, "<alvo> [ini] [fim] [passo]", modo_corta },
    { "avanco", 7, "<alvo> <k> [ini] [fim] [saida]", modo_avanco },
    { "varrek", 7, "<alvo> <k> [ini] [fim] [saida]", modo_varrek },
    { "cresce", 6, "<alvo> [ini] [fim] [saida]", modo_cresce },
    { "campo", 7, "<alvo> <lista> [referencia.pgm]", modo_campo },
    { "mapa", 5, "", modo_mapa },
    { "panorama", 5, "", modo_panorama },
    { "cortes", 5, "[folga]", modo_cortes },
    { "corte", 6, "<alvo>", modo_corte },
    { "varre1", 6, "<alvo> [saida] [jini] [jfim]", modo_varre1 },
    { "testa", 6, "<lista>", modo_testa },
    { "serie", 9, "<ini> <fim> <saida.yuv> <mapa.txt>", modo_serie },
    { "trinca", 7, "<alvo> <lista>", modo_trinca },
    { "borda", 7, "<alvo> <lista> [saida]", modo_borda },
    { "dumpyuv", 7, "<alvo> <saida.yuv>", modo_dumpyuv },
    { "dump", 7, "<alvo> <saida.pgm>", modo_dump },
    { "report", 5, "", modo_report },
};
static const int N_MODOS = sizeof MODOS / sizeof MODOS[0];

    const Modo *m = NULL;
    for (int k = 0; k < N_MODOS; k++)
        if (!strcmp(modo, MODOS[k].nome)) { m = &MODOS[k]; break; }
    if (!m) {
        fprintf(stderr, "modo desconhecido: %s\n\nmodos:\n", modo);
        for (int k = 0; k < N_MODOS; k++)
            fprintf(stderr, "  %-10s %s\n", MODOS[k].nome, MODOS[k].uso);
        return 1;
    }
    /* O prefixo sintetico preserva onde o alvo para, nao a imagem dele. */
    if (getenv("PREFIXO") && !strcmp(m->nome, "borda")) {
        /* No `borda`, so nos cortes do ritmo: a borda continua na imagem real. */
        int n = carrega_prefixo(getenv("PREFIXO"));
        if (n < 0) { fprintf(stderr, "PREFIXO: nao li %s\n", getenv("PREFIXO")); return 1; }
        prefixo_ritmo = 1;
        fprintf(stderr, "[+] prefixo sintetico nos cortes do ritmo: %d quadros de %s\n", n, getenv("PREFIXO"));
    } else if (getenv("PREFIXO")) {
        if (strcmp(m->nome, "avanco") && strcmp(m->nome, "corta")) {
            fprintf(stderr, "PREFIXO so vale nos modos avanco, corta e borda (nos cortes do ritmo)\n");
            return 1;
        }
        if (piso_tarja || piso_topo || piso_base || piso_croma || piso_trinca
            || intacto_ate || tarja_desce) {
            fprintf(stderr, "PREFIXO nao combina com piso de imagem\n");
            return 1;
        }
        int n = carrega_prefixo(getenv("PREFIXO"));
        if (n < 0) { fprintf(stderr, "PREFIXO: nao li %s\n", getenv("PREFIXO")); return 1; }
        prefixo_ligado = 1;
        fprintf(stderr, "[+] prefixo sintetico: %d quadros de %s\n", n, getenv("PREFIXO"));
    }
    if (argc < m->min_args) {
        fprintf(stderr, "uso: %s <mp4> <index.txt> <patches.txt> %s %s\n",
                argv[0], m->nome, m->uso);
        return 1;
    }
    return m->executa(argc, argv);
}
