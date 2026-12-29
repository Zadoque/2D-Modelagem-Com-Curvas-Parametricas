#ifndef OPENGL_H
#define OPENGL_H

#include "pontos.h"
#include "vetor.h"
#include "menu.h"
#include "aabb.h"
#include "performance.h"
#include "geometria_curvas.h"
// Incluir todas as curvas
#include "curvas/hermite.h"
#include "curvas/bezier.h"
#include "curvas/bspline.h"
#include "curvas/catmullrom.h"
#include "transformacoes.h"
#include "contadores_interface.h"

typedef struct {
  int indice;
  int selecionado;
} Selecao;

#include "edicao_bspline.h"
void initGL(void);
void finalizar_aplicacao(void);
void AlteraTamanhoJanela(int w, int h);
void display(void);
void desenhar_conteudo_principal(void);
void gerar_curva_selecionada(void);
void desenhar_curva_atual(void);
void onMouse(int button, int state, int x, int y);
void onMouseMove(int x, int y);
void onMotion(int x, int y);
/* Núcleo da issue #19; a interface da issue #18 chama esta função. */
int definir_modo_anti_autointerferencia(int ativo);
void opengl_benchmark_vbo_executar(int quantidade_controles, int quadros);
int traduzCoordenadaX(int x);
int traduzCoordenadaY(int y);

#endif
