"""Shared parameters for 3D printed parts (millimetres).

Adjust to the printer and filament once a test print shows the real fit.
"""

# printer
NOZZLE = 0.4
LAYER = 0.2

# walls and floors
WALL = 1.6          # 4 perimeters
FLOOR = 1.2         # 6 layers

# fits (gap per side)
CLEARANCE = 0.2     # sliding / snug fit
LOOSE = 0.4         # easy fit, e.g. printed threads >= M8

# edges
FILLET = 1.0
CHAMFER = 0.6       # bottom edges: avoids elephant foot

# eZ430-Chronos watch, measured values go here (TODO: measure)
WATCH = {}
