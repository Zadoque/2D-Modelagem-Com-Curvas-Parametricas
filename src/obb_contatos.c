#include "obb_interno.h"
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>
#include <stdlib.h>

typedef struct {
  ponto ponto;
  float u;
} AmostraCurva;

typedef struct {
  AmostraCurva *dados;
  int quantidade;
  int capacidade;
} AmostrasCurva;

typedef struct {
  AmostrasCurva *por_span;
  int quantidade;
} CacheAmostrasCurva;

static int amostrar_span(const BSplineTopologia *spline, int segmento, float tolerancia,
                         AmostrasCurva *amostras);

static void amostras_liberar(AmostrasCurva *amostras){
  free(amostras->dados);
  *amostras = (AmostrasCurva){0};
}

static int cache_amostras_inicializar(CacheAmostrasCurva *cache, int quantidade){
  if(!cache || quantidade <= 0){ return -1; }
  cache->por_span = calloc((size_t)quantidade, sizeof(*cache->por_span));
  if(!cache->por_span){ return -1; }
  cache->quantidade = quantidade;
  return 0;
}

static void cache_amostras_liberar(CacheAmostrasCurva *cache){
  if(!cache){ return; }
  for(int i = 0; i < cache->quantidade; i++){
    amostras_liberar(&cache->por_span[i]);
  }
  free(cache->por_span);
  *cache = (CacheAmostrasCurva){0};
}

static AmostrasCurva *cache_amostras_obter(const BSplineTopologia *spline,
                                           int segmento, float tolerancia,
                                           CacheAmostrasCurva *cache){
  if(!cache || segmento < 0 || segmento >= cache->quantidade){ return NULL; }
  AmostrasCurva *amostras = &cache->por_span[segmento];
  if(amostras->dados == NULL && amostrar_span(spline, segmento, tolerancia, amostras) != 0){
    return NULL;
  }
  return amostras;
}

static int amostras_adicionar(AmostrasCurva *amostras, ponto ponto_atual, float u){
  if(amostras->quantidade == amostras->capacidade){
    int capacidade = amostras->capacidade ? amostras->capacidade * 2 : 16;
    AmostraCurva *novos = realloc(amostras->dados, (size_t)capacidade * sizeof(*novos));
    if(!novos){ return -1; }
    amostras->dados = novos;
    amostras->capacidade = capacidade;
  }
  amostras->dados[amostras->quantidade++] = (AmostraCurva){ponto_atual, u};
  return 0;
}

static int amostrar_intervalo(const BSplineTopologia *spline, float u0, ponto p0, float u1,
                              ponto p1, float tolerancia, int profundidade,
                              AmostrasCurva *amostras){
  float meio_u = (u0 + u1) * 0.5f;
  ponto meio = bspline_topologia_avaliar(spline, meio_u);
  if(profundidade >= 14 || meio_u == u0 || meio_u == u1 ||
     bspline_trecho_plano(spline, u0, u1, tolerancia * 0.25f)){
    return amostras_adicionar(amostras, p1, u1);
  }
  if(amostrar_intervalo(spline, u0, p0, meio_u, meio, tolerancia, profundidade + 1,
                        amostras) != 0){
    return -1;
  }
  return amostrar_intervalo(spline, meio_u, meio, u1, p1, tolerancia, profundidade + 1,
                            amostras);
}

static int amostrar_span(const BSplineTopologia *spline, int segmento, float tolerancia,
                         AmostrasCurva *amostras){
  float inicio, fim;
  if(bspline_topologia_obter_span(spline, segmento, &inicio, &fim, NULL) != 0){ return -1; }
  ponto primeiro = bspline_topologia_avaliar(spline, inicio);
  ponto ultimo = bspline_topologia_avaliar(spline, fim);
  if(amostras_adicionar(amostras, primeiro, inicio) != 0){ return -1; }
  return amostrar_intervalo(spline, inicio, primeiro, fim, ultimo, tolerancia, 0, amostras);
}

static float cruzar(ponto a, ponto b){
  return a.point[0] * b.point[1] - a.point[1] * b.point[0];
}

static float distancia2(ponto a, ponto b){
  float dx = a.point[0] - b.point[0];
  float dy = a.point[1] - b.point[1];
  return dx * dx + dy * dy;
}

static float projetar_parametro(ponto ponto_teste, ponto inicio, ponto fim){
  ponto direcao = subtrair(fim, inicio);
  float comprimento2 = produto(direcao, direcao);
  if(comprimento2 <= OBB_EPSILON){ return 0.0f; }
  return fmaxf(0.0f, fminf(1.0f, produto(subtrair(ponto_teste, inicio), direcao) / comprimento2));
}

