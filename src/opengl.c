#define _POSIX_C_SOURCE 199309L
#define GL_GLEXT_PROTOTYPES
#include "opengl.h"
#include "obb.h"
#include "benchmark_painel.h"
#include "renderizacao_buffers.h"
#include <GL/freeglut_std.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glut.h>
#include <stdint.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef FLT_MAX
#define FLT_MAX 99999999.0f
#endif
/* Estado privado da interface. */
static Pontos g_clicks;
static Pontos g_curva_atual;
static Selecao selecao_ponto;
static Selecao_curva selecao_curva;
static int selecao_poligono;
static ponto centro;
static int precisa_refazer_curva;
static AABB_vec vetor_boxes;
static AABBTREE *arvore_boxes;
static GeometriaCurvas geometria_curva;
static BSplineTopologia bspline_topologica;
static OBBArvore arvore_obb;
static int bspline_topologica_inicializada;
static int selecao_bspline_topologica;
static unsigned revisao_densidade_selecionada;
static float limiar_densidade_selecionado;
static int interacao_menu;
static Pontos controles_shear_iniciais;
static ponto centro_shear_inicial;
static int shear_arrastando;
static int eixo_shear;
static int modo_anti_autointerferencia;
static int mostrar_pontos_controle = 1;
static int mostrar_arestas_controle = 1;
static int mostrar_aabbs = 0;
static int mostrar_arvore_aabb = 0;
static int mostrar_obbs = 0;
static int mostrar_arvore_obb = 0;
static int painel_benchmark_aberto;
static int benchmark_em_execucao;
static ConfiguracaoBenchmark configuracao_benchmark;
static ResultadoBenchmarkPainel resultados_benchmark[BENCH_CURVAS][BENCH_TESTES];
static uint32_t aleatorio_benchmark;
static int benchmark_curva_atual, benchmark_teste_atual, benchmark_amostra_atual;
static BuffersRenderizacao buffers_renderizacao;
#define TOLERANCIA_FORMA_DENSIDADE 1e-3f
#define TOLERANCIA_AUTOINTERFERENCIA 0.05f
/* Configurações visuais. */
static float cor_fundo[3] = {0.2f, 0.3f, 0.4f};

static double agora_benchmark_ms(void);
static void desenhar_quadro_benchmark_vbo(void);
static void texto_bitmap(int x, int y, const char *texto);
static void retangulo_benchmark(int x, int y, int largura, int altura, float r, float g, float b);

#define VISUAL_X 15
#define VISUAL_Y 60
#define VISUAL_LARGURA 238
#define VISUAL_LINHA 24
#define VISUAL_ALTURA 174

static const char *estado_visualizacao(int ativo){
  return ativo ? "ON" : "OFF";
}

static int processar_clique_visualizacao(int x, int y){
  int largura_janela = glutGet(GLUT_WINDOW_WIDTH);
  int altura_janela = glutGet(GLUT_WINDOW_HEIGHT);
  int largura_desenho = largura_janela - menu_largura;
  if(x < VISUAL_X || x > VISUAL_X + VISUAL_LARGURA ||
     y < VISUAL_Y || y > VISUAL_Y + VISUAL_ALTURA || x >= largura_desenho){
    return 0;
  }
  int indice = (y - VISUAL_Y - 25) / VISUAL_LINHA;
  if(y < VISUAL_Y + 25 || indice < 0 || indice >= 6){ return 1; }
  switch(indice){
  case 0: mostrar_pontos_controle = !mostrar_pontos_controle; break;
  case 1: mostrar_arestas_controle = !mostrar_arestas_controle; break;
  case 2: mostrar_aabbs = !mostrar_aabbs; break;
  case 3: mostrar_arvore_aabb = !mostrar_arvore_aabb; break;
  case 4: mostrar_obbs = !mostrar_obbs; break;
  case 5: mostrar_arvore_obb = !mostrar_arvore_obb; break;
  }
  (void)altura_janela;
  glutPostRedisplay();
  return 1;
}

static void desenhar_painel_visualizacao(int largura_desenho, int altura_janela){
  const char *nomes[6] = {"Pontos de controle", "Arestas de controle", "Caixas AABB",
                          "Arvore AABB", "Caixas OBB", "Arvore OBB"};
  const int estados[6] = {mostrar_pontos_controle, mostrar_arestas_controle, mostrar_aabbs,
                          mostrar_arvore_aabb, mostrar_obbs, mostrar_arvore_obb};
  int x = -largura_desenho / 2 + VISUAL_X;
  int y = altura_janela / 2 - VISUAL_Y - VISUAL_ALTURA;
  glColor3f(0.08f, 0.10f, 0.14f);
  glBegin(GL_QUADS);
  glVertex2i(x, y); glVertex2i(x + VISUAL_LARGURA, y);
  glVertex2i(x + VISUAL_LARGURA, y + VISUAL_ALTURA); glVertex2i(x, y + VISUAL_ALTURA);
  glEnd();
  glColor3f(0.65f, 0.75f, 0.85f);
  glBegin(GL_LINE_LOOP);
  glVertex2i(x, y); glVertex2i(x + VISUAL_LARGURA, y);
  glVertex2i(x + VISUAL_LARGURA, y + VISUAL_ALTURA); glVertex2i(x, y + VISUAL_ALTURA);
  glEnd();
  glColor3f(1.0f, 1.0f, 1.0f);
  texto_bitmap(x + 10, y + VISUAL_ALTURA - 17, "Visualizacao");
  for(int i = 0; i < 6; i++){
    int linha_y = y + VISUAL_ALTURA - 43 - i * VISUAL_LINHA;
    glColor3f(estados[i] ? 0.18f : 0.28f, estados[i] ? 0.55f : 0.30f,
              estados[i] ? 0.25f : 0.32f);
    glBegin(GL_QUADS);
    glVertex2i(x + 10, linha_y - 4); glVertex2i(x + 43, linha_y - 4);
    glVertex2i(x + 43, linha_y + 14); glVertex2i(x + 10, linha_y + 14);
    glEnd();
    glColor3f(1.0f, 1.0f, 1.0f);
    texto_bitmap(x + 16, linha_y + 1, estado_visualizacao(estados[i]));
    texto_bitmap(x + 52, linha_y + 1, nomes[i]);
  }
}

static uint32_t semente_benchmark_clock(void){
  struct timespec instante;
  if(clock_gettime(CLOCK_MONOTONIC, &instante) != 0){
    return UINT32_C(0x6d2b79f5);
  }
  uint64_t mistura = (uint64_t)instante.tv_sec * UINT64_C(1000000007) +
                     (uint64_t)instante.tv_nsec;
  mistura ^= mistura >> 32;
  uint32_t semente = (uint32_t)mistura ^ (uint32_t)(mistura >> 16);
  return semente ? semente : UINT32_C(0x6d2b79f5);
}

static uint32_t semente_benchmark_teste(uint32_t base, int curva, int teste){
  uint32_t x = base ^ UINT32_C(0x9e3779b9) * (uint32_t)(1 + curva * BENCH_TESTES + teste);
  x ^= x >> 16;
  x *= UINT32_C(0x85ebca6b);
  x ^= x >> 13;
  x *= UINT32_C(0xc2b2ae35);
  x ^= x >> 16;
  return x ? x : UINT32_C(0x6d2b79f5);
}

static int benchmark_atalho_contem(int x, int y, int largura_desenho, int altura){
  return x >= 12 && x <= 142 && y >= 12 && y <= 48 && x < largura_desenho &&
         y < altura;
}

static void desenhar_atalho_benchmark(int largura_desenho, int altura){
  float x = -0.5f * (float)largura_desenho + 12.0f;
  float y = 0.5f * (float)altura - 48.0f;
  retangulo_benchmark((int)(x + 0.5f * largura_desenho), (int)(y + 0.5f * altura),
                      130, 36, 0.12f, 0.28f, 0.45f);
  glColor3f(1.0f, 1.0f, 1.0f);
  texto_bitmap((int)(x + 9.0f + 0.5f * largura_desenho),
               (int)(y + 12.0f + 0.5f * altura), "Benchmark");
}

static void texto_bitmap(int x, int y, const char *texto){
  glRasterPos2i(x, y);
  for(const char *c = texto; *c; c++){ glutBitmapCharacter(GLUT_BITMAP_8_BY_13, *c); }
}

static void retangulo_benchmark(int x, int y, int largura, int altura, float r, float g, float b){
  glColor3f(r, g, b);
  glBegin(GL_QUADS);
  glVertex2i(x, y); glVertex2i(x + largura, y); glVertex2i(x + largura, y + altura); glVertex2i(x, y + altura);
  glEnd();
}

static void botao_ajuste_benchmark(int x, int y, char simbolo){
  retangulo_benchmark(x, y, 24, 22, 0.16f, 0.35f, 0.52f);
  glColor3f(1.0f, 1.0f, 1.0f);
  char texto[2] = {simbolo, '\0'};
  texto_bitmap(x + 8, y + 6, texto);
}

static void iniciar_benchmark_painel(void){
  for(int curva = 0; curva < BENCH_CURVAS; curva++){
    for(int teste = 0; teste < BENCH_TESTES; teste++){ benchmark_resultado_limpar(&resultados_benchmark[curva][teste]); }
  }
  configuracao_benchmark.semente = semente_benchmark_clock();
  aleatorio_benchmark = configuracao_benchmark.semente;
  benchmark_curva_atual = benchmark_teste_atual = benchmark_amostra_atual = 0;
  benchmark_em_execucao = 1;
}

