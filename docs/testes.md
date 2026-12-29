# Testes e regressões

Execute `make test` na raiz com Bash, GCC e GNU ld. Os 16 executáveis não
precisam de OpenGL. O executor cria um diretório temporário por execução,
compila com avisos tratados como erros e para na primeira falha.
O teste de alocação força erros de realocação. A mensagem de erro é esperada
se o teste terminar em OK e o comando retornar zero.

## Densidade

`test_refinamento` verifica a metade do arco com velocidade variável,
um trecho de comprimento zero, a prioridade de uma volta e a estabilidade
dos cortes. `test_editor` alterna entre os cinco níveis em curvas abertas
e fechadas. Para conferir o menu, crie oito controles e percorra os níveis
nos dois sentidos. Confira 8, 12, 16, 24, 32, 24, 16, 12, 8. Em 2×, mova
um controle. A nova base deve indicar 1× com 16 controles.

## Diagnóstico integrado

O último executável, [test_regressoes.c](../tests/test_regressoes.c), deve
informar zero divergências. Os valores em ponto flutuante podem variar.

| Caso | Resultado esperado |
|---|---|
| Seis controles alinhados com passo 100 | Faixas X de 100 a 200, 200 a 300 e 300 a 400 |
| Inflexão com Y alternando entre −120 e 120 | Erro amostrado de até 0,101 |
| Translação Y de 200 seguida de refit | Raiz contém as amostras |
| Quadrado periódico e vizinhos repetidos | Consultas global e local retornam zero |
| Laço em um único trecho | Ao menos um contato |
| Folha orientada | Excesso numérico inferior a 0,0001 na varredura |
| Hermite em t = 0,57 | Ordenada 376,907 dentro da caixa |
| Três amostras de autointerferência | Saldo zero de arenas AABB |

O teste de arenas intercepta construção e liberação com GNU ld. Ele só
contabiliza essas funções. Para repetir com instrumentação adicional em um
ambiente Linux compatível, use um compilador auxiliar temporário.

```bash
(
  set -eu
  pasta=$(mktemp -d)
  trap 'rm -rf "$pasta"' EXIT
  printf '%s\n' '#!/bin/sh' 'exec gcc -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "$@"' > "$pasta/cc"
  chmod +x "$pasta/cc"
  CC="$pasta/cc" make test
)
```

## Roteiro gráfico manual

1. Testar as quatro famílias abertas e fechadas. Ativar e desativar cada camada de caixas. Comparar as junções após mover, girar e redimensionar.
2. Em B-spline, remover controles até restarem três e reconstruir. As OBBs antigas devem desaparecer. Alterar densidade, atravessar a costura e confirmar que a seleção continua no traço.
3. Arrastar uma curva simples com proteção. Verificar que um movimento permitido persiste e que um cruzamento detectado restaura a posição. Tentar ativar proteção em uma curva já cruzada.
4. Abrir o painel em 800×800 e 1366×768. Conferir margens, botões e texto. Cancelar uma medição e confirmar que os controles da cena não mudaram.
5. Registrar sistema, compilador, implementação OpenGL, parâmetros, resultado e captura ao reportar uma falha.

## Integração contínua

O [workflow de CI](../.github/workflows/ci.yml) roda nas PRs para `main`,
nos pushes para `main` e sob demanda. O Linux compila com GCC e Clang
e executa a suíte, a comparação de densidade e o benchmark de CPU.
O teste com Xvfb e Mesa verifica se o benchmark gráfico termina e gera
vértices para 32 controles. A inspeção visual e os cliques continuam manuais.

Para reproduzir os testes com ASan, LSan e UBSan em Linux, execute
`CC=gcc SANITIZE=1 ASAN_OPTIONS=detect_leaks=1 make test`.
O Windows usa o terminal MSYS2 UCRT64 para compilar o executável nativo,
ler a versão e rodar o benchmark de CPU sem abrir uma janela.
