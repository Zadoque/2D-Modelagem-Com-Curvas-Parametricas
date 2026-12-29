# 2D modeling with parametric curves

Interactive C99 editor for cubic Bézier, Hermite, Catmull–Rom and B-spline
curves. [Portuguese guide](README.md) · [Version](VERSION) · [MIT license](LICENSE)

## Build and run

On Debian or Ubuntu, install a C compiler, GNU Make, OpenGL, GLU and FreeGLUT.

```sh
sudo apt update
sudo apt install build-essential freeglut3-dev libgl1-mesa-dev libglu1-mesa-dev
make
make test
make run
```

An unpinned Nix shell is available. For MSYS2 UCRT64 with GCC, FreeGLUT and GLEW, try
`./MakeFile.sh build` and `./MakeFile.sh run`. Native Windows graphics remain
unverified. Under WSL use the Linux Makefile.

## First curve

Choose **B-Spline**, open polygon and **Criar Ponto**. Add at least four
controls. Enable **Caixas AABB** to see bounds of the rendered polyline.
Adjacent ranges share a vertex. **Árvore AABB** shows the broader picking
bounds. Use **Selecionar Curva** to drag the curve and adjust stiffness.
OBBs support contact checks. With at least four B-spline controls, hover over
the density selector to preview the target count. Levels scale the base count
by 1, 1.5, 2, 3 and 4, rounding halves up. Longer spans and turns receive
priority. Run `make benchmark-densidade` to compare both methods without GL.

Moving the density selector from 1 to 5 and back to 1 restores the original
knots and controls if the curve was left untouched. Changing controls, dragging the curve or
switching closure sets the edited spline as the new 1× base. Dragging does
not add controls.

## Implementation and limitations

The editor prepares geometry and its picking tree before publishing an update.
Control points and curve vertices use separate VBOs. Widgets and overlays
require legacy OpenGL. Sampling and picking use world-space tolerances.
Contact detection is approximate. The editor supports one active curve without
persistence or undo. An incomplete closed Bézier can display an unpickable
straight closing edge.

Run `make benchmark` for CPU measurements. Use
`./bin/curvas-parametricas-2d --benchmark-vbo 1000 120` with a graphics context.
The [test guide](docs/testes.md), [architecture](docs/arquitetura.md),
[mathematical notes](docs/geometria.md) and [benchmark guide](docs/benchmark.md)
are in Portuguese.
