#include "edicao_bspline.h"
#include <stdio.h>
#include <math.h>

#define TOLERANCIA_FORMA_DENSIDADE 1e-3f
#define TOLERANCIA_AUTOINTERFERENCIA 0.05f
int sincronizar_bspline_topologica(EditorBSpline *ed, int fechado){
  if(ed->controles.quantidade_atual < 4){
    return -1;
  }
  if(!ed->bspline_topologica_inicializada ||
     ed->bspline_topologica.fechado != fechado ||
     ed->bspline_topologica.quantidade_controles_base != ed->controles.quantidade_atual){
    BSplineTopologia nova = {0};
    int resultado = fechado ?
                        bspline_topologia_inicializar_uniforme_fechada(&nova, &ed->controles, 3) :
                        bspline_topologia_inicializar_uniforme_aberta(&nova, &ed->controles, 3);
    if(resultado != 0){
      return -1;
    }
    bspline_topologia_liberar(&ed->base_densidade);
    bspline_topologia_liberar(&ed->bspline_topologica);
    ed->bspline_topologica = nova;
    ed->bspline_topologica_inicializada = 1;
    obb_arvore_liberar(&ed->arvore_obb);
    return 0;
  }
  for(int i = 0; i < ed->controles.quantidade_atual; i++){
    if(calcula_distancia(ed->bspline_topologica.controles.data[i], ed->controles.data[i]) > 0){
      bspline_topologia_liberar(&ed->base_densidade);
      obb_arvore_liberar(&ed->arvore_obb);
      ed->bspline_topologica.controles.data[i] = ed->controles.data[i];
    }
  }
  return 0;
}

int reconstruir_arvore_obb_bspline(EditorBSpline *ed){
  if(!ed->bspline_topologica_inicializada){
    return -1;
  }
  return obb_arvore_construir_bspline(&ed->arvore_obb, &ed->bspline_topologica);
}

static int vizinhos_bspline(EditorBSpline *ed, int span_central, int segmentos[7]){
  int quantidade = 0, n = ed->arvore_obb.quantidade_folhas;
  for(int d = -3; d <= 3 && quantidade < n; d++){
    int i = span_central + d;
    if(ed->bspline_topologica.fechado){ i = (i % n + n) % n; }
    if(i >= 0 && i < n){ segmentos[quantidade++] = i; }
  }
  return quantidade;
}

static int refit_obb_bspline_arrastada(EditorBSpline *ed, int span_central){
  int segmentos[7];
  int quantidade = vizinhos_bspline(ed, span_central, segmentos);
  return obb_arvore_refit_bspline(&ed->arvore_obb, &ed->bspline_topologica, segmentos, quantidade);
}