static double medir_desenho_painel(void){
  Pontos c = {0};
  GeometriaCurvas g = {0};
  BuffersRenderizacao vbo = {0};
  double ms = -1;
  if(!benchmark_cena_desenho(benchmark_curva_atual, configuracao_benchmark.quantidade_controles,
                             &aleatorio_benchmark, &c, &g)){
    renderizacao_buffers_inicializar(&vbo);
    if(vbo.disponivel){
      renderizacao_buffers_atualizar(&vbo, &g, &c);
      glFinish();
      double inicio = agora_benchmark_ms();
      renderizacao_desenhar_buffer(&vbo, vbo.controles, GL_POINTS, c.quantidade_atual);
      renderizacao_desenhar_buffer(&vbo, vbo.curva, GL_LINE_STRIP, g.vertices.quantidade_atual);
      glFinish();
      ms = agora_benchmark_ms() - inicio;
    }
  }
  renderizacao_buffers_liberar(&vbo);
  geometria_curvas_free(&g);
  pontos_free(&c);
  return ms;
}

static void passo_benchmark_painel(void){
  if(!benchmark_em_execucao){ return; }
  for(int passo = 0; passo < 8 && benchmark_em_execucao; passo++){
    while(benchmark_curva_atual < BENCH_CURVAS && !(configuracao_benchmark.mascara_curvas & (1u << benchmark_curva_atual))){ benchmark_curva_atual++; benchmark_teste_atual = 0; }
    if(benchmark_curva_atual == BENCH_CURVAS){ benchmark_em_execucao = 0; break; }
    while(benchmark_teste_atual < BENCH_TESTES && !(configuracao_benchmark.mascara_testes & (1u << benchmark_teste_atual))){ benchmark_teste_atual++; benchmark_amostra_atual = 0; }
    if(benchmark_teste_atual == BENCH_TESTES){ benchmark_curva_atual++; benchmark_teste_atual = 0; continue; }
    if(benchmark_amostra_atual == 0){
      aleatorio_benchmark = semente_benchmark_teste(configuracao_benchmark.semente,
                                                     benchmark_curva_atual,
                                                     benchmark_teste_atual);
    }
    TipoBenchmark tipo = (TipoBenchmark)(1u << benchmark_teste_atual);
    ResultadoBenchmarkPainel *resultado = &resultados_benchmark[benchmark_curva_atual][benchmark_teste_atual];
    if(tipo == BENCH_DESENHO){
      double ms = medir_desenho_painel();
      if(benchmark_amostra_atual >= configuracao_benchmark.warmup){
        benchmark_resultado_adicionar(resultado, ms);
      }
      benchmark_amostra_atual++;
      if(benchmark_amostra_atual >= configuracao_benchmark.warmup + configuracao_benchmark.repeticoes){ benchmark_teste_atual++; benchmark_amostra_atual = 0; }
      continue;
    }
    if(benchmark_amostra_atual >= configuracao_benchmark.warmup){
      (void)benchmark_painel_amostra_cpu(&configuracao_benchmark, benchmark_curva_atual, tipo,
                                         &aleatorio_benchmark, resultado);
    } else {
      ResultadoBenchmarkPainel descarte;
      benchmark_resultado_limpar(&descarte);
      (void)benchmark_painel_amostra_cpu(&configuracao_benchmark, benchmark_curva_atual, tipo,
                                         &aleatorio_benchmark, &descarte);
    }
    benchmark_amostra_atual++;
    if(benchmark_amostra_atual >= configuracao_benchmark.warmup + configuracao_benchmark.repeticoes){ benchmark_teste_atual++; benchmark_amostra_atual = 0; }
  }
  glutPostRedisplay();
}

static void desenhar_painel_benchmark(int largura, int altura){
  if(!painel_benchmark_aberto){ return; }
  glViewport(0, 0, largura, altura);
  if(largura < 1020){ largura = 1020; }
  if(altura < 640){ altura = 640; }
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluOrtho2D(0, largura, 0, altura); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  int x = largura / 2 - 510, y = altura / 2 - 320;
  retangulo_benchmark(x, y, 1020, 640, 0.06f, 0.07f, 0.10f);
  glColor3f(1, 1, 1); texto_bitmap(x + 25, y + 610, "Benchmark de desempenho");
  glColor3f(0.55f, 0.65f, 0.75f); texto_bitmap(x + 25, y + 588, "Configuracao e resultados progressivos (ms por operacao)");
  char linha[128];
  snprintf(linha, sizeof(linha), "Semente %u", (unsigned)configuracao_benchmark.semente);
  texto_bitmap(x + 720, y + 610, linha);
  snprintf(linha, sizeof(linha), "Repeticoes: %d   Warm-up: %d   R: %.2f   Distancia: %d   Raio: %.1f", configuracao_benchmark.repeticoes, configuracao_benchmark.warmup, configuracao_benchmark.rigidez, configuracao_benchmark.posicao_densidade, configuracao_benchmark.raio_arrasto);
  texto_bitmap(x + 25, y + 555, linha);
  snprintf(linha, sizeof(linha), "Pontos de controle: %d", configuracao_benchmark.quantidade_controles);
  texto_bitmap(x + 25, y + 575, linha);
  botao_ajuste_benchmark(x + 220, y + 565, '-');
  botao_ajuste_benchmark(x + 250, y + 565, '+');
  texto_bitmap(x + 25, y + 535, "Curvas:");
  static const char *nomes[] = {"Hermite", "Catmull", "B-spline", "Bezier"};
  for(int curva = 0; curva < BENCH_CURVAS; curva++){
    int cx = x + 115 + curva * 92;
    int ativo = configuracao_benchmark.mascara_curvas & (1u << curva);
    retangulo_benchmark(cx, y + 520, 82, 22, ativo ? 0.18f : 0.12f, ativo ? 0.48f : 0.16f, ativo ? 0.65f : 0.18f);
    glColor3f(1, 1, 1); texto_bitmap(cx + 6, y + 527, nomes[curva]);
  }
  texto_bitmap(x + 25, y + 495, "Testes:");
  static const char *testes[] = {"Geracao", "Desenho", "Picking", "Arrasto", "Auto"};
  for(int teste = 0; teste < BENCH_TESTES; teste++){
    int tx = x + 95 + teste * 105;
    int ativo = configuracao_benchmark.mascara_testes & (1u << teste);
    retangulo_benchmark(tx, y + 480, 95, 22, ativo ? 0.18f : 0.12f, ativo ? 0.48f : 0.16f, ativo ? 0.65f : 0.18f);
    glColor3f(1, 1, 1); texto_bitmap(tx + 5, y + 487, testes[teste]);
  }
  texto_bitmap(x + 25, y + 445, "Parametros");
  snprintf(linha, sizeof(linha), "Repeticoes: %d", configuracao_benchmark.repeticoes);
  texto_bitmap(x + 25, y + 425, linha);
  botao_ajuste_benchmark(x + 235, y + 415, '-');
  botao_ajuste_benchmark(x + 265, y + 415, '+');
  snprintf(linha, sizeof(linha), "Warm-up: %d", configuracao_benchmark.warmup);
  texto_bitmap(x + 390, y + 425, linha);
  botao_ajuste_benchmark(x + 575, y + 415, '-');
  botao_ajuste_benchmark(x + 605, y + 415, '+');
  snprintf(linha, sizeof(linha), "Rigidez R: %.2f", configuracao_benchmark.rigidez);
  texto_bitmap(x + 25, y + 405, linha);
  botao_ajuste_benchmark(x + 235, y + 395, '-');
  botao_ajuste_benchmark(x + 265, y + 395, '+');
  snprintf(linha, sizeof(linha), "Distancia: %d", configuracao_benchmark.posicao_densidade);
  texto_bitmap(x + 390, y + 405, linha);
  botao_ajuste_benchmark(x + 575, y + 395, '-');
  botao_ajuste_benchmark(x + 605, y + 395, '+');
  snprintf(linha, sizeof(linha), "Raio: %.1f", configuracao_benchmark.raio_arrasto);
  texto_bitmap(x + 25, y + 385, linha);
  botao_ajuste_benchmark(x + 235, y + 375, '-');
  botao_ajuste_benchmark(x + 265, y + 375, '+');
  texto_bitmap(x + 390, y + 385, "Protecao contra autointerferencia:");
  retangulo_benchmark(x + 700, y + 375, 95, 22,
                      configuracao_benchmark.anti_autointerferencia ? 0.20f : 0.30f,
                      configuracao_benchmark.anti_autointerferencia ? 0.55f : 0.22f,
                      0.28f);
  glColor3f(1, 1, 1);
  texto_bitmap(x + 715, y + 382, configuracao_benchmark.anti_autointerferencia ? "ON" : "OFF");
  texto_bitmap(x + 25, y + 355, "Resultados por curva (barras normalizadas por teste)");
  for(int teste = 0; teste < BENCH_TESTES; teste++){
    snprintf(linha, sizeof(linha), "%s", testes[teste]);
    glColor3f(0.75f, 0.8f, 0.9f); texto_bitmap(x + 105 + teste * 165, y + 335, linha);
  }
  for(int curva = 0; curva < BENCH_CURVAS; curva++){
    int base_y = y + 300 - curva * 64;
    glColor3f(1, 1, 1); texto_bitmap(x + 25, base_y + 7, nomes[curva]);
    for(int teste = 0; teste < BENCH_TESTES; teste++){
      double media = benchmark_resultado_media(&resultados_benchmark[curva][teste]);
      int barra = (int)fmin(125.0, media * 35.0);
      int bx = x + 105 + teste * 165;
      if(teste == 4 && curva != MODO_CURVA_BSPLINE){
        glColor3f(0.65f, 0.68f, 0.75f);
        texto_bitmap(bx, base_y + 3, "N/A");
        continue;
      }
      retangulo_benchmark(bx, base_y, barra, 16, 0.18f, 0.55f, 0.78f);
      if(teste == 4){
        snprintf(linha, sizeof(linha), "media %.3f ms N:%d", media,
                 resultados_benchmark[curva][teste].amostras);
      } else {
        snprintf(linha, sizeof(linha), "%.3f ms", media);
      }
      glColor3f(1,1,1); texto_bitmap(bx, base_y - 14, linha);
      if(teste == 3){
        double amostras = resultados_benchmark[curva][teste].amostras > 0 ?
                              (double)resultados_benchmark[curva][teste].amostras : 1.0;
        snprintf(linha, sizeof(linha), "I:%.2f R:%.2f",
                 resultados_benchmark[curva][teste].insercoes / amostras,
                 resultados_benchmark[curva][teste].remocoes / amostras);
        texto_bitmap(bx, base_y - 28, linha);
        if(curva == MODO_CURVA_BSPLINE && resultados_benchmark[curva][teste].amostras > 0){
          snprintf(linha, sizeof(linha), "D %.3f/%.3f", resultados_benchmark[curva][teste].soma_insercao_ms / resultados_benchmark[curva][teste].amostras, resultados_benchmark[curva][teste].soma_remocao_ms / resultados_benchmark[curva][teste].amostras);
          texto_bitmap(bx, base_y - 42, linha);
        }
      }
    }
  }
  texto_bitmap(x + 25, y + 55, benchmark_em_execucao ? "Executando... resultados atualizados a cada quadro" : "Pronto");
  retangulo_benchmark(x + 780, y + 25, 100, 35, 0.2f, 0.65f, 0.25f);
  retangulo_benchmark(x + 895, y + 25, 100, 35, 0.65f, 0.25f, 0.25f);
  glColor3f(1,1,1); texto_bitmap(x + 810, y + 38, benchmark_em_execucao ? "Rodando" : "Iniciar"); texto_bitmap(x + 925, y + 38, "Fechar");
}

