/* juizes.c -- a camada de MEDIDAS.
 *
 * Toda funcao aqui depende exclusivamente dos argumentos: recebe um plano de
 * pixels e devolve um numero ou um sim/nao. Nao le estado do decodificador, nao
 * sabe o que e um candidato, nao conhece piso nenhum.
 *
 * O motivo de existir nao e arrumacao: MEDIDA PURA SE TESTA SEM DECODIFICADOR.
 * Um quadro sintetico com estrutura conhecida -- borrao de N linhas a partir da
 * linha L, faixa com salto de valor V -- responde em milissegundos o que hoje
 * exige decodificar quadro real e olhar. Foi essa friccao que deixou passar as
 * armadilhas 40 a 43, todas da forma "a medida mede outra coisa".
 *
 * A POLITICA -- os piso_*, o estado da base, o trinca_ok, a linha de pontuacao
 * -- fica no reparador.c. Esta camada nao chama aquela.
 */
#include "juizes.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Tolerancia da comparacao entre linhas vizinhas. Fica DENTRO do modulo, com
 * ajustador, porque o valor vem de variavel de ambiente lida no main. */
static int tol_copia = 1;
void juizes_tolerancia(int t) { tol_copia = t; }

/* Blocagem do QUADRO INTEIRO: descontinuidade na grade 16x16 do macrobloco
 * contra a do interior. Num decode correto o deblocking deixa a razao perto de
 * 1; residuo corrompido cria degraus nas bordas e a razao sobe. Nao precisa de
 * imagem de referencia.
 *
 *   Y     plano de luma, empacotado com passo w
 *   w, h  largura e altura em pixels
 *
 * Devolve: razao borda/interior, tipicamente entre 0,8 e 1,5. **ZERO quando nao
 *          da para medir** -- e o valor de "tudo bem" nesta escala, entao um 0
 *          lido sem contexto passa por quadro perfeito.
 *
 * NAO CONFUNDIR com `blocagem_faixa`, que mede outra coisa, amostra diferente e
 * devolve 99,0 no caso de falha -- o veredicto OPOSTO. As duas convivem de
 * proposito: cada uma tem calibracao propria e unifica-las invalidaria as duas.
 * Aqui a calibracao e do quadro inteiro, com os valores 0,80 / 1,04 / 1,429
 * registrados no docs/CRITERIOS.md. Ver docs/planos/fechados/REFATORACAO.md, secao 2.
 *
 * Amostragem: TODO pixel, nos dois eixos. Borda e x%16==0 e y%16==0; interior e
 * so x%16==8 e y%16==8. */
double blocagem(const uint8_t *Y, int w, int h) {
    double borda = 0, interior = 0; long nb = 0, ni = 0;
    for (int y = 0; y < h; y++)
        for (int x = 16; x < w; x++) {
            int d = abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)y*w+x-1]);
            if (x % 16 == 0)      { borda += d; nb++; }
            else if (x % 16 == 8) { interior += d; ni++; }
        }
    for (int y = 16; y < h; y++)
        for (int x = 0; x < w; x++) {
            int d = abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)(y-1)*w+x]);
            if (y % 16 == 0)      { borda += d; nb++; }
            else if (y % 16 == 8) { interior += d; ni++; }
        }
    if (!nb || !ni || interior <= 0) return 0;
    return (borda / nb) / (interior / ni);
}

/* Fracao de linhas da metade de baixo que sao praticamente copia da linha
 * acima. Quando a slice termina cedo, o decoder propaga verticalmente o ultimo
 * macrobloco decodificado e a imagem vira listras: quase toda linha repete a
 * anterior. Numa imagem real isso e raro. E o sinal que o criterio sintatico
 * nao da -- ele aceita a slice truncada em silencio.
 *
 *   Y     plano de luma
 *   w, h  dimensoes em pixels
 *
 * Devolve: a fracao de linhas da metade de baixo que sao praticamente copia da
 * de cima, de 0 a 1. Cena desfocada da valores altos legitimamente -- ver a
 * `linhas_identicas`, que separa de forma binaria.
 */
double propagacao(const uint8_t *Y, int w, int h) {
    int y0 = h / 2, repet = 0, total = 0;
    for (int y = y0; y < h; y++) {
        long s = 0;
        for (int x = 0; x < w; x++)
            s += abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)(y-1)*w+x]);
        if ((double)s / w < 1.0) repet++;
        total++;
    }
    return total ? (double)repet / total : 0;
}

/* Quantas linhas de imagem real o frame tem antes de virar propagacao.
 * Pula a tarja preta do letterbox (linhas uniformes do topo) e devolve a
 * primeira linha a partir da qual 20 seguidas sao copia da anterior. E o proxy
 * util de "quao corrompido": mede o que sobrou de imagem, nao quanto byte o
 * decoder leu. Devolve -1 para quadro de ocultacao (poucos tons distintos),
 * que nao e imagem nenhuma -- armadilha 1 do ARMADILHAS.md.
 *
 *   Y     plano de luma
 *   w, h  dimensoes em pixels
 */
