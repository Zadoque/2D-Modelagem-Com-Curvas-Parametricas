# Mapa dos fontes C

[Guia do editor](README.md) · [Fluxo de dados](docs/arquitetura.md)

| Responsabilidade | Implementação | Entrada e saída |
|---|---|---|
| Inicialização | [main](src/main.c) | Argumentos, janela, callbacks do mouse, desenho e redimensionamento |
| Interação | [opengl](src/opengl.c), [menu](src/menu.c) | Eventos e coordenadas de tela → comandos e apresentação |
| Refinamento | [planejador](src/refinamento_adaptativo.c) | Prioridade por comprimento e giro, corte na metade do arco |
| Controles da interface | [slider](src/slider.c), [densidade](src/densidade.c), [contadores](src/contadores_interface.c) | Meta, posição, número de controles e vértices |
| Edição | [edicao_bspline](src/edicao_bspline.c) | Seleção e alvo → topologia, controles e OBBs sincronizados |
| Bases | [Bézier](src/curvas/bezier.c), [Hermite](src/curvas/hermite.c), [Catmull–Rom](src/curvas/catmullrom.c), [B-spline](src/curvas/bspline.c) | Quatro controles, parâmetro e pesos |
| Cúbicas | [curva_generica](src/curvas/curva_generica.c), [utils](src/curvas/utils.c) | Avaliadores → subdivisão, AABBs, seleção e arrasto |
| Nós | [bspline_topologia](src/bspline_topologia.c), [candidatos](src/bspline_topologia_candidatos.c), [picking](src/bspline_topologia_picking.c) | Parâmetro global, intervalos, lotes, avaliação e seleção |
| Geometria | [geometria_curvas](src/geometria_curvas.c), [aabb](src/aabb.c) | Polilinha, faixas, limites visuais e árvore em arena |
| Contatos | [obb](src/obb.c), [obb_contatos](src/obb_contatos.c) | Caixas e pares candidatos → aproximação de contatos |
| Álgebra | [pontos](src/pontos.c), [vetor](src/vetor.c), [matriz](src/matriz.c), [transformacoes](src/transformacoes.c) | Armazenamento, operações vetoriais e transformações 2D |
| Desenho | [renderizacao_buffers](src/renderizacao_buffers.c) | VBOs de vértices e controles com assinatura dos controles |
| Medição | [performance](src/performance.c), [benchmark_painel](src/benchmark_painel.c), [benchmark_resultados](src/benchmark_resultados.c), [painel_gl](src/painel_gl.c) | Instrumentação, amostras, estatísticas e apresentação |

O [executor de testes](tests/run_tests.sh) registra os fontes que compõem cada
executável independente. Veja os [casos de regressão](tests/test_regressoes.c).
