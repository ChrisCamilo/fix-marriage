/* testes_juizes.c -- testa a camada de medidas com quadros SINTETICOS.
 *
 * O ponto: aqui a resposta e conhecida por construcao. Monta-se um quadro com
 * borrao de N linhas a partir da linha L e pergunta-se a medida onde o borrao
 * comeca -- se ela responder outra coisa, o defeito e dela, nao do arquivo.
 *
 * Isso nao existia, e a falta custou caro: as armadilhas 40 a 43 sao todas da
 * forma "a medida mede outra coisa", e cada uma so apareceu depois de horas
 * decodificando quadro real e olhando. O caso da armadilha 40 esta abaixo e
 * responde em milissegundos.
 *
 *   gcc -O2 -o testes.exe src/testes/testes_juizes.c src/juizes.c -lm && ./testes.exe
 */
#include "juizes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define W 1920
#define H 1080

static int falhas = 0;

static void confere(const char *nome, long obtido, long esperado) {
    if (obtido == esperado) { printf("  ok    %-46s %ld\n", nome, obtido); return; }
    printf("  FALHA %-46s obtido %ld, esperado %ld\n", nome, obtido, esperado);
    falhas++;
}

/* Quadro de teste: imagem com textura ate `ate`, depois borrao.
 *
 *   Y       destino, W*H bytes
 *   ate     linha onde a imagem acaba e o borrao comeca
 *   deriva  quanto cada linha do borrao se afasta da anterior. 0 e copia byte a
 *           byte; 1 e o borrao que DERIVA, que foi o que quebrou a medida. */
static void monta(uint8_t *Y, int ate, int deriva) {
    for (int y = 0; y < ate; y++)
        for (int x = 0; x < W; x++)
            Y[(size_t)y * W + x] = (uint8_t)(40 + ((x * 7 + y * 13) % 60));
    for (int y = ate; y < H; y++)
        for (int x = 0; x < W; x++)
            Y[(size_t)y * W + x] = (uint8_t)(Y[(size_t)(y - 1) * W + x] + deriva);
}

