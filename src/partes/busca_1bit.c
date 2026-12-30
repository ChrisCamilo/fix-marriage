/* busca_1bit.c -- parte do reparador.c: acha o byte culpado e testa um bit de cada vez, em sequencia.
 * Nao se compila sozinho: o reparador.c o inclui, na ordem que esta la. */

/* ---- busca do byte culpado ----
 *
 *   ancora, alvo  indices no index.txt; a cadeia vai de um ao outro
 *
 * Devolve: o byte ate onde o decodificador consumiu antes de falhar. Prefere a
 * conta do proprio log (tamanho - bytestream) e so cai na busca binaria por
 * truncamento quando o log nao informa.
 */
static int acha_corte(int ancora, int alvo) {
    /* 1) o proprio decoder costuma informar quantos bytes sobraram */
    decodifica(ancora, alvo, NULL, 0, NULL);
    int len = ix[alvo].size;
    if (log_bytestream >= 0 && log_bytestream < len)
        return len - (int)log_bytestream;
    /* 2) senao, busca binaria truncando o NAL do alvo */
    uint8_t *tmp = malloc(len);
    memcpy(tmp, arq + ix[alvo].off, len);
    decodifica(ancora, alvo, NULL, 0, NULL);
    int ref_oc = log_ocultados, ref_er = log_erros;
    int lo = 5, hi = len;
    while (lo < hi) {
        int md = (lo + hi) / 2;
        tmp[0] = (md - 4) >> 24; tmp[1] = (md - 4) >> 16;
        tmp[2] = (md - 4) >> 8;  tmp[3] = (md - 4);
        decodifica(ancora, alvo, tmp, md, NULL);
        if (log_ocultados == ref_oc && log_erros == ref_er) hi = md; else lo = md + 1;
    }
    free(tmp);
    return lo;
}

/* Procura um flip de 1 bit que faca a cadeia inteira ficar perfeita.
 * Devolve o offset no payload (>=0) e escreve o bit em *bit_out.
 *
 *   alvo     indice do quadro a consertar
 *   janela   quantos bytes em volta do corte varrer
 *   bit_out  recebe o bit achado, quando houver
 *
 * Devolve: o deslocamento do byte consertado, ou -1 se nao achou. GRAVA no
 * patches.txt quando acha -- e o unico caminho que escreve em fonte de verdade.
 */
static int repara(int alvo, int janela, int *bit_out) {
    int ancora = ancora_de(alvo);
    if (decodifica(ancora, alvo, NULL, 0, NULL) == 0) return -2;  /* ja esta bom */
    int corte = acha_corte(ancora, alvo);
    int len = ix[alvo].size;
    uint8_t *base = arq + ix[alvo].off;
    int ini = corte - janela; if (ini < 0) ini = 0;
    int fim = corte + 3;      if (fim > len) fim = len;
    for (int off = fim - 1; off >= ini; off--) {      /* do corte para tras */
        uint8_t o = base[off];
        for (int b = 0; b < 8; b++) {
            base[off] = o ^ (1 << b);
            if (decodifica(ancora, alvo, NULL, 0, NULL) == 0) {
                base[off] = o;
                *bit_out = b;
                return off;
            }
            base[off] = o;
        }
    }
    return -1;
}

/* Ate onde o decoder de fato consome a amostra.
 *
 * Para frame que termina cedo SEM erro, `acha_corte` nao serve: ele localiza
 * onde o decoder reclamou, e esse nao reclama. O ponto util e outro -- a partir
 * de onde corromper nao muda mais a imagem, o dado nao esta sendo lido. O
 * primeiro bit corrompido esta perto dessa fronteira, porque foi ele que fez o
 * decoder parar ali. Busca binaria: O(log n) decodificacoes.
 *
 *   alvo  indice do quadro
 *
 * Devolve: o byte a partir do qual truncar nao muda mais o resultado, ou seja,
 * ate onde o decodificador realmente le. Busca binaria por truncamento.
 */
