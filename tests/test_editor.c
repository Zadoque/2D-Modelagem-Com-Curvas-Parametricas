#include "edicao_bspline.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

int main(void){
  for(int n = 4; n <= 7; n++){
    EstadoAplicacao estado = {.curva = MODO_CURVA_BSPLINE, .poligono = MODO_POLIGONO_FECHADO,
                              .limiar_distancia_controles = 230, .rigidez_movimento = 0.5f};
    EditorBSpline ed = {.estado = &estado, .selecao_bspline_topologica = 1};
    for(int i = 0; i < n; i++){
      float angulo = 6.2831853f*i/n;
      ponto p = {{50*cosf(angulo),50*sinf(angulo),1}};
      assert(!pontos_push(&ed.controles,p));
    }
    assert(!sincronizar_bspline_topologica(&ed,1));
    assert(!reconstruir_arvore_obb_bspline(&ed));
    assert(!editor_proteger(&ed,1));
    ed.selecao_curva.u_global = .25f;
    ponto alvo = bspline_topologia_avaliar(&ed.bspline_topologica,.25f);
    alvo.point[0] += 2;
    editor_arrastar(&ed,alvo);
    assert(calcula_distancia(alvo,bspline_topologia_avaliar(&ed.bspline_topologica,.25f)) < .001f);
    editor_arrastar(&ed,(ponto){{NAN,0,1}});
    assert(calcula_distancia(alvo,bspline_topologia_avaliar(&ed.bspline_topologica,.25f)) < .001f);
    ed.controles.data[0].point[1] += 3;
    assert(!sincronizar_bspline_topologica(&ed,1));
    assert(!ed.arvore_obb.quantidade_folhas);
    obb_arvore_liberar(&ed.arvore_obb);
    bspline_topologia_liberar(&ed.bspline_topologica);
    pontos_free(&ed.controles);
  }
  puts("test_editor: OK");
  return 0;
}
