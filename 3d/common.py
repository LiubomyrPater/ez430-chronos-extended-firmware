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

# eZ430-Chronos RF access point, white PCB (MSP430F5509 + CC1101), from the
# TI user's guide and part datasheets, see reference/rf-access-point.md.
# x = 0 at the PCB edge with the USB plug, y centred, PCB bottom z = 0.
DONGLE = {
    "pcb_l": 29.9,        # PCB length (drawing scaled to the 12.0 mm plug)
    "pcb_w": 15.0,        # PCB width (same)
    "pcb_t": 0.8,         # PCB thickness (BOM)
    "plug_w": 12.0,       # USB A plug shell (USB 2.0 standard, Lumberg 2410 07)
    "plug_h": 4.5,        # plug shell height, sits on the PCB top side
    "plug_out": 13.5,     # plug beyond the PCB edge (drawing)
    "plug_in": 3.4,       # plug over the PCB (drawing)
    "top_h": 1.1,         # tallest part on top besides the plug (TPS78225 SOT-23)
    "bottom_h": 1.5,      # tallest part on the bottom (32 kHz crystal Y2)
    "free_end": 4.0,      # strip at the antenna end without parts on both sides
    "pad_w": 2.5,         # corner pads of the lid pressing the PCB there
    "led": (-17.7, 6.6),  # green LED D1, top side (drawing)
    "led_hole": 2.0,
}
