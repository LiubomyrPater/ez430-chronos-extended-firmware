"""Shared design parameters for 3D printed parts (millimetres).

Slicing is not part of this repository; these values only shape the models.
Fits depend on the printer, adjust the clearances after a test print.
"""

# walls and floors (strong enough with a common 0.4 mm nozzle)
WALL = 1.6
FLOOR = 1.2

# fits (gap per side)
CLEARANCE = 0.2     # sliding / snug fit
LOOSE = 0.4         # easy fit, e.g. printed threads >= M8

# edges
FILLET = 1.0
CHAMFER = 0.6       # bottom edges: avoids elephant foot

# eZ430-Chronos watch, measured values go here (TODO: measure)
WATCH = {}
