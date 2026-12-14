"""bent_spec.py - Crushz's BENT page: the crusher's board after a circuit bender got to it (drawn by
tools/bent_board.py, the family's shared board; this file only says what is on Crushz's board).

The board: two clip stages (U1 TUBE, U2 MECH), the low-pass (U3 VCF), the gain cell (U4 VCA), a mains transformer and a
loose panel screw. The bends:
  FOLD     the clipper's diodes swapped for a folder (U1)        -> the wave turns back on itself, bell and metal
  SPUTTER  a tired coupling cap that charges on every hit (C5)  -> the stage chokes, then crawls back
  SQUEAL   the filter's output clipped back to its input (U3)   -> it rings at the cutoff after each hit
  RATTLE   the panel screw left loose                            -> a short clipped buzz when it gets loud
  GRAVEL   a scratchy bias pot (VR1)                             -> the tube's bias crackles with the sound
  HUM      mains ripple on the gain cell (T1 to U4)              -> the level wobbles at twice the mains
  ORDER    three jumpers between the modules                     -> Stock / Comp 1st / Filt 1st
  BEND     the toggle that switches all of it in (down = the stock box)
Khaki solder mask, an anvil in the copper, REV GC-72.

Q-Links in COLUMNS (the house direction): left column (bank 1) Fold, Sputter, Squeal, Rattle; right column (bank 2)
Gravel, Hum, Order, BEND. The layout, the mask and the anvil are registered here at import, so bent_board.py stays
identical to MoodRing's master.
"""

import bent_board as bb

bb.MASKS.setdefault("khaki", dict(sub=(58, 54, 34), pour=(128, 120, 84), hi=(146, 138, 98), hi2=(174, 165, 120),
                                  hatch=(158, 149, 108), panel=(27, 25, 16), line=(242, 238, 218),
                                  dim=(222, 214, 184), edge=(42, 39, 24), bevel=(150, 141, 102)))

_mascot_mask = bb.mascot_mask


def _anvil_mask(kind, x, y, s=1.0):
    """An anvil with a flattened record on its face and a few sparks, in the copper pour."""
    if kind != "anvil":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    def poly(points, fill=255):
        d.polygon(bb.pts([T(*q) for q in points]), fill=fill)

    def ell(cx, cy, rx, ry, fill=255):
        a, b = T(cx - rx, cy - ry), T(cx + rx, cy + ry)
        d.ellipse([bb.P(a[0]), bb.P(a[1]), bb.P(b[0]), bb.P(b[1])], fill=fill)

    poly([(0, 70), (40, 62), (80, 60), (290, 60), (290, 104), (222, 108), (206, 128), (204, 150), (226, 172), (252, 182),
          (252, 212), (78, 212), (78, 182), (104, 172), (126, 150), (124, 128), (106, 112), (70, 100), (28, 86)])
    for hx in (262, 276):
        poly([(hx - 4, 60), (hx + 4, 60), (hx + 4, 68), (hx - 4, 68)], 0)
    poly([(84, 66), (254, 66), (254, 70), (84, 70)], 0)                 # the steel face
    ell(168, 46, 92, 13)                                                # the record, hammered flat
    ell(168, 45, 66, 8.5, 0)
    ell(168, 45, 60, 7.2)
    ell(168, 45, 24, 3.4, 0)
    for ax, ay, bx, by in ((60, 26, 36, 4), (92, 16, 80, -12), (244, 16, 258, -12), (278, 26, 304, 4), (168, 14, 168, -18)):
        extras.append((bb.bezier(T(ax, ay), T(ax, ay), T(bx, by), T(bx, by), 8), 2.4))
        dots.append((T(bx, by)[0], T(bx, by)[1], 3.0 * s))
    return m, extras, dots


bb.mascot_mask = _anvil_mask

# ---- the two-column layout (registered into the shared board at import) --------------------------------------
COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    """The two Q-Link banks as columns, top to bottom (parameter names)."""
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


# ---- the parts -------------------------------------------------------------------------------------------------
U1 = (486, 76)           # tube stage
VR1 = (830, 90)          # bias pot
C5 = (728, 186)          # coupling cap
U2 = (836, 236)          # mech stage
U3 = (478, 376)          # low-pass
U4 = (800, 384)          # gain cell
T1 = (872, 506)          # mains transformer
SCR = (456, 520)         # the loose panel screw
JMP = (680, 488)         # ORDER jumpers


