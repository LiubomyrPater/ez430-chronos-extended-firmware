# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
"""Case for the eZ430 USB debugging interface MSP-eZ430U (programmer).

Three parts: a tray holding the PCB, a lid with snap detents (as
dongle_case), and an end cap over the J1 end. The cap is pulled off to use
J1. The tray pocket follows the PCB outline (it narrows at the plug, so the
PCB cannot move forward), posts under the test point holes carry it, the
lid presses it down there, and a lid rib behind the USB plug keeps it from
sliding back when the watch is pulled off J1. (Printed pins in the test
point holes were dropped 2026-10-11: too thin to print.)
Under the cap the lid is solid above J1 (the plug height is only needed at
the front) and has a pocket for the separate adapter, open to the top: it
is reached as soon as the cap is off. The adapter lies flat beside J1,
its contacts point to the PCB edge and drop through a slot in the roof
onto the free strip between the watch's guide arm / the crystal and the
PCB edge ("Rev 2.0" print), in a row along the PCB. The case is as high as the adapter with its contacts needs. The
J1 contacts stay free all around for the watch, and the neck is cut back
above the end of J1 where the watch's sensor carrier lies over it.

Dimensions and sources: ../reference/ez430u-programmer.md, values in
common.PROGRAMMER (many still estimates, marked !). Coordinates: x along
the PCB, PCB edge at the USB plug x = 0 (plug to +x); y across, centred;
PCB bottom z = 0.

Print: tray and cap as exported, lid upside down, no supports.
"""

from build123d import (Axis, Box, Cone, Cylinder, Plane, Polyline, Pos, Rot,
                       chamfer, extrude, fillet, make_face)

from common import CHAMFER, CLEARANCE, PROGRAMMER as P

GAP = CLEARANCE      # PCB / plug to case, per side
SIDE = 2.0           # side walls (lip + skirt)
FRONT = 1.0          # front wall around the plug
FLOOR = 1.2
TOP = 1.2
CORNER = 2.0         # vertical edge radius

LIP_T = 0.9          # tray lip, inner part of the side walls
LIP_H = 4.0          # lip height above the parting plane
LIP_GAP = 0.1        # lip to lid skirt

BUMP = 0.4           # side detents tray/lid, as in dongle_case
BUMP_L = 8.0
BUMP_FLAT = 0.8
BUMP_Z = 3.1
TONGUE_SLOT = 0.6
TONGUE_ROOM = 0.6    # free space inside the lip, the tongue bends in

PCB_PLAY = 0.15              # posts below / pads above the PCB (see the
                             # first dongle_case print: no play tilts it)
WIRE_MARK = 0.6              # drill marks for wire pins (user adds them
WIRE_TIP = (1.2, 1.0)        # by hand): cone in the posts; room for the
                             # wire tips in the lid pads, diameter, depth
                             # (the holes are 1.0, so is the wire)
STOP_T = 1.2                 # lid rib behind the USB plug
STOP_PLAY = 0.4              # rib to the plug (plug_in is from a drawing)
POST_R = 1.1                 # support under each hole
PAD_R = 1.5                  # lid pad above each hole: the ring around
                             # the wire tip room 0.9 thick (with 1.1 it was
                             # 0.4 and one pad printed without it, ~1 mm
                             # short, first print)
ROW_END = 1.1                # pad over the test point row beyond its ends
ROW_PAD_HOLES = 2            # holes of the row under the lid pad

CAP_WALL = 1.2       # end cap
CAP_GAP = 0.15       # cap over the case, per side
CAP_OVER = 11.0      # cap length over the case (neck with the adapter)
CAP_BUMP = 0.25      # cap detents on the tray sides
PIN_ROOM = 1.0       # free space beyond the J1 contacts

# derived
L, W = P["pcb_l"], P["pcb_w"]
HW_IN = W / 2 + GAP
HW_OUT = HW_IN + SIDE
X_IN_FRONT = GAP
X_OUT_FRONT = X_IN_FRONT + FRONT
X_BACK = -L - GAP                           # open end of tray and lid
Z_SPLIT = P["pcb_t"]                        # parting plane = PCB top
Z_BOT_IN = -(P["bottom_h"] + 0.3)
Z_BOT = Z_BOT_IN - FLOOR
Z_TOP_IN = P["pcb_t"] + P["plug_h"] + GAP
# plug bottom beyond the PCB edge: below the PCB top, so the opening goes
# into the tray front wall too (the first print only had it in the lid)
Z_PLUG0 = P["pcb_t"] + P["plug_h"] - P["plug_t"]
PLUG_BELOW = 0.5     # opening below the plug: the user cut the first print
                     # 1.5 mm deep into the tray wall to close it