static double agora_benchmark_ms(void){
  struct timespec instante;
  clock_gettime(CLOCK_MONOTONIC, &instante);
  return (double)instante.tv_sec * 1000.0 + (double)instante.tv_nsec / 1000000.0;
}

static void desenhar_quadro_benchmark_vbo(void){
  glClear(GL_COLOR_BUFFER_BIT);
  glColor3f(1.0f, 0.0f, 0.0f);
  glPointSize(8.0f);
  renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles, GL_POINTS,
                               g_clicks.quantidade_atual);
  glColor3f(0.0f, 1.0f, 0.0f);
  glLineWidth(1.0f);
  renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.curva,
                               geometria_curva.fechado ? GL_LINE_LOOP : GL_LINE_STRIP,
                               geometria_curva.vertices.quantidade_atual);
  glFinish();
}

void initGL(){
  glClearColor(cor_fundo[0], cor_fundo[1], cor_fundo[2], 1.0f);
  glPointSize(7.0f);
  glLineWidth(2.0f);

  // Inicializar estrutura para curva
  pontos_init(&g_clicks, 20);
  pontos_init(&g_curva_atual, 100);
  pontos_init(&controles_shear_iniciais, 20);
  performance_definir_buffers(&g_clicks, &g_curva_atual);
  geometria_curvas_init(&geometria_curva);
  contadores_interface_atualizar(&estado_atual, &g_clicks, &geometria_curva.vertices);
  bspline_topologica_inicializada = 0;
  obb_arvore_init(&arvore_obb);
  selecao_bspline_topologica = 0;
  aabb_vec_init(&vetor_boxes, 20);
  selecao_ponto.selecionado = 0;
  selecao_ponto.indice = 0;
  selecao_poligono = 0;
  shear_arrastando = 0;
  eixo_shear = 0;
  benchmark_configuracao_padrao(&configuracao_benchmark);
  renderizacao_buffers_inicializar(&buffers_renderizacao);
  centro.point[0] = 0;
  centro.point[1] = 0;
  centro.point[2] = 1;
  printf("OpenGL inicializado com sucesso!\n");
}

void finalizar_aplicacao(void){
  renderizacao_buffers_liberar(&buffers_renderizacao);
  aabb_tree_free(arvore_boxes);
  free(vetor_boxes.dados);
  geometria_curvas_free(&geometria_curva);
  if(bspline_topologica_inicializada){
    bspline_topologia_liberar(&bspline_topologica);
  }
  obb_arvore_liberar(&arvore_obb);
  pontos_free(&g_curva_atual);
  pontos_free(&g_clicks);
  pontos_free(&controles_shear_iniciais);
}

void opengl_benchmark_vbo_executar(int quantidade_controles, int quadros){
  if(quantidade_controles < 4){ quantidade_controles = 4; }
  if(quadros < 20){ quadros = 20; }
  estado_atual.curva = MODO_CURVA_BSPLINE;
  estado_atual.poligono = MODO_POLIGONO_ABERTO;
  for(int i = 0; i < quantidade_controles; i++){
    float fracao = (float)i / (float)(quantidade_controles - 1);
    ponto controle = {{-350.0f + 700.0f * fracao,
                       sinf((float)i * 1.6180339f) * 260.0f, 1.0f}};
    if(pontos_push(&g_clicks, controle) != 0){
      fprintf(stderr, "Erro ao criar controles para benchmark VBO\n");
      return;
    }
  }
  precisa_refazer_curva = 1;
  gerar_curva_selecionada();
  glViewport(0, 0, 800, 800);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  gluOrtho2D(-400.0, 400.0, -400.0, 400.0);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  for(int i = 0; i < 20; i++){
    desenhar_quadro_benchmark_vbo();
  }
  double inicio = agora_benchmark_ms();
  for(int i = 0; i < quadros; i++){
    desenhar_quadro_benchmark_vbo();
  }
  double desenho_ms = (agora_benchmark_ms() - inicio) / (double)quadros;

  inicio = agora_benchmark_ms();
  for(int i = 0; i < quadros; i++){
    int indice = quantidade_controles / 2;
    g_clicks.data[indice].point[1] = sinf((float)i * 0.1f) * 260.0f;
    precisa_refazer_curva = 1;
    gerar_curva_selecionada();
    desenhar_quadro_benchmark_vbo();
  }
  double completo_ms = (agora_benchmark_ms() - inicio) / (double)quadros;
  printf("[BENCH-VBO] controles=%d | vertices=%d | estatico=%.3f ms (%.1f FPS) | "
         "atualizacao+upload+desenho=%.3f ms (%.1f FPS)\n",
         g_clicks.quantidade_atual, geometria_curva.vertices.quantidade_atual, desenho_ms,
         desenho_ms > 0.0 ? 1000.0 / desenho_ms : 0.0, completo_ms,
         completo_ms > 0.0 ? 1000.0 / completo_ms : 0.0);
}

static int sincronizar_bspline_topologica(int fechado){
  if(g_clicks.quantidade_atual < 4){
    return -1;
  }
  if(!bspline_topologica_inicializada ||
     bspline_topologica.fechado != fechado ||
     bspline_topologica.quantidade_controles_base != g_clicks.quantidade_atual){
    if(bspline_topologica_inicializada){
      bspline_topologia_liberar(&bspline_topologica);
    }
    int resultado = fechado ?
                        bspline_topologia_inicializar_uniforme_fechada(&bspline_topologica, &g_clicks, 3) :
                        bspline_topologia_inicializar_uniforme_aberta(&bspline_topologica, &g_clicks, 3);
    if(resultado != 0){
      return -1;
    }
    bspline_topologica_inicializada = 1;
    obb_arvore_liberar(&arvore_obb);
    return 0;
  }
  for(int i = 0; i < g_clicks.quantidade_atual; i++){
    if(calcula_distancia(bspline_topologica.controles.data[i], g_clicks.data[i]) > 0){
      obb_arvore_liberar(&arvore_obb);
      bspline_topologica.controles.data[i] = g_clicks.data[i];
    }
  }
  return 0;
}

static int reconstruir_arvore_obb_bspline(void){
  if(!bspline_topologica_inicializada){
    return -1;
  }
  return obb_arvore_construir_bspline(&arvore_obb, &bspline_topologica);
}

static int vizinhos_bspline(int span_central, int segmentos[7]){
  int quantidade = 0, n = arvore_obb.quantidade_folhas;
  for(int d = -3; d <= 3 && quantidade < n; d++){
    int i = span_central + d;
    if(bspline_topologica.fechado){ i = (i % n + n) % n; }
    if(i >= 0 && i < n){ segmentos[quantidade++] = i; }
  }
  return quantidade;
}

static int refit_obb_bspline_arrastada(int span_central){
  int segmentos[7];
  int quantidade = vizinhos_bspline(span_central, segmentos);
  return obb_arvore_refit_bspline(&arvore_obb, &bspline_topologica, segmentos, quantidade);
}

static int sincronizar_controles_da_bspline(void){
  if(!bspline_topologica_inicializada){
    return -1;
  }
  g_clicks.quantidade_atual = 0;
  for(int i = 0; i < bspline_topologica.quantidade_controles_base; i++){
    if(pontos_push(&g_clicks, bspline_topologica.controles.data[i]) != 0){
      return -1;
    }
  }
  contadores_interface_atualizar(&estado_atual, &g_clicks, &geometria_curva.vertices);
  return 0;
}

