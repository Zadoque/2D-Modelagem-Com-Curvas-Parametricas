#define _POSIX_C_SOURCE 199309L

#include "benchmark_painel.h"
#include "geometria_curvas.h"
#include "curvas/bezier.h"
#include "curvas/bspline.h"
#include "curvas/catmullrom.h"
#include "curvas/hermite.h"
#include "obb.h"
#include "densidade.h"
#include "bspline_topologia.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

static double agora_ms_benchmark(void){
  struct timespec tempo;
  clock_gettime(CLOCK_MONOTONIC, &tempo);
  return (double)tempo.tv_sec * 1000.0 + (double)tempo.tv_nsec / 1e6;
}


static int controles_aleatorios(Pontos *controles, int quantidade, uint32_t *aleatorio){
  if(quantidade < 4){ quantidade = 4; }
  if(quantidade > 256){ quantidade = 256; }
  pontos_init(controles, (size_t)quantidade);
  for(int i = 0; i < quantidade; i++){
    ponto ponto = {{benchmark_aleatorio_intervalo(aleatorio, -400.0f, 400.0f),
                    benchmark_aleatorio_intervalo(aleatorio, -400.0f, 400.0f), 1.0f}};
    if(pontos_push(controles, ponto) != 0){
      pontos_free(controles);
      return -1;
    }
  }
  return 0;
}

static ResultadoPicking fazer_picking(int curva, AABBTREE *arvore, Pontos *controles, ponto alvo){
  switch(curva){
  case MODO_CURVA_HERMITE: return picking_hermite(arvore, controles, alvo, 5.0f, FLT_MAX);
  case MODO_CURVA_CATMULLROM: return picking_catmullrom(arvore, controles, alvo, 5.0f, FLT_MAX);
  case MODO_CURVA_BSPLINE: return picking_bspline(arvore, controles, alvo, 5.0f, FLT_MAX);
  case MODO_CURVA_BEZIER: return picking_bezier(arvore, controles, alvo, 5.0f, FLT_MAX);
  default: return (ResultadoPicking){.segmento_indice = -1};
  }
}

static void fazer_arrasto(int curva, Pontos *controles, int segmento, float t, ponto alvo,
                          float rigidez){
  switch(curva){
  case MODO_CURVA_HERMITE: arrastar_ponto_hermite(controles, segmento, t, alvo, rigidez); break;
  case MODO_CURVA_CATMULLROM: arrastar_ponto_catmullrom(controles, segmento, t, alvo, rigidez); break;
  case MODO_CURVA_BSPLINE: arrastar_ponto_bspline(controles, segmento, t, alvo, rigidez); break;
  case MODO_CURVA_BEZIER: arrastar_ponto_bezier(controles, segmento, t, alvo, rigidez); break;
  }
}

static ponto avaliar_segmento(int curva, const Pontos *controles, int segmento, float t){
  ponto p0 = controles->data[segmento];
  ponto p1 = controles->data[segmento + 1];
  ponto p2 = controles->data[segmento + 2];
  ponto p3 = controles->data[segmento + 3];
  switch(curva){
  case MODO_CURVA_HERMITE: {
    ponto t1, t2;
    calcular_tangentes_hermite(p0, p1, p2, p3, &t1, &t2);
    return calcular_ponto_hermite(p1, p2, t1, t2, t);
  }
  case MODO_CURVA_CATMULLROM: return calcular_ponto_catmullrom(p0, p1, p2, p3, t);
  case MODO_CURVA_BSPLINE: return calcular_ponto_bspline(p0, p1, p2, p3, t);
  default: return calcular_ponto_bezier(p0, p1, p2, p3, t);
  }
}

static ponto destino_no_raio(ponto origem, uint32_t *aleatorio, float raio){
  float angulo = benchmark_aleatorio_intervalo(aleatorio, 0.0f, 6.283185307f);
  float distancia = sqrtf(benchmark_aleatorio_intervalo(aleatorio, 0.0f, 1.0f)) * raio;
  ponto destino = origem;
  destino.point[0] += cosf(angulo) * distancia;
  destino.point[1] += sinf(angulo) * distancia;
  return destino;
}

static void ponto_interpolado(ponto *resultado, ponto origem, ponto destino, int passo,
                              int quantidade_passos){
  float fracao = (float)passo / (float)quantidade_passos;
  *resultado = origem;
  resultado->point[0] += (destino.point[0] - origem.point[0]) * fracao;
  resultado->point[1] += (destino.point[1] - origem.point[1]) * fracao;
}

static int quantidade_passos_arrasto(ponto origem, ponto destino){
  float dx = destino.point[0] - origem.point[0];
  float dy = destino.point[1] - origem.point[1];
  int passos = (int)ceilf(sqrtf(dx * dx + dy * dy) / 5.0f);
  return passos > 0 ? passos : 1;
}