int linhas_reais(const uint8_t *Y, int w, int h) {
    int hist[256] = {0}, distintos = 0;
    for (size_t i = 0; i < (size_t)w*h; i += 97) hist[Y[i]] = 1;
    for (int i = 0; i < 256; i++) distintos += hist[i];
    if (distintos < 16) return -1;                    /* quadro de ocultacao */

    /* Uma linha e RUIM de dois jeitos, e os dois precisam contar:
     *   - repetida: copia da anterior -> propagacao (slice terminou cedo);
     *   - blocada:  degraus fortes na grade 16x16 -> lixo de macrobloco.
     * Contar so a repeticao foi um erro caro: a busca incremental "melhorava" o
     * frame trocando propagacao limpa por ruido embaralhado, que nao repete e
     * por isso pontuava alto. Armadilha 2 do ARMADILHAS.md, na pratica.
     * A diferenca linha-a-linha e calculada UMA vez; o laco aninhado ingenuo
     * custava ~10 ms por frame e dominava a busca. */
    static _Thread_local unsigned char rep[2048];
    static _Thread_local float dl[2048], d30[2048];
    for (int y = 1; y < h; y++) {
        long s = 0, borda = 0, dentro = 0; int nb = 0, ni = 0, nv = 0;
        for (int x = 4; x < w; x += 4) {
            s += abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)(y-1)*w+x]); nv++;
            int dh = abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)y*w+x-1]);
            if (x % 16 == 0) { borda += dh; nb++; } else { dentro += dh; ni++; }
        }
        dl[y] = (float)s / nv;
        /* Borrao vertical e continuo entre linhas VIZINHAS -- comparar so com a
         * linha de cima nao o detecta, e foi assim que a busca burlou a metrica
         * pela terceira vez. O que o denuncia e a distancia longa: em imagem
         * real a linha y difere bastante da y-30; num borrao, quase nao. */
        long s30 = 0;
        if (y >= 30) {
            for (int x = 4; x < w; x += 4)
                s30 += abs((int)Y[(size_t)y*w+x] - (int)Y[(size_t)(y-30)*w+x]);
            d30[y] = (float)s30 / nv;
        } else d30[y] = 1e9f;
        int repetida = (dl[y] < 1) || (d30[y] < 2);
        /* degrau medio na borda do macrobloco > 2x o do interior = lixo */
        int blocada = (dentro > 0 && borda * ni > 2 * dentro * nb);
        rep[y] = repetida || blocada;
    }
    int y0 = 0;                                       /* fim do letterbox */
    for (int y = 1; y < h; y++) if (!rep[y]) { y0 = y; break; }

    /* Cresce a regiao boa de cima para baixo, medindo cada linha nova contra a
     * estatistica das que ja foram aceitas. E a ancora que faltava: limiar fixo
     * inventado por mim a busca aprende a burlar; a media do proprio conteudo
     * real do frame, nao. Lixo de macrobloco tem diferenca linha-a-linha muito
     * fora da distribuicao natural da imagem acima dele. */
    /* O que separa imagem real de borrao NAO e o nivel da diferenca, e a
     * REGULARIDADE dela. Medido em 60 linhas consecutivas:
     *   real:   8 9 8 7 9 7 7 6 7 6 6 6 ...   (suave)
     *   borrao: 15 4 3 3 10 3 3 3 8 3 3 3 ... (periodo 4: degrau + copias)
     * Saltos bruscos em 60 linhas: 0 no real, 8 no borrao. Limiar de nivel nao
     * separa -- as linhas borradas ficam em 1,3-2,2 e passavam raspando pelo
     * corte em 1. Contar salto brusco separa. */
    int jan = 0, saltos = 0;
    for (int y = y0 + 2; y < h; y++) {
        float a = dl[y-1], b = dl[y];
        int salto = (b > 3.0f * a + 1.0f) || (3.0f * b + 1.0f < a);
        saltos += salto; jan++;
        if (jan >= 40) {
            if (saltos >= 4) return (y - 40) - y0;    /* aqui virou borrao */
            saltos = 0; jan = 0;                      /* janela seguinte */
        }
        if (rep[y]) {                                 /* propagacao pura */
            int seq = 1;
            while (y + seq < h && rep[y + seq] && seq < 20) seq++;
            if (seq >= 20) return y - y0;
        }
    }
    return h - y0;
}

/* Diz se o quadro nao tem imagem nenhuma -- um unico valor em toda a area.
 *
 *   Y     plano de luma
 *   w, h  dimensoes em pixels
 *
 * Devolve: 1 se chapado, 0 se ha qualquer variacao. Quadro de fade e
 * legitimamente chapado, entao isto sozinho NAO e defeito. */
