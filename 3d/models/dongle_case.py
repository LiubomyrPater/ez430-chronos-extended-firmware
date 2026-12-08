# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
"""Snap-fit case for the eZ430-Chronos RF access point (USB dongle, white PCB).

Two parts: a bottom tray holding the PCB and a lid. Detent bumps on the
tray lip click into grooves in the lid skirt; a notch in the tray below the
back edge of the lid takes a fingernail or a small screwdriver to lift the
lid off again (blind, nothing can reach the PCB through it).

Dongle dimensions and sources: ../reference/rf-access-point.md, values in
common.DONGLE. Coordinates: x along the dongle, PCB edge at the USB plug is
x = 0 (plug points to +x); y across, centred; PCB bottom z = 0.

Print: both parts as exported (lid upside down), no supports.
"""

from build123d import (Axis, Box, Cylinder, Plane, Polyline, Pos, Rot,
                       chamfer, extrude, fillet, make_face)

from common import CHAMFER, CLEARANCE, DONGLE as D

GAP = CLEARANCE      # PCB / plug to case, per side
SIDE = 2.0           # side and back walls (lip + skirt)
FRONT = 1.0          # front wall, keeps most of the plug free
FLOOR = 1.2
TOP = 1.2
CORNER = 2.0         # vertical edge radius

LIP_T = 0.9          # tray lip, inner part of the wall
LIP_H = 4.0          # lip height above the parting plane
LIP_GAP = 0.1        # lip to lid skirt

BUMP = 0.4           # detent depth, 0.3 mm hold after the lip gap
BUMP_L = 8.0         # detent length along the side
BUMP_FLAT = 0.8      # flat top of the detent
BUMP_Z = 3.1         # detent centre above the parting plane
TONGUE_SLOT = 0.6    # slots beside a detent let the lip flex inward

PRY_W = 6.0          # pry notch for opening: width,
PRY_DEPTH = 0.8      # depth into the 2 mm back wall (1.2 mm stay solid)
PRY_H = 0.8          # and height below the lid edge

# ledge below and pads above the back strip of the PCB: with no play the
# first print clamped the PCB too hard, its back end sat higher than the
# plug end and the lid stood ~0.3 mm open at the back
PCB_PLAY = 0.15      # per side

# derived
HW_IN = D["pcb_w"] / 2 + GAP                 # inner half width
HW_OUT = HW_IN + SIDE
X_IN_FRONT = GAP
X_IN_BACK = -D["pcb_l"] - GAP
X_OUT_FRONT = X_IN_FRONT + FRONT
X_OUT_BACK = X_IN_BACK - SIDE
Z_SPLIT = D["pcb_t"]                         # parting plane = PCB top
Z_BOT_IN = -(D["bottom_h"] + 0.3)
Z_BOT = Z_BOT_IN - FLOOR
Z_TOP_IN = D["pcb_t"] + D["plug_h"] + GAP
Z_TOP = Z_TOP_IN + TOP
Z_LIP = Z_SPLIT + LIP_H
LEN = X_OUT_FRONT - X_OUT_BACK


def box(x0, x1, y0, y1, z0, z1):
    """Axis-aligned box from min/max coordinates."""
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(
        x1 - x0, y1 - y0, z1 - z0)


def outline(z0, z1):
    """Outer shell shape between two heights, rounded vertical edges."""
    b = box(X_OUT_BACK, X_OUT_FRONT, -HW_OUT, HW_OUT, z0, z1)
    return fillet(b.edges().filter_by(Axis.Z), CORNER)


def detent(y_sign, grow=0.0):
    """Trapezoid bump on the lip outer face (grow > 0: matching groove)."""
    y0 = HW_IN + LIP_T
    d, h = BUMP + grow, BUMP_FLAT / 2 + grow
    z = Z_SPLIT + BUMP_Z
    # 45 degree flanks: lead-in when closing, released by prying it open
    pts = [(y0 - 0.5, z - h - d), (y0, z - h - d), (y0 + d, z - h),
           (y0 + d, z + h), (y0, z + h + d), (y0 - 0.5, z + h + d)]
    face = Plane.YZ * make_face(Polyline(*pts, close=True))
    length = BUMP_L + 2 * grow
    part = Pos(-D["pcb_l"] / 2 - length / 2, 0, 0) * extrude(face, length)
    return part if y_sign > 0 else part.mirror(Plane.XZ)


