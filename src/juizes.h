/* juizes.h -- a camada de medidas. Ver o cabecalho de juizes.c.
 *
 * Nenhuma destas funcoes le estado global: o que elas medem esta inteiramente
 * nos argumentos. E o que permite testa-las com quadro sintetico, sem
 * decodificador.
 */
#ifndef JUIZES_H
#define JUIZES_H
#include <stdint.h>

/* Ajusta a tolerancia da comparacao entre linhas vizinhas (TOL_COPIA). Zero
 * exige igualdade byte a byte, que NAO mede o borrao -- ver armadilha 40. */
void juizes_tolerancia(int t);

double blocagem(const uint8_t *Y, int w, int h);
double propagacao(const uint8_t *Y, int w, int h);
int linhas_reais(const uint8_t *Y, int w, int h);
int sem_imagem(const uint8_t *Y, int w, int h);
int linha_copia(const uint8_t *Y, int w, int y);
int fronteira_borrao(const uint8_t *Y, int w, int h, int y0);
void estrutura_borrao(const uint8_t *Y, int w, int h, int y0,
                             int *ntrechos, int *maior, int *linhas, int *longos);
double blocagem_faixa(const uint8_t *Y, int w, int y0, int y1);
double tarja_baixo_desvio(const uint8_t *Y, int w, int h);
int tarja_baixo_uniforme(const uint8_t *Y, int w, int h);
int tarja_topo_uniforme(const uint8_t *Y, int w, int h, int valor_exigido);
int linhas_identicas(const uint8_t *Y, int w, int h);
int tarja_baixo_e_16(const uint8_t *Y, int w, int h);

/* Juiz de borda (docs/CRITERIOS.md). Fileiras de MBs medidas: fora das tarjas
 * e da borda delas. */
#define BORDA_TOPO 11
#define BORDA_FUNDO 58
#define BORDA_BLOCO 16
enum { BORDA_MELHOR, BORDA_EMPATE, BORDA_DUVIDA, BORDA_CURTO, BORDA_REPROVADO,
       BORDA_SEM_MEDIDA, BORDA_SEM_EFEITO, BORDA_SEM_QUADRO };
void borda_excesso(const uint8_t *Y, int w, int h, int topo, int fundo, float *ex);
int borda_blocos(const float *ex, const float *exr, int ini, int fim, int bloco, double *out);
double borda_escore(const float *ex, const float *exr, int ini, int fim, int bloco);
int borda_primeiro_mb(const uint8_t *A, const uint8_t *B, int w, int h);
void borda_veredito(int n, const double *escore, const int *alcance, double razao,
                    int min_alcance, int *v);

#endif
