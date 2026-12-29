#define _POSIX_C_SOURCE 199309L
#include "painel_gl.h"
#include "benchmark_painel.h"
#include "renderizacao_buffers.h"
#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

static void retangulo_benchmark(int x, int y, int largura, int altura, float r, float g, float b);
static int painel_benchmark_aberto;
static int benchmark_em_execucao;
static ConfiguracaoBenchmark configuracao_benchmark;
static ResultadoBenchmarkPainel resultados_benchmark[BENCH_CURVAS][BENCH_TESTES];
static uint32_t aleatorio_benchmark;
static int benchmark_curva_atual, benchmark_teste_atual, benchmark_amostra_atual;
void painel_inicializar(void){ benchmark_configuracao_padrao(&configuracao_benchmark); }
void painel_abrir(void){ painel_benchmark_aberto = 1; benchmark_em_execucao = 0; }
int painel_aberto(void){ return painel_benchmark_aberto; }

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

int benchmark_atalho_contem(int x, int y, int largura_desenho, int altura){
  return x >= 12 && x <= 142 && y >= 12 && y <= 48 && x < largura_desenho &&
         y < altura;
}

void desenhar_atalho_benchmark(int largura_desenho, int altura){
  float x = -0.5f * (float)largura_desenho + 12.0f;
  float y = 0.5f * (float)altura - 48.0f;
  retangulo_benchmark((int)x, (int)y,
                      130, 36, 0.12f, 0.28f, 0.45f);
  glColor3f(1.0f, 1.0f, 1.0f);
  texto_bitmap((int)(x + 9.0f),
               (int)(y + 12.0f), "Benchmark");
}

void texto_bitmap(int x, int y, const char *texto){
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

void passo_benchmark_painel(void){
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

void desenhar_painel_benchmark(int largura, int altura){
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

double agora_benchmark_ms(void){
  struct timespec instante;
  clock_gettime(CLOCK_MONOTONIC, &instante);
  return (double)instante.tv_sec * 1000.0 + (double)instante.tv_nsec / 1000000.0;
}

int processar_clique_painel_benchmark(int x, int y){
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
