#include "bspline_topologia.h"
#include "curvas/utils.h"
#include <float.h>
#include <math.h>

static ResultadoPicking refinar_span(const BSplineTopologia *spline, int ordinal, ponto mouse,
                                     float tolerancia, ResultadoPicking melhor){
  float inicio, fim;
  if(bspline_topologia_obter_span(spline, ordinal, &inicio, &fim, NULL) != 0){
    return melhor;
  }
  ponto anterior = bspline_topologia_avaliar(spline, inicio);
  for(int amostra = 1; amostra <= 64; amostra++){
    float fracao = (float)amostra / 64.0f;
    ponto atual = bspline_topologia_avaliar(spline, inicio + (fim - inicio) * fracao);
    float dx = atual.point[0] - anterior.point[0];
    float dy = atual.point[1] - anterior.point[1];
    float comprimento2 = dx * dx + dy * dy;
    float projecao = comprimento2 > 1e-8f ?
                          ((mouse.point[0] - anterior.point[0]) * dx +
                           (mouse.point[1] - anterior.point[1]) * dy) / comprimento2 :
                          0.0f;
    projecao = fmaxf(0.0f, fminf(1.0f, projecao));
    float px = anterior.point[0] + projecao * dx;
    float py = anterior.point[1] + projecao * dy;
    float erro_x = mouse.point[0] - px;
    float erro_y = mouse.point[1] - py;
    float distancia = sqrtf(erro_x * erro_x + erro_y * erro_y);
    if(distancia <= tolerancia && distancia < melhor.distancia){
      melhor.segmento_indice = ordinal;
      melhor.t = inicio + (fim - inicio) * ((float)(amostra - 1) + projecao) / 64.0f;
      melhor.distancia = distancia;
    }
    anterior = atual;
  }
  return melhor;
}

static ResultadoPicking percorrer_arvore(const BSplineTopologia *spline, const AABBTREE *no,
                                         ponto mouse, float tolerancia, ResultadoPicking melhor){
  if(!no || dist_mouse_aabb(mouse, no->box) > tolerancia ||
     dist_mouse_aabb(mouse, no->box) > melhor.distancia){
    return melhor;
  }
  if(!no->esquerda && !no->direita){
    return refinar_span(spline, no->box.segmento_indice, mouse, tolerancia, melhor);
  }
  float esquerda = no->esquerda ? dist_mouse_aabb(mouse, no->esquerda->box) : FLT_MAX;
  float direita = no->direita ? dist_mouse_aabb(mouse, no->direita->box) : FLT_MAX;
  const AABBTREE *primeiro = esquerda <= direita ? no->esquerda : no->direita;
  const AABBTREE *segundo = esquerda <= direita ? no->direita : no->esquerda;
  melhor = percorrer_arvore(spline, primeiro, mouse, tolerancia, melhor);
  return percorrer_arvore(spline, segundo, mouse, tolerancia, melhor);
}

ResultadoPicking bspline_topologia_picking_arvore(const BSplineTopologia *spline,
                                                   const AABBTREE *arvore, ponto mouse,
                                                   float tolerancia){
  ResultadoPicking sem = {-1, 0.0f, FLT_MAX};
  if(!spline || !arvore || !isfinite(mouse.point[0]) || !isfinite(mouse.point[1]) ||
     tolerancia < 0.0f){
    return sem;
  }
  return percorrer_arvore(spline, arvore, mouse, tolerancia, sem);
}

ResultadoPicking bspline_topologia_picking(const BSplineTopologia *spline, ponto mouse,
                                           float tolerancia){
  ResultadoPicking melhor = {-1, 0.0f, FLT_MAX};
  if(!spline || !isfinite(mouse.point[0]) || !isfinite(mouse.point[1]) || tolerancia < 0.0f){
    return melhor;
  }
  for(int ordinal = 0;; ordinal++){
    float inicio, fim;
    if(bspline_topologia_obter_span(spline, ordinal, &inicio, &fim, NULL) != 0){
      break;
    }
    melhor = refinar_span(spline, ordinal, mouse, tolerancia, melhor);
  }
  return melhor;
}
