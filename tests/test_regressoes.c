/* Regressões da auditoria. Executar com make test (GNU ld, --wrap). */
#include "benchmark_painel.h"
#include "geometria_curvas.h"
#include "curvas/hermite.h"
#include "obb.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

static int falhas, arenas;
static void conferir(const char *nome, int ok){
  printf("%s  %s\n", ok ? "OK   " : "FALHA", nome);
  falhas += !ok;
}

AABBTREE *__real_aabb_vec_para_arvore(AABB_vec *);
void __real_aabb_tree_free(AABBTREE *);
AABBTREE *__wrap_aabb_vec_para_arvore(AABB_vec *v){
  AABBTREE *a = __real_aabb_vec_para_arvore(v);
  arenas += a != NULL;
  return a;
}
void __wrap_aabb_tree_free(AABBTREE *a){
  arenas -= a != NULL;
  __real_aabb_tree_free(a);
}

static void painel(void){
  ConfiguracaoBenchmark cfg;
  benchmark_configuracao_padrao(&cfg);
  ResultadoBenchmarkPainel r;
  benchmark_resultado_limpar(&r);
  uint32_t seed = 1;
  int antes = arenas;
  for(int i = 0; i < 3; i++){
    assert(!benchmark_painel_amostra_cpu(&cfg, MODO_CURVA_BSPLINE,
            BENCH_AUTOINTERFERENCIA, &seed, &r));
  }
  printf("Arenas pendentes em 3 amostras = %d\n", arenas - antes);
  conferir("Liberar a arvore AABB no benchmark", arenas == antes && r.amostras == 3);
}

static float excesso(OBB b, ponto p){
  float erro = 0;
  for(int j = 0; j < 2; j++){
    float proj = 0;
    for(int e = 0; e < 2; e++)
      proj += (p.point[e] - b.centro.point[e]) * b.eixo[j].point[e];
    erro = fmaxf(erro, fabsf(proj) - b.extents[j]);
  }
  return erro;
}

static void caixas(Pontos *c){
  BSplineTopologia s;
  OBBArvore o;
  obb_arvore_init(&o);
  c->quantidade_atual = 9;
  for(int i = 0; i < 9; i++) c->data[i] = (ponto){{50*i,20*(i%2),1}};
  assert(!bspline_topologia_inicializar_uniforme_aberta(&s,c,3));
  assert(!obb_arvore_construir_bspline(&o,&s));
  for(int i = 0; i < 9; i++) s.controles.data[i].point[1] += 200;
  int todos[] = {0,1,2,3,4,5};
  assert(!obb_arvore_refit_bspline(&o,&s,todos,6));
  float erro = 0;
  for(int i = 0; i <= 600; i++)
    erro = fmaxf(erro,excesso(o.nos[o.raiz].caixa,bspline_topologia_avaliar(&s,i*.01f)));
  printf("Excesso na raiz = %g\n",erro);
  conferir("Raiz OBB apos refit",erro < .001f);
  obb_arvore_liberar(&o);
  bspline_topologia_liberar(&s);

  c->quantidade_atual = 4;
  ponto quadrado[] = {{{0,0,1}},{{100,0,1}},{{100,100,1}},{{0,100,1}}};
  for(int i = 0; i < 4; i++) c->data[i] = quadrado[i];
  assert(!bspline_topologia_inicializar_uniforme_fechada(&s,c,3));
  assert(!obb_arvore_construir_bspline(&o,&s));
  int vizinhos[] = {1,2,3,0,1,2,3};
  int global = obb_bspline_autointerseccoes(&o,&s,.05f,NULL,0);
  int local = obb_bspline_autointerseccoes_locais(&o,&s,vizinhos,7,.05f,NULL,0);
  printf("Global = %d, local = %d\n",global,local);
  conferir("Vizinhanca periodica com repeticoes",global == 0 && local == 0);
  obb_arvore_liberar(&o);
  bspline_topologia_liberar(&s);

  ponto laco[] = {{{184,-171,1}},{{-8,39,1}},{{-8,-39,1}},{{184,171,1}}};
  for(int i = 0; i < 4; i++) c->data[i] = laco[i];
  assert(!bspline_topologia_inicializar_uniforme_aberta(&s,c,3));
  assert(!obb_arvore_construir_bspline(&o,&s));
  assert(calcula_distancia(bspline_topologia_avaliar(&s,.25f),
                           bspline_topologia_avaliar(&s,.75f)) < .0001f);
  conferir("Cruzamento no mesmo trecho",obb_bspline_autointerseccoes(&o,&s,.01f,NULL,0)>0);
  obb_arvore_liberar(&o); bspline_topologia_liberar(&s);
  c->data[1].point[0] = 120;
  assert(!bspline_topologia_inicializar_uniforme_aberta(&s,c,3));
  assert(!obb_arvore_construir_bspline(&o,&s));
  erro = 0;
  for(int i = 0; i <= 10000; i++)
    erro = fmaxf(erro,excesso(o.nos[o.raiz].caixa,bspline_topologia_avaliar(&s,i/10000.f)));
  printf("Excesso na folha = %g\n",erro);
  conferir("Contencao pela folha OBB",erro < .0001f);
  obb_arvore_liberar(&o);
  bspline_topologia_liberar(&s);
}