static int arrastar_curva_discreto(int curva, Pontos *controles, int segmento, float t,
                                   ponto origem, ponto destino, float rigidez){
  int passos = quantidade_passos_arrasto(origem, destino);
  for(int passo = 1; passo <= passos; passo++){
    ponto mouse;
    ponto_interpolado(&mouse, origem, destino, passo, passos);
    fazer_arrasto(curva, controles, segmento, t, mouse, rigidez);
  }
  return 0;
}

static int arrastar_bspline_discreto(BSplineTopologia *spline, float u, ponto origem,
                                     ponto destino, float rigidez, int *segmento,
                                     float limiar, int remover,
                                     EstatisticasArrastoBSpline *estatisticas){
  int passos = quantidade_passos_arrasto(origem, destino);
  *estatisticas = (EstatisticasArrastoBSpline){0};
  for(int passo = 1; passo <= passos; passo++){
    ponto mouse;
    ponto_interpolado(&mouse, origem, destino, passo, passos);
    EstatisticasArrastoBSpline parcial;
    if(bspline_topologia_arrastar_com_estatisticas(spline, u, mouse, rigidez, *segmento,
                                                    limiar, remover, &parcial) < 0){
      return -1;
    }
    estatisticas->insercoes += parcial.insercoes;
    estatisticas->remocoes += parcial.remocoes;
    estatisticas->tempo_insercao_ms += parcial.tempo_insercao_ms;
    estatisticas->tempo_remocao_ms += parcial.tempo_remocao_ms;
    float t_local;
    if(bspline_topologia_remapear_parametro(spline, u, segmento, &t_local) != 0){
      return -1;
    }
  }
  return 0;
}

static int arrastar_bspline_discreto_simples(BSplineTopologia *spline, float u, ponto origem,
                                              ponto destino, float rigidez){
  int passos = quantidade_passos_arrasto(origem, destino);
  for(int passo = 1; passo <= passos; passo++){
    ponto mouse;
    ponto_interpolado(&mouse, origem, destino, passo, passos);
    if(bspline_topologia_arrastar(spline, u, mouse, rigidez) != 0){
      return -1;
    }
  }
  return 0;
}

static int arrastar_bspline_discreto_com_checada(BSplineTopologia *spline, float u, ponto origem,
                                                  ponto destino, float rigidez, OBBArvore *obbs){
  int passos = quantidade_passos_arrasto(origem, destino);
  for(int passo = 1; passo <= passos; passo++){
    ponto mouse;
    ponto_interpolado(&mouse, origem, destino, passo, passos);
    BSplineTopologia anterior = {0};
    if(bspline_topologia_copiar(spline, &anterior) != 0 ||
       bspline_topologia_arrastar(spline, u, mouse, rigidez) != 0){
      bspline_topologia_liberar(&anterior);
      return -1;
    }
    obb_arvore_liberar(obbs);
    obb_arvore_init(obbs);
    if(obb_arvore_construir_bspline(obbs, spline) != 0){
      bspline_topologia_liberar(spline);
      *spline = anterior;
      return -1;
    }
    if(obb_bspline_autointerseccoes(obbs, spline, 0.05f, NULL, 0) != 0){
      bspline_topologia_liberar(spline);
      *spline = anterior;
    } else {
      bspline_topologia_liberar(&anterior);
    }
  }
  return 0;
}

static int gerar_cena(int curva, Pontos *c, GeometriaCurvas *g, AABB_vec *caixas,
                      BSplineTopologia *s){
  if(curva == MODO_CURVA_BSPLINE){
    if(bspline_topologia_inicializar_uniforme_aberta(s,c,3)){ return -1; }
    return geometria_curvas_atualizar_bspline_topologica(g,caixas,s);
  }
  Pontos scratch = {0};
  int rc = geometria_curvas_atualizar(g,&scratch,caixas,c,(Curva)curva,0);
  pontos_free(&scratch);
  return rc;
}

int benchmark_cena_desenho(int curva, int quantidade, uint32_t *semente,
                            Pontos *c, GeometriaCurvas *g){
  BSplineTopologia s = {0};
  AABB_vec caixas = {0};
  if(controles_aleatorios(c,quantidade,semente)){ return -1; }
  int rc = gerar_cena(curva,c,g,&caixas,&s);
  bspline_topologia_liberar(&s);
  free(caixas.dados);
  return rc;
}

