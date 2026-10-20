# 3D printed parts

Only parts needed for the eZ430-Chronos project (stands, holders, …),
modelled as code with [build123d](https://build123d.readthedocs.io/)
(fillets, chamfers, ISO threads via bd_warehouse).

The repository holds the models and exports **STEP and STL**. Slicing is not
part of it: the slicer profile depends on the printer and filament, so it is
done by whoever prints the part.

## Layout

| Path | Content |
|---|---|
| `models/<name>.py` | one model per file, `build()` returns a Part (or `{suffix: Part}`) |
| `common.py` | shared print parameters: walls, clearances, fillets, measured sizes |
| `reference/` | dimensions of the parts the models fit, with sources |
| `build.py` | exports every model to `out/<name>/`: `.step`, `.stl` and a `.jpg` preview per part |
| `tools/render.py` | offscreen PNG render of an STL/STEP (VTK) |
| `tools/views_usbasp.py`, `tools/drawing_usbasp.py` | previews of `usbasp_case`: 3D views and an annotated top view (`out/usbasp_case/`) |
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

Arch: `uv` from the installer or `pacman -S uv`. macOS: `brew install uv`.

## Print notes

- Clearances in `common.py`: 0.2 mm per side for a snug fit, 0.4 mm for an
  easy fit. They depend on the printer; adjust after a test print if a part
  is too tight or too loose.
- Printed threads work from about M8; for M2–M5 use heat-set inserts or nut
  traps instead.
- Small chamfer on bottom edges against elephant foot.

## Models

| Model | Parts | Status |
|---|---|---|
| [dongle_case](models/dongle_case.py) | `bottom`, `lid` | snap-fit case for the RF access point ([dimensions](reference/rf-access-point.md)), printed once, back supports lowered after it |
| [programmer_case](models/programmer_case.py) | `tray`, `lid`, `cap` | case for the USB programmer MSP-eZ430U ([dimensions](reference/ez430u-programmer.md)): PCB in an outline pocket, lid rib behind the plug, flush end cap over J1, pocket for the adapter on the neck under the cap (its contacts reach down to the PCB beyond J1); **draft, dimensions partly estimated** |
| [usbasp_case](models/usbasp_case.py) | `tray`, `lid` | snap-fit case for a USBasp V2.0 AVR programmer (not part of the watch project; dimensions in `common.USBASP`): shroud over the 10-pin header for the ribbon socket, windows for the 5V/3.3V jumper and the LEDs, lid rib behind the USB plug and pads keep the PCB in place; **draft, measured, not printed yet** |
| [plate_programmers](models/plate_programmers.py) | one part | all parts of `programmer_case` and `usbasp_case` on one plate, for printing in one pass |