int main(void) {
    uint8_t *Y = malloc((size_t)W * H);
    int nt, mx, ln, lg;

    puts("borrao que COPIA byte a byte (deriva 0)");
    monta(Y, 500, 0);
    juizes_tolerancia(0);
    confere("fronteira, tolerancia 0", fronteira_borrao(Y, W, H, 160), 499);
    juizes_tolerancia(1);
    confere("fronteira, tolerancia 1", fronteira_borrao(Y, W, H, 160), 499);
    estrutura_borrao(Y, W, H, 499, &nt, &mx, &ln, &lg);
    confere("um trecho so", nt, 1);
    confere("cobre ate o fim", ln, H - 500);

    /* A ARMADILHA 40, em duas linhas de teste. O borrao deriva 1 por linha --
     * continua sendo borrao para qualquer olho -- e a tolerancia 0 nao o ve. */
    puts("\nborrao que DERIVA 1 por linha -- armadilha 40");
    monta(Y, 500, 1);
    juizes_tolerancia(0);
    confere("tolerancia 0 NAO acha o borrao", fronteira_borrao(Y, W, H, 160), H);
    juizes_tolerancia(1);
    confere("tolerancia 1 acha", fronteira_borrao(Y, W, H, 160), 499);

    puts("\ntarja: uniforme, valor livre e valor exigido");
    memset(Y, 16, (size_t)W * H);
    confere("baixo uniforme", tarja_baixo_uniforme(Y, W, H), 1);
    confere("baixo e 16", tarja_baixo_e_16(Y, W, H), 1);
    confere("topo uniforme, valor livre", tarja_topo_uniforme(Y, W, H, -1), 1);
    confere("topo uniforme, exige 16", tarja_topo_uniforme(Y, W, H, 16), 1);
    confere("desvio zero", (long)(tarja_baixo_desvio(Y, W, H) * 1000), 0);

    memset(Y, 15, (size_t)W * H);
    confere("tarja 15: uniforme sim", tarja_baixo_uniforme(Y, W, H), 1);
    confere("tarja 15: igual a 16 nao", tarja_baixo_e_16(Y, W, H), 0);
    confere("tarja 15: exigindo 16, nao", tarja_topo_uniforme(Y, W, H, 16), 0);

    /* PONTO CEGO DA AMOSTRAGEM, descoberto por este teste na primeira corrida.
     * A verificacao percorre `x += 8`, entao SETE DE CADA OITO COLUNAS nao sao
     * olhadas: um pixel errado em x=7 passa, o mesmo pixel em x=8 e pego.
     *
     * Nao e defeito -- e a amostragem escolhida, e mudar invalidaria
     * calibracao. Mas estava em lugar nenhum, e agora esta aqui: "tarja
     * uniforme" quer dizer "uniforme nas colunas multiplas de 8". */
    memset(Y, 15, (size_t)W * H);
    Y[(size_t)1000 * W + 7] = 200;
    confere("pixel em x=7 NAO e visto (passo 8)", tarja_baixo_uniforme(Y, W, H), 1);
    memset(Y, 15, (size_t)W * H);
    Y[(size_t)1000 * W + 8] = 200;
    confere("pixel em x=8 e visto", tarja_baixo_uniforme(Y, W, H), 0);

    /* JUIZ DE BORDA. Rampa suave (conteudo continuo) com UM MB deslocado em
     * nivel: o defeito dos falsos do 2342 (armadilha 65), por construcao. */
    puts("\njuiz de borda: rampa continua com um MB deslocado +20");
    int nmb = (W / 16) * ((H + 15) / 16);
    float *ex = malloc(sizeof(float) * nmb), *exr = malloc(sizeof(float) * nmb);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            Y[(size_t)y * W + x] = (uint8_t)(40 + (x + y) / 16);   /* ate 227: sem estourar o byte */
    borda_excesso(Y, W, H, BORDA_TOPO, BORDA_FUNDO, exr);
    double piorr = 0;
    for (int m = 0; m < nmb; m++) if (!isnan(exr[m]) && fabs(exr[m]) > piorr) piorr = fabs(exr[m]);
    confere("rampa: |excesso| maximo < 0,5 (x100)", (long)(piorr * 100) < 50, 1);
    confere("fileira 10 fora da medida (NAN)", isnan(exr[10 * 120 + 5]), 1);
    confere("fileira 59 fora da medida (NAN)", isnan(exr[59 * 120 + 5]), 1);
    uint8_t *Z = malloc((size_t)W * H);
    memcpy(Z, Y, (size_t)W * H);
    for (int y = 640; y < 656; y++)                      /* MB 4814: fileira 40, coluna 14 */
        for (int x = 224; x < 240; x++) Z[(size_t)y * W + x] += 20;
    borda_excesso(Z, W, H, BORDA_TOPO, BORDA_FUNDO, ex);
    confere("MB deslocado: excesso ~20 (arredondado)", lround(ex[4814]), 20);
    confere("MB longe dele: excesso ~0", lround(ex[3000]), 0);
    confere("primeiro MB diferente: 4814", borda_primeiro_mb(Y, Z, W, H), 4814);
    confere("imagens iguais: 8160", borda_primeiro_mb(Y, Y, W, H), nmb);
    /* bloco contra a referencia: a rampa e a referencia, entao so o degrau conta */
    double v[4];
    confere("bloco 4800-4816 contra a rampa: degrau / 16 MBs > 1", borda_escore(ex, exr, 4800, 4816, 16) > 1, 1);
    confere("bloco sem o MB deslocado: 0", lround(borda_escore(ex, exr, 4000, 4016, 16) * 100), 0);
    confere("bloco final menor que 8 fica de fora", borda_blocos(ex, exr, 0 + 1320, 1340, 16, v), 1);
    confere("bloco so com NAN nao conta", borda_blocos(ex, exr, 0, 16, 16, NULL), 0);
    puts("\njuiz de borda: veredito pela ordem");
    double esc[5] = { 0.5, 0.6, 1.0, 0.1, NAN };
    int alc[5] = { 200, 200, 200, 50, 200 }, ver[5];
    borda_veredito(5, esc, alc, 1.25, 120, ver);
    confere("o menor longo e MELHOR", ver[0], BORDA_MELHOR);
    confere("ate 1,25x o melhor tambem e MELHOR", ver[1], BORDA_MELHOR);
    confere("acima de 1,25x e REPROVADO", ver[2], BORDA_REPROVADO);
    confere("curto nao vira melhor, mesmo com escore menor", ver[3], BORDA_CURTO);
    confere("sem medida", ver[4], BORDA_SEM_MEDIDA);
    free(ex); free(exr); free(Z);

    free(Y);
    printf("\n%s\n", falhas ? "HOUVE FALHA" : "todos passaram");
    return falhas != 0;
}
