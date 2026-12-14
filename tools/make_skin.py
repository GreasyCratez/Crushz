#!/usr/bin/env python3
"""Crushz skin: writes Plugin Skins (TUI.json, Q-Links.json, every PNG) from code, plus screen previews.

PANEL: on the left the box as its owners know it (briefs/Crushz-ref/), drawn as a real rack unit (tools/rack_art.py, since
0.1.1): a gold-plated, brushed front in a black steel chassis with hex-socket screws, a name plate, the patch window with
< > and RANDOMIZE, and four modules - DISTORTION, FILTER, COMPRESSOR, MASTER - as black anodised plates set into pockets
milled in the gold, with lit lavender ON keys, machined knobs (knurled grip, diamond-cut gold chamfer, spun top, ivory
pointer) and a ring of gold studs that grow towards full. Our spin, where the real one carries its name and its line
drawing: our hand-lettered "Greasy" (from the Greasy.wtf mark, tools/gc_mark.py) and "Crushz" as polished gold badges. No brand, logo or product name of the original anywhere.

On the right, the deck (ours, labelled so): three Q-Link columns, read top to bottom,
  A  CRUSH    Tube, Mech, Cutoff, Res
  B  SQUEEZE  Amount, Volume, Mix, Phat
  C  OURS     Input, Low Keep, Width, Level
with the two clip curves as they bend, and the master key. The face knobs turn too (touch).

PATCH: every factory patch as a touch key, plus a column with Patch, Volume, Mix, Level.
BENT: the circuit-bent board (tools/bent_board.py, shared by the family; tools/bent_spec.py).

One layout table drives both the TUI.json and the preview renders, so the previews show exactly the geometry the MPC
gets (text is approximate: the MPC draws live values in Titillium Web).

Usage:  make_skin.py <build/params.json> <out skins dir> [--preview <dir>]
"""
import argparse
import json
import math
import os
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.environ.get("MPC_SDK") or os.path.join(HERE, "..", "..", ".."), "tools"))
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action, knob_filmstrip_data,  # noqa: E402
                    button_data, knob_overlay_data, overlay_component)
import bent_board  # noqa: E402  the BENT page, shared look across the GreasyCratez family
import bent_spec   # noqa: E402
import gc_mark     # noqa: E402  the Greasy.wtf mark
import rack_art    # noqa: E402  brushed metal, machined knobs, screws
from rack_art import GOLD as GOLD_M, ANOD, STEEL  # noqa: E402

SEMI = os.path.join(HERE, "fonts", "BarlowSemiCondensed-SemiBold.ttf")
MED = os.path.join(HERE, "fonts", "BarlowSemiCondensed-Medium.ttf")
MONT = os.path.join(HERE, "fonts", "Montserrat-VF.ttf")
BLACK = os.path.join(HERE, "fonts", "ArchivoBlack-Regular.ttf")

# ---- parameters: a mirror of src/crushz_params.h (checked against build/params.json) ---------------------------------
PARAMS = ["Level", "Tube", "Mech", "Dist On", "Cutoff", "Res", "Filter On", "Amount", "Phat", "Comp On", "Volume", "Mix",
          "Master On", "Input", "Low Keep", "Width", "Patch", "Patch Prev", "Patch Next", "Randomize",
          "Fold", "Sputter", "Squeal", "Rattle", "Gravel", "Hum", "Order", "Bend"]
P = {n: i for i, n in enumerate(PARAMS)}
BOOLS = ["Dist On", "Filter On", "Phat", "Comp On", "Master On", "Patch Prev", "Patch Next", "Randomize", "Bend"]
CHOICES = {"Order": ["Stock", "Comp 1st", "Filt 1st"], "Patch": []}         # Patch is filled from params.json


def H(name):
    return "Parameter %d" % P[name]


# ---- palette (sampled from the screenshot, the gold a little calmer) and geometry --------------------------------------
W, HT, S = 1280, 628, 3
GOLD_HI, GOLD, GOLD_LO = (224, 184, 78), (188, 147, 46), (140, 102, 26)
BEAD = (206, 162, 52)
PTR = (240, 196, 92)
SLATE_T, SLATE_B = (90, 85, 108), (27, 24, 31)           # a module, top to bottom
LAV = (176, 186, 250)                                    # the lit keys and the patch window
PRINT = (236, 231, 216)                                  # warm white silk-screen ink
DIM = (160, 154, 142)
LCD = (8, 8, 14)
INK_LIT = (40, 48, 136)
BG = (12, 12, 14)

FX, FY, FW, FH = 10, 6, 566, 616                          # the box
IN = 34                                                   # rail to module
MX0, MX1 = FX + IN, FX + FW - IN
MW = (MX1 - MX0 - 16) // 2
HDR = (MX0, 24, MX1 - MX0, 100)
GREASY_H = 82                                            # the lettered "Greasy" on the name plate, drips included
PAT = (MX0, 140, MX1 - MX0, 72)
MODS = {"Distortion": (MX0, 228, MW, 180), "Filter": (MX0 + MW + 16, 228, MW, 180),
        "Compressor": (MX0, 424, MW, 180), "Master": (MX0 + MW + 16, 424, MW, 180)}
WINDOW = (MX0 + 50, PAT[1] + 26, 244, 38)
KN = 86                                                   # face knob film strip, px
KR = 29                                                   # face knob cap radius
BEAD_R = 40
MOD_KNOBS = {"Distortion": (("Tube", 66), ("Mech", 176)), "Filter": (("Cutoff", 66), ("Res", 176)),
             "Compressor": (("Amount", 66),), "Master": (("Volume", 66), ("Mix", 176))}
MOD_ON = {"Distortion": "Dist On", "Filter": "Filter On", "Compressor": "Comp On", "Master": "Master On"}
KY = 106                                                  # knob centre under the module's top
ONW, ONH, ONPAD = 54, 34, 7
PHAT_C = (176, 92)

DX0, DX1, DY0, DY1 = 590, 1270, 6, 622                    # the deck
COLS = (("CRUSH", ("Tube", "Mech", "Cutoff", "Res")), ("SQUEEZE", ("Amount", "Volume", "Mix", "Phat")),
        ("OURS", ("Input", "Low Keep", "Width", "Level")))
COL_CX = (682, 846, 1010)
ROW_CY = (106, 240, 374, 508)
DK = 72
CELL_W, NAME_DY, VAL_DY, VAL_H = 140, 12, 25, 23
QGAP = 6
CARD = (1104, 1256)                                       # x range of the curve card
CURVE_W, CURVE_H = 148, 132
CURVES = (("Tube", 1106, 64), ("Mech", 1106, 236))
KEY = (1106, 474, 148, 110)

