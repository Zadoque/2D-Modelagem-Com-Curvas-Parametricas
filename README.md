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

As cinco posições usam distâncias de 230, 210, 190, 170 e 150 unidades.
Ao ir da posição 1 para a 5 e voltar à 1 sem editar a B-spline, o editor
recupera os controles e os nós originais. Duas posições podem ter a mesma
contagem se os intervalos que precisam de refinamento forem os mesmos.
Depois de uma edição, a prioridade é preservar a nova forma.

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

O script Bash usa GCC e FreeGLUT. Em MSYS2, use o terminal do ambiente que
contém o compilador e as bibliotecas. Execute `./MakeFile.sh build` e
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