int sem_imagem(const uint8_t *Y, int w, int h) {
    /* Amostra esparsa nao serve: o quadro de ocultacao com meia duzia de
     * macroblocos decodificados passa por ela e ainda e cinza. Usa o detector
     * de listra do projeto, que e o que separa imagem de propagacao. */
    return linhas_identicas(Y, w, h) > 400;   /* metade das 813 linhas */
}

/* Diz se a linha `y` repete a de cima, dentro da tolerancia do modulo.
 *
 *   Y  plano de luma
 *   w  largura, que e tambem o passo entre linhas
 *   y  a linha a testar, contra y-1
 *
 * Devolve: 1 se todas as colunas amostradas ficam dentro da tolerancia.
 *
 * Amostra `x += 16`: uma coluna de cada macrobloco. E a tolerancia importa mais
 * que a amostragem -- com zero isto mede coincidencia, nao borrao (armadilha
 * 40). Ajustar com juizes_tolerancia(). */
int linha_copia(const uint8_t *Y, int w, int y) {
    for (int x = 0; x < w; x += 16) {
        int d = (int)Y[(size_t)y * w + x] - (int)Y[(size_t)(y - 1) * w + x];
        if (d < -tol_copia || d > tol_copia) return 0;
    }
    return 1;
}

/* Primeira linha a partir de y0 que inicia uma sequencia de 8+ copias exatas.
 *
 *   Y     plano de luma
 *   w, h  dimensoes em pixels
 *   y0    a partir de que linha procurar
 *
 * Devolve: a ultima linha antes do borrao comecar, ou `h` quando nao acha
 * nenhum trecho de 8 linhas-copia seguidas. O `h` quer dizer "nao achei", NAO
 * "nao ha borrao" -- com tolerancia zero os dois se confundem (armadilha 40).
 */
int fronteira_borrao(const uint8_t *Y, int w, int h, int y0) {
    for (int y = y0 + 1; y < h - 8; ) {
        if (!linha_copia(Y, w, y)) { y++; continue; }
        int n = 0;
        while (y + n < h && linha_copia(Y, w, y + n)) n++;
        if (n >= 8) return y - 1;
        y += n + 1;
    }
    return h;
}

/* Estrutura do borrao abaixo de y: quantos trechos de 3+ e o maior deles. */
/* Estrutura do borrao abaixo de y0. Alem da contagem de trechos devolve quantas
 * LINHAS eles cobrem, porque contagem nao e comparavel entre candidatos: o
 * numero de trechos e proporcional a area que ainda esta borrada, e essa area
 * encolhe exatamente quando o conserto avanca. Medido no IDR 3047, a densidade
 * de trechos por linha e praticamente constante -- 0,2354 na base contra 0,2361
 * de media em 119 candidatos -- entao quem compara e a densidade e a cobertura,
 * nao os totais. Exigir "80% dos trechos da base" em valor absoluto reprovaria
 * um candidato por liberar imagem demais. */
void estrutura_borrao(const uint8_t *Y, int w, int h, int y0,
                             int *ntrechos, int *maior, int *linhas, int *longos) {
    int nt = 0, mx = 0, tot = 0, lg = 0;
    for (int y = y0 + 1; y < h; ) {
        if (!linha_copia(Y, w, y)) { y++; continue; }
        int n = 0;
        while (y + n < h && linha_copia(Y, w, y + n)) n++;
        if (n >= 3) { nt++; tot += n; if (n >= 8) lg += n; if (n > mx) mx = n; }
        y += n + 1;
    }
    *ntrechos = nt; *maior = mx;
    if (linhas) *linhas = tot;
    if (longos) *longos = lg;
}

/* Blocagem de uma FAIXA, nao do quadro. Mesma ideia da `blocagem` -- degrau na
 * grade 16x16 contra o interior -- com amostragem e convencao proprias.
 *
 *   Y       plano de luma, empacotado com passo w
 *   w       largura em pixels
 *   y0, y1  a faixa, [y0, y1), em linhas do quadro
 *
 * Devolve: razao borda/interior na faixa. **99,0 quando nao da para medir** --
 *          valor ALTO, que reprova em qualquer piso. A `blocagem` devolve ZERO
 *          no mesmo caso, que e o veredicto oposto.
 *
 * Calibracao propria, e por isso as duas nao se unificam: o limiar do juiz da
 * trinca e 1,45 NESTA faixa e NESTA amostragem. Medido no IDR 3047, na faixa
 * liberada: 0,97 em quadro bom, 1,34 no candidato aprovado pelo olho, 2,08 no
 * reprovado. No quadro inteiro os mesmos tres dao 1,07 / 1,17 / 1,19 e nao
 * separam nada -- era a medida certa no lugar errado (armadilha 41).
 *
 * Amostragem: 1 pixel em 4 no eixo X, linhas alternadas, so o eixo horizontal.
 * Interior e tudo que nao e x%16==0, ao contrario da `blocagem`. */