static int intersectar_segmentos(ponto a, ponto b, ponto c, ponto d, float tolerancia,
                                 float *ta, float *tb, ponto *interseccao, int *tipo){
  ponto r = subtrair(b, a);
  ponto s = subtrair(d, c);
  ponto c_menos_a = subtrair(c, a);
  float denominador = cruzar(r, s);
  if(fabsf(denominador) <= OBB_EPSILON){
    float melhor_distancia2 = FLT_MAX;
    float melhor_a = 0.0f, melhor_b = 0.0f;
    float candidatos[4][2] = {{0.0f, projetar_parametro(a, c, d)},
                               {1.0f, projetar_parametro(b, c, d)},
                               {projetar_parametro(c, a, b), 0.0f},
                               {projetar_parametro(d, a, b), 1.0f}};
    for(int i = 0; i < 4; i++){
      ponto pa = somar_escalado(a, r, candidatos[i][0]);
      ponto pb = somar_escalado(c, s, candidatos[i][1]);
      float distancia_atual2 = distancia2(pa, pb);
      if(distancia_atual2 < melhor_distancia2){
        melhor_distancia2 = distancia_atual2;
        melhor_a = candidatos[i][0];
        melhor_b = candidatos[i][1];
      }
    }
    if(melhor_distancia2 > tolerancia * tolerancia){ return 0; }
    *ta = melhor_a;
    *tb = melhor_b;
    ponto pa = somar_escalado(a, r, melhor_a);
    ponto pb = somar_escalado(c, s, melhor_b);
    *interseccao = (ponto){{(pa.point[0] + pb.point[0]) * 0.5f,
                            (pa.point[1] + pb.point[1]) * 0.5f, 1.0f}};
    *tipo = fabsf(cruzar(c_menos_a, r)) <= tolerancia * fmaxf(1.0f, hypotf(r.point[0], r.point[1])) ?
                CONTATO_SOBREPOSTO : CONTATO_TANGENCIAL;
    return 1;
  }
  float parametro_a = cruzar(c_menos_a, s) / denominador;
  float parametro_b = cruzar(c_menos_a, r) / denominador;
  float margem_a = tolerancia / fmaxf(1.0f, hypotf(r.point[0], r.point[1]));
  float margem_b = tolerancia / fmaxf(1.0f, hypotf(s.point[0], s.point[1]));
  if(parametro_a < -margem_a || parametro_a > 1.0f + margem_a ||
     parametro_b < -margem_b || parametro_b > 1.0f + margem_b){
    return 0;
  }
  parametro_a = fmaxf(0.0f, fminf(1.0f, parametro_a));
  parametro_b = fmaxf(0.0f, fminf(1.0f, parametro_b));
  *ta = parametro_a;
  *tb = parametro_b;
  *interseccao = somar_escalado(a, r, parametro_a);
  *tipo = CONTATO_TRANSVERSAL;
  return 1;
}

static int contato_e_juncao(const BSplineTopologia *spline, int spans,
                            int a, int b, float u_a, float u_b){
  int adjacentes = abs(a - b) == 1 || (spline->fechado && abs(a - b) == spans - 1);
  if(!adjacentes){ return 0; }
  int anterior = a;
  int posterior = b;
  if(spline->fechado && a == 0 && b == spans - 1){
    anterior = b;
    posterior = a;
  }
  float inicio_anterior, fim_anterior, inicio_posterior, fim_posterior;
  if(bspline_topologia_obter_span(spline, anterior, &inicio_anterior, &fim_anterior, NULL) != 0 ||
     bspline_topologia_obter_span(spline, posterior, &inicio_posterior, &fim_posterior, NULL) != 0){
    return 0;
  }
  float escala_a = fmaxf(1.0f, fabsf(fim_anterior - inicio_anterior));
  float escala_b = fmaxf(1.0f, fabsf(fim_posterior - inicio_posterior));
  float parametro_anterior = anterior == a ? u_a : u_b;
  float parametro_posterior = posterior == a ? u_a : u_b;
  return fabsf(parametro_anterior - fim_anterior) <= OBB_EPSILON_PARAMETRICO * escala_a &&
         fabsf(parametro_posterior - inicio_posterior) <= OBB_EPSILON_PARAMETRICO * escala_b;
}

static int confirmar_par(const BSplineTopologia *spline, int spans,
                         CacheAmostrasCurva *cache, int segmento_a, int segmento_b,
                         float tolerancia, InterseccaoBSpline *resultado){
  AmostrasCurva *a = cache_amostras_obter(spline, segmento_a, tolerancia, cache);
  AmostrasCurva *b = cache_amostras_obter(spline, segmento_b, tolerancia, cache);
  if(!a || !b){ return -1; }
  int encontrado = 0;
  for(int i = 1; i < a->quantidade && !encontrado; i++){
    /* No mesmo trecho, exclua a própria aresta e a junção trivial. */
    for(int j = segmento_a == segmento_b ? i + 2 : 1; j < b->quantidade; j++){
      float ta, tb;
      ponto contato;
      int tipo;
      if(!intersectar_segmentos(a->dados[i - 1].ponto, a->dados[i].ponto,
                                b->dados[j - 1].ponto, b->dados[j].ponto, tolerancia,
                                &ta, &tb, &contato, &tipo)){
        continue;
      }
      float u_a = a->dados[i - 1].u + (a->dados[i].u - a->dados[i - 1].u) * ta;
      float u_b = b->dados[j - 1].u + (b->dados[j].u - b->dados[j - 1].u) * tb;
      if(contato_e_juncao(spline, spans, segmento_a, segmento_b, u_a, u_b)){
        continue;
      }
      *resultado = (InterseccaoBSpline){.tipo = tipo,
                                        .segmento_a = segmento_a,
                                        .segmento_b = segmento_b,
                                        .u_a = u_a,
                                        .u_b = u_b,
                                        .ponto = contato};
      encontrado = 1;
      break;
    }
  }
  return encontrado;
}

int obb_confirmar_pares(const BSplineTopologia *spline, int spans,
                        const OBBCandidato *candidatos, int candidatos_total,
                        float tolerancia, InterseccaoBSpline *resultado, int capacidade){
  CacheAmostrasCurva cache = {0};
  if(cache_amostras_inicializar(&cache, spans) != 0){
    return -1;
  }
  int quantidade = 0;
  for(int i = 0; i < candidatos_total; i++){
    InterseccaoBSpline contato;
    int confirmado = confirmar_par(spline, spans, &cache, candidatos[i].segmento_a,
                                   candidatos[i].segmento_b, tolerancia, &contato);
    if(confirmado < 0){ cache_amostras_liberar(&cache); return -1; }
    if(confirmado){
      if(quantidade < capacidade && resultado){ resultado[quantidade] = contato; }
      quantidade++;
    }
  }
  cache_amostras_liberar(&cache);
  return quantidade;
}
