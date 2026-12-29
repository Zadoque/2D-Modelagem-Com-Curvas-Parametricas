#define _POSIX_C_SOURCE 200809L
#include "geometria_curvas.h"
#include "curvas/curva_generica.h"
#include "curvas/bezier.h"
#include "curvas/bspline.h"
#include "curvas/catmullrom.h"
#include "curvas/hermite.h"
#include <stdlib.h>
#include <time.h>
#include <float.h>
#include <math.h>
#include <limits.h>
#include <stdint.h>

typedef int (*Gerador)(ponto, ponto, ponto, ponto, Pontos *, AABB *, ponto *);

void geometria_curvas_init(GeometriaCurvas *g){
  pontos_init(&g->vertices, 100);
  g->faixas = NULL;
  g->quantidade_faixas = 0;
  g->capacidade_faixas = 0;
  g->fechado = 0;
}
void geometria_curvas_free(GeometriaCurvas *g){
  pontos_free(&g->vertices);
  free(g->faixas);
  g->faixas = NULL;
  g->quantidade_faixas = g->capacidade_faixas = 0;
}

static int reservar_faixa(GeometriaCurvas *g){
  if(g->quantidade_faixas < g->capacidade_faixas){
    return 0;
  }
  if(g->capacidade_faixas > INT_MAX / 2){ return -1; }
  int capacidade = g->capacidade_faixas ? g->capacidade_faixas * 2 : 16;
  if((size_t)capacidade > SIZE_MAX / sizeof(FaixaCurva)){ return -1; }
  FaixaCurva *novo = realloc(g->faixas, (size_t)capacidade * sizeof(*novo));
  if(!novo){
    return -1;
  }
  g->faixas = novo;
  g->capacidade_faixas = capacidade;
  return 0;
}

static int adicionar(GeometriaCurvas *g, Pontos *scratch, AABB_vec *boxes, const Pontos *c,
                     int inicio, Gerador gerar, ponto *ponto_final_saida){
  int n = c->quantidade_atual;
  AABB box = {0};
  box.segmento_indice = inicio;
  ponto ponto_final = {{0.0f, 0.0f, 1.0f}};
  if(gerar(c->data[inicio % n], c->data[(inicio + 1) % n], c->data[(inicio + 2) % n],
        c->data[(inicio + 3) % n], scratch, &box, &ponto_final)){ return -1; }
  if(isfinite(ponto_final.point[0]) && isfinite(ponto_final.point[1])){
    box.x_min = fminf(box.x_min, ponto_final.point[0]);
    box.y_min = fminf(box.y_min, ponto_final.point[1]);
    box.x_max = fmaxf(box.x_max, ponto_final.point[0]);
    box.y_max = fmaxf(box.y_max, ponto_final.point[1]);
  }
  if(ponto_final_saida){ *ponto_final_saida = ponto_final; }
  if(reservar_faixa(g) || aabb_vec_push(boxes, box)){
    return -1;
  }
  FaixaCurva faixa = {.inicio = g->vertices.quantidade_atual,
                      .quantidade = scratch->quantidade_atual};
  faixa.extremo_final = ponto_final;
  for(int i = 0; i < scratch->quantidade_atual; i++){
    if(pontos_push(&g->vertices, scratch->data[i])){
      return -1;
    }
  }
  g->faixas[g->quantidade_faixas++] = faixa;
  return 0;
}

static int amostrar_span_bspline(GeometriaCurvas *g, const BSplineTopologia *spline, ponto inicio,
                                 ponto fim, float u_inicio, float u_fim, unsigned profundidade){
  float u_meio = u_inicio + (u_fim - u_inicio) * 0.5f;
  ponto meio = bspline_topologia_avaliar(spline, u_meio);
  if(profundidade >= 10 || u_meio == u_inicio || u_meio == u_fim ||
     bspline_trecho_plano(spline, u_inicio, u_fim, 0.1f)){
    return pontos_push(&g->vertices, fim);
  }
  if(amostrar_span_bspline(g, spline, inicio, meio, u_inicio, u_meio, profundidade + 1) != 0){
    return -1;
  }
  return amostrar_span_bspline(g, spline, meio, fim, u_meio, u_fim, profundidade + 1);
}
int geometria_curvas_atualizar(GeometriaCurvas *g, Pontos *scratch, AABB_vec *boxes,
                               const Pontos *c, Curva tipo, int fechado){
  struct timespec inicio, fim;
  clock_gettime(CLOCK_MONOTONIC, &inicio);
  curva_subdivisao_iniciar_medicao();
  g->vertices.quantidade_atual = 0;
  g->quantidade_faixas = 0;
  g->fechado = fechado;
  boxes->quantidade = 0;
  int n = c->quantidade_atual;
  if(n < 4){
    return 0;
  }
  Gerador gerar;
  ponto ponto_final = {{0.0f, 0.0f, 1.0f}};
  int possui_segmento = 0;
  int fechamento_bezier_incompleto;
  int passo = 1;
  switch(tipo){
  case MODO_CURVA_HERMITE:
    gerar = gerar_curva_hermite;
    break;
  case MODO_CURVA_CATMULLROM:
    gerar = gerar_curva_catmullrom;
    break;
  case MODO_CURVA_BSPLINE:
    gerar = gerar_curva_bspline;
    break;
  default:
    gerar = gerar_curva_bezier;
    passo = 3;
    break;
  }
  for(int i = 0; i <= n - 4; i += passo){
    if(adicionar(g, scratch, boxes, c, i, gerar, &ponto_final)){
      return -1;
    }
    possui_segmento = 1;
  }
  if(fechado){
    if(tipo == MODO_CURVA_BEZIER){
      if(n % 3 == 0 && adicionar(g, scratch, boxes, c, n - 3, gerar, &ponto_final)){
        return -1;
      }
      possui_segmento = n % 3 == 0 || possui_segmento;
    } else {
      for(int i = n - 3; i < n; i++){
        if(adicionar(g, scratch, boxes, c, i, gerar, &ponto_final)){
          return -1;
        }
        possui_segmento = 1;
      }
    }
  }
  fechamento_bezier_incompleto = fechado && tipo == MODO_CURVA_BEZIER && n % 3 != 0;
  if(possui_segmento && (!fechado || fechamento_bezier_incompleto)){
    if(pontos_push(&g->vertices, ponto_final)){
      return -1;
    }
    g->faixas[g->quantidade_faixas - 1].quantidade++;
  }
  clock_gettime(CLOCK_MONOTONIC, &fim);
  double ms = (fim.tv_sec - inicio.tv_sec) * 1000.0 + (fim.tv_nsec - inicio.tv_nsec) / 1000000.0;
  curva_subdivisao_ajustar_orcamento(ms, (size_t)g->quantidade_faixas);
  return 0;
}