double blocagem_faixa(const uint8_t *Y, int w, int y0, int y1) {
    double bo = 0, bi = 0; long no = 0, ni = 0;
    for (int y = y0 + 1; y < y1; y += 2)
        for (int x = 16; x < w - 1; x += 4) {
            double d = fabs((double)Y[(size_t)y * w + x] - Y[(size_t)y * w + x - 1]);
            if (x % 16 == 0) { bo += d; no++; } else { bi += d; ni++; }
        }
    if (!no || !ni || bi == 0) return 99.0;
    return (bo / no) / (bi / ni);
}

/* Variante do piso da tarja de baixo que NAO fixa o valor em 16.
 * Existe para responder uma duvida de satisfazibilidade: o frame 13 decodifica
 * a tarja de cima em 15,000 com desvio zero, e todo quadro verificado do filme
 * tem 16. Se a tarja verdadeira dele for 15 -- herdada do frame 11, cuja tarja
 * so foi repintada depois da decodificacao e continua 15 no DPB -- entao exigir
 * 16 reprovaria ate o conserto certo, e o zero da varredura nao valeria nada.
 * Com o valor livre, sobra a uniformidade, que e o que se sabe a priori. */
/* Desvio da tarja de baixo. Em alvo que TEM tarja, ela e o melhor guia de
 * encadeamento que existe: o estado de chegada e desvio zero, e o caminho ate
 * la e monotono de um jeito que a fronteira do borrao nao e.
 *
 * Medido no frame 13: os candidatos que levam a fronteira a 1080 -- "sem borrao
 * nenhum" -- tem desvio de tarja de 13 a 26, contra ~2,5 dos que avancam pouco.
 * Ali "liberar tudo" quer dizer transformar a tarja em ruido. Seguir a fronteira
 * neste alvo e subir no ramo errado.
 *
 *   Y     plano de luma
 *   w, h  dimensoes; abaixo de 1920x1080 devolve -1
 *
 * Devolve: o desvio padrao das linhas 962 a 1079, ou -1 se nao da para medir.
 * Zero e o estado de chegada; -1 e ausencia de medida.
 */
double tarja_baixo_desvio(const uint8_t *Y, int w, int h) {
    if (w < 1920 || h < 1080) return -1;
    double s = 0, s2 = 0; long n = 0;
    for (int y = 962; y < 1080; y++)
        for (int x = 0; x < w; x++) { double c = Y[(size_t)y * w + x]; s += c; s2 += c * c; n++; }
    double m = s / n, va = s2 / n - m * m;
    return va > 0 ? sqrt(va) : 0;
}

/* Diz se a tarja de BAIXO e uniforme, com o valor que for.
 *
 *   Y     plano de luma
 *   w, h  dimensoes; abaixo de 1920x1080 devolve 0
 *
 * Devolve: 1 se todas as amostras das linhas 962 a 1079 sao iguais entre si.
 *
 * Amostra `x += 8`: SETE DE CADA OITO COLUNAS NAO SAO OLHADAS. Um pixel errado
 * em x=7 passa; o mesmo em x=8 e pego. Esta em src/testes/testes_juizes.c.
 *
 * A irma `tarja_baixo_e_16` e esta mesma funcao exigindo o valor 16. */
int tarja_baixo_uniforme(const uint8_t *Y, int w, int h) {
    if (w < 1920 || h < 1080) return 0;
    int v = Y[(size_t)962 * w];
    for (int y = 962; y < 1080; y++)
        for (int x = 0; x < w; x += 8)
            if (Y[(size_t)y * w + x] != v) return 0;
    return 1;
}

/* A tarja de baixo (linhas 962-1079) e a fileira de macrobloco 60 em diante --
 * DEPOIS do ponto onde o frame 13 falha, na fileira 55. Exigi-la como piso de
 * uma metrica de PROGRESSO e contradicao: reprova todo candidato que ainda nao
 * terminou o quadro, e foi o que zerou os 292.216 do frame 13.
 *
 * A tarja de CIMA e a fileira 0 a 7, decodificada antes de qualquer defeito
 * tardio. Serve de piso sem estragar a medida. Nao fixa o valor em 16 de
 * proposito: o frame 13 sai com a de cima em 15,000 e desvio zero, herdando o
 * frame 11, e uniformidade e o que se sabe a priori -- o valor, nao.
 *
 *   Y              plano de luma
 *   w, h           dimensoes em pixels
 *   valor_exigido  o valor que a tarja tem que ter; NEGATIVO aceita qualquer
 *                  um, exigindo so a uniformidade
 *
 * Devolve: 1 quando as linhas 0 a 123 sao todas iguais entre si e, se
 * `valor_exigido` for nao negativo, iguais a ele. 0 caso contrario, inclusive
 * com quadro menor que 1920x1080.
 */
