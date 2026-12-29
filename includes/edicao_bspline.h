#ifndef EDICAO_BSPLINE_H
#define EDICAO_BSPLINE_H
#include "geometria_curvas.h"
#include "obb.h"

typedef struct {
  int seg_curva;
  float t;
  float u_global;
  float t_local;
  Curva curva_selecionada;
} Selecao_curva;

typedef struct {
  EstadoAplicacao *estado;
  Pontos controles;
  Selecao_curva selecao_curva;
  ponto centro;
  BSplineTopologia bspline_topologica;
  OBBArvore arvore_obb;
  int bspline_topologica_inicializada;
  int selecao_bspline_topologica;
  unsigned revisao_densidade_selecionada;
  float limiar_densidade_selecionado;
  int modo_anti_autointerferencia;
} EditorBSpline;

void editor_arrastar(EditorBSpline *ed, ponto mouse);
int sincronizar_bspline_topologica(EditorBSpline *ed, int fechado);
int reconstruir_arvore_obb_bspline(EditorBSpline *ed);
void normalizar_densidade_bspline(EditorBSpline *ed, int preferir_remocao, int todos_os_spans);
int editor_proteger(EditorBSpline *ed, int ativo);
#endif
