#!/usr/bin/env python3
"""Build the 3D models in models/ to STEP, STL and a PNG preview.

Every models/<name>.py defines build() returning a build123d Part, or a dict
{suffix: Part} for several parts. Output goes to out/ (not in git).

usage (with the build123d venv):
    ~/cad/bin/python 3d/build.py            # all models
    ~/cad/bin/python 3d/build.py stand      # only models/stand.py
"""

import importlib.util
import os
import subprocess
import sys

from build123d import export_step, export_stl

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
sys.path.insert(0, HERE)


def load(name):
    path = os.path.join(HERE, "models", name + ".py")
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def export(name, part):
    base = os.path.join(OUT, name)
    export_step(part, base + ".step")
    export_stl(part, base + ".stl", tolerance=0.01, angular_tolerance=0.1)
    bb = part.bounding_box()
    print("%-20s %6.1f x %6.1f x %6.1f mm  %8.1f mm3" %
          (name, bb.size.X, bb.size.Y, bb.size.Z, part.volume))
    subprocess.run([sys.executable, os.path.join(HERE, "tools", "render.py"),
                    base + ".stl", base + ".png"], check=True,
                   stdout=subprocess.DEVNULL)


def main():
    os.makedirs(OUT, exist_ok=True)
    names = sys.argv[1:] or sorted(
        f[:-3] for f in os.listdir(os.path.join(HERE, "models"))
        if f.endswith(".py") and not f.startswith("_"))
    for name in names:
        result = load(name).build()
        if isinstance(result, dict):
            for suffix, part in result.items():
                export("%s-%s" % (name, suffix), part)
        else:
            export(name, result)


if __name__ == "__main__":
    main()
