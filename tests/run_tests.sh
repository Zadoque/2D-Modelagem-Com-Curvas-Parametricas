#!/usr/bin/env bash
set -euo pipefail

CC=${CC:-gcc}
TEMP_TESTES=$(mktemp -d)
trap 'rm -rf "$TEMP_TESTES"' EXIT
CFLAGS=(-std=c99 -Wall -Wextra -Wpedantic -Werror -Iincludes)
if [[ ${SANITIZE:-0} == 1 ]]; then
  CFLAGS+=(-g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
fi
CURVAS=(src/pontos.c src/aabb.c src/curvas/utils.c src/curvas/curva_generica.c src/curvas/bezier.c src/curvas/bspline.c src/curvas/hermite.c src/curvas/catmullrom.c)
BSPLINE=(src/bspline_topologia.c src/bspline_topologia_picking.c src/bspline_topologia_candidatos.c)
GEOMETRIA=(src/geometria_curvas.c)
OBB=(src/obb.c src/obb_contatos.c)

build_run() {
  local nome=$1
  shift
  "$CC" "${CFLAGS[@]}" "tests/$nome.c" "$@" -lm -o "$TEMP_TESTES/$nome"
  "$TEMP_TESTES/$nome"
}

build_run test_distancia src/pontos.c
build_run test_aabb src/pontos.c src/aabb.c src/curvas/utils.c
build_run test_obb src/pontos.c src/curvas/utils.c "${BSPLINE[@]}" "${OBB[@]}"
build_run test_refinamento src/refinamento_adaptativo.c src/pontos.c src/curvas/utils.c "${BSPLINE[@]}"
build_run test_editor src/refinamento_adaptativo.c src/edicao_bspline.c src/densidade.c src/pontos.c src/curvas/utils.c "${BSPLINE[@]}" "${OBB[@]}"
build_run test_curvas "${CURVAS[@]}"
build_run test_bspline_topologia src/pontos.c src/aabb.c src/curvas/utils.c src/densidade.c "${BSPLINE[@]}"
build_run test_picking "${CURVAS[@]}"
build_run test_geometria_curvas "${CURVAS[@]}" "${BSPLINE[@]}" "${GEOMETRIA[@]}"
build_run test_transformacoes src/pontos.c src/matriz.c src/transformacoes.c
build_run test_slider src/slider.c
build_run test_densidade src/densidade.c
build_run test_contadores_interface src/pontos.c src/contadores_interface.c
build_run test_benchmark_painel "${CURVAS[@]}" "${BSPLINE[@]}" "${OBB[@]}" "${GEOMETRIA[@]}" src/benchmark_resultados.c src/benchmark_painel.c src/densidade.c
build_run test_alocacao "${CURVAS[@]}" src/vetor.c -Wl,--wrap=realloc
build_run test_regressoes "${CURVAS[@]}" "${BSPLINE[@]}" "${OBB[@]}" "${GEOMETRIA[@]}" \
  src/benchmark_resultados.c src/benchmark_painel.c src/densidade.c \
  -Wl,--wrap=aabb_vec_para_arvore,--wrap=aabb_tree_free
