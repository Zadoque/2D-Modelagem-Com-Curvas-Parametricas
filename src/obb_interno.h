#ifndef OBB_INTERNO_H
#define OBB_INTERNO_H
#include "obb.h"

#define OBB_EPSILON 1e-8f
#define OBB_EPSILON_PARAMETRICO 1e-5f

static inline float produto(ponto a, ponto b){
  return a.point[0] * b.point[0] + a.point[1] * b.point[1];
}

static inline ponto subtrair(ponto a, ponto b){
  ponto resultado = {{a.point[0] - b.point[0], a.point[1] - b.point[1], 1.0f}};
  return resultado;
}

static inline ponto somar_escalado(ponto origem, ponto direcao, float escala){
  ponto resultado = {{origem.point[0] + direcao.point[0] * escala,
                      origem.point[1] + direcao.point[1] * escala, 1.0f}};
  return resultado;
}

int obb_confirmar_pares(const BSplineTopologia *spline, int spans,
                        const OBBCandidato *candidatos, int candidatos_total,
                        float tolerancia, InterseccaoBSpline *resultado, int capacidade);
#endif
