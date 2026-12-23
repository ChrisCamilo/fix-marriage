/* pares_falhos.c -- os pares e triplas de trocas que NAO fecham dizem onde esta o erro?
 *
 * Num quadro P ou B integro, a partir de um ponto sorteado, troca bits ao acaso com distancia media
 * dada (28 bits = os 3,5% de um bloco ruim). Depois faz a busca do leitor_pb.c desde o comeco do dano
 * ate onde a leitura morre e guarda, para cada bit da janela, ate onde chegaram a troca dele sozinha,
 * os pares e as triplas em que ele e a 1a troca. O pares_falhos.py mede se isso aponta o 1o erro.
 *
 * uso: pares_falhos <rbsp> <bit0> <qp> <B> <cabac_init_idc> <n0> <n1> <distancia media> <casos> <semente> <triplas>
 *        rbsp ... n1  como na lista do guia_pb.py; triplas: quantas sortear por caso, 0 = nenhuma
 * saida, posicoes em bits desde o comeco do dano:
 *   C caso inicio janela pares vivos distintos   vivos: pares que passam do MB da 2a troca;
 *                                                distintos: estados do leitor diferentes entre eles
 *   b caso bit erro primeiro morte1 pares media p90 max pares2 media2 triplas media max
 *                                                pares2: aqueles em que o bit e a 2a troca
 * Caso com janela de JAN bits ou mais e sorteado de novo. So le o rbsp; nada e gravado.
 *
 * Compilar: gcc -O3 -march=native -fopenmp -o $SB/pares_falhos.exe tools/lab/pares_falhos.c -lm */
#include "leitor_pb.h"
#include <omp.h>
#include <math.h>
#define JAN 2500
static unsigned long long r0; static double rnd(void){ r0^=r0<<13; r0^=r0>>7; r0^=r0<<17; return (r0>>11)/9007199254740992.0; }
/* resumo do estado do leitor, campo a campo: os bytes de enchimento das structs sao lixo e mudam a cada corrida */
static unsigned long long soma(unsigned long long h, const void *q, size_t n) { const unsigned char *p = q; while (n--) { h ^= *p++; h *= 1099511628211ULL; } return h; }
static unsigned long long soma_viz(unsigned long long h, const Viz *z) { return soma(soma(h, z, offsetof(Viz, mvd) + sizeof z->mvd), &z->cbf, sizeof z->cbf); }
static unsigned long long soma_v(unsigned long long h, const V *z) { return soma(soma(h, &z->r, 1), &z->x, 2*sizeof z->x); }
static unsigned long long hs(const P *s) {
    unsigned long long h = soma(14695981039346656037ULL, s, offsetof(P, cima)); for (int i = 0; i < W; i++) h = soma_viz(h, &s->cima[i]);
    h = soma_viz(h, &s->esq); h = soma(h, &s->mb, sizeof s->mb); h = soma(h, &s->dq, sizeof s->dq); if (TB) return h;
    for (int i = 0; i < W; i++) h = soma_v(soma_v(h, &s->vc[i][0]), &s->vc[i][1]);
    return soma_v(soma_v(soma_v(h, &s->ve[0]), &s->ve[1]), &s->vd); }