PGX, PGY, PGDX, PGDY = 44, 112, 244, 62                   # the PATCH page's grid of keys
PGW, PGH = 234, 52
PWIN = (132, 30, 300, 38)
PATCH_COL = ("Patch", "Volume", "Mix", "Level")
PCOL_CX = 1148


def font(path, size):
    return ImageFont.truetype(path, int(round(size)))


def mont(size, weight=700):
    f = ImageFont.truetype(MONT, int(round(size)))
    f.set_variation_by_axes([weight])
    return f


def rgba(c, a=255):
    return tuple(int(v) for v in c[:3]) + (a,)


def argb(c, a=255):
    return "%02x%02x%02x%02x" % (a, c[0], c[1], c[2])


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def text(d, xy, s, f, fill, track=0.0, anchor="m"):
    """Letter-spaced text, centred vertically on its capitals. anchor: l / m / r."""
    ws = [d.textlength(ch, font=f) for ch in s]
    total = sum(ws) + track * (len(s) - 1)
    x = xy[0] - (total / 2 if anchor == "m" else total if anchor == "r" else 0)
    b = f.getbbox("H")
    y = xy[1] - (b[1] + b[3]) / 2
    for ch, w in zip(s, ws):
        d.text((x, y), ch, font=f, fill=fill)
        x += w + track
    return total


def grad(w, h, top, bot, power=1.0):
    t = (np.linspace(0, 1, h, dtype=np.float32) ** power)[:, None, None]
    a = np.array(top, np.float32) + (np.array(bot, np.float32) - np.array(top, np.float32)) * t
    return Image.fromarray(np.repeat(a, w, 1).astype(np.uint8), "RGB").convert("RGBA")


def rr_mask(size, box, r):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle(box, radius=r, fill=255)
    return m


def down(im, w, h):
    return im.resize((w, h), Image.LANCZOS)


class Plate:
    """The page at 3x, with helpers that take screen pixels."""

    def __init__(self, col):
        self.im = Image.new("RGBA", (W * S, HT * S), rgba(col))

    def d(self):
        return ImageDraw.Draw(self.im, "RGBA")

    def slab(self, box, r, top, bot, power=1.0):
        x, y, w, h = [int(v * S) for v in box]
        self.im.paste(grad(w, h, top, bot, power), (x, y), rr_mask((w, h), [0, 0, w - 1, h - 1], int(r * S)))

    def bevel(self, box, r, hi, lo, width=1.5):
        """A lit upper-left edge and a shaded lower-right one, just inside the box."""
        x, y, w, h = [int(v * S) for v in box]
        ring = Image.new("L", (w, h), 0)
        ImageDraw.Draw(ring).rounded_rectangle([0, 0, w - 1, h - 1], radius=int(r * S), outline=255, width=int(width * S))
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
        q = 0.5 * min(1.0, h / w)                          # wide strips are lit from above, squares from the corner
        t = q * xx / w + (1 - q) * yy / h
        col = np.zeros((h, w, 4), np.uint8)
        k = np.clip(np.abs(t - 0.5) * 2, 0, 1) ** 0.6
        for c in range(3):
            col[:, :, c] = np.where(t < 0.5, hi[c], lo[c])
        col[:, :, 3] = (np.asarray(ring, np.float32) * k).astype(np.uint8)
        self.im.alpha_composite(Image.fromarray(col, "RGBA"), (x, y))

    def comp(self, im, x, y):
        """alpha_composite that may hang over the page's edge."""
        cx, cy = max(0, -x), max(0, -y)
        if cx or cy:
            im = im.crop((cx, cy, im.width, im.height))
        self.im.alpha_composite(im, (max(0, x), max(0, y)))

    def metal(self, box, r, stops, **kw):
        """A sheet of brushed metal (rack_art.plate) at this place."""
        x, y, w, h = [int(round(v * S)) for v in box]
        kw.setdefault("seed", (x * 7919 + y * 104729 + w) % 100000)
        self.comp(rack_art.plate(w, h, r * S, stops, s=S, **kw), x, y)

    def shadow(self, box, r, blur=5.0, dx=2.0, dy=4.0, a=150):
        x, y, w, h = [int(round(v * S)) for v in box]
        pad = int(blur * S * 3)
        m = Image.new("L", (w + 2 * pad, h + 2 * pad), 0)
        ImageDraw.Draw(m).rounded_rectangle([pad, pad, pad + w - 1, pad + h - 1], radius=int(r * S), fill=a)
        sh = Image.new("RGBA", m.size, (0, 0, 0, 255))
        sh.putalpha(m.filter(ImageFilter.GaussianBlur(blur * S)))
        self.comp(sh, x - pad + int(dx * S), y - pad + int(dy * S))

    def glass(self, box, r=4, top=(3, 3, 8), bot=(15, 15, 27), bezel=3.0):
        """A display window: a pocket in the panel, black glass, and the room's light across its top left corner."""
        x, y, w, h = box
        self.metal((x - bezel, y - bezel, w + 2 * bezel, h + 2 * bezel), r + bezel, ANOD, top=0.20, bot=0.20, sheen=0,
                   grain_amt=0, chamfer=bezel, bevel=0.55, sign=-1)
        self.slab(box, r, top, bot)
        X, Y, Wd, Hh = [int(round(v * S)) for v in box]
        g = Image.new("RGBA", (Wd, Hh), (0, 0, 0, 0))
        d = ImageDraw.Draw(g)
        d.polygon([(0, 0), (Wd * 0.46, 0), (Wd * 0.46 - Hh * 0.55, Hh), (0, Hh)], fill=(255, 255, 255, 13))
        d.polygon([(0, 0), (Wd * 0.20, 0), (Wd * 0.20 - Hh * 0.55, Hh), (0, Hh)], fill=(255, 255, 255, 9))
        d.rectangle([0, 0, Wd, int(2.2 * S)], fill=(0, 0, 0, 150))                      # the bezel's shadow on the glass
        g = g.filter(ImageFilter.GaussianBlur(0.8 * S))
        g.putalpha(Image.composite(g.getchannel("A"), Image.new("L", g.size, 0), rr_mask((Wd, Hh), [0, 0, Wd - 1, Hh - 1], r * S)))
        self.comp(g, X, Y)

    def line(self, pts, col, w):
        self.d().line([(a * S, b * S) for a, b in pts], fill=col, width=max(1, int(round(w * S))), joint="curve")

    def text(self, xy, s, f, fill, track=0.0, anchor="m"):
        return text(self.d(), (xy[0] * S, xy[1] * S), s, f, fill, track * S, anchor)

    def out(self):
        return down(self.im, W, HT)