typedef struct {
  BSplineTopologia spline;
  Selecao_curva selecao;
  unsigned revisao_densidade;
  float limiar_densidade;
  ponto centro;
  int valido;
} SnapshotArrastoBSpline;

static void snapshot_liberar(SnapshotArrastoBSpline *snapshot){
  if(snapshot->valido){ bspline_topologia_liberar(&snapshot->spline); }
  *snapshot = (SnapshotArrastoBSpline){0};
}

static int snapshot_capturar(SnapshotArrastoBSpline *snapshot){
  *snapshot = (SnapshotArrastoBSpline){0};
  if(bspline_topologia_copiar(&bspline_topologica, &snapshot->spline) != 0){ return -1; }
  snapshot->selecao = selecao_curva;
  snapshot->revisao_densidade = revisao_densidade_selecionada;
  snapshot->limiar_densidade = limiar_densidade_selecionado;
  snapshot->centro = centro;
  snapshot->valido = 1;
  return 0;
}

static int snapshot_restaurar(SnapshotArrastoBSpline *snapshot){
  if(!snapshot->valido){ return -1; }
  bspline_topologia_liberar(&bspline_topologica);
  bspline_topologica = snapshot->spline;
  snapshot->spline = (BSplineTopologia){0};
  snapshot->valido = 0;
  selecao_curva = snapshot->selecao;
  revisao_densidade_selecionada = snapshot->revisao_densidade;
  limiar_densidade_selecionado = snapshot->limiar_densidade;
  centro = snapshot->centro;
  if(reconstruir_arvore_obb_bspline() != 0 || sincronizar_controles_da_bspline() != 0){ return -1; }
  return 0;
}

static int bspline_possui_autointerseccao(void){
  return obb_bspline_autointerseccoes(&arvore_obb, &bspline_topologica,
                                      TOLERANCIA_AUTOINTERFERENCIA, NULL, 0);
}

static int bspline_possui_autointerseccao_local(int span_central){
  int segmentos[7];
  int quantidade = vizinhos_bspline(span_central, segmentos);
  return obb_bspline_autointerseccoes_locais(&arvore_obb, &bspline_topologica, segmentos,
                                              quantidade, TOLERANCIA_AUTOINTERFERENCIA,
                                              NULL, 0);
}

int definir_modo_anti_autointerferencia(int ativo){
  if(!ativo){
    modo_anti_autointerferencia = 0;
    estado_atual.anti_autointerferencia = 0;
    return 0;
  }
  if(estado_atual.curva != MODO_CURVA_BSPLINE || !bspline_topologica_inicializada ||
     arvore_obb.quantidade_folhas <= 0 || bspline_possui_autointerseccao() != 0){
    modo_anti_autointerferencia = 0;
    estado_atual.anti_autointerferencia = 0;
    return -1;
  }
  modo_anti_autointerferencia = 1;
  estado_atual.anti_autointerferencia = 1;
  return 0;
}

/* Toda alteração de nós feita pela interface passa por aqui. A referência
 * selecionada é preservada em u_global e só recebe um novo span/t local após
 * a transação de Oslo ou Lyche-Morken ter terminado. */
static int mutar_topologia_bspline(const float *nos, int quantidade, int remover){
  SnapshotArrastoBSpline snapshot;
  if(snapshot_capturar(&snapshot) != 0){
    return -1;
  }
  ReferenciaArrastoBSpline referencia;
  int possui_referencia = selecao_bspline_topologica && selecao_curva.seg_curva >= 0;
  if(possui_referencia &&
     bspline_topologia_capturar_referencia_arrasto(&bspline_topologica,
                                                   selecao_curva.u_global, &referencia) != 0){
    snapshot_liberar(&snapshot);
    return -1;
  }
  int resultado = remover ?
      remover_nos_lyche_morken(&bspline_topologica, nos, quantidade, TOLERANCIA_FORMA_DENSIDADE) :
      inserir_nos_oslo(&bspline_topologica, nos, quantidade);
  if(resultado < 0){
    snapshot_restaurar(&snapshot);
    snapshot_liberar(&snapshot);
    return -1;
  }
  int alterou = remover ? resultado > 0 : 1;
  if(alterou && possui_referencia){
    if(bspline_topologia_remapear_referencia_arrasto(&bspline_topologica, &referencia,
                                                     TOLERANCIA_FORMA_DENSIDADE) != 0){
      snapshot_restaurar(&snapshot);
      snapshot_liberar(&snapshot);
      return -1;
    }
    selecao_curva.u_global = referencia.u_global;
    selecao_curva.seg_curva = referencia.segmento_indice;
    selecao_curva.t_local = referencia.t_local;
  }
  if(alterou && reconstruir_arvore_obb_bspline() != 0){
    snapshot_restaurar(&snapshot);
    snapshot_liberar(&snapshot);
    return -1;
  }
  snapshot_liberar(&snapshot);
  return resultado;
}

static void normalizar_densidade_bspline(int preferir_remocao, int todos_os_spans){
  float nos[256];
  if(estado_atual.curva != MODO_CURVA_BSPLINE ||
     sincronizar_bspline_topologica(estado_atual.poligono == MODO_POLIGONO_FECHADO) != 0){
    return;
  }
  int quantidade = 0;
  if(todos_os_spans){
    quantidade = preferir_remocao ? bspline_topologia_candidatos_remocao_todos(
        &bspline_topologica, obter_limiar_densidade(), nos,
        (int)(sizeof(nos) / sizeof(nos[0]))) :
      bspline_topologia_candidatos_insercao_todos(
        &bspline_topologica, obter_limiar_densidade(), nos,
        (int)(sizeof(nos) / sizeof(nos[0])));
    if(quantidade <= 0){
      return;
    }
    if(mutar_topologia_bspline(nos, quantidade, preferir_remocao) >= 0){
      sincronizar_controles_da_bspline();
    }
    return;
  }
  int ultimo_span = 0;
  float inicio, fim;
  while(bspline_topologia_obter_span(&bspline_topologica, ultimo_span, &inicio, &fim, NULL) == 0){
    ultimo_span++;
  }
  int primeiro = ultimo_span - 1;
  for(int central = primeiro; central < ultimo_span; central++){
    float locais[7];
    int locais_qtd = preferir_remocao ?
        bspline_topologia_candidatos_remocao(&bspline_topologica, central,
                                              obter_limiar_densidade(), locais, 7) :
        bspline_topologia_candidatos_insercao(&bspline_topologica, central,
                                               obter_limiar_densidade(), locais, 7);
    for(int i = 0; i < locais_qtd; i++){
      int repetido = 0;
      for(int j = 0; j < quantidade; j++){
        if(fabsf(nos[j] - locais[i]) <= 1e-6f){ repetido = 1; break; }
      }
      if(!repetido && quantidade < (int)(sizeof(nos) / sizeof(nos[0]))){
        nos[quantidade++] = locais[i];
      }
    }
  }
  if(quantidade > 0){
    if(mutar_topologia_bspline(nos, quantidade, preferir_remocao) >= 0){
      sincronizar_controles_da_bspline();
    }
  }
}

static int atualizar_densidade_bspline_arrastada(void){
  float nos[7];
  float limiar = obter_limiar_densidade();
  unsigned revisao = obter_revisao_densidade();
  int alterados;

  if(!bspline_topologica_inicializada){
    return 0;
  }

  if(revisao != revisao_densidade_selecionada && limiar > limiar_densidade_selecionado){
    alterados = bspline_topologia_candidatos_remocao(&bspline_topologica,
                                                      selecao_curva.seg_curva, limiar, nos, 7);
    if(alterados > 0){
      alterados = mutar_topologia_bspline(nos, alterados, 1);
    }
  } else {
    alterados = bspline_topologia_candidatos_insercao(&bspline_topologica,
                                                       selecao_curva.seg_curva, limiar, nos, 7);
    if(alterados > 0 && mutar_topologia_bspline(nos, alterados, 0) < 0){
      return -1;
    }
  }
  revisao_densidade_selecionada = revisao;
  limiar_densidade_selecionado = limiar;
  if(alterados < 0){
    return -1;
  }
  if(alterados > 0){
    if(sincronizar_controles_da_bspline() != 0){
      return -1;
    }
  }
  return alterados;
}

static int iniciar_shear(void){
  if(g_clicks.quantidade_atual < 2){
    return 0;
  }
  if(g_clicks.quantidade_atual > controles_shear_iniciais.quantidade_max){
    pontos_free(&controles_shear_iniciais);
    pontos_init(&controles_shear_iniciais, (size_t)g_clicks.quantidade_atual);
  }
  memcpy(controles_shear_iniciais.data, g_clicks.data,
         (size_t)g_clicks.quantidade_atual * sizeof(*g_clicks.data));
  controles_shear_iniciais.quantidade_atual = g_clicks.quantidade_atual;
  centro_shear_inicial = centro;
  shear_arrastando = 1;
  eixo_shear = 0;
  return 1;
}

static int restaurar_controles_shear(void){
  if(!shear_arrastando || controles_shear_iniciais.quantidade_atual != g_clicks.quantidade_atual){
    return 0;
  }
  memcpy(g_clicks.data, controles_shear_iniciais.data,
         (size_t)g_clicks.quantidade_atual * sizeof(*g_clicks.data));
  centro = centro_shear_inicial;
  return 1;
}
static int profundidade_arvore(AABBTREE *no){
  if(no == NULL){
    return 0;
  }
  int e = profundidade_arvore(no->esquerda);
  int d = profundidade_arvore(no->direita);
  return 1 + (e > d ? e : d);
}

