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
    confere("bloco 4800-4816 contra a rampa: degrau / 16 MBs > 1", borda_blocos(ex, exr, 4800, 4816, 16, v) == 1 && v[0] > 1, 1);
    confere("bloco sem o MB deslocado: 0", borda_blocos(ex, exr, 4000, 4016, 16, v) == 1 && lround(v[0] * 100) == 0, 1);
    confere("bloco final menor que 8 fica de fora", borda_blocos(ex, exr, 0 + 1320, 1340, 16, v), 1);
    confere("bloco so com NAN nao conta", borda_blocos(ex, exr, 0, 16, 16, NULL), 0);
    puts("\njuiz de borda: corrida limpa a partir de 4704 (o MB deslocado esta no 7o bloco)");
    confere("para no bloco do degrau: 6", borda_corrida(ex, exr, 4704, 4900, 16, 1.0), 6);
    confere("alcance antes do degrau: todos os 6 blocos", borda_corrida(ex, exr, 4704, 4800, 16, 1.0), 6);
    confere("limiar acima do degrau: os 13 blocos ate o alcance", borda_corrida(ex, exr, 4704, 4900, 16, 100.0), 13);
    confere("degrau no primeiro bloco: 0", borda_corrida(ex, exr, 4800, 4900, 16, 1.0), 0);
    confere("so fileiras sem medida (NAN) nao interrompem", borda_corrida(ex, exr, 0, 64, 16, 0.0), 4);
    puts("\njuiz de borda: veredito pela maior corrida");
    int cor[4] = { 30, 12, 30, -1 }, ver[4];
    borda_veredito(4, cor, 8, ver);
    confere("a maior corrida e MELHOR", ver[0], BORDA_MELHOR);
    confere("menor que a maior e REPROVADO", ver[1], BORDA_REPROVADO);
    confere("empate na maior: os dois MELHOR (o empate e da imagem)", ver[2], BORDA_MELHOR);
    confere("sem medida", ver[3], BORDA_SEM_MEDIDA);
    int sujos[2] = { 1, 0 };
    borda_veredito(2, sujos, 8, ver);
    confere("maior corrida abaixo do piso: REPROVADO", ver[0], BORDA_REPROVADO);
    free(ex); free(exr); free(Z);

    puts("\njuiz de ritmo: a inversa da curva bytes -> MB");
    int cb[3] = { 1000, 2000, 3000 }, cm[3] = { 100, 300, 300 };
    confere("MB 50: metade do 1o trecho, byte 500", lround(ritmo_bytes(cb, cm, 3, 50)), 500);
    confere("MB 200: byte 1500", lround(ritmo_bytes(cb, cm, 3, 200)), 1500);
    confere("MB 300: onde o patamar comeca, 2000", lround(ritmo_bytes(cb, cm, 3, 300)), 2000);
    confere("MB 301: a curva nao alcanca (NAN)", !!isnan(ritmo_bytes(cb, cm, 3, 301)), 1);
    confere("curva vazia: NAN", !!isnan(ritmo_bytes(cb, cm, 0, 10)), 1);
    puts("\njuiz de ritmo: o irmao que acompanha");
    double pre[4] = { 2000, 1100, NAN, 300 }, rp;
    confere("o mais parecido (1100 para 1000), nao o liso", ritmo_irmao(4, pre, 1000, 480, &rp), 1);
    confere("r_pre dele: 0,91 (x100)", lround(rp * 100), 91);
    confere("alvo sem gasto antes: nenhum", ritmo_irmao(4, pre, 0, 480, &rp), -1);
    puts("\njuiz de ritmo: quando da para julgar (numeros da fase 0)");
    confere("2359, MELHOR do estagio 1: medivel", ritmo_medivel(446, 2703, 0.96), RITMO_OK);
    confere("3372: nenhum irmao acompanha (0,57)", ritmo_medivel(1665, 95, 0.57), RITMO_NAO_ACOMPANHA);
    confere("3378: irmao liso (0,30 B/MB)", ritmo_medivel(2238, 671, 1.06), RITMO_LISO);
    confere("trecho de 195 MBs: curto", ritmo_medivel(195, 1236, 0.96), RITMO_CURTO);
    confere("sem irmao", ritmo_medivel(446, 2703, NAN), RITMO_SEM_IRMAO);
    puts("\njuiz de ritmo: o nivel pelos dois cortes");
    confere("alcanca com 0,4 E: REPROVA", ritmo_nivel(1, 1), RITMO_REPROVA);
    confere("so com 0,6 E: DUVIDA", ritmo_nivel(0, 1), RITMO_DUVIDA);
    confere("precisa de mais de 0,6 E: OK", ritmo_nivel(0, 0), RITMO_OK);

    puts("\njuiz do acaso: a cauda da propria lista");
    double av[1001];                        /* 1000 errados exponenciais de escala 100, e a verdade */
    for (int i = 0; i < 1000; i++) av[i + 1] = -100 * log((i + 0.5) / 1000);
    av[0] = 3000;
    confere("longe da cauda: abaixo do limite", acaso_esperados(av, 1001, 0) < ACASO_LIM_LIMPO, 1);
    confere("o maior dos errados: ~1 por acaso", acaso_esperados(av + 1, 1000, 0) > 0.2
            && acaso_esperados(av + 1, 1000, 0) < 2, 1);
    confere("o da mediana: centenas", acaso_esperados(av + 1, 1000, 500) > 300, 1);
    confere("101 candidatos: tem regua", !!isnan(acaso_esperados(av, 101, 0)), 0);
    confere("100 candidatos: sem regua (NAN)", !!isnan(acaso_esperados(av, 100, 0)), 1);
    for (int i = 0; i < 1001; i++) av[i] = 5;
    confere("todos iguais: nada se destaca", acaso_esperados(av, 1001, 0) >= 1001, 1);

    free(Y);
    printf("\n%s\n", falhas ? "HOUVE FALHA" : "todos passaram");
    return falhas != 0;
}