int tarja_topo_uniforme(const uint8_t *Y, int w, int h, int valor_exigido) {
    if (w < 1920 || h < 1080) return 0;
    int v = Y[0];
    /* PISO_TOPO=2 exige o VALOR, nao so a uniformidade. Medido nos quadros
     * verificados 0, 5, 9, 12, 2340, 2350, 2360 e 3443: as DUAS tarjas dao
     * 16,000 com desvio 0,000, sem excecao. O frame 13 da 15,000 na de cima --
     * uniforme, entao nao e dessincronizacao, e deslocamento global de -1 num
     * trecho que decodifica MUITO antes do travamento da fileira 54. Julgar por
     * esse valor isola esse defeito dos outros. E por isso que o valor vem por
     * ARGUMENTO: a politica mora no chamador, e esta funcao nao le variavel de
     * ambiente nenhuma. */
    if (valor_exigido >= 0 && v != valor_exigido) return 0;
    for (int y = 0; y < 124; y++)
        for (int x = 0; x < w; x += 8)
            if (Y[(size_t)y * w + x] != v) return 0;
    return 1;
}

/* ---- linhas identicas: o detector de propagacao vertical ----
 * O `propagacao` conta linhas PARECIDAS com a de cima, e cena desfocada com
 * grandes areas uniformes acerta valores altos legitimamente -- o GOP 3368 tem
 * quadros perfeitos com propagacao 0,98. Linha EXATAMENTE identica separa de
 * forma binaria: medido em 137 quadros bons, todos dao ZERO; o IDR 1683,
 * listrado, da 34,3%. Ver armadilha 16.
 *
 *   Y     plano de luma
 *   w, h  dimensoes em pixels
 *
 * Devolve: o percentual de linhas EXATAMENTE iguais a de cima, de 0 a 100.
 */
int linhas_identicas(const uint8_t *Y, int w, int h) {
    int n = 0;
    for (int y = 137; y < 950 && y < h; y++) {
        long d = 0;
        for (int x = 0; x < w; x += 4)
            d += abs((int)Y[(size_t)y * w + x] - (int)Y[(size_t)(y - 1) * w + x]);
        if (d == 0) n++;
    }
    return n;
}

/* Diz se a tarja de BAIXO e uniforme E vale exatamente 16.
 *
 *   Y     plano de luma
 *   w, h  dimensoes; abaixo de 1920x1080 devolve 0
 *
 * Devolve: 1 so quando as linhas 962 a 1079 sao todas 16.
 *
 * O 16 nao e arbitrario: e o preto da faixa limitada (video_full_range_flag
 * ausente no SPS), e os quadros verificados do filme dao 16,000 com desvio
 * 0,000 sem excecao. Mesma amostragem e mesmo ponto cego da
 * `tarja_baixo_uniforme`, da qual difere so por exigir o valor. */
int tarja_baixo_e_16(const uint8_t *Y, int w, int h) {
    if (w < 1920 || h < 1080) return 0;
    for (int y = 962; y < 1080; y++)
        for (int x = 0; x < w; x += 8)
            if (Y[(size_t)y * w + x] != 16) return 0;
    return 1;
}

/* ---- juiz de borda (docs/CRITERIOS.md, secao "Juiz de borda") ----
 *
 * Julga os MBs que um candidato destrava pela emenda com os vizinhos: um bloco
 * deslocado em nivel deixa degrau na borda, conteudo continuo nao. Nasceu do
 * buraco do trinca_ok (armadilha 65): 259 falsos do 2342 tinham a grade de
 * tipos de MB igual a verdadeira e os primeiros MBs novos errados em 6 a 19
 * niveis. Porte em C do tools/medidas/juiz_borda.py (commit 11eea46); a
 * POLITICA (quem e a referencia, m_lo, o limiar, o empate) fica no reparador.c. */

/* Media dos valores nao-NAN de ex[ini..fim).
 *
 *   ex        excesso por MB, em ordem raster
 *   ini, fim  faixa de MBs, fim exclusivo
 *
 * Devolve: a media, ou NAN se nenhum valor da faixa e medido. */
static double borda_media(const float *ex, int ini, int fim) {
    double s = 0; int n = 0;
    for (int m = ini; m < fim; m++)
        if (!isnan(ex[m])) { s += ex[m]; n++; }
    return n ? s / n : NAN;
}