_TILES = {}


def tile(kind, r, *a):
    k = (kind, r) + a
    if k not in _TILES:
        _TILES[k] = getattr(rack_art, kind)(r, S, *a)
    return _TILES[k]


def stamp(p, im, cx, cy):
    p.comp(im, int(round(cx * S - im.width / 2)), int(round(cy * S - im.height / 2)))


def screw(p, cx, cy, r=9, rot=0.4):
    """A stainless hex-socket screw in a shallow counterbore."""
    d = p.d()
    x, y, R = cx * S, cy * S, (r + 2.2) * S
    d.ellipse([x - R, y - R, x + R, y + R], fill=(52, 34, 6, 255))                       # the counterbore's wall
    d.ellipse([x - R + S * 0.9, y - R + S * 1.3, x + R + S * 0.3, y + R + S * 0.5], fill=(246, 214, 128, 255))
    d.ellipse([x - R + S * 1.1, y - R + S * 1.1, x + R - S * 1.1, y + R - S * 1.1], fill=(22, 15, 4, 255))
    stamp(p, tile("screw", r, rot), cx, cy)


def module(p, box, r=9, seam=True):
    """A black anodised plate set into a pocket milled in the gold: the pocket's wall, a dark gap, the plate."""
    x, y, w, h = box
    if seam:
        p.metal((x - 3.5, y - 3.5, w + 7, h + 7), r + 3.5, GOLD_M, top=0.60, bot=0.50, sheen=0, grain_amt=0.008,
                chamfer=3.5, bevel=0.50, sign=-1)
    p.slab((x - 1, y - 1, w + 2, h + 2), r + 1, (7, 6, 5), (7, 6, 5))
    p.metal(box, r, ANOD, top=0.50, bot=0.30, sheen=0.05, grain_amt=0.020, chamfer=1.5, bevel=0.30, ao=0.07, streak=90)


def beads(p, cx, cy, n=13, rad=BEAD_R, r0=2.2, r1=5.0):
    """The ring of gold-plated studs, small at zero and large at full."""
    d = p.d()
    for k in range(n):
        a = math.radians(-150 + 300 * k / (n - 1) - 90)
        bx, by = cx + math.cos(a) * rad, cy + math.sin(a) * rad
        r = r0 + (r1 - r0) * k / (n - 1)
        x, y, q = bx * S, by * S, r * S
        if r < 2.0:                                                   # the deck's scale: gold-filled engraved dots
            d.ellipse([x - q, y - q, x + q, y + q], fill=rgba(mix(BEAD, (255, 240, 190), 0.25)))
            continue
        d.ellipse([x - q + S * 0.4, y - q + S * 0.8, x + q + S * 1.2, y + q + S * 1.6], fill=(0, 0, 0, 150))
        stamp(p, tile("dome", round(r, 2)), bx, by)


def knob_strip(size, r, frames=127):
    """The knob: machined aluminium, knurled black grip, diamond-cut gold chamfer, spun top, ivory pointer (rack_art)."""
    return rack_art.knob(size, r, frames, teeth=44 if r > 28.5 else 40)


# ---- keys ------------------------------------------------------------------------------------------------------------
LIT, UNLIT = ((226, 232, 255), (138, 154, 244)), ((56, 56, 64), (24, 24, 29))
KEY_EDGE = (6, 6, 9)


def key(w, h, r, top, bot, edge, draw=None, glow=None, pad=0):
    """A small moulded key on a clear tile; `pad` leaves room for its halo."""
    SS = 4
    im = Image.new("RGBA", ((w + 2 * pad) * SS, (h + 2 * pad) * SS), (0, 0, 0, 0))
    box = [pad * SS + SS, pad * SS + SS, (pad + w) * SS - SS, (pad + h) * SS - SS]
    if glow:
        g = Image.new("RGBA", im.size, (0, 0, 0, 0))
        ImageDraw.Draw(g).rounded_rectangle(box, radius=r * SS, fill=rgba(glow, 190))
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(pad * SS * 0.42)))
    ImageDraw.Draw(im).rounded_rectangle(box, radius=r * SS, fill=rgba(edge))
    bw = 2 * SS
    ib = (box[0] + bw, box[1] + bw, box[2] - bw, box[3] - bw)
    iw, ih = int(ib[2] - ib[0]), int(ib[3] - ib[1])
    im.paste(grad(iw, ih, top, bot), (int(ib[0]), int(ib[1])), rr_mask((iw, ih), [0, 0, iw - 1, ih - 1], (r - 2) * SS))
    cap = rr_mask(im.size, list(ib), (r - 2) * SS)
    fx = Image.new("RGBA", im.size, (0, 0, 0, 0))                        # the moulded cap: lit core, gloss above, shade below
    fd = ImageDraw.Draw(fx)
    if glow:
        fd.ellipse([ib[0] + iw * 0.12, ib[1] + ih * 0.10, ib[2] - iw * 0.12, ib[3] - ih * 0.10], fill=(255, 255, 255, 96))
    fd.rectangle([ib[0], ib[1] + ih * 0.80, ib[2], ib[3]], fill=(0, 0, 0, 80 if glow else 110))
    fx = fx.filter(ImageFilter.GaussianBlur(min(iw, ih) * 0.16))
    fd = ImageDraw.Draw(fx)
    fd.rounded_rectangle([ib[0] + 1.5 * SS, ib[1] + 1.5 * SS, ib[2] - 1.5 * SS, ib[1] + ih * 0.46], radius=max(1, (r - 3)) * SS,
                         fill=(255, 255, 255, 30 if glow else 16))
    fx.putalpha(Image.composite(fx.getchannel("A"), Image.new("L", im.size, 0), cap))
    im.alpha_composite(fx)
    d = ImageDraw.Draw(im, "RGBA")
    d.line([(ib[0] + r * SS, ib[1] + SS), (ib[2] - r * SS, ib[1] + SS)], fill=rgba(mix(top, (255, 255, 255), 0.55), 170), width=SS)
    if draw:
        draw(d, SS, (ib[0] + ib[2]) / 2, (ib[1] + ib[3]) / 2)
    return down(im, w + 2 * pad, h + 2 * pad)