PLUG_ABOVE = 0.3     # above the plug (printed openings come out ~0.1 low)
ADP_DROP = 0.2       # adapter contact tips above the PCB top
# the adapter (contacts down to the PCB) sets the height, else the plug
# features hanging from the lid's inner ceiling reach this far into it, so
# they are fused with it (only touching, they stayed separate shells)
Z_FUSE = Z_TOP_IN + 0.2
Z_TOP = max(Z_TOP_IN + TOP, P["pcb_t"] + ADP_DROP + P["adapter"][2] + 0.1)
Z_LIP = Z_SPLIT + LIP_H
# the case is thicker by the cap wall everywhere except the neck under the
# cap, so that the closed case with the cap on is flush all around
EXTRA = CAP_WALL + CAP_GAP
X_NECK = X_BACK + CAP_OVER
HW_OUT_M = HW_OUT + EXTRA
Z_BOT_M = Z_BOT - EXTRA
Z_TOP_M = Z_TOP + EXTRA
X_DET = (X_OUT_FRONT + X_NECK) / 2             # side detents, middle
X_CAP_DET = X_BACK + CAP_OVER / 2               # cap detents


def pcb_outline(grow=0.0, back=0.0):
    """PCB outline grown by `grow` (the y of the chamfer is shifted), the
    back end moved further back by `back`."""
    h0, flat = P["end_hw"] + grow, P["end_flat"]
    cx, ch = P["chamfer"]
    ch, hw = ch + grow, W / 2 + grow
    side = [(grow, h0), (-flat, h0), (cx + grow, ch), (cx + grow, hw),
            (-L - grow - back, hw)]
    pts = side + [(x, -y) for x, y in reversed(side)]
    return make_face(Polyline(*pts, close=True))


def box(x0, x1, y0, y1, z0, z1):
    """Axis-aligned box from min/max coordinates."""
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(
        x1 - x0, y1 - y0, z1 - z0)


def outline(x0, x1, hw, z0, z1, r=CORNER):
    """Rounded outer shape between two heights."""
    b = box(x0, x1, -hw, hw, z0, z1)
    return fillet(b.edges().filter_by(Axis.Z), r)


def x_cap_end():
    """Closed end of the cap."""
    return X_BACK - P["j1_out"] - PIN_ROOM - CAP_WALL


# adapter pocket in the lid neck, from the top; solid roof above J1 below
# it, a slot for the contacts outside the guide arm of the watch
Z_ROOF = P["pcb_t"] + P["j1_h"] + GAP
ADP_PIN_X = -L + 5.35                    # contacts in a row along x, centre
ADP_PIN_Y = 9.05                         # between the arm and the PCB edge
ADP_X0 = ADP_PIN_X - P["adapter"][1] / 2 - 0.1   # pocket
ADP_X1 = ADP_PIN_X + P["adapter"][1] / 2 + 0.1
ADP_Y1 = ADP_PIN_Y + 0.35                # contacts' side
ADP_Y0 = ADP_Y1 - P["adapter"][0] - 0.2
ADP_Z0 = Z_TOP - P["adapter_body"][1] - 0.1   # pocket floor
ADP_SLOT = (P["adapter_row"] + 0.6, 1.2)  # slot for the contacts, x and y


def envelope():
    """Outer shape of the closed case with the cap on, as one piece: tray,
    lid and cap are cut from it, so they meet flush, without rounded or
    chamfered edges at the joints."""
    e = outline(x_cap_end(), X_OUT_FRONT, HW_OUT_M, Z_BOT_M, Z_TOP_M,
                r=CORNER + EXTRA)
    e = chamfer(e.edges().group_by(Axis.Z)[0], CHAMFER)
    e = chamfer(e.edges().group_by(Axis.Z)[-1], CHAMFER)
    # closed end of the cap: it stands on it when printed
    e = chamfer(e.edges().group_by(Axis.X)[0].filter_by(Axis.X, reverse=True),
                CHAMFER)
    return e


def body(z0, z1):
    """Tray (z0..z1 below the parting plane) or lid: full size up to the
    cap, a narrower neck under the cap."""
    main = envelope() & box(X_NECK, X_OUT_FRONT + 1, -50, 50, z0, z1)
    zn0 = max(z0, Z_BOT)
    zn1 = min(z1, Z_TOP)
    neck = outline(X_BACK, X_NECK + 1, HW_OUT, zn0, zn1)
    return main + neck


