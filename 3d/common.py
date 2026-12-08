# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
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
    "pcb_l": 30.0,        # PCB length, measured (drawing: 29.9)
    "pcb_w": 15.0,        # PCB width, measured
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

# eZ430 USB debugging interface MSP-eZ430U Rev 2.0 (the programmer of the
# kit), from the PCB drawing in TI SLAU227 (J1 pitch 1.27 mm as scale, the
# USB plug width came out as 12.1 mm) and photos, see
# reference/ez430u-programmer.md. ! = estimate, to be measured.
# x = 0 at the PCB edge with the USB plug (plug to +x), y = 0 centred,
# +y the side of the test point row (on the left in a top view with the
# plug pointing up, photo DSC_0050), PCB bottom z = 0. Until 2026-10-10 the
# y values were mirrored (TP3 on +y).
PROGRAMMER = {
    "pcb_l": 34.1,        # PCB length, measured 2026-10-09
    "pcb_w": 19.9,        # PCB width, measured
    "pcb_t": 1.0,         # PCB thickness, measured
    # PCB outline at the plug end (photo DSC_0050, ~43.8 px/mm), half
    # widths: 7.35 at the edge, straight for 0.45 mm, a chamfer to 9.2
    # (18.4 wide, measured) at x -6.85, there a small step out to the full
    # width
    "end_hw": 7.35,
    "end_flat": 0.45,
    "chamfer": (-6.85, 9.2),
    "plug_w": 12.0,       # USB A plug shell
    "plug_h": 3.5,        # plug shell above the PCB, measured
    "plug_t": 4.5,        # plug shell thickness, caliper 2026-10-20: beyond
                          # the PCB edge its bottom is level with the PCB
                          # bottom (it hit the tray front wall, 1st print)
    "plug_out": 14.9,     # plug beyond the PCB edge, measured (15.0 caliper)
    "plug_in": 3.6,       # plug over the PCB (drawing)
    "top_h": 1.3,         # ! tallest parts on top besides plug and J1
    "bottom_h": 1.5,      # tallest on the bottom: USB shell tabs, measured
    "j1_x": (-32.8, -28.9),   # J1 header body along x (drawing, scaled)
    "j1_w": 8.3,          # J1 body width (photo DSC_0050)
    "j1_h": 2.4,          # J1 body above the PCB, measured
    "j1_out": 0.0,        # J1 contacts do not reach beyond the PCB end
    # test points: plated holes, used for the pins of the tray (drawing,
    # scaled to the measured PCB size); a 0.9 mm needle passes just so
    "holes": [(-6.42, -7.05), (-6.24, 5.77),                 # TP beside plug
              (-11.46, 8.47), (-13.98, 8.47), (-16.48, 8.47), (-19.07, 8.47), (-21.52, 8.47)],    # TP row
    "hole_d": 1.0,
    # J1 contacts bend from the body top onto pads beyond it (photo)
    "j1_pads_x": -27.1,   # end of the pads towards the plug
    "j1_pads_w": 7.4,     # width of the pad row
    # parts next to the adapter contacts (photo DSC_0050, ~43 px/mm)
    "q1": (-27.9, -22.9, 4.8, 8.1, 1.1),    # crystal x0, x1, y0, y1, height
    "r2": (-29.4, -28.7, 5.6, 6.8, 0.6),    # resistor R2
    # watch module plugged onto J1 (photos DSC_0050-53): two guide arms of
    # its frame slide over the PCB top on both sides of J1 (photo DSC_0050:
    # 1.1 mm wide at |y| 6.5..7.9, 3.0 mm onto the PCB), with margin
    "arms_y": (6.2, 8.2),         # |y| range of the arms
    "arms_in": 3.5,               # how far they reach over the PCB
    "arms_h": 2.0,                # ! arm height above the PCB top
    # the round pressure sensor carrier of the watch lies over the end of
    # J1 (photo DSC_0050): circle Ø ~11.4 mm, centre 3.4 mm beyond the PCB
    # end, y 0.4, reaches 2.3 mm onto the PCB; with margin
    "disc": (3.4, 0.4, 6.0),      # centre beyond the end, y, radius
    # separate 4-pin adapter (right angle socket, 1.27 mm pitch, photo),
    # measured: plastic 6.7 wide, 5.7 long with the bent contacts, 5.9 high
    # with the contacts
    "adapter": (5.7, 6.7, 5.9),
    # its plastic body lying flat, measured: length, height; the 4 contacts
    # leave it at one end (5.9 - 4.3 = 1.6 below its top), run ~1.7 mm on
    # and bend down
    "adapter_body": (4.0, 2.2),
    "adapter_drop": 4.3,          # contacts after the bend, measured
    "adapter_row": 4.3,           # contact row width (3 x 1.27 + contact)
}
