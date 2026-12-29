#define _POSIX_C_SOURCE 199309L
#define GL_GLEXT_PROTOTYPES
#include "opengl.h"
#include "obb.h"
#include "painel_gl.h"
#include "edicao_bspline.h"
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
static Pontos g_curva_atual;
static Selecao selecao_ponto;
static int selecao_poligono;
static int precisa_refazer_curva;
static AABB_vec vetor_boxes;
static AABBTREE *arvore_boxes;
static GeometriaCurvas geometria_curva, proxima_geometria;
static AABB_vec proximas_caixas;
static int interacao_menu;
static Pontos controles_shear_iniciais;
static ponto centro_shear_inicial;
static int shear_arrastando;
static int eixo_shear;
static int mostrar_pontos_controle = 1;
static int mostrar_arestas_controle = 1;
static int mostrar_aabbs = 0;
static int mostrar_arvore_aabb = 0;
static int mostrar_obbs = 0;
static int mostrar_arvore_obb = 0;
static BuffersRenderizacao buffers_renderizacao;
static EditorBSpline editor = {.estado = &estado_atual};

int definir_modo_anti_autointerferencia(int ativo){ return editor_proteger(&editor, ativo); }
/* Configurações visuais. */
static float cor_fundo[3] = {0.2f, 0.3f, 0.4f};

static void desenhar_quadro_benchmark_vbo(void);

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

static void desenhar_quadro_benchmark_vbo(void){
  glClear(GL_COLOR_BUFFER_BIT);
  glColor3f(1.0f, 0.0f, 0.0f);
  glPointSize(8.0f);
  renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles, GL_POINTS,
                               editor.controles.quantidade_atual);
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
  pontos_init(&editor.controles, 20);
  pontos_init(&g_curva_atual, 100);
  pontos_init(&controles_shear_iniciais, 20);
  performance_definir_buffers(&editor.controles, &g_curva_atual);
  geometria_curvas_init(&geometria_curva);
  contadores_interface_atualizar(&estado_atual, &editor.controles, &geometria_curva.vertices);
  editor.bspline_topologica_inicializada = 0;
  obb_arvore_init(&editor.arvore_obb);
  editor.selecao_bspline_topologica = 0;
  aabb_vec_init(&vetor_boxes, 20);
  selecao_ponto.selecionado = 0;
  selecao_ponto.indice = 0;
  selecao_poligono = 0;
  shear_arrastando = 0;
  eixo_shear = 0;
  painel_inicializar();
  renderizacao_buffers_inicializar(&buffers_renderizacao);
  editor.centro.point[0] = 0;
  editor.centro.point[1] = 0;
  editor.centro.point[2] = 1;
  printf("OpenGL inicializado com sucesso!\n");
}

void finalizar_aplicacao(void){
  renderizacao_buffers_liberar(&buffers_renderizacao);
  aabb_tree_free(arvore_boxes);
  free(vetor_boxes.dados);
  free(proximas_caixas.dados);
  geometria_curvas_free(&proxima_geometria);
  geometria_curvas_free(&geometria_curva);
  if(editor.bspline_topologica_inicializada){
    bspline_topologia_liberar(&editor.bspline_topologica);
  }
  obb_arvore_liberar(&editor.arvore_obb);
  pontos_free(&g_curva_atual);
  pontos_free(&editor.controles);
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
    if(pontos_push(&editor.controles, controle) != 0){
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
    editor.controles.data[indice].point[1] = sinf((float)i * 0.1f) * 260.0f;
    precisa_refazer_curva = 1;
    gerar_curva_selecionada();
    desenhar_quadro_benchmark_vbo();
  }
  double completo_ms = (agora_benchmark_ms() - inicio) / (double)quadros;
  printf("[BENCH-VBO] controles=%d | vertices=%d | estatico=%.3f ms (%.1f FPS) | "
         "atualizacao+upload+desenho=%.3f ms (%.1f FPS)\n",
         editor.controles.quantidade_atual, geometria_curva.vertices.quantidade_atual, desenho_ms,
         desenho_ms > 0.0 ? 1000.0 / desenho_ms : 0.0, completo_ms,
         completo_ms > 0.0 ? 1000.0 / completo_ms : 0.0);
}