static void faixas(Pontos *c){
  GeometriaCurvas g;
  geometria_curvas_init(&g);
  AABB_vec b;
  aabb_vec_init(&b,8);
  c->quantidade_atual = 6;
  for(int k = 0; k < 2; k++){
    for(int i = 0; i < 6; i++) c->data[i] = (ponto){{100*i,k*(i%2?120:-120),1}};
    BSplineTopologia s;
    assert(!bspline_topologia_inicializar_uniforme_aberta(&s,c,3));
    assert(!geometria_curvas_atualizar_bspline_topologica(&g,&b,&s));
    assert(g.quantidade_faixas == 3);
    if(!k){
      int ok = 1;
      for(int i = 0; i < 3; i++){
        AABB visual;
        assert(!geometria_aabb_visual(&g, i, &visual));
        float a = visual.x_min, z = visual.x_max;
        printf("X visual [%g,%g] | picking [%g,%g]\n",a,z,b.dados[i].x_min,b.dados[i].x_max);
        ok &= fabsf(a-100*(i+1)) < .001f && fabsf(z-100*(i+2)) < .001f;
      }
      conferir("Uniao das faixas visuais",ok);
    } else {
      ponto p = bspline_topologia_avaliar(&s,.25f);
      float d = INFINITY;
      for(int i = 1; i < g.vertices.quantidade_atual; i++)
        d = fminf(d,calcula_dist_ponto_segmento(p,g.vertices.data[i-1],g.vertices.data[i]));
      printf("Distancia da curva a polilinha = %g\n",d);
      conferir("Inflexao em S",d <= .101f);
    }
    bspline_topologia_liberar(&s);
  }
  geometria_curvas_free(&g);
  free(b.dados);
}

static void hermite(Pontos *c){
  ponto a={{0,-149,1}}, b={{100,247,1}}, d={{200,311,1}}, e={{300,-59,1}};
  ponto m,n,fim;
  AABB box={0};
  calcular_tangentes_hermite(a,b,d,e,&m,&n);
  gerar_curva_hermite(a,b,d,e,c,&box,&fim);
  float y = calcular_ponto_hermite(b,d,m,n,.57f).point[1];
  printf("Hermite y = %g, max = %g\n",y,box.y_max);
  conferir("Contencao de Hermite",y <= box.y_max);
}

int main(void){
  Pontos c;
  pontos_init(&c,16);
  faixas(&c);
  caixas(&c);
  hermite(&c);
  pontos_free(&c);
  painel();
  printf("Divergencias = %d\n",falhas);
  return falhas != 0;
}