static void desenhar_no_arvore(AABBTREE *no, int profundidade, int prof_max){
  if(no == NULL){
    return;
  }

  float t = (prof_max > 0) ? (float)profundidade / (float)prof_max : 0.0f;
  glColor3f(1.0f - t, t * 0.8f, t);
  glLineWidth(fmaxf(1.0f, 4.0f - profundidade * 0.5f));

  glBegin(GL_LINE_LOOP);
  glVertex2f(no->box.x_min, no->box.y_min);
  glVertex2f(no->box.x_max, no->box.y_min);
  glVertex2f(no->box.x_max, no->box.y_max);
  glVertex2f(no->box.x_min, no->box.y_max);
  glEnd();

  desenhar_no_arvore(no->esquerda, profundidade + 1, prof_max);
  desenhar_no_arvore(no->direita, profundidade + 1, prof_max);
}

void desenhar_arvore_aabb(AABBTREE *raiz){
  if(raiz == NULL){
    return;
  }
  int prof_max = profundidade_arvore(raiz) - 1;
  desenhar_no_arvore(raiz, 0, prof_max);
  glLineWidth(1.0f);
}

static void vertices_obb_render(const OBB *caixa, ponto vertices[4]){
  static const int sinais[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  for(int i = 0; i < 4; i++){
    vertices[i] = caixa->centro;
    vertices[i].point[0] += sinais[i][0] * caixa->extents[0] * caixa->eixo[0].point[0];
    vertices[i].point[1] += sinais[i][0] * caixa->extents[0] * caixa->eixo[0].point[1];
    vertices[i].point[0] += sinais[i][1] * caixa->extents[1] * caixa->eixo[1].point[0];
    vertices[i].point[1] += sinais[i][1] * caixa->extents[1] * caixa->eixo[1].point[1];
  }
}

static void desenhar_obb_caixa(const OBB *caixa, float r, float g, float b){
  if(!caixa){ return; }
  ponto vertices[4];
  vertices_obb_render(caixa, vertices);
  glColor3f(r, g, b);
  glBegin(GL_LINE_LOOP);
  for(int i = 0; i < 4; i++){ glVertex2f(vertices[i].point[0], vertices[i].point[1]); }
  glEnd();
}

static void desenhar_obbs_folhas(const OBBArvore *arvore){
  if(!arvore || !arvore->nos){ return; }
  for(int i = 0; i < arvore->quantidade_nos; i++){
    const OBBNo *no = &arvore->nos[i];
    if(no->esquerda < 0 && no->direita < 0){
      float t = arvore->quantidade_folhas > 1 ?
                    (float)no->segmento_indice / (float)(arvore->quantidade_folhas - 1) : 0.0f;
      desenhar_obb_caixa(&no->caixa, 0.85f, 0.25f + 0.5f * t, 0.15f);
    }
  }
}

static void desenhar_no_arvore_obb(const OBBArvore *arvore, int indice, int profundidade){
  if(!arvore || !arvore->nos || indice < 0 || indice >= arvore->quantidade_nos){ return; }
  const OBBNo *no = &arvore->nos[indice];
  float intensidade = fmaxf(0.2f, 1.0f - 0.12f * (float)profundidade);
  desenhar_obb_caixa(&no->caixa, 0.25f, 0.65f * intensidade, 0.95f);
  if(no->esquerda >= 0){ desenhar_no_arvore_obb(arvore, no->esquerda, profundidade + 1); }
  if(no->direita >= 0){ desenhar_no_arvore_obb(arvore, no->direita, profundidade + 1); }
}

static void desenhar_arvore_obb(const OBBArvore *arvore){
  if(arvore && arvore->raiz >= 0){ desenhar_no_arvore_obb(arvore, arvore->raiz, 0); }
}

void gerar_curva_selecionada(){
  if(!precisa_refazer_curva){
    return;
  }
  performance_iniciar_medicao();
  int fechado = estado_atual.poligono == MODO_POLIGONO_FECHADO;
  int resultado;
  if(estado_atual.curva == MODO_CURVA_BSPLINE && sincronizar_bspline_topologica(fechado) == 0){
    performance_definir_buffers(&g_clicks, &geometria_curva.vertices);
    performance_iniciar_geracao_topologica();
    resultado = geometria_curvas_atualizar_bspline_topologica(&geometria_curva, &vetor_boxes,
                                                               &bspline_topologica);
    performance_finalizar_geracao_topologica((size_t)geometria_curva.vertices.quantidade_atual);
    if(arvore_obb.quantidade_folhas == 0 && reconstruir_arvore_obb_bspline() != 0){
      fprintf(stderr, "Erro ao construir arvore OBB\n");
    }
  } else {
    obb_arvore_liberar(&arvore_obb);
    resultado = geometria_curvas_atualizar(&geometria_curva, &g_curva_atual, &vetor_boxes,
                                            &g_clicks, estado_atual.curva, fechado);
  }
  if(resultado != 0){
    fprintf(stderr, "Erro ao atualizar geometria da curva\n");
  }
  contadores_interface_atualizar(&estado_atual, &g_clicks, &geometria_curva.vertices);
  performance_definir_buffers(&g_clicks, &geometria_curva.vertices);
  renderizacao_buffers_atualizar(&buffers_renderizacao, &geometria_curva, &g_clicks);
  /* A árvore AABB também pode ser exibida; portanto ela precisa acompanhar
     a geometria, e não somente ser reconstruída no fim do picking. */
  aabb_tree_free(arvore_boxes);
  arvore_boxes = aabb_vec_para_arvore(&vetor_boxes);
  precisa_refazer_curva = 0;
}
void desenhar_aabbs(AABB_vec *v){
  if(v == NULL || v->quantidade == 0){
    return;
  }

  for(int i = 0; i < v->quantidade; i++){
    // Varia a cor pelo índice — ciclo por matiz HSV simples
    float t = (float)i / (float)(v->quantidade);
    // R G B variando em ciclos defasados
    float r = 0.5f + 0.5f * sinf(t * 6.2831f);
    float g = 0.5f + 0.5f * sinf(t * 6.2831f + 2.094f); // +120 graus
    float b = 0.5f + 0.5f * sinf(t * 6.2831f + 4.189f); // +240 graus
    glColor3f(r, g, b);

    float x0 = v->dados[i].x_min;
    float y0 = v->dados[i].y_min;
    float x1 = v->dados[i].x_max;
    float y1 = v->dados[i].y_max;

    // Desenha os 4 lados da caixa
    glBegin(GL_LINE_LOOP);
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x1, y1);
    glVertex2f(x0, y1);
    glEnd();
  }
}

static void desenhar_aabbs_renderizados(const GeometriaCurvas *geometria){
  if(!geometria || !geometria->faixas){ return; }
  for(int faixa = 0; faixa < geometria->quantidade_faixas; faixa++){
    AABB box;
    if(geometria_aabb_visual(geometria, faixa, &box) != 0){ continue; }
    float x_min = box.x_min, x_max = box.x_max;
    float y_min = box.y_min, y_max = box.y_max;
    float t = geometria->quantidade_faixas > 1 ?
                  (float)faixa / (float)(geometria->quantidade_faixas - 1) : 0.0f;
    glColor3f(0.35f + 0.5f * t, 0.25f, 0.85f - 0.5f * t);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x_min, y_min); glVertex2f(x_max, y_min);
    glVertex2f(x_max, y_max); glVertex2f(x_min, y_max);
    glEnd();
  }
}

void desenhar_curva_atual(){
  glLineWidth(0.1f);
  renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.curva,
                               geometria_curva.fechado ? GL_LINE_LOOP : GL_LINE_STRIP,
                               geometria_curva.vertices.quantidade_atual);
}

void AlteraTamanhoJanela(int w, int h){
  // Recalcular dimensões do menu
  atualizar_dimensoes_menu();

  glViewport(0, 0, w, h);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();

  int meio_x = (w - menu_largura) / 2;
  int meio_y = h / 2;
  gluOrtho2D(-meio_x, meio_x, -meio_y, meio_y);

  glMatrixMode(GL_MODELVIEW);

  glutPostRedisplay(); // Forçar redesenho
}

void desenhar_centro_poligono(){
  if(g_clicks.quantidade_atual < 2){
    return;
  }
  // Desenhar cruz no centro
  glColor3f(1.0f, 1.0f, 0.0f); // Magenta
  glLineWidth(2.0f);

  glBegin(GL_LINES);
  glVertex2f(centro.point[0] - 10, centro.point[1]);
  glVertex2f(centro.point[0] + 10, centro.point[1]);
  glVertex2f(centro.point[0], centro.point[1] - 10);
  glVertex2f(centro.point[0], centro.point[1] + 10);
  glEnd();

  glPointSize(8.0f);
  glBegin(GL_POINTS);
  glVertex2f(centro.point[0], centro.point[1]);
  glEnd();
}

void desenhar_conteudo_principal(){
  gerar_curva_selecionada();
  if(mostrar_pontos_controle){
    glColor3f(1.0f, 0.0f, 0.0f);
    glPointSize(8.0f);
    renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles, GL_POINTS,
                                 g_clicks.quantidade_atual);
  }
  if(mostrar_arestas_controle){
    glColor3f(0.0f, 1.0f, 0.0f);
    glLineWidth(0.1f);
    switch(estado_atual.poligono){
    case MODO_POLIGONO_FECHADO:
      if(g_clicks.quantidade_atual <= 2){
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_STRIP, g_clicks.quantidade_atual);
      } else {
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_LOOP, g_clicks.quantidade_atual);
      }
      break;
    case MODO_POLIGONO_ABERTO:
      if(g_clicks.quantidade_atual >= 2){
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_STRIP, g_clicks.quantidade_atual);
      }
      break;
    }
  }

  desenhar_centro_poligono();
  if(mostrar_aabbs){ desenhar_aabbs_renderizados(&geometria_curva); }
  if(mostrar_arvore_aabb){ desenhar_arvore_aabb(arvore_boxes); }
  if(mostrar_obbs){ desenhar_obbs_folhas(&arvore_obb); }
  if(mostrar_arvore_obb){ desenhar_arvore_obb(&arvore_obb); }
  desenhar_curva_atual();
  desenhar_painel_visualizacao((int)(glutGet(GLUT_WINDOW_WIDTH) - menu_largura),
                               glutGet(GLUT_WINDOW_HEIGHT));
}