/* Excesso de borda de cada MB: degrau medio na borda menos o gradiente medio
 * das linhas logo de dentro e de fora dela, na borda de cima e na da esquerda,
 * e a media das duas. Conteudo continuo da perto de zero; um bloco deslocado
 * em nivel da degrau. A borda da esquerda existe porque um MB errado por dentro
 * pode ter a primeira linha certa (o 4817 do 2350, 154 niveis de erro, excesso
 * de cima -3,9).
 *
 *   Y      plano de luma, passo w
 *   w, h   dimensoes; w multiplo de 16
 *   topo   primeira fileira de MBs medida (>= 1: usa a linha 16*topo-2)
 *   fundo  ultima fileira medida (16*fundo+16 <= h); fora de [topo, fundo] NAN
 *   ex     saida, (w/16) * ((h+15)/16) valores em ordem raster
 *
 * Devolve: nada; preenche ex. Na coluna 0 nao ha vizinho a esquerda e vale so a
 * borda de cima. Modo limpo obrigatorio (sem deblocking): o filtro alisa
 * justamente o degrau que se mede. */
void borda_excesso(const uint8_t *Y, int w, int h, int topo, int fundo, float *ex) {
    int nx = w / 16, ny = (h + 15) / 16;
    for (int m = 0; m < nx * ny; m++) ex[m] = NAN;
    for (int r = topo; r <= fundo && r < ny; r++) {
        int y0 = 16 * r;
        for (int c = 0; c < nx; c++) {
            int x0 = 16 * c;
            double deg = 0, gr = 0;
            for (int x = x0; x < x0 + 16; x++) {
                int a = Y[(size_t)(y0 - 2) * w + x], b = Y[(size_t)(y0 - 1) * w + x];
                int d = Y[(size_t)y0 * w + x], e = Y[(size_t)(y0 + 1) * w + x];
                deg += abs(d - b);
                gr += abs(b - a) + abs(e - d);
            }
            double cima = deg / 16 - gr / 32;
            double esq = cima;
            if (c > 0) {
                deg = 0; gr = 0;
                for (int y = y0; y < y0 + 16; y++) {
                    const uint8_t *l = Y + (size_t)y * w;
                    deg += abs(l[x0] - l[x0 - 1]);
                    gr += abs(l[x0 - 1] - l[x0 - 2]) + abs(l[x0 + 1] - l[x0]);
                }
                esq = deg / 16 - gr / 32;
            }
            ex[r * nx + c] = (float)((cima + esq) / 2);
        }
    }
}

/* Blocos de `bloco` MBs seguidos em [ini, fim): excesso do candidato menos o do
 * mesmo bloco na referencia. A referencia tira o conteudo da conta -- borda que
 * a cena ja tinha nao pesa; sem ela, o limiar das fileiras de cima nao valia
 * para as de baixo (a verdade do 3381 dava 2,55 contra 1,32).
 *
 *   ex        excesso do candidato (ou do base), por MB
 *   exr       excesso do quadro de referencia, mesma grade
 *   ini, fim  faixa de MBs; o ultimo bloco, se menor que bloco/2, fica de fora
 *             (a nao ser que seja o unico)
 *   bloco     MBs por bloco (16)
 *   out       destino dos valores, ou NULL para so contar
 *
 * Devolve: quantos blocos tiveram medida (os todos-NAN ficam de fora). */
int borda_blocos(const float *ex, const float *exr, int ini, int fim, int bloco, double *out) {
    int n = 0;
    for (int s = ini; s < fim; s += bloco) {
        int e = s + bloco < fim ? s + bloco : fim;
        if (e - s < bloco / 2 && s != ini) continue;
        double a = borda_media(ex, s, e), b = borda_media(exr, s, e);
        if (isnan(a) || isnan(b)) continue;
        if (out) out[n] = a - b;
        n++;
    }
    return n;
}

/* Corrida limpa de um candidato: quantos blocos seguidos, a partir de m_lo,
 * ficam abaixo do limiar antes do primeiro que passa. Substituiu o pior bloco
 * ate o alcance (2026-12-03, banco de dois bits): num quadro com um segundo
 * erro mais adiante, a verdade tambem decodifica lixo entre esse erro e o
 * alcance, e o pior bloco a punia igual aos falsos -- no 3328 ela caiu para
 * 541 de 2120. A corrida mede onde o lixo COMECA, nao se ele existe.
 *
 *   ex, exr   excesso do candidato e da referencia
 *   ini, fim  m_lo e o alcance (MB onde o candidato para)
 *   bloco     MBs por bloco; o ultimo pode ser menor
 *   limiar    bloco acima disto interrompe (2x o p99 dos genuinos)
 *
 * Devolve: o numero de blocos antes do primeiro acima do limiar, ou o total de
 * blocos de [ini, fim) se nenhum passa. Bloco sem medida conta e nao
 * interrompe. */
int borda_corrida(const float *ex, const float *exr, int ini, int fim, int bloco, double limiar) {
    int k = 0;
    for (int s = ini; s < fim; s += bloco, k++) {
        int e = s + bloco < fim ? s + bloco : fim;
        double a = borda_media(ex, s, e), b = borda_media(exr, s, e);
        if (!isnan(a) && !isnan(b) && a - b > limiar) return k;
    }
    return k;
}