def lamp_key(w, h, r, label, size, lit, pad=ONPAD):
    def f(d, k, cx, cy):
        text(d, (cx, cy), label, mont(size * k, 800), rgba(INK_LIT if lit else (150, 150, 160)), 1.0 * k)
    return key(w, h, r, *(LIT if lit else UNLIT), KEY_EDGE, f, LAV if lit else None, pad)


def gold_key(w, h, label, size, on=False, arrow=0):
    """A gold-plated metal key with an engraved legend; it brightens while it is held."""
    SS = 4
    im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    ImageDraw.Draw(im).rounded_rectangle([SS, SS, w * SS - SS, h * SS - SS], radius=6 * SS, fill=(8, 6, 3, 255))
    cap = rack_art.plate((w - 5) * SS, (h - 5) * SS, 4.5 * SS, GOLD_M, seed=w * 31 + h, s=SS, top=0.86 if on else 0.72,
                         bot=0.66 if on else 0.48, sheen=0.05, grain_amt=0.022, chamfer=1.6, bevel=0.32, streak=40)
    im.alpha_composite(cap, (int(2.5 * SS), int(2.5 * SS)))
    d = ImageDraw.Draw(im, "RGBA")
    cx, cy, k = w * SS / 2, h * SS / 2, SS
    ink = (52, 36, 6)
    if arrow:
        a = 8 * k * arrow
        d.polygon([(cx + a, cy + k), (cx - a * 0.8, cy - 8 * k), (cx - a * 0.8, cy + 10 * k)], fill=(255, 240, 190, 130))
        d.polygon([(cx + a, cy), (cx - a * 0.8, cy - 9 * k), (cx - a * 0.8, cy + 9 * k)], fill=rgba(ink))
    else:
        text(d, (cx, cy + k), label, mont(size * k, 800), (255, 240, 190, 140), 1.2 * k)
        text(d, (cx, cy), label, mont(size * k, 800), rgba(ink), 1.2 * k)
    return down(im, w, h)


def deck_phat(lit):
    """PHAT at the foot of column B: cell-sized, with its name and state drawn in, so it sits inside the Q-Link frame."""
    im = Image.new("RGBA", (CELL_W, DK + VAL_DY + VAL_H), (0, 0, 0, 0))
    im.alpha_composite(lamp_key(120, 52, 13, "PHAT", 23, lit, 8), (2, 2))
    d = ImageDraw.Draw(im)
    text(d, (CELL_W / 2, DK + NAME_DY), "PHAT MODE", font(SEMI, 18), rgba(PRINT), 1.1)
    text(d, (CELL_W / 2, DK + VAL_DY + VAL_H / 2), "FAST + FAT" if lit else "SMOOTH", font(SEMI, 18), rgba(LAV if lit else DIM), 0.6)
    return im


def master_key(lit):
    pad = 8

    def f(d, k, cx, cy):
        col = rgba(INK_LIT if lit else DIM)
        text(d, (cx, cy - 12 * k), "ON" if lit else "OFF", mont(34 * k, 800), col, 2 * k)
        text(d, (cx, cy + 22 * k), "MASTER" if lit else "BYPASSED", font(SEMI, 18 * k), col, 1.5 * k)
    return key(KEY[2] - 2 * pad, KEY[3] - 2 * pad, 14, *(LIT if lit else UNLIT), KEY_EDGE, f, LAV if lit else None, pad)


def patch_key(name, idx, lit):
    ours = idx == 0 or idx > 20

    def f(d, k, cx, cy):
        x0 = cx - (PGW / 2 - 14) * k
        text(d, (x0, cy), "%02d" % idx, font(SEMI, 17 * k), rgba(INK_LIT if lit else (LAV if ours else PTR)), 0.5 * k, "l")
        text(d, (x0 + 32 * k, cy), name, font(SEMI, 23 * k), rgba((28, 34, 108) if lit else PRINT), 0.3 * k, "l")
    return key(PGW, PGH, 9, *(LIT if lit else ((60, 60, 67), (27, 27, 32))), (5, 5, 7), f)


# ---- the curves: a mirror of tubeDb / mechDb / headroomOf / clipTube / clipMech in src/crushz_engine.h -----------------
def clip_curve(kind, a, x):
    s = 1 + 7 * (1 - a) ** 8
    g = 10 ** ((20 if kind == "Tube" else 36) * a / 20)
    if kind == "Tube":
        f = lambda u: u / np.sqrt(1 + u * u)      # noqa: E731
        b = 0.42 * a
        return s * (f(x * g / s + b) - f(b))
    u = x * g / s
    return s * u / (1 + u ** 4) ** 0.25 * (1 - 0.35 * u * u / (u * u + 9))


def curve_strip(kind, frames=26):
    w, h, k = CURVE_W, CURVE_H, 3
    strip = Image.new("RGBA", (w, h * frames), (0, 0, 0, 0))
    x = np.linspace(-1, 1, 240)
    cx, cy = w * k / 2, h * k / 2
    X = lambda v: cx + v * (w / 2 - 8) * k        # noqa: E731
    Y = lambda v: cy - v * (h / 2 - 14) * k       # noqa: E731
    for fi in range(frames):
        im = Image.new("RGBA", (w * k, h * k), rgba(LCD))
        d = ImageDraw.Draw(im, "RGBA")
        grid = (46, 46, 68, 255)
        for t in (-0.5, 0.0, 0.5):
            d.line([(X(t), 0), (X(t), h * k)], fill=grid, width=k)
        d.line([(0, cy), (w * k, cy)], fill=grid, width=k)
        d.line([(X(-1), Y(-1)), (X(1), Y(1))], fill=(92, 94, 136, 255), width=k)
        y = np.clip(clip_curve(kind, fi / (frames - 1), x), -1.15, 1.15)
        pts = [(X(a), Y(b)) for a, b in zip(x, y)]
        d.line(pts, fill=rgba(LAV, 70), width=7 * k, joint="curve")
        d.line(pts, fill=rgba(mix(LAV, (255, 255, 255), 0.35)), width=int(2.6 * k), joint="curve")
        d.polygon([(0, 0), (w * k * 0.50, 0), (w * k * 0.50 - h * k * 0.55, h * k), (0, h * k)], fill=(255, 255, 255, 11))
        d.polygon([(0, 0), (w * k * 0.22, 0), (w * k * 0.22 - h * k * 0.55, h * k), (0, h * k)], fill=(255, 255, 255, 8))
        d.rectangle([0, 0, w * k, 2 * k], fill=(0, 0, 0, 140))
        strip.paste(down(im, w, h), (0, fi * h))
    return strip


