#include "densidade.h"
#include <limits.h>

/* Posição 1 é a menor densidade e posição 5 a maior. */
static const float limiares[DENSIDADE_POSICOES] = {230.0f, 210.0f, 190.0f, 170.0f, 150.0f};

float densidade_limiar_por_posicao(int posicao){
  if(posicao < 0){
    posicao = 0;
  }
  if(posicao >= DENSIDADE_POSICOES){
    posicao = DENSIDADE_POSICOES - 1;
  }
  return limiares[posicao];
}

int densidade_posicao_por_x(int x_mouse, int x_inicio, int largura){
  if(largura <= 0 || x_mouse <= x_inicio){
    return 0;
  }
  if(x_mouse >= x_inicio + largura){
    return DENSIDADE_POSICOES - 1;
  }
  return (x_mouse - x_inicio) * DENSIDADE_POSICOES / largura;
}

int densidade_contem(const SeletorDensidade *seletor, int x, int y){
  return seletor && x >= seletor->x && x <= seletor->x + seletor->largura &&
         y >= seletor->y && y <= seletor->y + seletor->altura;
}


int densidade_meta(int base, int posicao){
  static const int meios[] = {2, 3, 4, 6, 8};
  if(base < 4 || posicao < 0 || posicao >= DENSIDADE_POSICOES){ return -1; }
  long long alvo = ((long long)base * meios[posicao] + 1) / 2;
  return alvo > INT_MAX - 4 ? -1 : (int)alvo;
}

const char *densidade_rotulo(int posicao){
  static const char *rotulos[] = {"1x", "1,5x", "2x", "3x", "4x"};
  return posicao >= 0 && posicao < DENSIDADE_POSICOES ? rotulos[posicao] : "";
}