def detent(y_sign, x, grow=0.0):
    """Trapezoid bump on the tray lip (grow > 0: matching groove)."""
    y0 = HW_IN + LIP_T
    d, h = BUMP + grow, BUMP_FLAT / 2 + grow
    z = Z_SPLIT + BUMP_Z
    pts = [(y0 - 0.5, z - h - d), (y0, z - h - d), (y0 + d, z - h),
           (y0 + d, z + h), (y0, z + h + d), (y0 - 0.5, z + h + d)]
    face = Plane.YZ * make_face(Polyline(*pts, close=True))
    length = BUMP_L + 2 * grow
    part = Pos(x - length / 2, 0, 0) * extrude(face, length)
    return part if y_sign > 0 else part.mirror(Plane.XZ)


def cap_detent(y_sign, grow=0.0):
    """Small bump on the outer tray side for the end cap."""
    r = CAP_BUMP + grow
    part = Pos(X_CAP_DET, HW_OUT, (Z_BOT + Z_SPLIT) / 2) * (
        Rot(0, 90, 0) * Cylinder(r * 2, 3.0 + 2 * grow))
    part = part & box(X_CAP_DET - 3, X_CAP_DET + 3, HW_OUT, HW_OUT + r,
                      Z_BOT, Z_SPLIT)
    return part if y_sign > 0 else part.mirror(Plane.XZ)


def tray():
    t = body(Z_BOT_M - 1, Z_SPLIT)
    # pocket in the PCB outline (narrower at the plug), open at the back end
    t -= Pos(0, 0, Z_BOT_IN) * extrude(pcb_outline(GAP, back=1.0),
                                       Z_SPLIT + 1 - Z_BOT_IN)
    # posts under the test point holes; the row gets one rail
    row = [h for h in P["holes"] if h[1] > 7]
    xs = [h[0] for h in row]
    t += box(min(xs) - POST_R, max(xs) + POST_R, row[0][1] - POST_R,
             HW_IN, Z_BOT_IN, -PCB_PLAY)
    for x, y in P["holes"]:
        if (x, y) not in row:
            t += Pos(x, y, (Z_BOT_IN - PCB_PLAY) / 2) * Cylinder(
                POST_R, -PCB_PLAY - Z_BOT_IN)
    # drill marks in the post tops, for wire pins through the holes
    for x, y in P["holes"]:
        t -= Pos(x, y, -PCB_PLAY - WIRE_MARK / 2) * Cone(
            0, WIRE_MARK, WIRE_MARK)
    # lip along both sides (front and back stay open)
    lip = box(X_BACK, X_IN_FRONT, -HW_IN - LIP_T, HW_IN + LIP_T,
              Z_SPLIT, Z_LIP)
    lip -= box(X_BACK - 1, X_IN_FRONT + 1, -HW_IN, HW_IN, Z_SPLIT, Z_LIP)
    t += lip
    for s in (1, -1):
        t += detent(s, X_DET)
        for x in (X_DET - BUMP_L / 2 - 0.5 - TONGUE_SLOT,
                  X_DET + BUMP_L / 2 + 0.5):
            y = s * (HW_IN + LIP_T / 2)
            t -= box(x, x + TONGUE_SLOT, y - LIP_T, y + LIP_T,
                     Z_SPLIT, Z_LIP + 1)
        t += cap_detent(s)
    # lower part of the USB plug opening
    pw = P["plug_w"] / 2 + GAP
    t -= box(X_IN_FRONT - 1, X_OUT_FRONT + 1, -pw, pw, Z_PLUG0 - PLUG_BELOW,
             Z_SPLIT + 1)
    return t


