#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
"""Build the 3D models in models/ to STEP, STL and a JPEG preview.

Every models/<name>.py defines build() returning a build123d Part, or a dict
{suffix: Part} for several parts. Output goes to out/<name>/ (not in git).

usage (with the build123d venv):
    ~/cad/bin/python 3d/build.py            # all models
    ~/cad/bin/python 3d/build.py stand      # only models/stand.py
"""

import importlib.util
import os
import subprocess
import sys

from build123d import export_step, export_stl
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
sys.path.insert(0, HERE)
sys.path.insert(1, os.path.join(HERE, "models"))   # models using others


def load(name):
    path = os.path.join(HERE, "models", name + ".py")
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def export(model, name, part):
    base = os.path.join(OUT, model, name)
    export_step(part, base + ".step")
    export_stl(part, base + ".stl", tolerance=0.01, angular_tolerance=0.1)
    bb = part.bounding_box()
    print("%-20s %6.1f x %6.1f x %6.1f mm  %8.1f mm3" %
          (name, bb.size.X, bb.size.Y, bb.size.Z, part.volume))
    subprocess.run([sys.executable, os.path.join(HERE, "tools", "render.py"),
                    base + ".stl", base + ".png"], check=True,
                   stdout=subprocess.DEVNULL)
    Image.open(base + ".png").convert("RGB").save(base + ".jpg", quality=85)
    os.remove(base + ".png")


def main():
    names = sys.argv[1:] or sorted(
        f[:-3] for f in os.listdir(os.path.join(HERE, "models"))
        if f.endswith(".py") and not f.startswith("_"))
    for name in names:
        os.makedirs(os.path.join(OUT, name), exist_ok=True)
        result = load(name).build()
        if isinstance(result, dict):
            for suffix, part in result.items():
                export(name, "%s-%s" % (name, suffix), part)
        else:
            export(name, name, result)


if __name__ == "__main__":
    main()