void display(){
  int largura_janela = glutGet(GLUT_WINDOW_WIDTH);
  int altura_janela = glutGet(GLUT_WINDOW_HEIGHT);
  int largura_desenho = largura_janela - menu_largura;

  glClear(GL_COLOR_BUFFER_BIT);

  //  PARTE 1: DESENHAR ÁREA PRINCIPAL
  glViewport(0, 0, largura_desenho, altura_janela);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  gluOrtho2D((float)(largura_desenho) / 2 * (-1), (float)(largura_desenho) / 2,
             (float)(altura_janela) / 2 * (-1), (float)(altura_janela) / 2);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  passo_benchmark_painel();
  glClear(GL_COLOR_BUFFER_BIT);
  // Desenhar eixos
  glColor3f(0.5f, 0.5f, 0.5f);
  glBegin(GL_LINES);
  glVertex2f(-(int)(largura_desenho / 2), 0);
  glVertex2f((int)(largura_desenho / 2), 0);
  glVertex2f(0, -(int)(altura_janela / 2));
  glVertex2f(0, (int)(altura_janela / 2));
  glEnd();

  desenhar_atalho_benchmark(largura_desenho, altura_janela);

  // Desenhar conteúdo
  desenhar_conteudo_principal();

  // === PARTE 2: DESENHAR MENU LATERAL ===
  glViewport(largura_desenho, 0, menu_largura, altura_janela);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  gluOrtho2D(0, menu_largura, 0, altura_janela);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  // Fundo do menu
  glColor3f(0.8f, 0.8f, 0.8f);
  glBegin(GL_QUADS);
  glVertex2f(0, 0);
  glVertex2f(menu_largura, 0);
  glVertex2f(menu_largura, altura_janela);
  glVertex2f(0, altura_janela);
  glEnd();

  desenhar_botoes_menu();
  desenhar_info();
  desenhar_painel_benchmark(largura_janela, altura_janela);
  glutSwapBuffers();
}

static int processar_clique_painel_benchmark(int x, int y){
  int largura = glutGet(GLUT_WINDOW_WIDTH), altura = glutGet(GLUT_WINDOW_HEIGHT);
  if(largura <= 0 || altura <= 0){ return 1; }
  if(largura < 1020){ x = x * 1020 / largura; largura = 1020; }
  if(altura < 640){ y = y * 640 / altura; altura = 640; }
  int esquerda = largura / 2 - 510, baixo = altura / 2 - 320;
  int local_x = x - esquerda, local_y = (altura - y) - baixo;
  if(local_y >= 25 && local_y <= 60){
    if(local_x >= 780 && local_x <= 880){ if(!benchmark_em_execucao){ iniciar_benchmark_painel(); } return 1; }
    if(local_x >= 895 && local_x <= 995){ painel_benchmark_aberto = 0; benchmark_em_execucao = 0; return 1; }
  }
  if(benchmark_em_execucao){ return 1; }
  if(local_x >= 115 && (local_x-115)%92 < 82 && local_y >= 520 && local_y <= 542){
    int indice = (local_x - 115) / 92;
    if(indice >= 0 && indice < BENCH_CURVAS){ configuracao_benchmark.mascara_curvas ^= 1u << indice; return 1; }
  }
  if(local_y >= 565 && local_y <= 590 && local_x >= 215 && local_x <= 280){
    if(local_x < 245){
      configuracao_benchmark.quantidade_controles =
          configuracao_benchmark.quantidade_controles > 4 ?
          configuracao_benchmark.quantidade_controles - 1 : 4;
    } else {
      configuracao_benchmark.quantidade_controles =
          configuracao_benchmark.quantidade_controles < 256 ?
          configuracao_benchmark.quantidade_controles + 1 : 256;
    }
    return 1;
  }
  if(local_x >= 95 && (local_x-95)%105 < 95 && local_y >= 480 && local_y <= 502){
    int indice = (local_x - 95) / 105;
    if(indice >= 0 && indice < BENCH_TESTES){ configuracao_benchmark.mascara_testes ^= 1u << indice; return 1; }
  }
  if(local_y >= 415 && local_y <= 440){
    if(local_x >= 230 && local_x <= 290){
      if(local_x < 260){ configuracao_benchmark.repeticoes = configuracao_benchmark.repeticoes > 10 ? configuracao_benchmark.repeticoes - 10 : 1; }
      else { configuracao_benchmark.repeticoes += 10; }
    } else if(local_x >= 565 && local_x <= 635){
      if(local_x < 595){ configuracao_benchmark.warmup = configuracao_benchmark.warmup > 5 ? configuracao_benchmark.warmup - 5 : 0; }
      else { configuracao_benchmark.warmup += 5; }
    }
    return 1;
  }
  if(local_y >= 395 && local_y <= 415){
    if(local_x >= 230 && local_x <= 290){
      if(local_x < 260){ configuracao_benchmark.rigidez = fmaxf(0.0f, configuracao_benchmark.rigidez - 0.05f); }
      else { configuracao_benchmark.rigidez = fminf(1.0f, configuracao_benchmark.rigidez + 0.05f); }
    } else if(local_x >= 565 && local_x <= 635){
      if(local_x < 595){ configuracao_benchmark.posicao_densidade = configuracao_benchmark.posicao_densidade > 0 ? configuracao_benchmark.posicao_densidade - 1 : 0; }
      else { configuracao_benchmark.posicao_densidade = configuracao_benchmark.posicao_densidade < 4 ? configuracao_benchmark.posicao_densidade + 1 : 4; }
    }
    return 1;
  }
  if(local_y >= 375 && local_y <= 395){
    if(local_x >= 230 && local_x <= 290){
      if(local_x < 260){ configuracao_benchmark.raio_arrasto = fmaxf(0.0f, configuracao_benchmark.raio_arrasto - 5.0f); }
      else { configuracao_benchmark.raio_arrasto += 5.0f; }
    } else if(local_x >= 690 && local_x <= 800){
      configuracao_benchmark.anti_autointerferencia = !configuracao_benchmark.anti_autointerferencia;
    }
    return 1;
  }
  return 1;
}

