#define _POSIX_C_SOURCE 200809L
#include "densidade.h"
#include "refinamento_adaptativo.h"
#include <math.h>
#include <stdio.h>
#include <time.h>

static double tempo_us(void){
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec*1e6 + t.tv_nsec/1e3;
}

static int comparar(const BSplineTopologia *base, int nivel, int adaptativo){
  BSplineTopologia s = {0};
  int alvo = densidade_meta(base->controles.quantidade_atual,nivel);
  double inicio = tempo_us();
  if(bspline_topologia_copiar(base,&s)){ return -1; }
  int rc = 0;
  if(adaptativo){
    rc = refinamento_aplicar(&s,alvo);
  } else if(nivel){
    float nos[12];
    int n = bspline_topologia_candidatos_insercao_todos(&s,densidade_limiar_por_posicao(nivel),nos,12);
    rc = n > 0 ? inserir_nos_oslo(&s,nos,n) : n;
  }
  double tempo = tempo_us()-inicio;
  float erro = 0;
  for(int i = 0; !rc && i <= 1000; i++){
    float u = (base->fechado ? 8.f : 5.f)*i/1000;
    float d = calcula_distancia(bspline_topologia_avaliar(base,u),bspline_topologia_avaliar(&s,u));
    if(!isfinite(d)){ rc = -1; }
    erro = fmaxf(erro,d);
  }
  int total = s.controles.quantidade_atual;
  printf("%s,%s,%d,%d,%.2f,%.8f\n",base->fechado ? "fechada" : "aberta",
         adaptativo ? "adaptativo" : "distancia",nivel+1,total,tempo,erro);
  bspline_topologia_liberar(&s);
  return rc || erro > .001f || (adaptativo && total != alvo);
}

int main(void){
  ponto dados[] = {{{0,0,1}},{{240,0,1}},{{400,20,1}},{{530,80,1}},
                   {{510,260,1}},{{320,290,1}},{{110,220,1}},{{0,160,1}}};
  Pontos pontos = {.data = dados, .quantidade_atual = 8, .quantidade_max = 8};
  puts("curva,metodo,nivel,controles,tempo_us,desvio_max_amostrado");
  int falha = 0;
  for(int f = 0; f <= 1; f++){
    BSplineTopologia base = {0};
    if(f ? bspline_topologia_inicializar_uniforme_fechada(&base,&pontos,3) :
           bspline_topologia_inicializar_uniforme_aberta(&base,&pontos,3)){ return 1; }
    for(int i = 0; i < DENSIDADE_POSICOES; i++){
      falha |= comparar(&base,i,0);
      falha |= comparar(&base,i,1);
    }
    bspline_topologia_liberar(&base);
  }
  return falha != 0;
}