static int iniciar_shear(void){
  if(editor.controles.quantidade_atual < 2){
    return 0;
  }
  if(editor.controles.quantidade_atual > controles_shear_iniciais.quantidade_max){
    pontos_free(&controles_shear_iniciais);
    pontos_init(&controles_shear_iniciais, (size_t)editor.controles.quantidade_atual);
  }
  memcpy(controles_shear_iniciais.data, editor.controles.data,
         (size_t)editor.controles.quantidade_atual * sizeof(*editor.controles.data));
  controles_shear_iniciais.quantidade_atual = editor.controles.quantidade_atual;
  centro_shear_inicial = editor.centro;
  shear_arrastando = 1;
  eixo_shear = 0;
  return 1;
}

static int restaurar_controles_shear(void){
  if(!shear_arrastando || controles_shear_iniciais.quantidade_atual != editor.controles.quantidade_atual){
    return 0;
  }
  memcpy(editor.controles.data, controles_shear_iniciais.data,
         (size_t)editor.controles.quantidade_atual * sizeof(*editor.controles.data));
  editor.centro = centro_shear_inicial;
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

static void desenhar_obb_caixa(const OBB *caixa, float r, float g, float b){
  if(!caixa){ return; }
  ponto vertices[4];
  vertices_obb(caixa, vertices);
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
  if(estado_atual.curva == MODO_CURVA_BSPLINE && editor.controles.quantidade_atual >= 4){
    if(sincronizar_bspline_topologica(&editor, fechado)){ return; }
    performance_iniciar_geracao_topologica();
    resultado = geometria_curvas_atualizar_bspline_topologica(&proxima_geometria, &proximas_caixas,
                                                               &editor.bspline_topologica);
    performance_finalizar_geracao_topologica((size_t)proxima_geometria.vertices.quantidade_atual);
    if(!resultado && !editor.arvore_obb.quantidade_folhas){ resultado = reconstruir_arvore_obb_bspline(&editor); }
  } else {
    obb_arvore_liberar(&editor.arvore_obb);
    resultado = geometria_curvas_atualizar(&proxima_geometria, &g_curva_atual, &proximas_caixas,
                                            &editor.controles, estado_atual.curva, fechado);
  }
  AABBTREE *nova = resultado ? NULL : aabb_vec_para_arvore(&proximas_caixas);
  if(resultado || (!nova && proximas_caixas.quantidade)){
    fprintf(stderr, "Geometria incompleta. Mantendo o último traço válido.\n");
    return;
  }
  GeometriaCurvas anterior = geometria_curva;
  geometria_curva = proxima_geometria;
  proxima_geometria = anterior;
  AABB_vec antigas = vetor_boxes;
  vetor_boxes = proximas_caixas;
  proximas_caixas = antigas;
  aabb_tree_free(arvore_boxes);
  arvore_boxes = nova;
  contadores_interface_atualizar(&estado_atual, &editor.controles, &geometria_curva.vertices);
  performance_definir_buffers(&editor.controles, &geometria_curva.vertices);
  renderizacao_buffers_atualizar(&buffers_renderizacao, &geometria_curva, &editor.controles);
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
  if(editor.controles.quantidade_atual < 2){
    return;
  }
  // Desenhar cruz no editor.centro
  glColor3f(1.0f, 1.0f, 0.0f); // Magenta
  glLineWidth(2.0f);

  glBegin(GL_LINES);
  glVertex2f(editor.centro.point[0] - 10, editor.centro.point[1]);
  glVertex2f(editor.centro.point[0] + 10, editor.centro.point[1]);
  glVertex2f(editor.centro.point[0], editor.centro.point[1] - 10);
  glVertex2f(editor.centro.point[0], editor.centro.point[1] + 10);
  glEnd();

  glPointSize(8.0f);
  glBegin(GL_POINTS);
  glVertex2f(editor.centro.point[0], editor.centro.point[1]);
  glEnd();
}

void desenhar_conteudo_principal(){
  gerar_curva_selecionada();
  if(precisa_refazer_curva){ desenhar_curva_atual(); return; }
  if(mostrar_pontos_controle){
    glColor3f(1.0f, 0.0f, 0.0f);
    glPointSize(8.0f);
    renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles, GL_POINTS,
                                 editor.controles.quantidade_atual);
  }
  if(mostrar_arestas_controle){
    glColor3f(0.0f, 1.0f, 0.0f);
    glLineWidth(0.1f);
    switch(estado_atual.poligono){
    case MODO_POLIGONO_FECHADO:
      if(editor.controles.quantidade_atual <= 2){
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_STRIP, editor.controles.quantidade_atual);
      } else {
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_LOOP, editor.controles.quantidade_atual);
      }
      break;
    case MODO_POLIGONO_ABERTO:
      if(editor.controles.quantidade_atual >= 2){
        renderizacao_desenhar_buffer(&buffers_renderizacao, buffers_renderizacao.controles,
                                     GL_LINE_STRIP, editor.controles.quantidade_atual);
      }
      break;
    }
  }

  desenhar_centro_poligono();
  if(mostrar_aabbs){ desenhar_aabbs_renderizados(&geometria_curva); }
  if(mostrar_arvore_aabb){ desenhar_arvore_aabb(arvore_boxes); }
  if(mostrar_obbs){ desenhar_obbs_folhas(&editor.arvore_obb); }
  if(mostrar_arvore_obb){ desenhar_arvore_obb(&editor.arvore_obb); }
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

