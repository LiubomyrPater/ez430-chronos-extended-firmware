# 3D printed parts

Parts for the eZ430-Chronos (stands, holders, …), modelled as code with
[build123d](https://build123d.readthedocs.io/) (fillets, chamfers, ISO
threads via bd_warehouse) and sliced with PrusaSlicer.

## Layout

| Path | Content |
|---|---|
| `models/<name>.py` | one model per file, `build()` returns a Part (or `{suffix: Part}`) |
| `common.py` | shared print parameters: walls, clearances, fillets, measured watch sizes |
| `build.py` | exports every model to `out/<name>.step`, `.stl` and a `.png` preview |
| `tools/render.py` | offscreen PNG render of an STL/STEP (VTK) |
| `out/` | generated files, not in git |

## Build

Needs the build123d environment (Python 3.12, see below):

```bash
~/cad/bin/python 3d/build.py          # all models
~/cad/bin/python 3d/build.py stand    # one model
```

Interactive 3D view while editing: `~/cad/bin/python -m ocp_vscode`, then open
http://localhost:3939 and call `show(part)` in the model.

## Setup (once)

```bash
uv venv --python 3.12 ~/cad
uv pip install --python ~/cad build123d bd_warehouse ocp_vscode vtk
```

Arch: `uv` from the installer or `pacman -S uv`; PrusaSlicer from pacman.
macOS: `brew install uv` and `brew install --cask prusaslicer`.

## Print notes

- Clearances in `common.py`: 0.2 mm per side for a snug fit, 0.4 mm for an
  easy fit; check with a test print and adjust once.
- Printed threads work from about M8; for M2–M5 use heat-set inserts or nut
  traps instead.
- Small chamfer on bottom edges against elephant foot.

## Models

| Model | Status |
|---|---|
| — | none yet |
