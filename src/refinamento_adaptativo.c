#include "refinamento_adaptativo.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

enum { AMOSTRAS = 32 };
typedef struct {
  float a, b, corte;
  double arco, giro, prioridade;
} Trecho;

/* A tabela é local ao intervalo. O corte interpola a metade do arco
 * acumulado, inclusive quando a velocidade paramétrica varia. */
static Trecho medir(const BSplineTopologia *s, float a, float b){
  Trecho t = {.a = a, .b = b, .corte = a + (b-a)*.5f};
  double soma[AMOSTRAS+1] = {0};
  ponto anterior = bspline_topologia_avaliar(s,a);
  double vx = 0, vy = 0;
  for(int i = 1; i <= AMOSTRAS; i++){
    float u = i == AMOSTRAS ? b : a + (b-a)*((float)i/AMOSTRAS);
    ponto p = bspline_topologia_avaliar(s,u);
    double x = (double)p.point[0] - anterior.point[0];
    double y = (double)p.point[1] - anterior.point[1];
    double d = hypot(x,y);
    soma[i] = soma[i-1] + d;
    if(d > 0){
      if(vx || vy){ t.giro += atan2(fabs(vx*y-vy*x), vx*x+vy*y); }
      vx = x;
      vy = y;
    }
    anterior = p;
  }
  t.arco = soma[AMOSTRAS];
  for(int i = 1; i <= AMOSTRAS && t.arco > 0; i++){
    if(soma[i] >= t.arco/2 && soma[i] > soma[i-1]){
      double f = (t.arco/2-soma[i-1])/(soma[i]-soma[i-1]);
      float corte = (float)(a + (b-a)*(i-1+f)/AMOSTRAS);
      if(corte > a && corte < b){ t.corte = corte; }
      break;
    }
  }
  return t;
}

static int precede(Trecho a, Trecho b){
  return a.prioridade > b.prioridade ||
         (a.prioridade == b.prioridade && a.a < b.a);
}

static void inserir(Trecho *fila, int *n, Trecho t, double arco, double giro){
  if(!(t.corte > t.a && t.corte < t.b)){ return; }
  t.prioridade = arco > 0 ? .6*t.arco/arco + .4*t.giro/giro : t.b-t.a;
  int i = (*n)++;
  while(i && precede(t, fila[(i-1)/2])){
    fila[i] = fila[(i-1)/2];
    i = (i-1)/2;
  }
  fila[i] = t;
}

static Trecho extrair(Trecho *fila, int *n){
  Trecho maior = fila[0], ultimo = fila[--*n];
  int i = 0;
  while(i < *n/2){
    int j = 2*i+1;
    if(j+1 < *n && precede(fila[j+1],fila[j])){ j++; }
    if(!precede(fila[j],ultimo)){ break; }
    fila[i] = fila[j];
    i = j;
  }
  fila[i] = ultimo;
  return maior;
}

int refinamento_planejar(const BSplineTopologia *s, int quantidade, float *nos){
  if(!s || !s->nos || !s->controles.data || s->grau != 3 || quantidade < 0 ||
     (quantidade && !nos) || s->quantidade_nos < 4 ||
     quantidade > INT_MAX-s->quantidade_nos){ return -1; }
  if(!quantidade){ return 0; }
  size_t capacidade = (size_t)s->quantidade_nos + quantidade;
  if(capacidade > SIZE_MAX/sizeof(Trecho)){ return -1; }
  Trecho *fila = malloc(capacidade*sizeof(*fila));
  if(!fila){ return -1; }
  double arco = 0, giro = 0;
  int total = 0, n = 0;
  float a,b;
  while(!bspline_topologia_obter_span(s,total,&a,&b,NULL)){
    Trecho t = medir(s,a,b);
    if(!isfinite(t.arco) || !isfinite(t.giro)){ free(fila); return -1; }
    fila[total++] = t;
    arco += t.arco;
    giro += t.giro;
  }
  /* Não amplificar o ruído angular de curvas quase retas. */
  giro = fmax(giro, 3.141592653589793);
  for(int i = 0; i < total; i++){ inserir(fila,&n,fila[i],arco,giro); }
  for(int i = 0; i < quantidade; i++){
    if(!n){ free(fila); return -1; }
    Trecho t = extrair(fila,&n);
    nos[i] = t.corte;
    if(i+1 < quantidade){
      inserir(fila,&n,medir(s,t.a,t.corte),arco,giro);
      inserir(fila,&n,medir(s,t.corte,t.b),arco,giro);
    }
  }
  free(fila);
  return 0;
}

int refinamento_aplicar(BSplineTopologia *s, int alvo){
  if(!s || alvo < s->controles.quantidade_atual || alvo < 4){ return -1; }
  int n = alvo - s->controles.quantidade_atual;
  if(!n){ return 0; }
  if((size_t)n > SIZE_MAX/sizeof(float)){ return -1; }
  float *nos = malloc((size_t)n*sizeof(*nos));
  if(!nos){ return -1; }
  int rc = refinamento_planejar(s,n,nos);
  if(!rc){ rc = inserir_nos_oslo(s,nos,n); }
  free(nos);
  return rc;
}