void processar_clique_desenho(int x, int y){
  x = traduzCoordenadaX(x);
  y = traduzCoordenadaY(y);
  ponto mouse = {{0,0,1}};
  mouse.point[0] = x;
  mouse.point[1] = y;
  mouse.point[2] = 1;
  switch(estado_atual.criacao_ou_selecao){
  case MODO_APAGAR_PONTO:
    for(int i = 0; i < editor.controles.quantidade_atual; i++){
      if(calcula_distancia(mouse, editor.controles.data[i]) < 4){
        for(int j = i; j < editor.controles.quantidade_atual - 1; j++){
          editor.controles.data[j] = editor.controles.data[j + 1];
        }
        editor.controles.quantidade_atual--;
        normalizar_densidade_bspline(&editor, 0, 0);
        contadores_interface_atualizar(&estado_atual, &editor.controles, &geometria_curva.vertices);
        calcular_centro_medio(&editor.centro, &editor.controles);
        precisa_refazer_curva = 1;
        glutPostRedisplay();
        break;
      }
    }

    break;
  case MODO_CRIAR_PONTO:
    if(pontos_push(&editor.controles, mouse)){ return; }
    normalizar_densidade_bspline(&editor, 0, 0);
    contadores_interface_atualizar(&estado_atual, &editor.controles, &geometria_curva.vertices);
    calcular_centro_medio(&editor.centro, &editor.controles);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
    break;
  case MODO_SELECIONAR_PONTO:
    for(int i = 0; i < editor.controles.quantidade_atual; i++){
      if(calcula_distancia(mouse, editor.controles.data[i]) < 6){
        selecao_ponto.selecionado = 1;
        selecao_ponto.indice = i;
        break;
      }
    }
    break;
  case MODO_SELECIONAR_CURVA:
    gerar_curva_selecionada();
    if(precisa_refazer_curva){ return; }
    switch(estado_atual.curva){
    case MODO_CURVA_BSPLINE: {
      ResultadoPicking resultado;
      editor.selecao_bspline_topologica =
          sincronizar_bspline_topologica(&editor, estado_atual.poligono == MODO_POLIGONO_FECHADO) == 0;
      if(editor.selecao_bspline_topologica){
        resultado = bspline_topologia_picking_arvore(&editor.bspline_topologica, arvore_boxes, mouse, 5.0f);
      } else {
        resultado = picking_bspline(arvore_boxes, &editor.controles, mouse, 5.0f, FLT_MAX);
      }

      if(resultado.segmento_indice != -1){
        ReferenciaArrastoBSpline referencia;
        if(bspline_topologia_capturar_referencia_arrasto(&editor.bspline_topologica, resultado.t,
                                                          &referencia) != 0){
          break;
        }
        editor.selecao_curva.seg_curva = referencia.segmento_indice;
        editor.selecao_curva.t = resultado.t;
        editor.selecao_curva.u_global = referencia.u_global;
        editor.selecao_curva.t_local = referencia.t_local;
        editor.revisao_densidade_selecionada = obter_revisao_densidade();
        editor.limiar_densidade_selecionado = obter_limiar_densidade();
        editor.selecao_curva.curva_selecionada = MODO_CURVA_BSPLINE;
      }
      break;
    }
    case MODO_CURVA_BEZIER: {
      ResultadoPicking resultado = picking_bezier(arvore_boxes, &editor.controles, mouse, 5.0f, FLT_MAX);

      if(resultado.segmento_indice != -1){
        editor.selecao_curva.seg_curva = resultado.segmento_indice;
        editor.selecao_curva.t = resultado.t;
        editor.selecao_curva.curva_selecionada = MODO_CURVA_BEZIER;
      }
      break;
    }
    case MODO_CURVA_HERMITE: {
      ResultadoPicking resultado = picking_hermite(arvore_boxes, &editor.controles, mouse, 5.0f, FLT_MAX);
      if(resultado.segmento_indice != -1){
        editor.selecao_curva.seg_curva = resultado.segmento_indice;
        editor.selecao_curva.t = resultado.t;
        editor.selecao_curva.curva_selecionada = MODO_CURVA_HERMITE;
      }
      break;
    }
    case MODO_CURVA_CATMULLROM: {
      ResultadoPicking resultado =
          picking_catmullrom(arvore_boxes, &editor.controles, mouse, 5.0f, FLT_MAX);
      if(resultado.segmento_indice != -1){
        editor.selecao_curva.seg_curva = resultado.segmento_indice;
        editor.selecao_curva.t = resultado.t;
        editor.selecao_curva.curva_selecionada = MODO_CURVA_CATMULLROM;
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
      if(editor.controles.quantidade_atual >= 2){
        if((calcula_distancia(editor.centro, mouse)) < 6){
          selecao_poligono = 1;
          break;
        }
        for(int i = 0; i < editor.controles.quantidade_atual; i++){
          if(calcula_distancia(mouse, editor.controles.data[i]) < 6){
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
      if(editor.controles.quantidade_atual >= 2){
        for(int i = 0; i < editor.controles.quantidade_atual; i++){
          if(calcula_distancia(mouse, editor.controles.data[i]) < 6){
            selecao_poligono = 3;
            selecao_ponto.indice = i;
          }
        }
      }
      break;

    case ESCALA:
      printf("escala agora");
      if(editor.controles.quantidade_atual >= 2){
        for(int i = 0; i < editor.controles.quantidade_atual; i++){
          if(calcula_distancia(mouse, editor.controles.data[i]) < 6){
            selecao_poligono = 4;
            selecao_ponto.indice = i;
          }
        }
      }
      break;
    case SHEAR:
      if(editor.controles.quantidade_atual >= 2){
        for(int i = 0; i < editor.controles.quantidade_atual; i++){
          if(calcula_distancia(mouse, editor.controles.data[i]) < 6){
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
      precisa_refazer_curva |= (criacao_ou_selecao_ponto == estado_atual.criacao_ou_selecao) ? 0 : 1;
      estado_atual.criacao_ou_selecao = criacao_ou_selecao_ponto;
      if(estado_atual.criacao_ou_selecao == MODO_CRIAR_PONTO){
        estado_atual.operacao = NENHUMA;
      }
      break;
    case 1:
      precisa_refazer_curva |= (poligono == estado_atual.poligono) ? 0 : 1;
      estado_atual.poligono = poligono;
      break;
    case 2:
      precisa_refazer_curva |= (curva == estado_atual.curva) ? 0 : 1;
      estado_atual.curva = curva;
      break;
    case 3:
      precisa_refazer_curva |= (operacao == estado_atual.operacao) ? 0 : 1;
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
      normalizar_densidade_bspline(&editor, posicao < posicao_anterior, 1);
      calcular_centro_medio(&editor.centro, &editor.controles);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
    }
    return 1;
  }
  if(estado_atual.criacao_ou_selecao == MODO_SELECIONAR_CURVA &&
     estado_atual.curva == MODO_CURVA_BSPLINE &&
     botao_anti_autointerferencia_contem(x, y)){
    definir_modo_anti_autointerferencia(!editor.modo_anti_autointerferencia);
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
      if(painel_aberto()){
        (void)processar_clique_painel_benchmark(x, y);
        glutPostRedisplay();
        return;
      }
      int largura_janela = glutGet(GLUT_WINDOW_WIDTH);
      int largura_desenho = largura_janela - menu_largura;
      if(x < largura_desenho){
        if(benchmark_atalho_contem(x, y, largura_desenho, glutGet(GLUT_WINDOW_HEIGHT))){
          painel_abrir();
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
          painel_abrir();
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
      gerar_curva_selecionada();
      if(selecao_ponto.selecionado){
        selecao_ponto.selecionado = 0;
        selecao_ponto.indice = 0;
      }
      if(selecao_poligono){
        selecao_poligono = 0;
      }
      shear_arrastando = 0;
      eixo_shear = 0;
      if(editor.selecao_curva.seg_curva >= 0){
        editor.selecao_curva.seg_curva = -1;
      }
      editor.selecao_bspline_topologica = 0;
    }
  }
  if((button == 3 || button == 4) && estado_atual.operacao == ESCALA){
    ponto mouse;
    mouse.point[0] = traduzCoordenadaX(x);
    mouse.point[1] = traduzCoordenadaY(y);
    mouse.point[2] = 1;
    if(calcula_distancia(mouse, editor.centro) < 3){
      if(button == 3){
        aumentar_escala(&editor.controles, editor.centro);
      } else {
        diminuir_escala(&editor.controles, editor.centro);
      }
      calcular_centro_medio(&editor.centro, &editor.controles);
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
  ponto mouse = {{0,0,1}};
  mouse.point[0] = x;
  mouse.point[1] = y;
  if(editor.selecao_curva.seg_curva >= 0){
    switch(editor.selecao_curva.curva_selecionada){
    case MODO_CURVA_BSPLINE:
      if(editor.selecao_bspline_topologica){
        editor_arrastar(&editor, mouse);
      } else {
        arrastar_ponto_bspline(&editor.controles, editor.selecao_curva.seg_curva, editor.selecao_curva.t, mouse,
                               obter_rigidez_movimento());
      }
      calcular_centro_medio(&editor.centro, &editor.controles);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_HERMITE:
      arrastar_ponto_hermite(&editor.controles, editor.selecao_curva.seg_curva, editor.selecao_curva.t, mouse,
                             obter_rigidez_movimento());
      calcular_centro_medio(&editor.centro, &editor.controles);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_BEZIER:
      arrastar_ponto_bezier(&editor.controles, editor.selecao_curva.seg_curva, editor.selecao_curva.t, mouse,
                            obter_rigidez_movimento());
      calcular_centro_medio(&editor.centro, &editor.controles);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    case MODO_CURVA_CATMULLROM:
      arrastar_ponto_catmullrom(&editor.controles, editor.selecao_curva.seg_curva, editor.selecao_curva.t, mouse,
                                obter_rigidez_movimento());
      calcular_centro_medio(&editor.centro, &editor.controles);
      precisa_refazer_curva = 1;
      glutPostRedisplay();
      break;
    default:
      printf("\n\tNão era para chegar aqui");
      exit(-1);
      break;
    }
  } else if(selecao_ponto.selecionado){
    editor.controles.data[selecao_ponto.indice].point[0] = x;
    editor.controles.data[selecao_ponto.indice].point[1] = y;
    calcular_centro_medio(&editor.centro, &editor.controles);
    precisa_refazer_curva = 1;
    glutPostRedisplay(); // Redesenhar se necessário
  } else if(selecao_poligono == 1 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    translacao_com_mouse(&editor.controles, editor.centro, x, y);
    calcular_centro_medio(&editor.centro, &editor.controles);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 2 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    translacao_com_mouse(&editor.controles, editor.controles.data[selecao_ponto.indice], x, y);
    calcular_centro_medio(&editor.centro, &editor.controles);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 3 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    rotacionar_com_mouse(&editor.controles, &editor.centro, mouse, selecao_ponto.indice);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  } else if(selecao_poligono == 4 && estado_atual.criacao_ou_selecao == MODO_SELECIONAR_POLIGONO){
    escala_com_mouse(&editor.controles, &editor.centro, mouse, selecao_ponto.indice);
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
      cisalhar_x_com_mouse(&editor.controles, &centro_shear_inicial, mouse, selecao_ponto.indice);
    } else if(eixo_shear == 2){
      cisalhar_y_com_mouse(&editor.controles, &centro_shear_inicial, mouse, selecao_ponto.indice);
    }
    calcular_centro_medio(&editor.centro, &editor.controles);
    precisa_refazer_curva = 1;
    glutPostRedisplay();
  }
}