def lid():
    c = body(Z_SPLIT, Z_TOP_M + 1)
    c -= box(X_BACK - 1, X_IN_FRONT, -HW_IN, HW_IN, Z_SPLIT, Z_TOP_IN)
    # skirt over the tray lip: only the slots beside the inside, the lip
    # rises above Z_TOP_IN (cutting the full width there left the ceiling
    # higher and the pads below it floating, found with the slicer)
    sk = HW_IN + LIP_T + LIP_GAP
    for s in (1, -1):
        y0, y1 = sorted((s * (HW_IN - 0.01), s * sk))
        c -= box(X_BACK - 1, X_IN_FRONT, y0, y1, Z_SPLIT, Z_LIP + LIP_GAP)
    # opening for the USB plug
    pw = P["plug_w"] / 2 + GAP
    c -= box(X_IN_FRONT - 1, X_OUT_FRONT + 1, -pw, pw,
             Z_SPLIT, Z_SPLIT + P["plug_h"] + PLUG_ABOVE)
    for s in (1, -1):
        c -= detent(s, X_DET, grow=0.05)
    # neck: solid roof above J1, with the adapter pocket from the top
    c += box(X_BACK, X_NECK, -HW_IN, HW_IN, Z_ROOF, Z_FUSE)
    c -= box(ADP_X0, ADP_X1, ADP_Y0, ADP_Y1, ADP_Z0, Z_TOP + 1)
    c -= box(ADP_PIN_X - ADP_SLOT[0] / 2, ADP_PIN_X + ADP_SLOT[0] / 2,
             ADP_Y1 - ADP_SLOT[1], ADP_Y1, Z_ROOF - 1, ADP_Z0 + 1)
    # room for the watch's sensor carrier over the end of J1
    c -= watch_disc()
    # pads pressing the PCB at the holes
    row = [h for h in P["holes"] if h[1] > 7]
    # the pad over the row covers only its two holes next to the crystal
    # Q1, away from the snap tongue (user, after the first print: the
    # tongue needs room to bend in); it ends TONGUE_ROOM before the tray
    # lip, along the row ROW_END beyond the holes (Q1 is next to the last)
    pad = sorted(row)[:ROW_PAD_HOLES]
    xs = [h[0] for h in pad]
    c += box(min(xs) - ROW_END, max(xs) + ROW_END, row[0][1] - PAD_R,
             HW_IN - TONGUE_ROOM, Z_SPLIT + PCB_PLAY, Z_FUSE)
    for x, y in P["holes"]:
        if (x, y) not in row:
            c += Pos(x, y, (Z_SPLIT + PCB_PLAY + Z_FUSE) / 2) * Cylinder(
                PAD_R, Z_FUSE - Z_SPLIT - PCB_PLAY)
    # room for the tips of wire pins (added by hand) in the pads
    for x, y in P["holes"]:
        if (x, y) not in row or (x, y) in pad:
            c -= Pos(x, y, Z_SPLIT + WIRE_TIP[1]) * Cylinder(
                WIRE_TIP[0] / 2, 2 * WIRE_TIP[1])
    # rib behind the USB plug, above the parts there (the plug's solder
    # tabs): the PCB cannot slide back towards J1
    x0 = -P["plug_in"] - STOP_PLAY
    pw = P["plug_w"] / 2
    c += box(x0 - STOP_T, x0, -pw, pw, P["pcb_t"] + P["top_h"] + 0.2,
             Z_FUSE)
    return c


def cap():
    """End cap: a plain sleeve over the neck and the J1 contacts."""
    hw_in = HW_OUT + CAP_GAP
    z0_in, z1_in = Z_BOT - CAP_GAP, Z_TOP + CAP_GAP
    x_case = X_BACK + CAP_OVER                  # open end, over the case
    x_pins = X_BACK - P["j1_out"] - PIN_ROOM    # free room for the contacts
    c = envelope() & box(x_cap_end() - 1, x_case, -50, 50, -50, 50)
    c -= outline(x_pins, x_case + 1, hw_in, z0_in, z1_in,
                 r=CORNER + CAP_GAP)
    for s in (1, -1):
        c -= cap_detent(s, grow=0.05)
    return c


def adapter():
    """The separate adapter in its pocket: plastic body and the contacts,
    first on towards the PCB edge, then down to the PCB (one block each)."""
    al, aw, ah = P["adapter"]
    bl, bh = P["adapter_body"]
    y1, z0 = ADP_Y1 - 0.1, ADP_Z0 + 0.05
    y0, x, cw = y1 - al, ADP_PIN_X, P["adapter_row"] / 2
    zt = z0 + bh - ah
    zm = zt + P["adapter_drop"]
    return (box(x - aw / 2, x + aw / 2, y0, y0 + bl, z0, z0 + bh)
            + box(x - cw, x + cw, y0 + bl, y1, zm - 0.25, zm + 0.25)
            + box(x - cw, x + cw, y1 - 0.5, y1, zt, zm))


def watch_arms():
    """Keep-out for the guide arms of the watch module on J1."""
    y0, y1 = P["arms_y"]
    x0, x1 = -L - 0.5, -L + P["arms_in"]
    z0, z1 = P["pcb_t"], P["pcb_t"] + P["arms_h"]
    return box(x0, x1, y0, y1, z0, z1) + box(x0, x1, -y1, -y0, z0, z1)