def bottom():
    tray = outline(Z_BOT, Z_SPLIT)
    tray = chamfer(tray.edges().group_by(Axis.Z)[0], CHAMFER)
    # pocket: PCB outline, down to the cavity for the bottom components
    tray -= box(X_IN_BACK, X_IN_FRONT, -HW_IN, HW_IN, Z_BOT_IN, Z_SPLIT)
    # support under the back strip of the PCB (no parts there)
    tray += box(X_IN_BACK, -D["pcb_l"] + D["free_end"], -HW_IN, HW_IN,
                Z_BOT_IN, -PCB_PLAY)
    # lip along both sides and the back
    lip = box(X_IN_BACK - LIP_T, X_IN_FRONT, -HW_IN - LIP_T, HW_IN + LIP_T,
              Z_SPLIT, Z_LIP)
    lip -= box(X_IN_BACK, X_IN_FRONT + 1, -HW_IN, HW_IN, Z_SPLIT, Z_LIP)
    tray += lip
    for s in (1, -1):
        tray += detent(s)
        # slots beside the detent: the lip part with the bump becomes a
        # tongue that bends inward while the lid is pressed on
        for x in (-D["pcb_l"] / 2 - BUMP_L / 2 - 0.5 - TONGUE_SLOT,
                  -D["pcb_l"] / 2 + BUMP_L / 2 + 0.5):
            y = s * (HW_IN + LIP_T / 2)
            tray -= box(x, x + TONGUE_SLOT, y - LIP_T, y + LIP_T,
                        Z_SPLIT, Z_LIP + 1)
    # pry notch at the back, in the tray below the lid edge: a screwdriver
    # lifts the lid there and is stopped by the rest of the tray wall, it
    # never reaches inside (the antenna is right behind the back end)
    tray -= box(X_OUT_BACK - 1, X_OUT_BACK + PRY_DEPTH, -PRY_W / 2, PRY_W / 2,
                Z_SPLIT - PRY_H, Z_SPLIT + 1)
    return tray


def lid():
    cap = outline(Z_SPLIT, Z_TOP)
    cap = chamfer(cap.edges().group_by(Axis.Z)[-1], CHAMFER)
    # space over the PCB and the plug
    cap -= box(X_IN_BACK, X_OUT_FRONT - FRONT, -HW_IN, HW_IN,
               Z_SPLIT, Z_TOP_IN)
    # skirt over the tray lip
    sk = HW_IN + LIP_T + LIP_GAP
    cap -= box(X_IN_BACK - LIP_T - LIP_GAP, X_IN_FRONT, -sk, sk,
               Z_SPLIT, Z_LIP + LIP_GAP)
    # opening for the USB plug in the front wall
    pw = D["plug_w"] / 2 + GAP
    cap -= box(X_IN_FRONT - 1, X_OUT_FRONT + 1, -pw, pw,
               Z_SPLIT, Z_SPLIT + D["plug_h"] + GAP)
    # grooves for the detents
    for s in (1, -1):
        cap -= detent(s, grow=0.05)
    # pads pressing the PCB down at the back corners (free of parts)
    for s in (1, -1):
        y0, y1 = sorted((s * (HW_IN - D["pad_w"]), s * HW_IN))
        cap += box(X_IN_BACK, -D["pcb_l"] + D["free_end"] - 0.5, y0, y1,
                   D["pcb_t"] + PCB_PLAY, Z_TOP_IN)
    # window over the LED
    x, y = D["led"]
    cap -= Pos(x, y, Z_TOP) * Cylinder(D["led_hole"] / 2, 2 * TOP + 2)
    return cap


def pcb():
    """Simplified dongle for fit checks: PCB, plug, component envelopes."""
    p = box(-D["pcb_l"], 0, -D["pcb_w"] / 2, D["pcb_w"] / 2, 0, D["pcb_t"])
    p += box(-D["plug_in"], D["plug_out"], -D["plug_w"] / 2,
             D["plug_w"] / 2, D["pcb_t"], D["pcb_t"] + D["plug_h"])
    end = -D["pcb_l"] + D["free_end"]
    p += box(end, 0, -D["pcb_w"] / 2, D["pcb_w"] / 2,
             D["pcb_t"], D["pcb_t"] + D["top_h"])
    p += box(end, 0, -D["pcb_w"] / 2, D["pcb_w"] / 2, -D["bottom_h"], 0)
    return p


def build():
    return {
        "bottom": bottom(),
        # upside down for printing, top face on the bed
        "lid": Pos(0, 0, Z_TOP) * Rot(180, 0, 0) * lid(),
    }


if __name__ == "__main__":
    b, l, d = bottom(), lid(), pcb()
    print("case %.1f x %.1f x %.1f mm" % (LEN, 2 * HW_OUT, Z_TOP - Z_BOT))
    print("bottom/lid overlap  %.3f mm3" % (b & l).volume)
    print("dongle/bottom       %.3f mm3" % (d & b).volume)
    print("dongle/lid          %.3f mm3" % (d & l).volume)
    print("plug outside case   %.1f mm" % (D["plug_out"] - X_OUT_FRONT))