# ---- the maker's mark ---------------------------------------------------------------------------------------------------
def gold_badge(p, m, px, py, drop=2, edge=1.0):
    """A mask as polished gold metal: soft and hard shadow, lit top edge, a darker belly, light coming back from below."""
    dark = Image.new("RGBA", m.size, (3, 2, 2, 255))
    dark.putalpha(m)
    soft = dark.copy()
    soft.putalpha(m.point(lambda v: v * 0.55))
    pad = 8 * S
    big = Image.new("RGBA", (m.width + 2 * pad, m.height + 2 * pad), (0, 0, 0, 0))
    big.alpha_composite(soft, (pad, pad))
    p.comp(big.filter(ImageFilter.GaussianBlur(2.2 * S)), px - pad + int(2 * S), py - pad + int(3.5 * S))
    p.im.alpha_composite(dark, (px + int(drop * S), py + int(drop * S)))
    t = np.linspace(0, 1, m.height, dtype=np.float32)[:, None]
    tone = np.interp(t, [0, 0.10, 0.46, 0.56, 0.80, 1.0], [0.97, 0.86, 0.66, 0.50, 0.62, 0.80]) + np.zeros((1, m.width), np.float32)
    tone = tone + rack_art.grain(m.height, m.width, 5, 200) * 0.012
    g = rack_art.rgba_of(rack_art.ramp(tone, GOLD_M), np.ones(tone.shape, np.float32))
    g.putalpha(m)
    p.im.alpha_composite(g, (px, py))
    from PIL import ImageChops
    e = max(1, int(edge * S))
    hi = ImageChops.subtract(m, ImageChops.offset(m, e, e))            # the edge that faces the light
    lo = ImageChops.subtract(m, ImageChops.offset(m, -e, -e))
    for msk, col, a in ((hi, (255, 250, 226), 0.85), (lo, (60, 38, 6), 0.75)):
        lay = Image.new("RGBA", m.size, col + (255,))
        lay.putalpha(msk.point(lambda v, a=a: v * a))
        p.im.alpha_composite(lay, (px, py))


def stretched(p, x, cy, s, f, sx, fill, drop=2, metal=False):
    """Letters stretched sideways with a hard drop shadow. metal: a polished gold badge (lit top edge, a darker belly,
    light coming back up from below). Returns the right edge."""
    b = f.getbbox(s)
    m = Image.new("L", (b[2] + 8, b[3] + 12), 0)
    ImageDraw.Draw(m).text((2, 2), s, font=f, fill=255)
    m = m.crop(m.getbbox())
    m = m.resize((int(m.width * sx), m.height), Image.LANCZOS)
    px, py = int(x * S), int(cy * S - m.height / 2)
    if metal:
        gold_badge(p, m, px, py, drop)
    else:
        dark = Image.new("RGBA", m.size, (3, 2, 2, 255))
        dark.putalpha(m)
        p.im.alpha_composite(dark, (px + int(drop * S), py + int(drop * S)))
        g = grad(m.width, m.height, *fill)
        g.putalpha(m)
        p.im.alpha_composite(g, (px, py))
    return x + m.width / S


def backdrop(p):
    """Behind the unit: the dark of the rack, a little lighter at the top."""
    p.slab((0, 0, W, HT), 0, (26, 26, 29), (7, 7, 9))


def draw_panel():
    p = Plate(BG)
    backdrop(p)
    # --- the box: a black steel chassis round a gold-plated, brushed front ------------------------------------------
    p.shadow((FX, FY, FW, FH), 12, 6, 0, 3, 200)
    p.metal((FX, FY, FW, FH), 12, ANOD, top=0.46, bot=0.24, sheen=0.04, grain_amt=0.012, chamfer=2.0, bevel=0.36)
    p.slab((FX + 7, FY + 7, FW - 14, FH - 14), 9, (6, 5, 4), (6, 5, 4))
    body = (FX + 9, FY + 9, FW - 18, FH - 18)
    p.metal(body, 8, GOLD_M, seed=72, top=0.70, bot=0.50, sheen=0.085, grain_amt=0.034, chamfer=2.6, bevel=0.34, streak=110)
    for rail in ((FX + 1, 150, 13, 400), (FX + FW - 14, 150, 13, 400), (FX + 110, FY, FW - 220, 9), (FX + 110, FY + FH - 9, FW - 220, 9)):
        p.shadow(rail, 4, 2.0, 0.6, 1.2, 150)
        p.metal(rail, 4, ANOD, top=0.62, bot=0.34, sheen=0.05, grain_amt=0.012, chamfer=1.4, bevel=0.40)   # the raised rails
    for k, (x, y) in enumerate(((FX + 22, FY + 21), (FX + FW - 22, FY + 21), (FX + 22, FY + FH - 21), (FX + FW - 22, FY + FH - 21))):
        screw(p, x, y, 8.5, 0.4 + 0.9 * k)
    # --- the name plate -------------------------------------------------------------------------------------------------
    module(p, HDR, 9)
    x, y, w, h = HDR
    p.d().rounded_rectangle([(x + 7) * S, (y + 7) * S, (x + w - 7) * S, (y + h - 7) * S], radius=5 * S, outline=rgba(GOLD, 210), width=int(1.4 * S))
    g = gc_mark.greasy(GREASY_H * S)                                        # our hand-lettered "Greasy" (tools/gc_mark.py)
    cf = font(BLACK, 60 * S)
    cb = cf.getbbox("Crushz")
    gx = x + (w - (g.width / S + 14 + (cb[2] - cb[0]) / S)) / 2              # the pair, centred on the plate
    gold_badge(p, g, int(gx * S), int((y + h / 2 + 3) * S - g.height / 2), drop=1.4, edge=0.6)
    e = stretched(p, gx + g.width / S + 14, y + h / 2 - 9, "Crushz", cf, 1.0, None, metal=True)
    p.text((e, y + h - 21), "REV GC-72", mont(13 * S, 600), rgba(PRINT, 220), 0.8, "r")
    # --- the patch window -----------------------------------------------------------------------------------------------
    module(p, PAT, 8)
    x, y, w, h = PAT
    p.text((x + 14, y + 13), "Patch", mont(15 * S, 800), rgba(PRINT), 0.6, "l")
    window(p, WINDOW)
    # --- the modules ----------------------------------------------------------------------------------------------------
    for name, box in MODS.items():
        module(p, box)
        x, y, w, h = box
        stretched(p, x + 72, y + 25 + (2 if "p" in name else 0), name, mont(19 * S, 900), 1.16, (PRINT, mix(PRINT, SLATE_T, 0.18)), 1)
        for par, dx in MOD_KNOBS[name]:
            beads(p, x + dx, y + KY)
            p.text((x + dx, y + KY + 57), par.upper(), mont(16 * S, 600), rgba(PRINT), 0.7)
    x, y, w, h = MODS["Compressor"]
    bx = (x + PHAT_C[0] - 38, y + 58, 76, 112)
    p.metal(bx, 5, ANOD, top=0.30, bot=0.22, sheen=0, grain_amt=0.012, chamfer=2.0, bevel=0.50, sign=-1)
    p.text((x + PHAT_C[0], y + 131), "PHAT", mont(16 * S, 600), rgba(PRINT), 0.7)
    p.text((x + PHAT_C[0], y + 150), "MODE", mont(16 * S, 600), rgba(PRINT), 0.7)
    draw_deck(p)
    return p.out()


