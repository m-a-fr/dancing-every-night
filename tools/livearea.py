#!/usr/bin/env python3
"""Compose l'icône, l'image de démarrage et le fond de la LiveArea (direction « After Hours ») : la lune entre les deux
arcs de cibles, et la ville de l'écran titre en fond. PNG indexés 8 bits, comme l'exige la console.

Usage : tools/.venv/bin/python tools/livearea.py
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FONT = str(ROOT / "art/fonts/Rajdhani-Bold.ttf")
CITY = Image.open(ROOT / "assets/ui/city_title.jpg").convert("RGB")
QUIET = Image.open(ROOT / "assets/ui/city_menu.jpg").convert("RGB")
NIGHT, IVORY, MINT, LILAC, PLUM = (8, 13, 32), (244, 239, 230), (92, 236, 205), (196, 154, 246), (35, 23, 51)
K = 4  # suréchantillonnage


def font(px):
    return ImageFont.truetype(FONT, int(px))


def cover(img, w, h, cx=0.5, cy=0.5):
    s = max(w / img.width, h / img.height)
    im = img.resize((round(img.width * s), round(img.height * s)), Image.LANCZOS)
    x, y = round((im.width - w) * cx), round((im.height - h) * cy)
    return im.crop((x, y, x + w, y + h))


def veil(img, left=0.0, right=0.0, color=NIGHT):
    """Voile nuit en dégradé horizontal (opacités aux deux bords)."""
    w, h = img.size
    grad = Image.new("L", (w, 1))
    grad.putdata([int(255 * (left + (right - left) * x / (w - 1))) for x in range(w)])
    return Image.composite(Image.new("RGB", img.size, color), img, grad.resize(img.size))


def arcs(d, cx, cy, r, width):
    """Les deux arcs de cibles du jeu : menthe à gauche, lilas à droite, trois points chacun."""
    import math
    for side, col in ((180, MINT), (0, LILAC)):
        d.arc([cx - r, cy - r, cx + r, cy + r], side - 52, side + 52, fill=col, width=int(width))
        for a in (-52, 0, 52):
            x, y = cx + r * math.cos(math.radians(side + a)), cy + r * math.sin(math.radians(side + a))
            q = width * 1.55
            d.ellipse([x - q, y - q, x + q, y + q], fill=col)


def moon(img, cx, cy, r, glow=True):
    if glow:
        g = Image.new("L", img.size, 0)
        ImageDraw.Draw(g).ellipse([cx - r * 1.25, cy - r * 1.25, cx + r * 1.25, cy + r * 1.25], fill=150)
        g = g.filter(ImageFilter.GaussianBlur(r * 0.32))
        img.paste(Image.new("RGB", img.size, (150, 100, 225)), (0, 0), g)
    m = Image.new("L", img.size, 0)
    ImageDraw.Draw(m).ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
    face = Image.new("RGB", img.size, (222, 200, 252))
    spots = Image.new("L", img.size, 0)
    s = ImageDraw.Draw(spots)
    for dx, dy, q in ((-.35, -.2, .26), (.12, .3, .3), (.38, -.28, .17), (-.18, .52, .13), (.02, -.55, .11)):
        s.ellipse([cx + (dx - q) * r, cy + (dy - q * .8) * r, cx + (dx + q) * r, cy + (dy + q * .8) * r], fill=70)
    face.paste((170, 130, 226), (0, 0), spots.filter(ImageFilter.GaussianBlur(r * 0.11)))
    img.paste(face, (0, 0), m)


def wordmark(width, align="left"):
    """DANCING / EVERY NIGHT sur fond transparent, EVERY NIGHT justifié sur la largeur de DANCING."""
    big = font(200)
    w = big.getbbox("DANCING")[2]
    im = Image.new("RGBA", (w + 8, 300), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.text((0, -30), "DANCING", font=big, fill=IVORY)
    small = font(84)
    text = "EVERY NIGHT"
    sp = (w - small.getlength(text)) / (len(text) - 1)
    x = 0.0
    for ch in text:
        d.text((x, 168), ch, font=small, fill=MINT if x < w * 0.45 else LILAC)
        x += small.getlength(ch) + sp
    im = im.crop(im.getbbox())
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def paste(img, mark, x, y):
    shadow = Image.new("RGBA", mark.size, NIGHT + (0,))
    shadow.putalpha(mark.getchannel("A").point(lambda a: int(a * 0.6)))
    img.paste(shadow, (x, y + max(2, mark.height // 40)), shadow)
    img.paste(mark, (x, y), mark)


def icon():
    n = 128 * K
    im = Image.new("RGB", (n, n), NIGHT)
    moon(im, n / 2, n / 2, n * 0.21)
    arcs(ImageDraw.Draw(im), n / 2, n / 2, n * 0.36, n * 0.028)
    return im.resize((128, 128), Image.LANCZOS)


def startup():
    w, h = 280 * K, 158 * K
    im = veil(cover(QUIET, w, h), 0.3, 0.3)
    moon(im, w * 0.19, h * 0.5, h * 0.18)
    arcs(ImageDraw.Draw(im), w * 0.19, h * 0.5, h * 0.31, h * 0.022)
    mark = wordmark(int(w * 0.57))
    paste(im, mark, int(w * 0.385), (h - mark.height) // 2)
    return im.resize((280, 158), Image.LANCZOS)


def background():
    w, h = 1680, 1000
    im = veil(cover(CITY, w, h, 0.5, 0.35), 0.55, 0.0)
    paste(im, wordmark(int(w * 0.38)), int(w * 0.055), int(h * 0.10))
    return im.resize((840, 500), Image.LANCZOS)


def main():
    for name, im in (("icon0.png", icon()), ("livearea/contents/startup.png", startup()),
                     ("livearea/contents/bg.png", background())):
        out = ROOT / "sce_sys" / name
        im.quantize(255, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG).save(out, optimize=True)
        print(out.relative_to(ROOT))


if __name__ == "__main__":
    main()
