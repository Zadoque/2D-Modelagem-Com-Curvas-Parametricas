# Algoritmos de edição e seleção

## Intervalos e seleção

Um trecho da spline corresponde a um intervalo de nós. O ordinal conta
trechos válidos. O índice do nó identifica as funções de base ativas.
Em uma spline aberta com intervalos simples, somar o grau ao ordinal dá o
índice diretamente. Havendo nós repetidos, a busca pula intervalos vazios.
Altere o vetor de nós pelas operações públicas para manter essa informação.

O parâmetro global é $u$. Em um intervalo $[a,b]$, a coordenada local é
$t=(u-a)/(b-a)$. A seleção topológica projeta o cursor sobre 64 subsegmentos
por trecho candidato. O campo `ResultadoPicking.t` desse percurso contém
$u$. Os geradores genéricos usam $t$ local e refinamento recursivo.

| Camada | Limite usado | Para que serve |
|---|---|---|
| Caixas AABB | Amostras da faixa e extremo final | Inspecionar a polilinha |
| Árvore AABB | Controles ativos na spline topológica ou envoltória Bézier nas cúbicas genéricas | Descartar regiões longe do cursor |
| Caixas OBB | Projeções dos controles Bézier locais nos eixos de covariância | Encontrar pares candidatos |
| Árvore OBB | Caixa dos cantos dos filhos | Atualização e busca hierárquica |

As faixas da spline compartilham o índice de junção. A última faixa
periódica guarda o extremo nos metadados, pois GL_LINE_LOOP fecha o desenho.
Duas caixas consecutivas podem se sobrepor.

## Subdivisão

As cúbicas genéricas usam dois meios intervalos e orçamentos de trabalho.
Na B-spline topológica, avaliam-se os dois controles internos Bézier de
cada subintervalo em relação à corda. Essa escolha evita aceitar uma curva
em S apenas porque o ponto médio está sobre a reta. A geração limita a
profundidade a 10 e usa 0,1 unidade. A confirmação de contatos usa até 14
níveis e um quarto da tolerância recebida. Os limites de profundidade e
precisão podem encerrar o refinamento antes da tolerância desejada.

## Topologia e proteção

O seletor guarda uma cópia da topologia antes da primeira troca de posição.
Cada nível é calculado a partir dessa mesma referência. Voltar ao nível inicial
copia os nós e controles guardados, sem resolver outro sistema numérico.
Uma edição dos controles, um arrasto aceito ou uma mudança de fechamento
invalida a referência. O editor prepara a nova topologia, remapeia a seleção
e constrói a árvore antes de publicar a posição do seletor.

Na redução periódica sem referência anterior mais simples, o gerador de
candidatos inverte localmente a inserção de cada nó simples e verifica
se os dois lados reproduzem o controle central. O lote preserva pelo menos
quatro controles e ainda passa pela verificação de forma da reconstrução.

A inserção aberta processa os nós em ordem. A remoção aberta pode aceitar
parte do lote. Na periódica, cada pedido de remoção precisa encontrar uma
ocorrência distinta após normalização. A reconstrução periódica resolve um
sistema denso e compara posições em uma grade. Essa verificação amostral
não certifica o erro máximo contínuo.

O refit atualiza folhas, marca ancestrais e percorre a arena na ordem de
construção, com filhos antes dos pais. O SAT indica possíveis contatos.
A confirmação compara polilinhas e considera também arestas não vizinhas
do mesmo trecho. Contatos triviais de junção são descartados. A consulta
local considera a vizinhança de até sete trechos do arrasto cúbico.