def window(p, box):
    p.glass(box)


def cell_print(p, param, cx, cy):
    p.text((cx, cy + DK / 2 + NAME_DY), param.upper(), font(SEMI, 18 * S), rgba(PRINT), 1.1)
    y = cy + DK / 2 + VAL_DY
    bw = 140 if param == "Patch" else 116
    p.glass((cx - bw / 2, y, bw, VAL_H), 4, bezel=1.6)
    beads(p, cx, cy, rad=34.0, r0=0.9, r1=1.7)


def draw_deck(p):
    box = (DX0, DY0, DX1 - DX0, DY1 - DY0)
    p.shadow(box, 12, 6, 0, 3, 200)
    p.metal(box, 12, GOLD_M, seed=73, top=0.72, bot=0.50, sheen=0.08, grain_amt=0.030, chamfer=2.0, bevel=0.34, streak=110)
    inner = (DX0 + 7, DY0 + 7, DX1 - DX0 - 14, DY1 - DY0 - 14)
    p.metal((inner[0] - 2, inner[1] - 2, inner[2] + 4, inner[3] + 4), 9, GOLD_M, top=0.6, bot=0.5, sheen=0, grain_amt=0,
            chamfer=2.0, bevel=0.5, sign=-1)
    module(p, inner, 7, seam=False)
    p.text((DX0 + 24, DY0 + 24), "Crusher deck", mont(17 * S, 800), rgba(PRINT), 1.0, "l")
    p.text((DX1 - 22, DY0 + 24), "THE SAME KNOBS FOR YOUR Q-LINKS. THE THIRD COLUMN IS OURS.", font(SEMI, 15 * S), rgba(PTR), 0.5, "r")
    for (title, params), cx in zip(COLS, COL_CX):
        for par, cy in zip(params, ROW_CY):
            if par != "Phat":
                cell_print(p, par, cx, cy)
    mid = (CARD[0] + CARD[1]) / 2
    for kind, x, y in CURVES:
        p.glass((x, y, CURVE_W, CURVE_H), 3)
        p.text((mid, y + CURVE_H + 17), kind.upper() + " CURVE", font(SEMI, 16 * S), rgba(PRINT), 1.2)
    p.text((mid, 452), "WHOLE BOX", font(SEMI, 16 * S), rgba(PRINT), 1.2)


def draw_patch():
    p = Plate(BG)
    backdrop(p)
    box = (6, 6, W - 12, HT - 12)
    p.shadow(box, 12, 6, 0, 3, 200)
    p.metal(box, 12, GOLD_M, seed=74, top=0.72, bot=0.50, sheen=0.08, grain_amt=0.034, chamfer=2.4, bevel=0.34, streak=110)
    module(p, (20, 20, 1012, HT - 40), 9)
    module(p, (1044, 20, 208, HT - 40), 9)
    p.text((44, 49), "Patch", mont(24 * S, 800), rgba(PRINT), 0.6, "l")
    window(p, PWIN)
    p.text((PGX + 2, 95), "00 OUR START, 01-20 THE OLD BANK, KNOB FOR KNOB", font(SEMI, 16 * S), rgba(PTR), 1.0, "l")
    p.text((PGX + 3 * PGDX + 2, 95), "21-28 OURS", font(SEMI, 16 * S), rgba(LAV), 1.0, "l")
    p.text((PGX + 2, 574), "RANDOMIZE ROLLS ONLY THE MODULES THAT ARE SWITCHED ON, AND KEEPS THE LEVEL SANE.", font(MED, 16 * S), rgba(DIM), 0.5, "l")
    for par, cy in zip(PATCH_COL, ROW_CY):
        cell_print(p, par, PCOL_CX, cy)
    return p.out()


# ---- widgets: one table for the TUI and the previews ----------------------------------------------------------------------
def btn(param, x, y, w, h, img, idx=1, n=1):
    return dict(kind="button", param=param, x=int(x), y=int(y), w=w, h=h, img=img, idx=idx, n=n)