/* Primeiro MB, em ordem raster, em que duas imagens diferem.
 *
 *   A, B   planos de luma, passo w
 *   w, h   dimensoes; w multiplo de 16
 *
 * Devolve: o indice do MB, ou (w/16)*((h+15)/16) se as imagens sao iguais. Na
 * fileira de MBs da primeira linha diferente, a coluna mais a esquerda que
 * difere em qualquer das 16 linhas dela. */
int borda_primeiro_mb(const uint8_t *A, const uint8_t *B, int w, int h) {
    int nx = w / 16, ny = (h + 15) / 16;
    int y = 0;
    while (y < h && !memcmp(A + (size_t)y * w, B + (size_t)y * w, w)) y++;
    if (y >= h) return nx * ny;
    int r = y / 16, y1 = 16 * r + 16 < h ? 16 * r + 16 : h;
    for (int c = 0; c < nx; c++)
        for (int yy = 16 * r; yy < y1; yy++)
            if (memcmp(A + (size_t)yy * w + 16 * c, B + (size_t)yy * w + 16 * c, 16))
                return r * nx + c;
    return nx * ny;
}

/* Veredito pela corrida limpa: a maior e MELHOR, o resto REPROVADO. No banco
 * de 2026-12-03 a verdade teve a maior corrida em todos os casos medidos, P e
 * B, com um e com dois bits plantados; nos empates o desempate e a imagem.
 * A ordem sozinha elege o menos sujo mesmo quando a verdade nao esta na
 * lista; o piso impede isso. A menor corrida da verdade no banco foi 15.
 *
 *   n        quantos candidatos
 *   corrida  corrida limpa de cada um (negativa = sem medida)
 *   piso     abaixo disto ninguem e MELHOR (8 blocos: uma fileira de MBs)
 *   v        saida, um BORDA_* por candidato
 *
 * Devolve: nada; preenche v. EMPATE e DUVIDA entre os MELHOR dependem das
 * imagens e ficam com quem chama. */
void borda_veredito(int n, const int *corrida, int piso, int *v) {
    int melhor = -1;
    for (int k = 0; k < n; k++) if (corrida[k] > melhor) melhor = corrida[k];
    for (int k = 0; k < n; k++)
        v[k] = corrida[k] < 0 ? BORDA_SEM_MEDIDA
             : corrida[k] == melhor && melhor >= piso ? BORDA_MELHOR : BORDA_REPROVADO;
}

/* ---- juiz de ritmo (docs/planos/fechados/PLANO_JUIZ_RITMO.md, armadilha 69) ----
 *
 * O falso que decodifica corridas de skip/direct anda rapido demais: monta MBs
 * copiados da referencia integra, limpos por construcao, e deixa o NAL sem uso.
 * A regua e a curva bytes -> MB de um irmao integro que acompanha o alvo antes
 * do bit. E veto, nunca nota (armadilha 53): quem decide a ordem e a corrida.
 * A fase 0 (2026-12-04) calibrou os numeros abaixo. */

/* Menor byte em que uma curva bytes -> MB alcanca o MB m, interpolado entre os
 * pontos. Porte da `inversa` da fase 0: o ponto anterior ao primeiro e (0, 0),
 * e um patamar devolve o byte onde ele comeca.
 *
 *   b   bytes de corte, crescentes
 *   m   MB alcancado em cada corte
 *   n   quantos pontos
 *   mb  o MB procurado
 *
 * Devolve: o byte (fracionario); NAN se a curva vazia ou se o ultimo ponto nao
 * alcanca mb. */
double ritmo_bytes(const int *b, const int *m, int n, double mb) {
    if (n <= 0 || m[n - 1] < mb) return NAN;
    double ab = 0, am = 0;
    for (int i = 0; i < n; i++) {
        if (m[i] >= mb) {
            if (m[i] == am) return b[i];
            return ab + (b[i] - ab) * (mb - am) / (m[i] - am);
        }
        ab = b[i]; am = m[i];
    }
    return NAN;
}

/* O irmao que acompanha: entre os candidatos a irmao, o que gastou nas MBs antes
 * de m0 o mais parecido com o proprio alvo (|log r_pre| minimo). Na fase 0, o de
 * tamanho parecido deu banda de 0,01 a 78 nos B, e o mais barato do GOP deixava
 * o falso do 2359 passar; o que acompanha deu a verdade de 0,81 a 1,52.
 *
 *   n          quantos irmaos
 *   pre_irmao  bytes que cada irmao gasta no trecho antes de m0 (NAN se nao tem)
 *   pre_alvo   bytes que a base do alvo gasta no mesmo trecho
 *   piso       irmao que gasta menos que isto no trecho nao conta (liso)
 *   r_pre      saida: pre_alvo / pre_irmao do escolhido; NAN se nenhum
 *
 * Devolve: o indice do escolhido, ou -1. */
