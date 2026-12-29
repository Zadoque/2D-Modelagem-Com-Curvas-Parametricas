# Medições de desempenho

Compile com `make` e registre commit, compilador, flags, CPU e, para desenho,
GPU, driver, janela e sincronização vertical.

| Entrada | Medição |
|---|---|
| `make benchmark` | 1.000 repetições de CPU, incluindo o fluxo topológico separado |
| `./bin/curvas-parametricas-2d --benchmark 5000` | Quantidade explícita de repetições |
| `./bin/curvas-parametricas-2d --benchmark-vbo 1000 120` | B-spline com 1.000 controles e 120 quadros por cenário, com contexto gráfico |
| Painel Benchmark | Amostras incrementais por família e teste |

O painel inicia com 8 controles, 10 aquecimentos, 100 repetições, rigidez
0,5 e raio 30. Registre a semente exibida. A interface escolhe outra
semente a cada execução. Para repetir exatamente uma sequência de CPU,
inicialize o gerador com o mesmo estado no teste e conserve a ordem das chamadas.

O desenho do painel prepara controles e VBOs próprios antes de cronometrar
as chamadas de desenho com sincronização. O cenário de picking prepara
a árvore antes do cronômetro. A opção Auto mede, para B-spline, a diferença
entre arrasto verificado e simples, truncada em zero. Com a chave desligada
essa métrica não coleta amostras. Uma célula vazia ou sem amostras não
representa uma operação instantânea.

Compare tempos por operação com os mesmos parâmetros. A medição de geração
isolada não permite concluir o FPS da aplicação completa.

## Comparação de densidade

Execute `make benchmark-densidade` sem OpenGL. Cada linha usa uma cópia da
mesma base de oito controles, aberta ou fechada. O nível 1 é a referência.
Nos demais níveis, compara-se uma passagem por distância (210, 190, 170
e 150 unidades) com a meta adaptativa. O tempo inclui cópia, planejamento
e inserção. Uma execução isolada serve como diagnóstico, sem estimar a
latência média. A medição exclui o desenho e a verificação de 1.001 posições
no domínio original. O comando falha se o desvio amostrado exceder 0,001
unidade ou se a contagem adaptativa divergir da meta.
