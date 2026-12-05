#!/usr/bin/env python3
"""Assemble les symboles Xbox (art/pad_icons/xbox/, pack « Input Prompts » de Kenney, CC0) aux couleurs des icônes du jeu.

    tools/.venv/bin/python tools/xbox_atlas.py

Sorties : assets/ui/xbox_icons.png (cellules 128), _64 et _32. Colonnes : Y, B, A (ordre des lanes, voir sprites.c),
X, LB, RB, Menu, View. Ligne 0 = bouton (fond clair, symbole sombre), ligne 1 = symbole seul en blanc (notes).
"""
import io
import re
from pathlib import Path

import resvg_py
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "art" / "pad_icons" / "xbox"
OUT = ROOT / "assets" / "ui"
NAMES = ["button_y", "button_b", "button_a", "button_x", "lb", "rb", "button_menu", "button_view"]
FACE, MARK = "#AFC1D1", "#1C1F2A"
HIRES = 512
LETTER_ZOOM = 1.35   # les lettres seules sont agrandies : même présence que les symboles des autres notes


def render(d, fill):
    svg = f'<svg width="64" height="64" xmlns="http://www.w3.org/2000/svg"><path fill="{fill}" d="{d}"/></svg>'
    png = bytes(resvg_py.svg_to_bytes(svg_string=svg, width=HIRES, height=HIRES))
    return Image.open(io.BytesIO(png)).convert("RGBA")


def area(sub):
    n = [float(v) for v in re.findall(r"-?\d+(?:\.\d+)?", sub)]
    return (max(n[0::2]) - min(n[0::2])) * (max(n[1::2]) - min(n[1::2]))


def cells(name):
    d = re.search(r' d="([^"]+)"', (SRC / f"xbox_{name}.svg").read_text()).group(1)
    subs = ["M" + s for s in d.split("M") if s.strip()]
    outer = max(subs, key=area)
    button = render(outer, MARK)
    button.alpha_composite(render(d, FACE))
    rest = " ".join(s for s in subs if s is not outer)
    white = render(rest, "#FFFFFF")
    big = int(HIRES * LETTER_ZOOM)
    white = white.resize((big, big), Image.LANCZOS)
    off = (big - HIRES) // 2
    return button, white.crop((off, off, off + HIRES, off + HIRES))


icons = [cells(n) for n in NAMES]
for cell, suffix in ((128, ""), (64, "_64"), (32, "_32")):
    atlas = Image.new("RGBA", (cell * len(NAMES), cell * 2))
    for col, pair in enumerate(icons):
        for row, im in enumerate(pair):
            atlas.paste(im.resize((cell, cell), Image.LANCZOS), (col * cell, row * cell))
    atlas.save(OUT / f"xbox_icons{suffix}.png", optimize=True)
print("ok")
