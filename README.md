# Modelagem 2D com curvas paramétricas

Editor interativo em C99 com OpenGL e FreeGLUT para explorar Bézier, Hermite,
Catmull–Rom e B-splines cúbicas abertas ou periódicas.

[English](README_EN.md) · [Primeiros testes](docs/testes.md) · [Fundamentação matemática](docs/geometria.md)

## Primeira curva

1. Execute `make run` após instalar as dependências abaixo. Escolha **B-Spline**, o polígono aberto e **Criar Ponto**.
2. Clique na área de desenho para criar ao menos quatro controles. Com seis pontos próximos e alinhados, observe três trechos na ausência de refinamento.
3. Em **Visualização**, ative **Caixas AABB**. Cada par de caixas vizinhas deve incluir a junção. Ative **Árvore AABB** para comparar os limites usados na seleção.
4. Use **Selecionar Curva** e arraste o traço. Ajuste a rigidez para redistribuir o movimento dos controles. A densidade pode inserir ou remover nós da B-spline.
5. Ative as caixas OBB para examinar a orientação local. O modo de proteção verifica contatos no arrasto da B-spline e pode recusar a ativação se já houver cruzamentos.

### Densidade de controle

Com pelo menos quatro controles na B-spline, passe o cursor sobre cada
posição para ver a quantidade prevista. As opções são **1×, 1,5×, 2×, 3× e
4×**. Com oito controles, você obtém 8, 12, 16, 24 e 32. Meio controle é
arredondado para cima. O editor prioriza trechos longos e mudanças de direção.

Sem editar a curva, voltar a 1× recupera exatamente os controles e nós
originais. Um arrasto aceito, uma edição dos controles ou uma mudança de
fechamento estabelece uma nova base de 1× com a quantidade atual.
O arrasto não insere novos controles automaticamente.

Compare os métodos com `make benchmark-densidade` sem precisar de OpenGL.

## Dependências

- Compilador C99, GNU Make, OpenGL, GLU e FreeGLUT;
- servidor gráfico com suporte a OpenGL para executar a interface.

Ubuntu/Debian:

```sh
sudo apt update
sudo apt install build-essential freeglut3-dev libgl1-mesa-dev libglu1-mesa-dev
```

Fedora:

```sh
sudo dnf install gcc make freeglut-devel mesa-libGL-devel mesa-libGLU-devel
```

Arch Linux:

```sh
sudo pacman -S base-devel freeglut glu
```

No Nix, execute `nix-shell`. O `shell.nix` usa o canal Nixpkgs da máquina e
não é pinado.

## Compilação, testes e instalação

```sh
git clone https://github.com/Zadoque/2D-Modelagem-Com-Curvas-Parametricas.git
cd 2D-Modelagem-Com-Curvas-Parametricas
make
make run
```

```sh
make test
make benchmark
make clean
make install PREFIX="$HOME/.local"
make uninstall PREFIX="$HOME/.local"
```

Uso direto:

```sh
./bin/curvas-parametricas-2d --version
./bin/curvas-parametricas-2d --benchmark 5000
```

### Windows e WSL

No MSYS2, abra o terminal UCRT64 e instale GCC, FreeGLUT e GLEW.

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,freeglut,glew}
```

Execute `./MakeFile.sh build` e
`./MakeFile.sh run`. No WSL, prefira o Makefile Linux. A extensão `.exe`
escolhida pelo script não converte um binário Linux em executável nativo.
A execução gráfica no Windows ainda requer validação.

## Guias

| Objetivo | Referência |
|---|---|
| Entender a edição e a publicação dos buffers | [Arquitetura](docs/arquitetura.md) |
| Localizar um módulo | [Arquivos C](ARQUIVOS_C.md) |
| Estudar as bases, derivadas e referências | [Geometria](docs/geometria.md) |
| Investigar seleção e autointerseções | [Algoritmos](docs/algoritmos.md) |
| Reproduzir falhas e verificar a janela | [Testes](docs/testes.md) |
| Medir geração, seleção e desenho | [Benchmark](docs/benchmark.md) |
| Propor uma alteração | [Contribuição](CONTRIBUTING.md) e [histórico](CHANGELOG.md) |

## Limites atuais

Há uma curva ativa, sem persistência, exportação ou desfazer. A seleção e o
desenho são aproximações com tolerâncias em coordenadas do mundo. A janela
precisa de VBOs e de um contexto compatível com OpenGL legado. Uma Bézier
fechada com quantidade incompleta de controles pode mostrar uma reta de
fechamento fora do índice de seleção. Use seis ou nove controles para
experimentar um ciclo de trechos cúbicos completos.

## Versão e licença

O projeto usa versionamento semântico a partir de `0.1.0`; o build lê a
versão de `VERSION`. Distribuído sob a [licença MIT](LICENSE).

Copyright © 2026 Zadoque Carneiro.
