/* patches.c -- parte do reparador.c: le e grava o patches.txt, e repinta a tarja.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- patches ---- */
typedef struct { long off; int bit; } Patch;
static Patch patches[200000];
/* Nome do arquivo de patches. Existe porque o modo `repair` grava nele e os
 * blocos de modo viraram funcoes proprias, sem acesso ao argv do main. */
static const char *arq_patches = NULL;
static int n_patch = 0;

/* Le o patches.txt e aplica cada linha ao buffer do MP4 em memoria, por XOR.
 * O arquivo em disco nunca e tocado.
 *
 *   fn  caminho do patches.txt
 *
 * Nao devolve nada; preenche o vetor global `patches` e `n_patch`. Arquivo
 * ausente e silencioso, o que e proposital: varredura em MP4 cru tem que rodar.
 *
 * ATENCAO: toda medida sobre bytes tem que sair DESTE buffer, nunca do arquivo
 * lido direto. Script que abre o MP4 por fora enxerga dano ja consertado -- ver
 * armadilha 49, que custou uma sessao. */
static void carrega_patches(const char *fn) {
    FILE *f = fopen(fn, "r");
    if (!f) return;
    long o; int b;
    while (fscanf(f, "%ld %d", &o, &b) == 2) {
        patches[n_patch].off = o; patches[n_patch].bit = b; n_patch++;
        arq[o] ^= (1 << b);
    }
    fclose(f);
    fprintf(stderr, "[+] %d patches carregados de %s\n", n_patch, fn);
}
/* Acrescenta uma linha ao patches.txt. E a UNICA funcao do programa que
 * escreve numa fonte de verdade, e por isso abre em modo "ab": nunca reescreve
 * o arquivo, so acrescenta.
 *
 *   fn    caminho do patches.txt, vindo do argv via `arq_patches`
 *   off   deslocamento absoluto no MP4, em bytes
 *   bit   qual bit do byte inverter, de 0 a 7
 *
 * Nao devolve nada e nao confere nada: quem chama ja decidiu que o patch passa
 * no criterio. Linha repetida se CANCELA -- XOR duas vezes e identidade -- e
 * isso e usado de proposito para desfazer reparo aceito por engano. */
static void grava_patch(const char *fn, long off, int bit) {
    FILE *f = fopen(fn, "ab");   /* binario: mantem LF tambem no Windows */
    fprintf(f, "%ld %d\n", off, bit);
    fclose(f);
}

/* A tarja inferior vale exatamente 16 com desvio zero em todo quadro genuino
 * (ver CRITERIOS.md). E gabarito conhecido a priori: quadro borrado ou listrado
 * nao produz isso por acaso -- os candidatos reprovados deram de 138 a 221.
 * Serve para aceitar na remontagem quadros cuja IMAGEM esta certa mas que nao
 * passam no criterio rigoroso, que e o caso dos dois fades do filme. */
/* Repintura da tarja, por LISTA EXPLICITA de frames.
 *
 * O frame 11 produz a imagem certa -- campo 43, o valor que a rampa do fade
 * preve -- e tem as duas tarjas em 15,000 com desvio zero. A causa esta na
 * predicao ponderada: os macroblocos da tarja decodificam como inter em vez de
 * intra, e 16 * 40/32 - 5 da exatamente 15. Nao ha conserto de bitstream (sete
 * vias fechadas), mas o valor certo da tarja e conhecido a priori.
 *
 * A lista e explicita de proposito. Um criterio generico do tipo "tarja
 * uniforme mas fora de 16" pegaria 761 frames, dos quais 736 tem tarja 128 --
 * o cinza de ocultacao. Repintar aqueles seria maquiar lixo. So entra quadro
 * cuja IMAGEM foi verificada contra gabarito.
 *
 *   t  indice do quadro
 *
 * Devolve: 1 se o quadro esta na lista de REPINTA, 0 caso contrario. Repintar e
 * OCULTACAO, nao reparo: melhora o que se ve e nao afirma nada sobre os bits.
 */
static int repinta_tarja(int t) {
    const char *l = getenv("REPINTA");
    if (!l) return 0;
    char buf[256]; snprintf(buf, sizeof buf, ",%s,", l);
    char alvo[16]; snprintf(alvo, sizeof alvo, ",%d,", t);
    return strstr(buf, alvo) != NULL;
}
