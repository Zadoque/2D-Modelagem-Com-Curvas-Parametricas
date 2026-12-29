#include "edicao_bspline.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static void verificar_seletor(int fechado){
  EstadoAplicacao estado = {.curva = MODO_CURVA_BSPLINE, .limiar_distancia_controles = 230,
                            .poligono = fechado ? MODO_POLIGONO_FECHADO : MODO_POLIGONO_ABERTO};
  EditorBSpline ed = {.estado = &estado, .selecao_bspline_topologica = 1};
  ponto quadrado[] = {{{-100,-100,1}},{{100,-100,1}},{{100,100,1}},{{-100,100,1}}};
  for(int i = 0; i < 4; i++){ assert(!pontos_push(&ed.controles, quadrado[i])); }
  assert(!sincronizar_bspline_topologica(&ed, fechado));
  ed.selecao_curva.u_global = .75f;
  ponto original[201];
  float dominio = fechado ? 4 : 1;
  for(int i = 0; i <= 200; i++){
    original[i] = bspline_topologia_avaliar(&ed.bspline_topologica, dominio*i/200);
  }
  int ordem[] = {4, 0, 1, 2, 3, 4, 3, 2, 1, 0};
  for(int ciclo = 0; ciclo < 5; ciclo++){
    for(int j = 0; j < 10; j++){
      int pos = ordem[j];
      assert(!editor_selecionar_densidade(&ed, pos));
      int esperado = pos < 2 ? 4 : (fechado ? 8 : 5);
      assert(ed.controles.quantidade_atual == esperado);
      assert(ed.bspline_topologica.controles.quantidade_atual == esperado);
      assert(ed.arvore_obb.quantidade_folhas == esperado - (fechado ? 0 : 3));
      assert(ed.selecao_curva.u_global == .75f);
      if(pos == 0){
        for(int i = 0; i < 4; i++){
          assert(calcula_distancia(ed.controles.data[i], quadrado[i]) == 0);
        }
        for(int i = 0; i < ed.bspline_topologica.quantidade_nos; i++){
          assert(ed.bspline_topologica.nos[i] == (float)(fechado ? i : i-3));
        }
      }
      for(int i = 0; i <= 200; i++){
        ponto p = bspline_topologia_avaliar(&ed.bspline_topologica, dominio*i/200);
        assert(calcula_distancia(original[i],p) <= .001f);
      }
    }
  }
  assert(!editor_selecionar_densidade(&ed,4));
  /* Sem referência guardada, a redução periódica precisa separar os nós
   * redundantes dos quatro nós que sustentam a forma. */
  bspline_topologia_liberar(&ed.base_densidade);
  assert(!editor_selecionar_densidade(&ed,0));
  assert(ed.controles.quantidade_atual == 4);
  assert(!editor_selecionar_densidade(&ed,4));
  ed.controles.data[1].point[1] += 11;
  assert(!sincronizar_bspline_topologica(&ed,fechado));
  assert(!ed.base_densidade.nos);
  for(int i = 0; i <= 200; i++){
    original[i] = bspline_topologia_avaliar(&ed.bspline_topologica, dominio*i/200);
  }
  assert(!editor_selecionar_densidade(&ed,0));
  for(int i = 0; i <= 200; i++){
    ponto p = bspline_topologia_avaliar(&ed.bspline_topologica, dominio*i/200);
    assert(calcula_distancia(original[i],p) <= .001f);
  }
  assert(editor_selecionar_densidade(&ed,-1) == -1);
  assert(estado.posicao_densidade == 0);
  bspline_topologia_liberar(&ed.base_densidade);
  bspline_topologia_liberar(&ed.bspline_topologica);
  obb_arvore_liberar(&ed.arvore_obb);
  pontos_free(&ed.controles);
}

int main(void){
  verificar_seletor(0);
  verificar_seletor(1);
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