static int medir(const ConfiguracaoBenchmark *cfg, int curva, TipoBenchmark tipo,
                 uint32_t *rng, ResultadoBenchmarkPainel *r, Pontos *c,
                 GeometriaCurvas *g, AABB_vec *caixas, BSplineTopologia *s){
  double inicio = agora_ms_benchmark();
  if(tipo == BENCH_GERACAO || tipo == BENCH_PICKING){
    if(gerar_cena(curva,c,g,caixas,s)){ return -1; }
    if(tipo == BENCH_PICKING){
      AABBTREE *arvore = aabb_vec_para_arvore(caixas);
      if(!arvore){ return -1; }
      ponto alvo = {{benchmark_aleatorio_intervalo(rng,-400,400),
                     benchmark_aleatorio_intervalo(rng,-400,400),1}};
      inicio = agora_ms_benchmark();
      if(curva == MODO_CURVA_BSPLINE){
        (void)bspline_topologia_picking_arvore(s,arvore,alvo,5);
      } else {
        (void)fazer_picking(curva,arvore,c,alvo);
      }
      double ms = agora_ms_benchmark() - inicio;
      aabb_tree_free(arvore);
      benchmark_resultado_adicionar(r,ms);
      return 0;
    }
  } else {
    int passo = curva == MODO_CURVA_BEZIER ? 3 : 1;
    int total = 1 + (c->quantidade_atual - 4) / passo;
    int segmento = (int)(benchmark_proximo_aleatorio(rng) % (unsigned)total) * passo;
    float t = benchmark_aleatorio_intervalo(rng,0,1), u = segmento + t;
    ponto origem = avaliar_segmento(curva,c,segmento,t);
    ponto destino = destino_no_raio(origem,rng,cfg->raio_arrasto);
    if(curva == MODO_CURVA_BSPLINE && bspline_topologia_inicializar_uniforme_aberta(s,c,3)){
      return -1;
    }
    inicio = agora_ms_benchmark();
    if(tipo == BENCH_AUTOINTERFERENCIA){
      BSplineTopologia copia = {0};
      OBBArvore obbs;
      obb_arvore_init(&obbs);
      if(bspline_topologia_copiar(s,&copia)){ return -1; }
      inicio = agora_ms_benchmark();
      int rc = arrastar_bspline_discreto_simples(&copia,u,origem,destino,cfg->rigidez);
      double simples = agora_ms_benchmark() - inicio;
      inicio = agora_ms_benchmark();
      if(!rc){ rc = arrastar_bspline_discreto_com_checada(s,u,origem,destino,cfg->rigidez,&obbs); }
      double delta = agora_ms_benchmark() - inicio - simples;
      obb_arvore_liberar(&obbs);
      bspline_topologia_liberar(&copia);
      if(rc){ return -1; }
      benchmark_resultado_adicionar(r,fmax(0,delta));
      return 0;
    }
    if(curva == MODO_CURVA_BSPLINE){
      EstatisticasArrastoBSpline e;
      if(arrastar_bspline_discreto(s,u,origem,destino,cfg->rigidez,&segmento,
          densidade_limiar_por_posicao(cfg->posicao_densidade),cfg->posicao_densidade < 2,&e)){
        return -1;
      }
      r->insercoes += e.insercoes;
      r->remocoes += e.remocoes;
      r->soma_insercao_ms += e.tempo_insercao_ms;
      r->soma_remocao_ms += e.tempo_remocao_ms;
    } else {
      arrastar_curva_discreto(curva,c,segmento,t,origem,destino,cfg->rigidez);
    }
  }
  benchmark_resultado_adicionar(r,agora_ms_benchmark()-inicio);
  return 0;
}

int benchmark_painel_amostra_cpu(const ConfiguracaoBenchmark *cfg, int curva,
                                 TipoBenchmark tipo, uint32_t *rng, ResultadoBenchmarkPainel *r){
  if(!cfg || !rng || !r || curva < 0 || curva >= BENCH_CURVAS ||
     (tipo != BENCH_PICKING && tipo != BENCH_GERACAO && tipo != BENCH_ARRASTO &&
      tipo != BENCH_AUTOINTERFERENCIA)){ return -1; }
  if(tipo == BENCH_AUTOINTERFERENCIA &&
     (curva != MODO_CURVA_BSPLINE || !cfg->anti_autointerferencia)){ return 0; }
  Pontos c = {0};
  GeometriaCurvas g = {0};
  AABB_vec caixas = {0};
  BSplineTopologia s = {0};
  if(controles_aleatorios(&c,cfg->quantidade_controles,rng)){ return -1; }
  int rc = medir(cfg,curva,tipo,rng,r,&c,&g,&caixas,&s);
  bspline_topologia_liberar(&s);
  free(caixas.dados);
  geometria_curvas_free(&g);
  pontos_free(&c);
  return rc;
}
