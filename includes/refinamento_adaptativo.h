#ifndef REFINAMENTO_ADAPTATIVO_H
#define REFINAMENTO_ADAPTATIVO_H
#include "bspline_topologia.h"

/* Preenche em ordem de prioridade. O prefixo de qualquer tamanho é um plano válido. */
int refinamento_planejar(const BSplineTopologia *base, int quantidade, float *nos);
int refinamento_aplicar(BSplineTopologia *spline, int alvo);
#endif