void processar_clique_desenho(int x, int y){
  x = traduzCoordenadaX(x);
  y = traduzCoordenadaY(y);
  ponto mouse;
  mouse.point[0] = x;
  mouse.point[1] = y;
  mouse.point[2] = 1;
  switch(estado_atual.criacao_ou_selecao){
  case MODO_APAGAR_PONTO:
    for(int i = 0; i < g_clicks.quantidade_atual; i++){
      if(calcula_distancia(mouse, g_clicks.data[i]) < 4){
        for(int j = i; j < g_clicks.quantidade_atual - 1; j++){
          g_clicks.data[j] = g_clicks.data[j + 1];
        }
        g_clicks.quantidade_atual--;
        normalizar_densidade_bspline(0, 0);
        contadores_interface_atualizar(&estado_atual, &g_clicks, &geometria_curva.vertices);
        calcular_centro_medio(&centro, &g_clicks);
        precisa_refazer_curva = 1;
        glutPostRedisplay();
        break;
      }
    }

    break;
  case MODO_CRIAR_PONTO:
    pontos_push(&g_clicks, mouse);
    normalizar_densidade_bspline(0, 0);
    contadores_interface_atualizar(&estado_atual, &g_clicks, &geometria_curva.vertices);
    calcular_centro_medio(&centro, &g_clicks);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
    break;
  case MODO_SELECIONAR_PONTO:
    for(int i = 0; i < g_clicks.quantidade_atual; i++){
      if(calcula_distancia(mouse, g_clicks.data[i]) < 6){
        selecao_ponto.selecionado = 1;
        selecao_ponto.indice = i;
        break;
      }
    }
    break;
  case MODO_SELECIONAR_CURVA:
    switch(estado_atual.curva){
    case MODO_CURVA_BSPLINE: {
      ResultadoPicking resultado;
      selecao_bspline_topologica =
          sincronizar_bspline_topologica(estado_atual.poligono == MODO_POLIGONO_FECHADO) == 0;
      if(selecao_bspline_topologica){
        resultado = bspline_topologia_picking_arvore(&bspline_topologica, arvore_boxes, mouse, 5.0f);
      } else {
        resultado = picking_bspline(arvore_boxes, &g_clicks, mouse, 5.0f, FLT_MAX);
      }

      if(resultado.segmento_indice != -1){
        ReferenciaArrastoBSpline referencia;
        if(bspline_topologia_capturar_referencia_arrasto(&bspline_topologica, resultado.t,
                                                          &referencia) != 0){
          break;
        }
        selecao_curva.seg_curva = referencia.segmento_indice;
        selecao_curva.t = resultado.t;
        selecao_curva.u_global = referencia.u_global;
        selecao_curva.t_local = referencia.t_local;
        revisao_densidade_selecionada = obter_revisao_densidade();
        limiar_densidade_selecionado = obter_limiar_densidade();
        selecao_curva.curva_selecionada = MODO_CURVA_BSPLINE;
      }
      break;
    }
    case MODO_CURVA_BEZIER: {
      ResultadoPicking resultado = picking_bezier(arvore_boxes, &g_clicks, mouse, 5.0f, FLT_MAX);

      if(resultado.segmento_indice != -1){
        selecao_curva.seg_curva = resultado.segmento_indice;
        selecao_curva.t = resultado.t;
        selecao_curva.curva_selecionada = MODO_CURVA_BEZIER;
      }
      break;
    }
    case MODO_CURVA_HERMITE: {
      ResultadoPicking resultado = picking_hermite(arvore_boxes, &g_clicks, mouse, 5.0f, FLT_MAX);
      if(resultado.segmento_indice != -1){
        selecao_curva.seg_curva = resultado.segmento_indice;
        selecao_curva.t = resultado.t;
        selecao_curva.curva_selecionada = MODO_CURVA_HERMITE;
      }
      break;
    }
    case MODO_CURVA_CATMULLROM: {
      ResultadoPicking resultado =
          picking_catmullrom(arvore_boxes, &g_clicks, mouse, 5.0f, FLT_MAX);
      if(resultado.segmento_indice != -1){
        selecao_curva.seg_curva = resultado.segmento_indice;
        selecao_curva.t = resultado.t;
        selecao_curva.curva_selecionada = MODO_CURVA_CATMULLROM;
      }
      break;
    }
    default:
      printf("\n\tNão era para ser possível chegar aqui.");
      exit(-1);
      break;
    }
    break;
  case MODO_SELECIONAR_POLIGONO:
    switch(estado_atual.operacao){
    case TRANSLACAO:
      if(g_clicks.quantidade_atual >= 2){
        if((calcula_distancia(centro, mouse)) < 6){
          selecao_poligono = 1;
          break;
        }
        for(int i = 0; i < g_clicks.quantidade_atual; i++){
          if(calcula_distancia(mouse, g_clicks.data[i]) < 6){
            selecao_poligono = 2;
            selecao_ponto.indice = i;
            break;
          }
        }
        break;
      }
      break;
    case ROTACAO:
      printf("rotacao agora");
      if(g_clicks.quantidade_atual >= 2){
        for(int i = 0; i < g_clicks.quantidade_atual; i++){
          if(calcula_distancia(mouse, g_clicks.data[i]) < 6){
            selecao_poligono = 3;
            selecao_ponto.indice = i;
          }
        }
      }
      break;

    case ESCALA:
      printf("escala agora");
      if(g_clicks.quantidade_atual >= 2){
        for(int i = 0; i < g_clicks.quantidade_atual; i++){
          if(calcula_distancia(mouse, g_clicks.data[i]) < 6){
            selecao_poligono = 4;
            selecao_ponto.indice = i;
          }
        }
      }
      break;
    case SHEAR:
      if(g_clicks.quantidade_atual >= 2){
        for(int i = 0; i < g_clicks.quantidade_atual; i++){
          if(calcula_distancia(mouse, g_clicks.data[i]) < 6){
            if(iniciar_shear()){
              selecao_poligono = 5;
              selecao_ponto.indice = i;
            }
            break;
          }
        }
      }
      break;
    case NENHUMA:
      break;
    }
  }
}
int traduzCoordenadaX(int x){
  int largura = (glutGet(GLUT_WINDOW_WIDTH) - menu_largura) / 2;
  return (x < largura) ? (largura - x) * (-1) : x - largura;
}

int traduzCoordenadaY(int y){
  int altura = glutGet(GLUT_WINDOW_HEIGHT) / 2;
  return (y < altura) ? (altura - y) : (y - altura) * (-1);
}

void verificar_clique_botao_generico(void *botao, TipoBotao tipo, int x, int y){
  int x_botao = 0, y_botao = 0, altura_botao = 0, largura_botao = 0, mudanca = 0;
  Criacao_ou_selecao criacao_ou_selecao_ponto = MODO_CRIAR_PONTO;
  Poligono poligono = MODO_POLIGONO_ABERTO;
  Curva curva = MODO_CURVA_HERMITE;
  Operacoes operacao = NENHUMA;
  switch(tipo){
  case TIPO_BOTAO1: {
    Botoes1 *b = (Botoes1 *)botao;
    x_botao = b->x;
    y_botao = b->y;
    altura_botao = b->altura;
    largura_botao = b->largura;
    criacao_ou_selecao_ponto = b->acao;
    mudanca = 0;
    break;
  }
  case TIPO_BOTAO2: {
    Botoes2 *b = (Botoes2 *)botao;
    x_botao = b->x;
    y_botao = b->y;
    altura_botao = b->altura;
    largura_botao = b->largura;
    poligono = b->acao;
    mudanca = 1;
    break;
  }
  case TIPO_BOTAO3: {
    Botoes3 *b = (Botoes3 *)botao;
    x_botao = b->x;
    y_botao = b->y;
    altura_botao = b->altura;
    largura_botao = b->largura;
    curva = b->acao;
    mudanca = 2;
    break;
  }
  case TIPO_OPERACAO: {
    BotoesOperacoes *b = (BotoesOperacoes *)botao;
    x_botao = b->x;
    y_botao = b->y;
    altura_botao = b->altura;
    largura_botao = b->largura;
    operacao = b->acao;
    mudanca = 3;
    break;
  }
  default:
    return;
  }
  //  Verificar se clique foi dentro do botão
  if(x >= x_botao && x <= x_botao + largura_botao && y >= y_botao && y <= y_botao + altura_botao){
    switch(mudanca){
    case 0:
      precisa_refazer_curva = (criacao_ou_selecao_ponto == estado_atual.criacao_ou_selecao) ? 0 : 1;
      estado_atual.criacao_ou_selecao = criacao_ou_selecao_ponto;
      if(estado_atual.criacao_ou_selecao == MODO_CRIAR_PONTO){
        estado_atual.operacao = NENHUMA;
      }
      break;
    case 1:
      precisa_refazer_curva = (poligono == estado_atual.poligono) ? 0 : 1;
      estado_atual.poligono = poligono;
      break;
    case 2:
      precisa_refazer_curva = (curva == estado_atual.curva) ? 0 : 1;
      estado_atual.curva = curva;
      break;
    case 3:
      precisa_refazer_curva = (operacao == estado_atual.operacao) ? 0 : 1;
      estado_atual.operacao = operacao;
      break;
    }
    if(precisa_refazer_curva){
      glutPostRedisplay();
    }
  }
}
int processar_clique_menu(int x, int y){
  int altura_janela = glutGet(GLUT_WINDOW_HEIGHT);
  y = altura_janela - y; // Inverter Y (GLUT usa origem superior esquerda)
  if(estado_atual.criacao_ou_selecao == MODO_SELECIONAR_CURVA &&
     slider_contem(&slider_rigidez, x, y)){
    estado_atual.rigidez_movimento =
        slider_valor_por_x(x, slider_rigidez.x, slider_rigidez.largura);
    slider_rigidez.arrastando = 1;
    glutPostRedisplay();
    return 1;
  }
  if(densidade_contem(&seletor_densidade, x, y)){
    int posicao =
        densidade_posicao_por_x(x, seletor_densidade.x, seletor_densidade.largura);
    if(posicao != estado_atual.posicao_densidade){
      int posicao_anterior = estado_atual.posicao_densidade;
      estado_atual.posicao_densidade = posicao;
      estado_atual.limiar_distancia_controles = densidade_limiar_por_posicao(posicao);
      estado_atual.revisao_densidade++;
      normalizar_densidade_bspline(posicao < posicao_anterior, 1);
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
    }
    return 1;
  }
  if(estado_atual.criacao_ou_selecao == MODO_SELECIONAR_CURVA &&
     estado_atual.curva == MODO_CURVA_BSPLINE &&
     botao_anti_autointerferencia_contem(x, y)){
    definir_modo_anti_autointerferencia(!modo_anti_autointerferencia);
    glutPostRedisplay();
    return 1;
  }
  if(y <= botoes.botoes1[4].y + botoes.botoes1[4].altura + 2){
    for(int i = 0; i < 5; i++){
      verificar_clique_botao_generico(&botoes.botoes1[i], TIPO_BOTAO1, x, y);
    }
  } else if(y <= botoes.botoes2[1].y + botoes.botoes2[1].altura + 22){
    for(int i = 0; i < 2; i++){
      verificar_clique_botao_generico(&botoes.botoes2[i], TIPO_BOTAO2, x, y);
    }
  } else if(y <= botoes.botoes3[3].y + botoes.botoes3[3].altura + 2){
    for(int i = 0; i < 4; i++){
      verificar_clique_botao_generico(&botoes.botoes3[i], TIPO_BOTAO3, x, y);
    }
  } else if(estado_atual.criacao_ou_selecao != MODO_CRIAR_PONTO){
    for(int i = 0; i < 4; i++){
      verificar_clique_botao_generico(&botoes_operacoes[i], TIPO_OPERACAO, x, y);
    }
  }
  if(estado_atual.anti_autointerferencia &&
     (estado_atual.criacao_ou_selecao != MODO_SELECIONAR_CURVA ||
      estado_atual.curva != MODO_CURVA_BSPLINE)){
    definir_modo_anti_autointerferencia(0);
  }
  return 0;
}