def panel_widgets():
    wg = []
    for name, (x, y, w, h) in MODS.items():
        wg.append(btn(MOD_ON[name], x + 10 - ONPAD, y + 8 - ONPAD, ONW + 2 * ONPAD, ONH + 2 * ONPAD, "key_on"))
        for par, dx in MOD_KNOBS[name]:
            wg.append(dict(kind="face", param=par, x=x + dx - KN // 2, y=y + KY - KN // 2, w=KN, h=KN))
    x, y, w, h = MODS["Compressor"]
    wg.append(btn("Phat", x + PHAT_C[0] - 23 - ONPAD, y + PHAT_C[1] - 19 - ONPAD, 46 + 2 * ONPAD, 38 + 2 * ONPAD, "key_phat"))
    wx, wy, ww, wh = WINDOW
    wg.append(dict(kind="name", param="Patch", x=wx, y=wy, w=ww, h=wh))
    wg.append(btn("Patch Prev", wx - 41, wy, 34, wh, "key_prev"))
    wg.append(btn("Patch Next", wx + ww + 7, wy, 34, wh, "key_next"))
    wg.append(btn("Randomize", wx + ww + 54, wy, MX1 - 12 - (wx + ww + 54), wh, "key_rand"))
    for c, ((title, params), cx) in enumerate(zip(COLS, COL_CX)):
        for par, cy in zip(params, ROW_CY):
            box = (cx - CELL_W // 2, cy - DK // 2, CELL_W, DK + VAL_DY + VAL_H)
            if par == "Phat":
                wg.append(dict(btn(par, *box, "deck_phat"), col=c))
            else:
                wg.append(dict(kind="knob", param=par, x=box[0], y=box[1], w=box[2], h=box[3], col=c))
    for kind, x, y in CURVES:
        wg.append(dict(kind="curve", param=kind, x=x, y=y, w=CURVE_W, h=CURVE_H, frames=26, strip="curve_%s.png" % kind.lower()))
    wg.append(btn("Master On", *KEY, "key_master"))
    return wg


def patch_widgets():
    wg = []
    names = CHOICES["Patch"]
    for i in range(len(names)):                                    # Init + the 20 in three columns of seven, ours in the fourth
        c, r = divmod(i, 7) if i <= 20 else (3, i - 21)
        wg.append(btn("Patch", PGX + c * PGDX, PGY + r * PGDY, PGW, PGH, "patch_%02d" % i, i, len(names)))
    x, y, w, h = PWIN
    wg.append(dict(kind="name", param="Patch", x=x, y=y, w=w, h=h))
    wg.append(btn("Patch Prev", x + w + 14, y, 56, h, "key_prev_l"))
    wg.append(btn("Patch Next", x + w + 78, y, 56, h, "key_next_l"))
    wg.append(btn("Randomize", x + w + 160, y, 190, h, "key_rand_l"))
    for par, cy in zip(PATCH_COL, ROW_CY):
        wg.append(dict(kind="knob", param=par, x=PCOL_CX - CELL_W // 2, y=cy - DK // 2, w=CELL_W, h=DK + VAL_DY + VAL_H, col=0))
    return wg


def qrects(widgets):
    out = []
    for c in sorted({w["col"] for w in widgets if "col" in w}):
        b = [w for w in widgets if w.get("col") == c]
        l, t = min(w["x"] for w in b) - QGAP, min(w["y"] for w in b) - QGAP
        r, m = max(w["x"] + w["w"] for w in b) + QGAP, max(w["y"] + w["h"] for w in b) + QGAP
        out.append("%d %d %d %d" % (l, t, r - l, m - t))
    return out


# ---- TUI.json / Q-Links.json -------------------------------------------------------------------------------------------------
def live(colour, height):
    return Obj([("version", 1),
                ("textStyle", obj(("version", 1), ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(height)))),
                                  ("colour", argb(colour)), ("justification", "horizontallyCentred verticallyCentred"), ("case", "Original"))),
                ("type", "Value"), ("handleName", "Data")])


def focus(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "18ffffff"), ("outlineColour", argb(LAV)),
                                       ("backgroundInset", 2.0), ("outlineThickness", 1.0)), "0 0 %d %d" % (w, h), "No", "Show", "WhenFocussed")


ACTS = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", "knob overlay"),
        action("Enter Pressed", "Show Overlay", "Data", "knob overlay")]


def definitions():
    ch = DK + VAL_DY + VAL_H

    def name_box(w, h):
        return component_definition(ACTS[:1], [entry("value", "Label", live(LAV, 25.0), "0 0 %d %d" % (w, h), "No", "Show", "Always")], "00000000")

    def cell(width, size):
        return component_definition(ACTS, [focus(CELL_W, ch),
            entry("knob", "Knob", knob_filmstrip_data("knob_deck.png", 127), "%d 0 %d %d" % ((CELL_W - DK) // 2, DK, DK), "No", "Show", "Always"),
            entry("value", "Label", live(LAV, size), "%d %d %d %d" % ((CELL_W - width) // 2, DK + VAL_DY - 1, width, VAL_H), "No", "Show", "Always")], "00000000")
    return {
        "deck knob": cell(116, 19.0),
        "patch knob": cell(140, 17.0),
        "face knob": component_definition(ACTS, [focus(KN, KN),
            entry("knob", "Knob", knob_filmstrip_data("knob_face.png", 127), "0 0 %d %d" % (KN, KN), "No", "Show", "Always")], "00000000"),
        "patch window": name_box(WINDOW[2], WINDOW[3]),
        "patch window large": name_box(PWIN[2], PWIN[3]),
    }


def children(widgets):
    out = []
    for w in widgets:
        p, k = w["param"], w["kind"]
        b = "%d %d %d %d" % (w["x"], w["y"], w["w"], w["h"])
        remap = [("Data", H(p))]
        ref = obj(("version", 1), ("handleName", "Data"))
        if k == "knob":
            out.append(entry(p, "patch knob" if p == "Patch" else "deck knob", ref, b, "Yes", "Hide", "Always", remap=remap))
        elif k == "face":
            out.append(entry(p + " face", "face knob", ref, b, "Yes", "Hide", "Always", remap=remap))
        elif k == "name":
            out.append(entry("patch name", "patch window" if w["w"] == WINDOW[2] else "patch window large", ref, b, "No", "Hide", "Always", remap=remap))
        elif k == "button":
            out.append(entry("%s %s" % (p, w["img"]), "Button", button_data(w["img"] + "_on.png", w["img"] + "_off.png", w["idx"], w["n"]),
                             b, "No", "Hide", "Always", remap=remap))
        elif k == "curve":
            out.append(entry(p + " curve", "Image", obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", w["strip"]),
                                                        ("numFrames", w["frames"]), ("handleName", "Data")), b, "No", "Hide", "Always", remap=remap))
    return out


def build_tui():
    defs = list(definitions().items())
    defs.append(("knob overlay", overlay_component("KnobOverlay", knob_overlay_data(False), "ff141218")))
    bdefs, bch, brects = bent_board.tui_page(bent_spec.SPEC, H)
    defs.extend(bdefs.items())
    tabs = []
    for k, (name, ch, bg, rects) in enumerate((("PANEL", children(panel_widgets()), "bg_panel.png", qrects(panel_widgets())),
                                               ("PATCH", children(patch_widgets()), "bg_patch.png", qrects(patch_widgets())),
                                               ("BENT", bch, "bg_bent.png", brects))):
        tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", k), ("fnKeySubIndex", 0),
                        ("componentDefinition", component_definition([], ch, "ff141218", bg_image=bg)), ("qlinkBoundsData", rects)))
    rep = [obj(("key", H(n)), ("value", list(c))) for n, c in CHOICES.items()]
    rep += [obj(("key", H(n)), ("value", ["Off", "On"])) for n in BOOLS]
    return obj(("pageData", obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs]))),
               ("replacementStrings", rep), ("info", obj(("version", 1), ("type", "CompleteDescription"))), ("tabs", tabs))))


def build_qlinks():
    def qmap(groups):
        m = {13 + c - 4 * r: P[p] for c, g in enumerate(groups) for r, p in enumerate(g)}
        return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))
    panel = [c[1] for c in COLS]
    pages = (panel, [PATCH_COL], bent_spec.qlink_columns(bent_spec.SPEC))
    maps = [obj(("Tab", k + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(g))) for k, g in enumerate(pages)]
    return obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("Screen Mode Q-Links", obj(("version", 4), ("map", maps))),
               ("Program Mode Q-Links", qmap(panel + [["Dist On", "Filter On", "Comp On", "Master On"]])))


