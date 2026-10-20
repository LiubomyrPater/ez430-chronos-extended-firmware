# eZ430 USB debugging interface MSP-eZ430U Rev 2.0

The USB programmer (FET) of the kit, used with `make usb-install`. Values
for the case `models/programmer_case.py` are in `common.PROGRAMMER`.

Sources: the PCB drawing "eZ430-RF, USB Debugger, PCB Components Layout"
in TI **SLAU227** (eZ430-RF2500 Development Tool User's Guide, page 16;
same board, marked MSP-eZ430U Rev2.0), and photos of the user's board
(`ez430u-top.jpg`, `ez430u-bottom.jpg`, `ez430u-side.jpg`, reduced copies;
the originals were deleted 2026-10-11).

The drawing has no usable dimension text ("PCB dimension 1?x3?mm", the
bitmap is too coarse). Scale from J1: 6 contacts at 1.27 mm pitch; with it
the USB plug comes out 12.1 mm wide (standard 12.0) and the test point row
2.54 mm pitch, so the drawing values below should be within ~0.3 mm.
**!** = estimate from photos, to be measured.

| Item | Value | Source |
|---|---|---|
| PCB | 34.1 × 19.9 mm; at the plug end 14.7 wide, straight for 0.45 mm, chamfers to 18.4 wide (measured) at 6.85 mm from the edge, there a small step out to the full width (the tray pocket follows this outline) | measured / photo DSC_0050 |
| PCB thickness | 1.0 mm | measured |
| Plug end | 14.3 mm wide, chamfers 7.2 mm long | drawing |
| USB A plug | 12.0 wide, ~4.5 high on the top side | standard, ! height |
| Plug beyond the PCB | 15.4 mm, 3.6 mm over the PCB | drawing ! |
| J1 (Mill-Max 850-10-006-20-001000, 6 × 1.27 mm) | body x −33.1…−29.2, 7.9 wide, ~2.6 high; contacts ~3 mm beyond the PCB end | drawing, ! height and contacts |
| Top parts | QFN32, MSOP-8 ×2, crystal Q1 1.1 high (measured), 0402/0603 parts, ≤ ~1.3 mm | photo ! |
| Bottom parts | TQFP64 (≈ 12 × 12 mm with leads), MSOP-8 ×2, ≤ ~1.6 mm; USB shell tabs soldered through | photo ! |
| Separate adapter (only for flashing the RF dongle) | 4-pin right angle socket, 1.27 mm pitch (photo); plastic 6.7 wide, 5.7 long with the bent contacts, 5.9 high with the contacts (measured); body 4.0 long × 2.2 high, contacts 4.3 after the bend (measured), leaving the body 1.6 below its top, ~1.7 on, then down. Stored in the lid neck beside J1 (+y, crystal side), turned so that the contacts drop in a row along the PCB onto the free strip between the watch's guide arm / Q1 and the PCB edge, where "Rev 2.0" is printed (x ≈ −30.9..−26.6, y ≈ 9.05); pocket floor 1.3 mm above the roof over J1; this sets the case height | measured / photo ! |
| Watch on J1 (DSC_0050) | guide arms 1.1 wide at \|y\| 6.5..7.9, 3.0 mm onto the PCB; the round sensor carrier (Ø ~11.4) lies over the last ~2.3 mm of J1, so the lid neck is cut back there; J1 contacts bend from its top onto pads up to x −27.1 | photo |

Coordinates as in the model: x = 0 at the PCB edge with the plug (plug to
+x), y centred, +y the side of the test point row (left in a top view
with the plug pointing up), PCB bottom z = 0. Before 2026-10-10 the model
was mirrored (+y on the TP3 side).

## Test point holes (pins of the tray)

Plated through holes, nothing soldered in; a plastic pin in them shorts
nothing.

| Hole | x | y |
|---|---|---|
| TP3 beside the plug (−y) | −6.42 | −7.05 |
| TP1 beside the plug (+y) | −6.24 | +5.77 |
| row along the +y edge (5) | −11.46, −13.98, −16.48, −19.07, −21.52 | +8.47 |

Hole diameter ~1.0 mm (!), pads ~1.5 mm.

## Watch module on J1

Photos `ez430u-watch-top.jpg`, `ez430u-watch-side.jpg`: the watch module
plugs onto J1 in line with the PCB. Two black guide arms of its frame slide
over the **top of the PCB on both sides of J1**, about 5.5 mm deep, near the
long edges (|y| ≈ 7–9 mm), not higher than the chips on the PCB (user,
photos). Nothing of the watch goes under
the PCB. The case keeps this space free (`watch_arms()` keep-out in the
model: under the lid roof, z up to PCB top + 2.8 mm, between J1 and the
side walls).

## To measure

PCB length, width, thickness; plug overhang and height; J1 body height and
contact overhang; adapter size; tallest bottom part; hole diameter and the
distance between the outer holes of the row (checks the 2.54 mm pitch);
watch guide arms: distance between them and how far they reach over the
PCB (their height is fine: below the lid roof with ~1.5 mm to spare).