static inline long corre(P*w){ while(!w->morto&&w->mb<W*H){le_mb(w); if(w->pos>nbits+9)w->morto=1;} return w->pos; }
static int ci(const void*a,const void*b){int x=*(int*)a,y=*(int*)b;return (x>y)-(x<y);}
static int cu(const void*a,const void*b){unsigned long long x=*(unsigned long long*)a,y=*(unsigned long long*)b;return (x>y)-(x<y);}
int main(int c,char**v){
  long n; dado=le(v[1],&n); while(n&&!dado[n-1])n--; nbits=8*n;
  long b0=atol(v[2]); QP=atoi(v[3]);TB=atoi(v[4]);MODELO=atoi(v[5]);NR[0]=atoi(v[6]);NR[1]=atoi(v[7]);
  double g=atof(v[8]); int casos=atoi(v[9]); r0=88172645463325252ULL^(atoll(v[10])*2654435761ULL); long mt=atol(v[11]); for(int i=0;i<20;i++)rnd();
  u8*bom=malloc(n+16); memcpy(bom,dado,n+16); P*ck=malloc(sizeof(P)*(W*H+1));
  for(int k=0,t=0;k<casos&&t<casos*6;t++){
    memcpy(dado,bom,n+16); long s0=b0+1000+(long)(rnd()*(nbits-b0-1000-25000)); 
    static u8 er[JAN]; memset(er,0,sizeof er); long x=s0-1, e1=-1;
    for(;;){ x+=1+(long)(log(1-rnd())/log(1-1/g)); if(x>=nbits-100||x>s0+60000)break; dado[x>>3]^=128>>(x&7); if(e1<0)e1=x; if(x-s0<JAN)er[x-s0]=1; }
    P s; tr=NULL; inicia(&s,b0); int d=0; for(;;){ d=s.mb; ck[d]=s; if(d==W*H)break; le_mb(&s); if(s.morto)break; }
    long D=s.pos; if(d==W*H||D-s0>=JAN||D<=e1) continue; int N=D-s0; k++;
    static long m1[JAN]; static double mp[JAN],mt3[JAN]; static int np[JAN],p90[JAN],mx[JAN],nt[JAN],x3[JAN]; static double sg[JAN]; static int ns[JAN]; memset(sg,0,sizeof sg);memset(ns,0,sizeof ns);
    long vivos=0; size_t cap=1<<22; unsigned long long*hh=malloc(cap*8); long nh=0; long tot=0;
    /* mortes de 1 troca, para estimar quantas triplas ha */
    #pragma omp parallel for schedule(dynamic,4) reduction(+:tot)
    for(int i=0;i<N;i++){ T t={{s0+i},1}; tr=&t; P w; int a=0,b=d; while(a<b){int m=(a+b+1)/2; if(ck[m].pos<=s0+i)a=m; else b=m-1;} copia(&w,&ck[a]); m1[i]=corre(&w); tr=NULL; long q=m1[i]-s0-i; tot+=q*q/2; }
    double pr= mt>0 ? (double)mt/(tot+1) : 0; if(pr>1)pr=1;
    #pragma omp parallel for schedule(dynamic,1) reduction(+:vivos)
    for(int i=0;i<N;i++){ long u=s0+i; T t={{u},1}; P G; int a=0,b=d; while(a<b){int m=(a+b+1)/2; if(ck[m].pos<=u)a=m; else b=m-1;} copia(&G,&ck[a]);
      unsigned long long z=u*0x9E3779B97F4A7C15ULL+k; int cp=0,*dp=malloc(sizeof(int)*(m1[i]-u+2)); double sp=0,st=0; int n3=0,mx3=0; long q=u+1; P g0;
      while(!G.morto&&G.mb<W*H){ copia(&g0,&G); tr=&t; le_mb(&G); if(G.pos>nbits+9)G.morto=1;
        for(;q<G.pos&&q<nbits;q++){ T t2={{u,q},2}; tr=&t2; P w; copia(&w,&g0); int h=0; P w0;
          long r=q+1; long fim;
          while(!w.morto&&w.mb<W*H){ copia(&w0,&w); tr=&t2; le_mb(&w); if(w.pos>nbits+9)w.morto=1;
            if(!h&&w.pos>q){ h=1; if(!w.morto){ vivos++; unsigned long long y=hs(&w); long j;
              #pragma omp atomic capture
              j=nh++;
              if((size_t)j<cap)hh[j]=y; } }
            for(;r<w.pos&&r<nbits;r++){ z^=z<<13;z^=z>>7;z^=z<<17; if((z>>11)/9007199254740992.0>=pr)continue; T t3={{u,q,r},3}; tr=&t3; P y; copia(&y,&w0); int f=corre(&y)-s0; st+=f; n3++; if(f>mx3)mx3=f; } }
          fim=w.pos-s0; dp[cp++]=fim; sp+=fim; if(q-s0<N){
            #pragma omp atomic
            sg[q-s0]+=fim;
            #pragma omp atomic
            ns[q-s0]++; } } }
      qsort(dp,cp,sizeof(int),ci); np[i]=cp; mp[i]=cp?sp/cp:0; p90[i]=cp?dp[(int)(cp*.9)]:0; mx[i]=cp?dp[cp-1]:0; nt[i]=n3; mt3[i]=n3?st/n3:0; x3[i]=mx3; free(dp); tr=NULL; }
    long m=nh<(long)cap?nh:cap; qsort(hh,m,8,cu); long di=0; for(long i=0;i<m;i++)di+=!i||hh[i]!=hh[i-1]; free(hh); long pares=0; for(int i=0;i<N;i++)pares+=np[i];
    printf("C %d %ld %d %ld %ld %ld\n",k,s0,N,pares,vivos,di);
    for(int i=0;i<N;i++)printf("b %d %d %d %d %ld %d %.2f %d %d %d %.2f %d %.2f %d\n",k,i,er[i],s0+i==e1,m1[i]-s0,np[i],mp[i],p90[i],mx[i],ns[i],ns[i]?sg[i]/ns[i]:0,nt[i],mt3[i],x3[i]);
    fflush(stdout);
  }
  return 0; }