int geometria_curvas_atualizar_bspline_topologica(GeometriaCurvas *g, AABB_vec *boxes,
                                                   const BSplineTopologia *spline){
  if(!g || !boxes || !spline || spline->grau != 3 || spline->controles.quantidade_atual < 4){
    return -1;
  }
  g->vertices.quantidade_atual = 0;
  g->quantidade_faixas = 0;
  g->fechado = spline->fechado;
  boxes->quantidade = 0;
  for(int ordinal = 0;; ordinal++){
    float inicio, fim;
    int indice_no;
    if(bspline_topologia_obter_span(spline, ordinal, &inicio, &fim, &indice_no) != 0){
      break;
    }
    AABB box = {0};
    box.x_min = box.y_min = FLT_MAX;
    box.x_max = box.y_max = -FLT_MAX;
    box.segmento_indice = ordinal;
    for(int i = indice_no - (int)spline->grau; i <= indice_no; i++){
      int indice_controle = i;
      if(spline->fechado){
        indice_controle %= spline->controles.quantidade_atual;
        if(indice_controle < 0){ indice_controle += spline->controles.quantidade_atual; }
      }
      ponto controle = spline->controles.data[indice_controle];
      if(controle.point[0] < box.x_min){ box.x_min = controle.point[0]; }
      if(controle.point[0] > box.x_max){ box.x_max = controle.point[0]; }
      if(controle.point[1] < box.y_min){ box.y_min = controle.point[1]; }
      if(controle.point[1] > box.y_max){ box.y_max = controle.point[1]; }
    }
    box.esq_x_min = box.dir_x_min = box.x_min;
    box.esq_x_max = box.dir_x_max = box.x_max;
    box.esq_y_min = box.dir_y_min = box.y_min;
    box.esq_y_max = box.dir_y_max = box.y_max;
    if(reservar_faixa(g) || aabb_vec_push(boxes, box)){
      return -1;
    }
    FaixaCurva faixa = {.inicio = g->vertices.quantidade_atual, .quantidade = 0};
    ponto ponto_inicio = bspline_topologia_avaliar(spline, inicio);
    ponto ponto_fim = bspline_topologia_avaliar(spline, fim);
    /* A junção pertence às duas faixas, mas ocupa um único vértice. */
    if(ordinal > 0){ faixa.inicio--; }
    if(ordinal == 0 && pontos_push(&g->vertices, ponto_inicio) != 0){
      return -1;
    }
    if(amostrar_span_bspline(g, spline, ponto_inicio, ponto_fim, inicio, fim, 0) != 0){
      return -1;
    }
    faixa.quantidade = g->vertices.quantidade_atual - faixa.inicio;
    faixa.extremo_final = ponto_fim;
    g->faixas[g->quantidade_faixas++] = faixa;
  }
  if(g->fechado && g->quantidade_faixas){
    /* GL_LINE_LOOP já fecha o traço. O extremo fica nos metadados. */
    g->vertices.quantidade_atual--;
    g->faixas[g->quantidade_faixas - 1].quantidade--;
  }
  return 0;
}

int geometria_aabb_visual(const GeometriaCurvas *g, int indice, AABB *box){
  if(!g || !box || indice < 0 || indice >= g->quantidade_faixas){ return -1; }
  FaixaCurva f = g->faixas[indice];
  if(f.inicio < 0 || f.quantidade <= 0 ||
     f.inicio > g->vertices.quantidade_atual - f.quantidade){ return -1; }
  *box = (AABB){.segmento_indice = indice};
  reset_box(box);
  for(int i = 0; i <= f.quantidade; i++){
    ponto p = i == f.quantidade ? f.extremo_final : g->vertices.data[f.inicio + i];
    box->x_min = fminf(box->x_min, p.point[0]);
    box->x_max = fmaxf(box->x_max, p.point[0]);
    box->y_min = fminf(box->y_min, p.point[1]);
    box->y_max = fmaxf(box->y_max, p.point[1]);
  }
  return 0;
}
