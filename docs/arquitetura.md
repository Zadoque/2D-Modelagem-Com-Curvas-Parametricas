# Arquitetura do editor

O aplicativo trabalha com uma cena interativa. O GLUT encaminha mouse,
redimensionamento e desenho a [opengl.c](../src/opengl.c). O menu contém os
parâmetros de interação. O editor recebe uma referência a esse estado e
pode ser exercitado sem janela por [test_editor.c](../tests/test_editor.c).

## Ciclo de atualização

1. Um comando altera controles, seleção ou topologia e sinaliza uma atualização pendente.
2. Para uma B-spline com quatro ou mais controles, o editor sincroniza a representação topológica. Mudança de quantidade ou fechamento reinicializa a base uniforme. Lotes topológicos sincronizam a nova contagem de volta para o editor.
3. O gerador escreve na geometria de preparação. Cada faixa referencia índices na polilinha e guarda um extremo final. O vetor de seleção alimenta a árvore AABB.
4. A nova árvore deve existir quando houver caixas. Em erro de geração ou construção, o traço publicado permanece disponível e a atualização continua pendente.
5. Em sucesso, o aplicativo troca os conjuntos de geometria e caixas, libera a arena anterior e atualiza os contadores e VBOs. Soltar o mouse sem nova alteração não reconstrói a árvore novamente.

## Propriedade e duração

| Recurso | Responsável | Liberação |
|---|---|---|
| Controles editáveis, topologia e OBB | EditorBSpline na aplicação | pontos_free, bspline_topologia_liberar, obb_arvore_liberar |
| Referência ao EstadoAplicacao | Menu, emprestada ao editor | Duração estática |
| Faixas e vértices de cada conjunto | GeometriaCurvas | geometria_curvas_free |
| Vetores de AABB e árvore | Aplicação | free dos dados e aabb_tree_free na raiz |
| VBOs da cena | Adaptador OpenGL | renderizacao_buffers_liberar com contexto ativo |
| Amostras e buffers do painel | Rotina de medição | Ao concluir cada amostra |

O ponto selecionado mantém o parâmetro global durante alterações de nós.
O editor captura o estado antes do arrasto e restaura a cópia se uma etapa
falhar ou a proteção detectar contato. A publicação em CPU não cobre falhas
do driver. Algumas rotinas de inicialização encerram o processo se a
alocação inicial falhar.

## Desenho

A curva e os controles usam VBOs separados. O adaptador usa glBufferData
ao ampliar a capacidade e glBufferSubData quando há espaço. Uma assinatura
evita reenviar controles inalterados. O desenho usa glDrawArrays. Eixos,
menu e caixas ainda usam o modo imediato. Consulte o [mapa dos fontes](../ARQUIVOS_C.md).