void onMouse(int button, int state, int x, int y){
  if(button == GLUT_LEFT_BUTTON){
    if(state == GLUT_DOWN){
      if(painel_benchmark_aberto){
        (void)processar_clique_painel_benchmark(x, y);
        glutPostRedisplay();
        return;
      }
      int largura_janela = glutGet(GLUT_WINDOW_WIDTH);
      int largura_desenho = largura_janela - menu_largura;
      if(x < largura_desenho){
        if(benchmark_atalho_contem(x, y, largura_desenho, glutGet(GLUT_WINDOW_HEIGHT))){
          painel_benchmark_aberto = 1;
          benchmark_em_execucao = 0;
          glutPostRedisplay();
          return;
        }
        if(processar_clique_visualizacao(x, y)){
          return;
        }
        // Clique na área de desenho
        processar_clique_desenho(x, y);
      } else {
        // Clique no menu
        interacao_menu = processar_clique_menu(x - largura_desenho, y);
        if(botao_benchmark_contem(x - largura_desenho, glutGet(GLUT_WINDOW_HEIGHT) - y)){
          painel_benchmark_aberto = 1;
          interacao_menu = 0;
          glutPostRedisplay();
        }
      }
    } else {
      if(interacao_menu){
        interacao_menu = 0;
        finalizar_arrasto_menu();
        return;
      }
      if(finalizar_arrasto_menu()){
        return;
      }
      /* A geometria fica atualizada durante o arrasto; a árvore, usada apenas
         por picking, continua sendo reconstruída somente ao soltar o mouse. */
      gerar_curva_selecionada();
      // Libera árvore anterior antes de recriar
      aabb_tree_free(arvore_boxes);
      arvore_boxes = aabb_vec_para_arvore(&vetor_boxes);
      if(selecao_ponto.selecionado){
        selecao_ponto.selecionado = 0;
        selecao_ponto.indice = 0;
      }
      if(selecao_poligono){
        selecao_poligono = 0;
      }
      shear_arrastando = 0;
      eixo_shear = 0;
      if(selecao_curva.seg_curva >= 0){
        selecao_curva.seg_curva = -1;
      }
      selecao_bspline_topologica = 0;
    }
  }
  if((button == 3 || button == 4) && estado_atual.operacao == ESCALA){
    ponto mouse;
    mouse.point[0] = traduzCoordenadaX(x);
    mouse.point[1] = traduzCoordenadaY(y);
    mouse.point[2] = 1;
    if(calcula_distancia(mouse, centro) < 3){
      if(button == 3){
        aumentar_escala(&g_clicks, centro);
      } else {
        diminuir_escala(&g_clicks, centro);
      }
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
    }
  }
}

void onMouseMove(int x, int y){
  int largura_janela = glutGet(GLUT_WINDOW_WIDTH);
  int largura_desenho = largura_janela - menu_largura;
  int change = 0;
  int estado = 0;
  int menu_x = x - largura_desenho;
  int menu_y = glutGet(GLUT_WINDOW_HEIGHT) - y;

  if(x >= largura_desenho){
    // Mouse no menu

    for(int i = 0; i < 5; i++){
      Botoes1 *botao = &botoes.botoes1[i];
      estado = (menu_x >= botao->x && menu_x <= botao->x + botao->largura && menu_y >= botao->y &&
                menu_y <= botao->y + botao->altura);
      change += ((botao->destacado) != estado) ? 1 : 0;
      botao->destacado = estado;
    }
    for(int i = 0; i < 2; i++){
      Botoes2 *botao = &botoes.botoes2[i];
      estado = (menu_x >= botao->x && menu_x <= botao->x + botao->largura && menu_y >= botao->y &&
                menu_y <= botao->y + botao->altura);
      change += ((botao->destacado) != estado) ? 1 : 0;
      botao->destacado = estado;
    }
    for(int i = 0; i < 4; i++){
      Botoes3 *botao = &botoes.botoes3[i];
      estado = (menu_x >= botao->x && menu_x <= botao->x + botao->largura && menu_y >= botao->y &&
                menu_y <= botao->y + botao->altura);
      change += ((botao->destacado) != estado) ? 1 : 0;
      botao->destacado = estado;
    }
    estado = estado_atual.criacao_ou_selecao == MODO_SELECIONAR_CURVA &&
             estado_atual.curva == MODO_CURVA_BSPLINE &&
             botao_anti_autointerferencia_contem(menu_x, menu_y);
    change += (botao_anti_autointerferencia.destacado != estado) ? 1 : 0;
    botao_anti_autointerferencia.destacado = estado;
    if(estado_atual.criacao_ou_selecao != MODO_CRIAR_PONTO){
      for(int i = 0; i < 4; i++){
        BotoesOperacoes *botao = &botoes_operacoes[i];
        estado = (menu_x >= botao->x && menu_x <= botao->x + botao->largura && menu_y >= botao->y &&
                  menu_y <= botao->y + botao->altura);
        change += ((botao->destacado) != estado) ? 1 : 0;
        botao->destacado = estado;
      }
    }
    for(int i = 0; i < 2; i++){
      InfoItem *information = &info[i];
      estado = (menu_x >= information->x && menu_x <= information->x + information->largura &&
                menu_y >= information->y && menu_y <= information->y + information->altura);
      change += ((information->destacado) != estado) ? 1 : 0;
      information->destacado = estado;
    }
    processar_mouse_move_menu(menu_x, menu_y);
    if(change){
      precisa_refazer_curva = 1;
      glutPostRedisplay();
    }
  } else {
    botao_anti_autointerferencia.destacado = 0;
    processar_mouse_move_menu(-1, -1);
  }
}

void onMotion(int x, int y){
  int largura_desenho = glutGet(GLUT_WINDOW_WIDTH) - menu_largura;
  int menu_y = glutGet(GLUT_WINDOW_HEIGHT) - y;
  if(processar_arrasto_menu(x - largura_desenho, menu_y)){
    return;
  }
  x = traduzCoordenadaX(x);
  y = traduzCoordenadaY(y);
  ponto mouse;
  mouse.point[0] = x;
  mouse.point[1] = y;
  if(selecao_curva.seg_curva >= 0){
    switch(selecao_curva.curva_selecionada){
    case MODO_CURVA_BSPLINE:
      if(selecao_bspline_topologica){
        SnapshotArrastoBSpline snapshot;
        int protegido = modo_anti_autointerferencia;
        int resultado = protegido ? snapshot_capturar(&snapshot) : 0;
        if(resultado == 0 &&
           bspline_topologia_arrastar(&bspline_topologica, selecao_curva.u_global, mouse,
                                      obter_rigidez_movimento()) == 0 &&
           refit_obb_bspline_arrastada(selecao_curva.seg_curva) == 0 &&
           sincronizar_controles_da_bspline() == 0 &&
           atualizar_densidade_bspline_arrastada() >= 0){
          if(protegido && bspline_possui_autointerseccao_local(selecao_curva.seg_curva) != 0){
            snapshot_restaurar(&snapshot);
          }
        } else if(protegido){
          snapshot_restaurar(&snapshot);
        }
        if(protegido){
          snapshot_liberar(&snapshot);
        }
      } else {
        arrastar_ponto_bspline(&g_clicks, selecao_curva.seg_curva, selecao_curva.t, mouse,
                               obter_rigidez_movimento());
      }
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_HERMITE:
      arrastar_ponto_hermite(&g_clicks, selecao_curva.seg_curva, selecao_curva.t, mouse,
                             obter_rigidez_movimento());
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_BEZIER:
      arrastar_ponto_bezier(&g_clicks, selecao_curva.seg_curva, selecao_curva.t, mouse,
                            obter_rigidez_movimento());
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_CATMULLROM:
      arrastar_ponto_catmullrom(&g_clicks, selecao_curva.seg_curva, selecao_curva.t, mouse,
                                obter_rigidez_movimento());
      calcular_centro_medio(&centro, &g_clicks);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    default:
      printf("\n\tNão era para chegar aqui");
      exit(-1);
      break;
    }
  } else if(selecao_ponto.selecionado){
    g_clicks.data[selecao_ponto.indice].point[0] = x;
    g_clicks.data[selecao_ponto.indice].point[1] = y;
    calcular_centro_medio(&centro, &g_clicks);
    precisa_refazer_curva = 1;
    glutPostRedisplay(); // Redesenhar se necessário
  } else if(selecao_poligono == 1 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    translacao_com_mouse(&g_clicks, centro, x, y);
    calcular_centro_medio(&centro, &g_clicks);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 2 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    translacao_com_mouse(&g_clicks, g_clicks.data[selecao_ponto.indice], x, y);
    calcular_centro_medio(&centro, &g_clicks);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 3 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    rotacionar_com_mouse(&g_clicks, &centro, mouse, selecao_ponto.indice);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 4 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    escala_com_mouse(&g_clicks, &centro, mouse, selecao_ponto.indice);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 5 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    if(!restaurar_controles_shear()){
      return;
    }
    ponto controle = controles_shear_iniciais.data[selecao_ponto.indice];
    float dx = mouse.point[0] - controle.point[0];
    float dy = mouse.point[1] - controle.point[1];
    float vx = controle.point[0] - centro_shear_inicial.point[0];
    float vy = controle.point[1] - centro_shear_inicial.point[1];
    if(eixo_shear == 0){
      if(fabsf(dx) >= fabsf(dy) && fabsf(vy) > 1e-6f){
        eixo_shear = 1;
      } else if(fabsf(vx) > 1e-6f){
        eixo_shear = 2;
      }
    }
    if(eixo_shear == 1){
      cisalhar_x_com_mouse(&g_clicks, &centro_shear_inicial, mouse, selecao_ponto.indice);
    } else if(eixo_shear == 2){
      cisalhar_y_com_mouse(&g_clicks, &centro_shear_inicial, mouse, selecao_ponto.indice);
    }
    calcular_centro_medio(&centro, &g_clicks);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  }
}