int ritmo_irmao(int n, const double *pre_irmao, double pre_alvo, double piso, double *r_pre) {
    int melhor = -1;
    double dm = 0;
    *r_pre = NAN;
    if (!(pre_alvo > 0)) return -1;
    for (int k = 0; k < n; k++) {
        if (isnan(pre_irmao[k]) || pre_irmao[k] < piso) continue;
        double r = pre_alvo / pre_irmao[k], d = fabs(log(r));
        if (melhor < 0 || d < dm) { melhor = k; dm = d; *r_pre = r; }
    }
    return melhor;
}

/* Da para julgar o ritmo deste candidato? Fora destas condicoes a banda natural
 * da fase 0 nao garante nada e o juiz fica sem medida, sem veto.
 *
 *   L      MBs do trecho, m1 - m0
 *   E      bytes que o irmao gasta no trecho (NAN se nao alcanca)
 *   r_pre  razao antes do bit contra o irmao escolhido (NAN se nenhum)
 *
 * Devolve: RITMO_OK (medivel) ou o motivo -- RITMO_SEM_IRMAO, RITMO_NAO_ACOMPANHA
 * (r_pre fora de [0,8; 1,25]), RITMO_CURTO (< 240 MBs, duas fileiras) ou
 * RITMO_LISO (irmao com < 1 byte por MB: fade, tarja, skip puro; ali a escolha
 * de skip varia de quadro para quadro). */
int ritmo_medivel(int L, double E, double r_pre) {
    if (isnan(r_pre)) return RITMO_SEM_IRMAO;
    if (r_pre < RITMO_PRE_LO || r_pre > RITMO_PRE_HI) return RITMO_NAO_ACOMPANHA;
    if (L < RITMO_CURTO_MBS) return RITMO_CURTO;
    if (isnan(E) || E < RITMO_LISO_BPM * L) return RITMO_LISO;
    return RITMO_OK;
}

/* O nivel pelos dois cortes. O candidato cortado em b0 + 0,4 E (e 0,6 E) ainda
 * alcanca m1 - 16? A verdade precisa de ~E bytes e, cortada antes, para antes.
 * Dois niveis porque ~1% dos trechos de B integros ficou abaixo de 0,4 na fase 0
 * (regioes baratas): abaixo de 0,4 reprova, de 0,4 a 0,6 vai para o olho.
 *
 *   chega_reprova  1 se alcancou com o corte em 0,4 E
 *   chega_duvida   1 se alcancou com o corte em 0,6 E
 *
 * Devolve: RITMO_REPROVA, RITMO_DUVIDA ou RITMO_OK. */
int ritmo_nivel(int chega_reprova, int chega_duvida) {
    if (chega_reprova) return RITMO_REPROVA;
    if (chega_duvida) return RITMO_DUVIDA;
    return RITMO_OK;
}

/* ---- juiz do acaso (docs/LABORATORIO.md 2g) ----
 *
 * MELHOR so quer dizer "o melhor da lista", e numa lista em que todos estao
 * errados alguem e o primeiro. Caminho errado do CABAC morre cedo, com cauda
 * quase exponencial, e a propria lista do `avanco`, que e quase toda de
 * caminhos errados, mede essa cauda no quadro julgado. Por isso nao ha numero
 * trazido de outro quadro. */

/* Quantos dos outros candidatos chegariam por acaso ao avanco deste: a cauda
 * exponencial ajustada aos 10% maiores da lista, sem o julgado. E um indice, nao
 * uma probabilidade calibrada: a cauda real e um pouco mais pesada, e no
 * laboratorio o melhor falso deu menos de 0,01 em 4 de 32 listas.
 *
 *   x  o avanco de cada candidato, em ordem DECRESCENTE
 *   n  quantos
 *   j  qual e o julgado
 *
 * Devolve: os esperados com avanco >= x[j], no maximo n; NAN com menos de
 * ACASO_MIN_LISTA candidatos alem do julgado. */
double acaso_esperados(const double *x, int n, int j) {
    int m = n - 1;
    if (m < ACASO_MIN_LISTA) return NAN;
    int k = m / 10 > 20 ? m / 10 : 20;
    double u = x[k < j ? k : k + 1], soma = 0;   /* o k-esimo dos outros */
    for (int i = 0, c = 0; c < k; i++) {
        if (i == j) continue;
        soma += x[i] - u; c++;
    }
    double b = soma / k;
    if (b <= 0) return x[j] > u ? 0 : n;         /* cauda sem espalhamento */
    double e = k * exp(-(x[j] - u) / b);
    return e < n ? e : n;
}