static int sincronizar_controles_da_bspline(EditorBSpline *ed){
  if(!ed->bspline_topologica_inicializada){
    return -1;
  }
  if(pontos_reservar(&ed->controles, (size_t)ed->bspline_topologica.quantidade_controles_base)){ return -1; }
  ed->controles.quantidade_atual = 0;
  for(int i = 0; i < ed->bspline_topologica.quantidade_controles_base; i++){
    if(pontos_push(&ed->controles, ed->bspline_topologica.controles.data[i]) != 0){
      return -1;
    }
  }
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

static int snapshot_capturar(EditorBSpline *ed, SnapshotArrastoBSpline *snapshot){
  *snapshot = (SnapshotArrastoBSpline){0};
  if(bspline_topologia_copiar(&ed->bspline_topologica, &snapshot->spline) != 0){ return -1; }
  snapshot->selecao = ed->selecao_curva;
  snapshot->revisao_densidade = ed->revisao_densidade_selecionada;
  snapshot->limiar_densidade = ed->limiar_densidade_selecionado;
  snapshot->centro = ed->centro;
  snapshot->valido = 1;
  return 0;
}

static int snapshot_restaurar(EditorBSpline *ed, SnapshotArrastoBSpline *snapshot){
  if(!snapshot->valido){ return -1; }
  bspline_topologia_liberar(&ed->bspline_topologica);
  ed->bspline_topologica = snapshot->spline;
  snapshot->spline = (BSplineTopologia){0};
  snapshot->valido = 0;
  ed->selecao_curva = snapshot->selecao;
  ed->revisao_densidade_selecionada = snapshot->revisao_densidade;
  ed->limiar_densidade_selecionado = snapshot->limiar_densidade;
  ed->centro = snapshot->centro;
  obb_arvore_liberar(&ed->arvore_obb);
  if(sincronizar_controles_da_bspline(ed) || reconstruir_arvore_obb_bspline(ed)){ return -1; }
  return 0;
}

static int bspline_possui_autointerseccao(EditorBSpline *ed){
  return obb_bspline_autointerseccoes(&ed->arvore_obb, &ed->bspline_topologica,
                                      TOLERANCIA_AUTOINTERFERENCIA, NULL, 0);
}

static int bspline_possui_autointerseccao_local(EditorBSpline *ed, int span_central){
  int segmentos[7];
  int quantidade = vizinhos_bspline(ed, span_central, segmentos);
  return obb_bspline_autointerseccoes_locais(&ed->arvore_obb, &ed->bspline_topologica, segmentos,
                                              quantidade, TOLERANCIA_AUTOINTERFERENCIA,
                                              NULL, 0);
}

int editor_proteger(EditorBSpline *ed, int ativo){
  if(!ativo){
    ed->modo_anti_autointerferencia = 0;
    ed->estado->anti_autointerferencia = 0;
    return 0;
  }
  if(ed->estado->curva != MODO_CURVA_BSPLINE || !ed->bspline_topologica_inicializada ||
     ed->arvore_obb.quantidade_folhas <= 0 || bspline_possui_autointerseccao(ed) != 0){
    ed->modo_anti_autointerferencia = 0;
    ed->estado->anti_autointerferencia = 0;
    return -1;
  }
  ed->modo_anti_autointerferencia = 1;
  ed->estado->anti_autointerferencia = 1;
  return 0;
}

/* Toda alteração de nós feita pela interface passa por aqui. A referência
 * selecionada é preservada em u_global e só recebe um novo span/t local após
 * a transação de Oslo ou Lyche-Morken ter terminado. */
static int mutar_topologia_bspline(EditorBSpline *ed, const float *nos, int quantidade, int remover){
  SnapshotArrastoBSpline snapshot;
  if(snapshot_capturar(ed, &snapshot) != 0){
    return -1;
  }
  ReferenciaArrastoBSpline referencia;
  int possui_referencia = ed->selecao_bspline_topologica && ed->selecao_curva.seg_curva >= 0;
  if(possui_referencia &&
     bspline_topologia_capturar_referencia_arrasto(&ed->bspline_topologica,
                                                   ed->selecao_curva.u_global, &referencia) != 0){
    snapshot_liberar(&snapshot);
    return -1;
  }
  int resultado = remover ?
      remover_nos_lyche_morken(&ed->bspline_topologica, nos, quantidade, TOLERANCIA_FORMA_DENSIDADE) :
      inserir_nos_oslo(&ed->bspline_topologica, nos, quantidade);
  if(resultado < 0){
    snapshot_restaurar(ed, &snapshot);
    snapshot_liberar(&snapshot);
    return -1;
  }
  int alterou = remover ? resultado > 0 : 1;
  if(alterou && possui_referencia){
    if(bspline_topologia_remapear_referencia_arrasto(&ed->bspline_topologica, &referencia,
                                                     TOLERANCIA_FORMA_DENSIDADE) != 0){
      snapshot_restaurar(ed, &snapshot);
      snapshot_liberar(&snapshot);
      return -1;
    }
    ed->selecao_curva.u_global = referencia.u_global;
    ed->selecao_curva.seg_curva = referencia.segmento_indice;
    ed->selecao_curva.t_local = referencia.t_local;
  }
  if(alterou && (pontos_reservar(&ed->controles, (size_t)ed->bspline_topologica.quantidade_controles_base) ||
                 reconstruir_arvore_obb_bspline(ed) != 0)){
    snapshot_restaurar(ed, &snapshot);
    snapshot_liberar(&snapshot);
    return -1;
  }
  snapshot_liberar(&snapshot);
  return resultado;
}

/* A saída é uma cópia privada. Só se publica após validar o lote inteiro. */
static int preparar_densidade(EditorBSpline *ed, int posicao, float limiar,
                              BSplineTopologia *nova, Selecao_curva *selecao){
  if(bspline_topologia_copiar(&ed->base_densidade, nova)){ return -1; }
  if(posicao != ed->posicao_base){
    int remover = posicao < ed->posicao_base;
    int capacidade = nova->quantidade_nos;
    float *nos = malloc((size_t)capacidade * sizeof(*nos));
    if(!nos){ return -1; }
    int n = remover ?
      bspline_topologia_candidatos_remocao_todos(nova, limiar, nos, capacidade) :
      bspline_topologia_candidatos_insercao_todos(nova, limiar, nos, capacidade);
    int rc = n;
    if(n > 0){
      rc = remover ? remover_nos_lyche_morken(nova, nos, n, TOLERANCIA_FORMA_DENSIDADE) :
                     inserir_nos_oslo(nova, nos, n);
    }
    free(nos);
    if(rc < 0){ return -1; }
  }
  if(ed->selecao_bspline_topologica && selecao->seg_curva >= 0){
    ReferenciaArrastoBSpline ref;
    if(bspline_topologia_capturar_referencia_arrasto(&ed->bspline_topologica,
                                                     selecao->u_global, &ref) ||
       bspline_topologia_remapear_referencia_arrasto(nova, &ref, TOLERANCIA_FORMA_DENSIDADE)){
      return -1;
    }
    selecao->seg_curva = ref.segmento_indice;
    selecao->t_local = ref.t_local;
    selecao->u_global = selecao->t = ref.u_global;
  }
  return 0;
}

/* Todas as posições partem da mesma forma até a próxima edição. Assim
 * voltar ao nível inicial não depende de uma inversão numérica do refino. */
int editor_selecionar_densidade(EditorBSpline *ed, int posicao){
  if(!ed || !ed->estado || posicao < 0 || posicao >= DENSIDADE_POSICOES){ return -1; }
  EstadoAplicacao *estado = ed->estado;
  if(posicao == estado->posicao_densidade){ return 0; }
  float limiar = densidade_limiar_por_posicao(posicao);
  if(estado->curva == MODO_CURVA_BSPLINE && ed->controles.quantidade_atual >= 4){
    if(sincronizar_bspline_topologica(ed, estado->poligono == MODO_POLIGONO_FECHADO)){
      return -1;
    }
    if(!ed->base_densidade.nos){
      if(bspline_topologia_copiar(&ed->bspline_topologica, &ed->base_densidade)){ return -1; }
      ed->posicao_base = estado->posicao_densidade;
    }
    BSplineTopologia nova = {0};
    OBBArvore arvore;
    obb_arvore_init(&arvore);
    Selecao_curva selecao = ed->selecao_curva;
    if(preparar_densidade(ed, posicao, limiar, &nova, &selecao) ||
       obb_arvore_construir_bspline(&arvore, &nova) ||
       pontos_reservar(&ed->controles, (size_t)nova.quantidade_controles_base)){
      bspline_topologia_liberar(&nova);
      obb_arvore_liberar(&arvore);
      return -1;
    }
    bspline_topologia_liberar(&ed->bspline_topologica);
    obb_arvore_liberar(&ed->arvore_obb);
    ed->bspline_topologica = nova;
    ed->arvore_obb = arvore;
    ed->selecao_curva = selecao;
    if(sincronizar_controles_da_bspline(ed)){ return -1; }
  }
  estado->posicao_densidade = posicao;
  estado->limiar_distancia_controles = limiar;
  ed->revisao_densidade_selecionada = ++estado->revisao_densidade;
  ed->limiar_densidade_selecionado = limiar;
  return 0;
}

void editor_controles_alterados(EditorBSpline *ed){
  bspline_topologia_liberar(&ed->base_densidade);
  if(ed->estado->curva != MODO_CURVA_BSPLINE ||
     sincronizar_bspline_topologica(ed, ed->estado->poligono == MODO_POLIGONO_FECHADO)){ return; }
  int ultimo = 0;
  float a, b, nos[7];
  while(!bspline_topologia_obter_span(&ed->bspline_topologica, ultimo, &a, &b, NULL)){ ultimo++; }
  int n = bspline_topologia_candidatos_insercao(&ed->bspline_topologica, ultimo-1,
                                                 ed->estado->limiar_distancia_controles, nos, 7);
  if(n < 0 || (n > 0 && (mutar_topologia_bspline(ed, nos, n, 0) < 0 ||
                         sincronizar_controles_da_bspline(ed)))){
    fprintf(stderr, "Erro ao ajustar densidade.\n");
  }
}

static int atualizar_densidade_bspline_arrastada(EditorBSpline *ed){
  float nos[7];
  float limiar = ed->estado->limiar_distancia_controles;
  unsigned revisao = ed->estado->revisao_densidade;
  int alterados;

  if(!ed->bspline_topologica_inicializada){
    return 0;
  }

  if(revisao != ed->revisao_densidade_selecionada && limiar > ed->limiar_densidade_selecionado){
    alterados = bspline_topologia_candidatos_remocao(&ed->bspline_topologica,
                                                      ed->selecao_curva.seg_curva, limiar, nos, 7);
    if(alterados > 0){
      alterados = mutar_topologia_bspline(ed, nos, alterados, 1);
    }
  } else {
    alterados = bspline_topologia_candidatos_insercao(&ed->bspline_topologica,
                                                       ed->selecao_curva.seg_curva, limiar, nos, 7);
    if(alterados > 0 && mutar_topologia_bspline(ed, nos, alterados, 0) < 0){
      return -1;
    }
  }
  ed->revisao_densidade_selecionada = revisao;
  ed->limiar_densidade_selecionado = limiar;
  if(alterados < 0){
    return -1;
  }
  if(alterados > 0){
    if(sincronizar_controles_da_bspline(ed) != 0){
      return -1;
    }
  }
  return alterados;
}

void editor_arrastar(EditorBSpline *ed, ponto mouse){
  SnapshotArrastoBSpline snapshot;
  if(snapshot_capturar(ed, &snapshot)){ return; }
  if(bspline_topologia_arrastar(&ed->bspline_topologica, ed->selecao_curva.u_global, mouse,
                                ed->estado->rigidez_movimento) ||
     refit_obb_bspline_arrastada(ed, ed->selecao_curva.seg_curva) ||
     sincronizar_controles_da_bspline(ed) ||
     atualizar_densidade_bspline_arrastada(ed) < 0 ||
     (ed->modo_anti_autointerferencia && bspline_possui_autointerseccao_local(ed, ed->selecao_curva.seg_curva))){
    if(snapshot_restaurar(ed, &snapshot)){ fprintf(stderr, "Falha ao restaurar edição.\n"); }
  } else {
    bspline_topologia_liberar(&ed->base_densidade);
  }
  snapshot_liberar(&snapshot);
}
