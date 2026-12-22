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
enum { BORDA_MELHOR, BORDA_EMPATE, BORDA_DUVIDA, BORDA_REPROVADO,
       BORDA_SEM_MEDIDA, BORDA_SEM_EFEITO, BORDA_SEM_QUADRO };
void borda_excesso(const uint8_t *Y, int w, int h, int topo, int fundo, float *ex);
int borda_blocos(const float *ex, const float *exr, int ini, int fim, int bloco, double *out);
int borda_corrida(const float *ex, const float *exr, int ini, int fim, int bloco, double limiar);
int borda_primeiro_mb(const uint8_t *A, const uint8_t *B, int w, int h);
void borda_veredito(int n, const int *corrida, int piso, int *v);

/* Juiz de ritmo (docs/planos/fechados/PLANO_JUIZ_RITMO.md, armadilha 69): os numeros
 * vem da fase 0. */
#define RITMO_PRE 960          /* MBs antes de m0 onde o irmao tem que acompanhar */
#define RITMO_PRE_LO 0.8
#define RITMO_PRE_HI 1.25
#define RITMO_CURTO_MBS 240
#define RITMO_LISO_BPM 1.0
enum { RITMO_OK, RITMO_DUVIDA, RITMO_REPROVA, RITMO_CURTO, RITMO_LISO,
       RITMO_NAO_ACOMPANHA, RITMO_SEM_IRMAO, RITMO_NAO_MEDIDO };
double ritmo_bytes(const int *b, const int *m, int n, double mb);
int ritmo_irmao(int n, const double *pre_irmao, double pre_alvo, double piso, double *r_pre);
int ritmo_medivel(int L, double E, double r_pre);
int ritmo_nivel(int chega_reprova, int chega_duvida);

/* Juiz do acaso (docs/LABORATORIO.md 2g): quanto um caminho errado avanca. */
#define ACASO_MIN_LISTA 100    /* com menos candidatos que isto nao ha regua */
#define ACASO_LIM_LIMPO 1e-3   /* esperados por acaso, avanco limpo desde o bit */
#define ACASO_LIM_ALCANCE 1e-2 /* idem, avanco total ate parar */
double acaso_esperados(const double *x, int n, int j);

#endif