def watch_disc():
    """Keep-out for the watch's round sensor carrier over the end of J1."""
    dx, dy, r = P["disc"]
    z0 = P["pcb_t"] + P["j1_h"]
    return Pos(-L - dx, dy, z0 + 10) * Cylinder(r, 20)


def pcb():
    """Simplified programmer for fit checks."""
    p = extrude(pcb_outline(), P["pcb_t"])
    for x, y in P["holes"]:
        p -= Pos(x, y, P["pcb_t"] / 2) * Cylinder(P["hole_d"] / 2, 2)
    p += box(-P["plug_in"], P["plug_out"], -P["plug_w"] / 2,
             P["plug_w"] / 2, P["pcb_t"], P["pcb_t"] + P["plug_h"])
    p += box(0, P["plug_out"], -P["plug_w"] / 2, P["plug_w"] / 2,
             Z_PLUG0, P["pcb_t"])
    j0, j1 = P["j1_x"]
    jw = P["j1_w"] / 2
    p += box(j0, j1, -jw, jw, P["pcb_t"], P["pcb_t"] + P["j1_h"])
    p += box(-L - P["j1_out"], j0, -jw, jw, P["pcb_t"] + 0.3,
             P["pcb_t"] + 1.0)
    pw = P["j1_pads_w"] / 2
    p += box(j1, P["j1_pads_x"], -pw, pw, P["pcb_t"], P["pcb_t"] + P["j1_h"])
    for x0, x1, y0, y1, h in (P["q1"], P["r2"]):
        p += box(x0, x1, y0, y1, P["pcb_t"], P["pcb_t"] + h)
    return p


def build():
    return {
        "tray": tray(),
        # upside down for printing, top face on the bed
        "lid": Pos(0, 0, Z_TOP) * Rot(180, 0, 0) * lid(),
        # standing on its closed end
        "cap": Rot(0, -90, 0) * cap(),
    }


if __name__ == "__main__":
    t, l, c, d = tray(), lid(), cap(), pcb()
    print("solids per part (1 each, else loose pieces):",
          [len(x.solids()) for x in (t, l, c)])
    print("case with cap %.1f x %.1f x %.1f mm" % (
        X_OUT_FRONT - c.bounding_box().min.X, 2 * HW_OUT_M, Z_TOP_M - Z_BOT_M))
    print("tray/lid overlap    %.3f mm3" % (t & l).volume)
    # nothing of the lid may stand right inside the lip at the tongues
    tz = 0.0
    for sg in (1, -1):
        y0, y1 = sorted((sg * (HW_IN - TONGUE_ROOM), sg * HW_IN))
        tz += (l & box(X_DET - BUMP_L / 2 - 1, X_DET + BUMP_L / 2 + 1, y0, y1,
                       Z_SPLIT, Z_TOP_IN)).volume
    print("lid inside the snap tongues %.3f mm3 (must be 0)" % tz)
    print("tray/cap overlap    %.3f mm3" % (t & c).volume)
    print("lid/cap overlap     %.3f mm3" % (l & c).volume)
    print("pcb/tray            %.3f mm3" % (d & t).volume)
    print("pcb/lid             %.3f mm3" % (d & l).volume)
    print("pcb/cap             %.3f mm3" % (d & c).volume)
    print("watch arms/tray,lid %.3f %.3f mm3 (watch on J1, cap off)" % (
        (watch_arms() & t).volume, (watch_arms() & l).volume))
    a = adapter()
    print("adapter/lid, /cap   %.3f %.3f mm3" % ((a & l).volume,
                                                 (a & c).volume))
    print("adapter/pcb, /arms  %.3f %.3f mm3 (pcb with J1 pads, Q1, R2)" % (
        (a & d).volume, (a & watch_arms()).volume))
    print("watch sensor carrier/tray,lid,adapter %.3f %.3f %.3f mm3" % (
        (watch_disc() & t).volume, (watch_disc() & l).volume,
        (watch_disc() & a).volume))
    print("roof above J1 %.2f mm, pocket floor %.2f mm thick, contacts "
          "%.2f mm above the PCB at y %.2f..%.2f (PCB edge %.2f)" % (
              Z_ROOF, ADP_Z0 - Z_ROOF, a.bounding_box().min.Z - P["pcb_t"],
              ADP_Y1 - 0.6, ADP_Y1 - 0.1, W / 2))
