#include "refinamento_adaptativo.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void verificar_plano(int fechado){
  Pontos pontos = {0};
  BSplineTopologia s = {0};
  for(int i = 0; i < 8; i++){
    ponto p = {{100*cosf(i), 50*sinf(3*i), 1}};
    assert(!pontos_push(&pontos,p));
  }
  assert(!(fechado ? bspline_topologia_inicializar_uniforme_fechada(&s,&pontos,3) :
                     bspline_topologia_inicializar_uniforme_aberta(&s,&pontos,3)));
  float curto[4], longo[24];
  assert(!refinamento_planejar(&s,4,curto));
  assert(!refinamento_planejar(&s,24,longo));
  for(int i = 0; i < 4; i++){ assert(curto[i] == longo[i]); }
  ponto antes[1001];
  float fim = fechado ? 8 : 5;
  for(int i = 0; i <= 1000; i++){ antes[i] = bspline_topologia_avaliar(&s,fim*i/1000); }
  assert(!refinamento_aplicar(&s,32));
  assert(!refinamento_aplicar(&s,48));
  assert(s.controles.quantidade_atual == 48);
  for(int i = 0; i <= 1000; i++){
    assert(calcula_distancia(antes[i],bspline_topologia_avaliar(&s,fim*i/1000)) < .001f);
  }
  bspline_topologia_liberar(&s);
  pontos_free(&pontos);
}

int main(void){
  verificar_plano(0);
  verificar_plano(1);
  Pontos pontos = {0};
  BSplineTopologia s = {0};
  for(int i = 0; i < 4; i++){ assert(!pontos_push(&pontos,(ponto){{0,0,1}})); }
  assert(!bspline_topologia_inicializar_uniforme_aberta(&s,&pontos,3));
  float u;
  assert(!refinamento_planejar(&s,1,&u) && u == .5f);
  /* x(u) = 100 u³. Metade do arco não coincide com u = 0,5. */
  s.controles.data[3].point[0] = 600;
  assert(!refinamento_planejar(&s,1,&u) && fabsf(u-cbrtf(.5f)) < .001f);
  bspline_topologia_liberar(&s);
  for(int i = 0; i < 4; i++){ pontos.data[i].point[0] = i*100; }
  assert(!pontos_push(&pontos,(ponto){{200,60,1}}));
  assert(!bspline_topologia_inicializar_uniforme_aberta(&s,&pontos,3));
  /* A volta no segundo trecho supera a prioridade da reta mais longa. */
  assert(!refinamento_planejar(&s,1,&u) && u > 1 && u < 2);
  bspline_topologia_liberar(&s);
  pontos_free(&pontos);
  puts("test_refinamento: OK");
}