# ---- previews ----------------------------------------------------------------------------------------------------------------
DEMO = {"Tube": (1.0, "100 %"), "Mech": (0.28, "28 %"), "Cutoff": (1.0, "20.0 kHz"), "Res": (0.475, "48 %"), "Amount": (0.815, "82 %"),
        "Volume": (0.655, "-6.5 dB"), "Mix": (1.0, "100 %"), "Input": (0.5, "+0.0 dB"), "Low Keep": (0.0, "0 %"), "Width": (0.5, "100 %"),
        "Level": (0.5, "+0.0 dB"), "Patch": (2 / 28, "American Crunch"), "Dist On": (1, ""), "Filter On": (1, ""), "Comp On": (1, ""),
        "Master On": (1, ""), "Phat": (1, "")}


def preview(bg, widgets, assets, frames):
    im = bg.copy()
    d = ImageDraw.Draw(im)

    def strip(name, n, v):
        s = assets[name]
        h = s.height // n
        k = int(round(v * (n - 1)))
        return s.crop((0, k * h, s.width, (k + 1) * h))
    for w in widgets:
        v, t = DEMO.get(w["param"], (0, ""))
        k = w["kind"]
        if k == "knob":
            im.alpha_composite(strip("knob_deck.png", 127, v), (w["x"] + (CELL_W - DK) // 2, w["y"]))
            size = 18
            while d.textlength(t, font=font(SEMI, size)) > 112:
                size -= 1
            text(d, (w["x"] + CELL_W / 2, w["y"] + DK + VAL_DY + VAL_H / 2), t, font(SEMI, size), rgba(LAV))
        elif k == "face":
            im.alpha_composite(strip("knob_face.png", 127, v), (w["x"], w["y"]))
        elif k == "curve":
            im.alpha_composite(strip(w["strip"], w["frames"], v), (w["x"], w["y"]))
        elif k == "name":
            text(d, (w["x"] + w["w"] / 2, w["y"] + w["h"] / 2), t, font(SEMI, 24), rgba(LAV), 0.5)
        elif k == "button":
            on = int(round(v * (w["n"] - 1))) == w["idx"] if w["n"] > 1 else v >= 0.5
            im.alpha_composite(assets[w["img"] + ("_on.png" if on else "_off.png")], (w["x"], w["y"]))
    if frames:
        for q in qrects(widgets):
            x, y, w, h = map(int, q.split())
            d.rounded_rectangle([x, y, x + w, y + h], radius=10, outline=(255, 162, 26, 255), width=3)
    return im


def check_params(path):
    with open(path, encoding="utf-8") as f:
        params = json.load(f)["params"]
    names = [q["name"] for q in params]
    if names != PARAMS:
        sys.exit("make_skin: the plugin's parameters are %s" % names)
    for q in params:
        if q["name"] == "Patch":
            CHOICES["Patch"] = q["choices"]
        elif q["name"] in CHOICES and q["choices"] != CHOICES[q["name"]]:
            sys.exit("make_skin: choices of %s differ: %s" % (q["name"], q["choices"]))
    if len(CHOICES["Patch"]) != 29:
        sys.exit("make_skin: the PATCH page is laid out for 29 patches, the plugin has %d" % len(CHOICES["Patch"]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("params")
    ap.add_argument("out")
    ap.add_argument("--preview")
    a = ap.parse_args()
    check_params(a.params)
    shutil.rmtree(a.out, ignore_errors=True)
    os.makedirs(a.out)
    assets = {}

    def save(name, im):
        assets[name] = im
        im.save(os.path.join(a.out, name), optimize=True)

    save("knob_face.png", knob_strip(KN, KR))
    save("knob_deck.png", knob_strip(DK, 28))
    for kind, _, _ in CURVES:
        save("curve_%s.png" % kind.lower(), curve_strip(kind))
    by_img = {w["img"]: w for w in panel_widgets() + patch_widgets() if w["kind"] == "button"}
    for on in (False, True):
        e = "_on.png" if on else "_off.png"
        save("key_on" + e, lamp_key(ONW, ONH, 8, "ON", 17, on))
        save("key_phat" + e, lamp_key(46, 38, 12, "P", 20, on))
        save("deck_phat" + e, deck_phat(on))
        save("key_master" + e, master_key(on))
        for img, label, arrow in (("key_prev", "", -1), ("key_next", "", 1), ("key_prev_l", "", -1), ("key_next_l", "", 1),
                                  ("key_rand", "RANDOMIZE", 0), ("key_rand_l", "RANDOMIZE", 0)):
            w = by_img[img]
            save(img + e, gold_key(w["w"], w["h"], label, 14 if img == "key_rand" else 18, on, arrow))
        for i, n in enumerate(CHOICES["Patch"]):
            save("patch_%02d%s" % (i, e), patch_key(n, i, on))
    bgs = {"bg_panel.png": draw_panel(), "bg_patch.png": draw_patch(), "bg_bent.png": bent_board.render_page(bent_spec.SPEC)}
    for n, im in bgs.items():
        im.convert("RGB").save(os.path.join(a.out, n), optimize=True)
    for n, im in bent_board.make_assets(bent_spec.SPEC).items():
        save(n, im)
    for n, o in (("TUI.json", build_tui()), ("Q-Links.json", build_qlinks())):
        with open(os.path.join(a.out, n), "w", encoding="utf-8", newline="\n") as f:
            f.write(dump_json(o) + "\n")
    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
        for name, bg, wg in (("PANEL", "bg_panel.png", panel_widgets()), ("PATCH", "bg_patch.png", patch_widgets())):
            for fr, sfx in ((True, ""), (False, " (clean)")):
                preview(bgs[bg], wg, assets, fr).convert("RGB").save(os.path.join(a.preview, "Crushz - %s%s.png" % (name, sfx)))
        bent_board.page_with_widgets(bgs["bg_bent.png"].convert("RGBA"), bent_spec.SPEC, assets, bent_spec.DEMO).convert("RGB").save(
            os.path.join(a.preview, "Crushz - BENT.png"))
    print("make_skin: %d files, %.1f KB" % (len(os.listdir(a.out)), sum(os.path.getsize(os.path.join(a.out, n)) for n in os.listdir(a.out)) / 1024))


if __name__ == "__main__":
    main()