def parts(d, lyr):
    _ = lyr
    bb.dip(d, U1[0], U1[1], 8, 104, 42, ["TUBE", "CLIP A"], print_size=14)
    bb.silk_text(d, (U1[0] - 84, U1[1] - 38), "U1", 14)
    bb.trimpot(d, VR1[0], VR1[1], 34, 40)
    bb.silk_text(d, (VR1[0] - 74, VR1[1] - 38), "VR1 BIAS", 13)
    bb.electrolytic(d, C5[0], C5[1], 21, "")
    bb.silk_text(d, (C5[0] + 26, C5[1] - 34), "C5 22u", 13)
    bb.dip(d, U2[0], U2[1], 8, 104, 42, ["MECH", "CLIP B"], print_size=14)
    bb.silk_text(d, (U2[0] - 84, U2[1] + 24), "U2", 14)
    bb.dip(d, U3[0], U3[1], 14, 128, 46, ["VCF", "LOW PASS"], print_size=14)
    bb.silk_text(d, (U3[0] - 96, U3[1] - 40), "U3", 14)
    bb.dip(d, U4[0], U4[1], 8, 104, 42, ["VCA", "PHAT"], print_size=14)
    bb.silk_text(d, (U4[0] + 66, U4[1] - 38), "U4", 14)
    bb.motor(d, T1[0], T1[1], 33, "T1 MAINS")
    x, y = SCR                                                       # a big cross-head screw, half out of its hole
    d.ellipse([bb.P(x - 27), bb.P(y - 25), bb.P(x + 31), bb.P(y + 33)], fill=(26, 24, 16))
    d.ellipse([bb.P(x - 26), bb.P(y - 26), bb.P(x + 26), bb.P(y + 26)], fill=(128, 128, 134), outline=(58, 58, 62), width=bb.PW(1.6))
    d.ellipse([bb.P(x - 22), bb.P(y - 23), bb.P(x + 17), bb.P(y + 16)], fill=(168, 168, 174))
    for ax, ay in ((15, 6), (-6, 15)):
        d.line(bb.pts([(x - ax, y - ay), (x + ax, y + ay)]), fill=(44, 44, 48), width=bb.PW(6))
    bb.silk_text(d, (x - 42, y - 48), "PANEL SCREW", 13)
    for k in range(3):
        bb.silk_rect(d, (JMP[0] - 34 + k * 34 - 12, JMP[1] - 10, JMP[0] - 34 + k * 34 + 12, JMP[1] + 10), r=3)
    bb.silk_text(d, (JMP[0] - 92, JMP[1] - 7), "JP1", 13)
    bb.glass_diode(d, 640, 62, (214, 190, 140), (20, 20, 20))
    bb.glass_diode(d, 640, 90, (214, 190, 140), (20, 20, 20))
    bb.silk_text(d, (622, 36), "D1 D2", 13)


SPEC = dict(
    mask="khaki",
    title="CRUSHZ",
    rev="REV GC-72",
    mascot=("anvil", 452, 136, 0.78),
    seed=72,
    top=[
        dict(kind="knob", param="Fold", name="Fold", pad_dx=LPAD, to=(U1[0] - 40, U1[1] + 34),
             path=bb.route_hv(lpad(0), (U1[0] - 40, U1[1] + 34))),
        dict(kind="knob", param="Sputter", name="Sputter", pad_dx=LPAD, to=(C5[0], C5[1] + 24),
             path=bb.route_hv(lpad(1), (C5[0], C5[1] + 24))),
        dict(kind="knob", param="Squeal", name="Squeal", pad_dx=LPAD, to=(U3[0] - 40, U3[1] + 36),
             path=bb.route_hv(lpad(2), (U3[0] - 40, U3[1] + 36))),
        dict(kind="knob", param="Rattle", name="Rattle", pad_dx=LPAD, to=(SCR[0], SCR[1] + 28),
             path=bb.route_hv(lpad(3), (SCR[0], SCR[1] + 28))),
    ],
    bottom=[
        dict(kind="knob", param="Gravel", name="Gravel", pad_dx=RPAD, to=(VR1[0] + 22, VR1[1] - 8),
             path=bb.route_hv(rpad(0), (VR1[0] + 22, VR1[1] - 8))),
        dict(kind="knob", param="Hum", name="Hum", pad_dx=RPAD, to=(914, U4[1]),
             path=bb.route_hv(rpad(1), (914, U4[1])) + [(U4[0] + 56, U4[1])]),
        dict(kind="seg", param="Order", name="Order", options=["Stock", "Comp 1st", "Filt 1st"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(U1[0] + 56, U1[1]), (612, U1[1])],
        [(668, U1[1]), (VR1[0] - 24, VR1[1])],
        [(C5[0] + 24, C5[1] + 10), (U2[0] - 56, U2[1])],
        [(U2[0] - 14, U2[1] + 34), (U2[0] - 14, U4[1] - 34)],
        [(U3[0] + 70, U3[1]), (U4[0] - 56, U4[1])],
        [(U4[0] + 30, U4[1] + 34), (T1[0], T1[1] - 36)],
        [(JMP[0], JMP[1] - 12), (JMP[0], 440), (U4[0] - 40, U4[1] + 34)],
    ],
    parts=parts,
    tape=[],
    wires=[
        ((U3[0] + 44, U3[1] - 34), (580, 320), (380, 320), (U3[0] - 44, U3[1] - 34), (226, 60, 60)),      # SQUEAL: out to in
        ((T1[0] - 30, T1[1] - 10), (770, 480), (750, 450), (U4[0] - 14, U4[1] + 34), (240, 200, 40)),      # HUM: mains to the cell
        ((VR1[0] - 10, VR1[1] + 22), (780, 150), (600, 160), (U1[0] + 36, U1[1] + 34), (60, 160, 236)),   # GRAVEL: bias pot
    ],
    leads=[],
    glue=[(C5[0], C5[1], 36, 28)],
    kapton=[(U2[0] + 4, U2[1] + 30, 70, 14, 6, 72)],
    sticker=(628, 412),
    notes=[
        (352, 118, "folder in", 20, -4),
        (560, 322, "chokes on every hit", 20, -2),
        (350, 418, "out to in", 20, -3),
        (498, 516, "leave it loose", 20, 3),
        (866, 116, "dirty pot", 20, 4),
        (756, 520, "wall power", 20, -4),
        (622, 505, "swap the boxes", 20, -2),
    ],
    arrows=[],
    skulls=[(560, 470, 10)],
    stars=[(352, 64), (756, 318)],
    tag=(352, 226),
    legend=(544, 562),
)

PRODUCT = "Crushz"
TABS = ["PANEL", "PATCH", "BENT"]
ACTIVE = 2
DEMO = {"Fold": (0.4, "40 %"), "Sputter": (0.25, "25 %"), "Squeal": (0.0, "Off"), "Rattle": (0.35, "35 %"),
        "Gravel": (0.5, "50 %"), "Hum": (0.15, "15 %"), "Order": (1, ""), "Bend": (1, "")}