static int acha_consumo(int alvo) {
    int len = ix[alvo].size;
    uint8_t *base = arq + ix[alvo].off;
    uint8_t *copia = malloc(len);
    memcpy(copia, base, len);
    /* O buffer tem que existir ANTES de desligar exigir_imagem: e ele que
     * habilita a captura, e sem captura o hash nunca muda e a busca binaria
     * colapsa no limite inferior. */
    if (!cap_buf) cap_buf = malloc((size_t)1920 * 1088);
    int salvo = exigir_imagem; exigir_imagem = 0;   /* aqui so importa a imagem */
    decodifica(alvo, alvo, NULL, 0, NULL);
    uint64_t h_ref = cap_hash;

    int lo = 5, hi = len;               /* menor p tal que corromper [p,len) nao muda nada */
    while (lo < hi) {
        int md = (lo + hi) / 2;
        memcpy(copia, base, len);
        for (int k = md; k < len; k++) copia[k] ^= 0xFF;
        decodifica(alvo, alvo, copia, len, NULL);
        if (cap_hash == h_ref) hi = md; else lo = md + 1;
    }
    exigir_imagem = salvo;
    free(copia);
    return lo;
}

/* Busca de 1 bit restrita a [ini,fim). Nao grava nada.
 *
 *   ancora, alvo      indices no index.txt
 *   ini, fim          a faixa de bytes a varrer, [ini, fim)
 *   off_out, bit_out  recebem o primeiro acerto
 *
 * Devolve: 1 se achou, 0 se nao. Para no PRIMEIRO acerto, entao serve para
 * decidir "existe solucao?" e nao para contar quantas.
 */
static int busca1(int ancora, int alvo, int ini, int fim, int *off_out, int *bit_out) {
    uint8_t *base = arq + ix[alvo].off;
    for (int off = fim - 1; off >= ini; off--) {
        uint8_t o = base[off];
        for (int b = 0; b < 8; b++) {
            base[off] = o ^ (1 << b);
            int r = decodifica(ancora, alvo, NULL, 0, NULL);
            base[off] = o;
            if (r == 0) { *off_out = off; *bit_out = b; return 1; }
        }
    }
    return 0;
}

/* Busca de 2 bits em [ini,fim). Custo C(n,2) decodificacoes: manter estreita. */
static int busca2(int ancora, int alvo, int ini, int fim,
                  int *o1, int *b1, int *o2, int *b2) {
    uint8_t *base = arq + ix[alvo].off;
    int nb = (fim - ini) * 8;
    for (int p = 0; p < nb; p++) {
        int f1 = ini + p / 8, t1 = p % 8;
        base[f1] ^= (1 << t1);
        for (int q = p + 1; q < nb; q++) {
            int f2 = ini + q / 8, t2 = q % 8;
            base[f2] ^= (1 << t2);
            int r = decodifica(ancora, alvo, NULL, 0, NULL);
            base[f2] ^= (1 << t2);
            if (r == 0) {
                base[f1] ^= (1 << t1);
                *o1 = f1; *b1 = t1; *o2 = f2; *b2 = t2;
                return 1;
            }
        }
        base[f1] ^= (1 << t1);
    }
    return 0;
}

/* Varre [ini,fim) SEM parar na primeira solucao e acumula todas.
 * Serve para responder se o conserto de 1 bit e unico: se houver mais de uma
 * solucao, o criterio de decodificacao perfeita nao distingue a correta. */
static int conta_solucoes(int ancora, int alvo, int ini, int fim,
                          int *offs, int *bits, int max, int *guardados) {
    uint8_t *base = arq + ix[alvo].off;
    int n = 0;
    for (int off = ini; off < fim; off++) {
        uint8_t o = base[off];
        for (int b = 0; b < 8; b++) {
            base[off] = o ^ (1 << b);
            int r = decodifica(ancora, alvo, NULL, 0, NULL);
            base[off] = o;
            if (r == 0) {
                if (*guardados < max) {
                    offs[*guardados] = off; bits[*guardados] = b; (*guardados)++;
                }
                n++;              /* conta todas, mesmo alem do que cabe guardar */
            }
        }
    }
    return n;
}
