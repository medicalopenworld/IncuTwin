#!/usr/bin/env python3
"""Iconos de «Recibe calor» (LVGL 9, ARGB8888 30x30) en dos propuestas para que Pablo elija:

  a) img_icon_heat_waves: termometro (contorno tinta, mercurio ambar) con ondas de calor suaves que
     suben a su derecha. Es el de serie.
  b) img_icon_heat_sun:   solecito calido (ambar con rayos naranja).

Siempre ambar/naranja (familia #F5A93B), nunca rojo de alarma ni llama (la llama es de la racha).
Van en su color sobre el circulo del simbolo (ui_home.c no los pinta de blanco). La propuesta se
elige con CONFIG_INCUTWIN_HEAT_ICON_SUN (Kconfig, «Iconos»).

Uso: python tools/gen_heat_icons.py [--png <carpeta>]   (escribe components/assets/img_heat.c)
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ASSETS = os.path.join(ROOT, "components", "assets")
sys.path.insert(0, HERE)
from lvgl9_c import c_header, emit_argb8888, write_header  # noqa: E402

S = 8                      # supermuestreo
W = H = 30
INK = (31, 42, 90)         # COL_INK
AMBER = (245, 169, 59)     # COL_WARM, #F5A93B
ORANGE = (238, 132, 36)    # naranja calido (no rojo)
CREAM = (255, 253, 248)    # COL_CARD


def _canvas():
    im = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def _down(im):
    return im.resize((W, H), Image.LANCZOS)


def _wave(d, x0, y_bottom, y_top, amp, width, col, phase=0.0):
    """Onda vertical que sube de y_bottom a y_top (en px finales), mas tenue arriba."""
    pts = []
    n = 40
    for i in range(n + 1):
        t = i / n
        y = y_bottom + (y_top - y_bottom) * t
        x = x0 + amp * math.sin(phase + t * 2.2 * math.pi)
        pts.append((x * S, y * S))
    r = width * S / 2
    for i in range(n):
        t = i / n
        a = int(255 * (1.0 - 0.55 * t))  # se desvanece al subir
        c = col + (a,)
        d.line((pts[i], pts[i + 1]), fill=c, width=int(width * S))
        d.ellipse((pts[i][0] - r, pts[i][1] - r, pts[i][0] + r, pts[i][1] + r), fill=c)


def heat_waves():
    im, d = _canvas()
    # termometro a la izquierda: tubo y bulbo con contorno tinta, mercurio ambar
    cx, tw = 10.5, 3.2          # centro y semiancho interior del tubo
    top, bot = 3.0, 19.5
    br = 5.6                    # radio interior del bulbo
    by = 22.6
    o = 1.6                     # grosor del contorno
    d.rounded_rectangle(((cx - tw - o) * S, (top - o) * S, (cx + tw + o) * S, bot * S), radius=(tw + o) * S, fill=INK)
    d.ellipse(((cx - br - o) * S, (by - br - o) * S, (cx + br + o) * S, (by + br + o) * S), fill=INK)
    d.rounded_rectangle(((cx - tw) * S, top * S, (cx + tw) * S, bot * S), radius=tw * S, fill=CREAM)
    d.ellipse(((cx - br) * S, (by - br) * S, (cx + br) * S, (by + br) * S), fill=AMBER)
    d.rectangle(((cx - tw + 1.1) * S, 9.0 * S, (cx + tw - 1.1) * S, (by - 2) * S), fill=AMBER)
    # rayitas de la escala
    for y in (6.5, 9.5, 12.5):
        d.line(((cx + tw - 1.6) * S, y * S, (cx + tw) * S, y * S), fill=INK, width=int(1.0 * S))
    # ondas de calor que suben a la derecha
    _wave(d, 20.0, 23.0, 5.0, 1.5, 2.2, ORANGE, phase=0.0)
    _wave(d, 25.6, 20.0, 8.0, 1.3, 2.0, AMBER, phase=1.2)
    return _down(im)


def heat_sun():
    im, d = _canvas()
    c = 15.0
    rc = 6.6                    # nucleo
    # rayos: ocho, redondeados, alternando largo y corto
    for k in range(8):
        a = k * math.pi / 4 + math.pi / 8
        r0 = rc + 2.6
        r1 = r0 + (4.2 if k % 2 == 0 else 3.0)
        p0 = (c + r0 * math.cos(a), c + r0 * math.sin(a))
        p1 = (c + r1 * math.cos(a), c + r1 * math.sin(a))
        w = 2.4
        d.line((p0[0] * S, p0[1] * S, p1[0] * S, p1[1] * S), fill=ORANGE + (255,), width=int(w * S))
        for p in (p0, p1):
            r = w * S / 2
            d.ellipse((p[0] * S - r, p[1] * S - r, p[0] * S + r, p[1] * S + r), fill=ORANGE + (255,))
    o = 1.5
    d.ellipse(((c - rc - o) * S, (c - rc - o) * S, (c + rc + o) * S, (c + rc + o) * S), fill=INK)
    d.ellipse(((c - rc) * S, (c - rc) * S, (c + rc) * S, (c + rc) * S), fill=AMBER)
    # brillo suave arriba a la izquierda
    d.ellipse(((c - 3.6) * S, (c - 3.8) * S, (c - 0.6) * S, (c - 1.2) * S), fill=(255, 214, 140, 255))
    return _down(im)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--png", help="carpeta donde dejar tambien los PNG (30x30 y x8)")
    args = ap.parse_args()
    waves, sun = heat_waves(), heat_sun()
    with open(os.path.join(ASSETS, "img_heat.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write(c_header("Iconos de «Recibe calor»: termometro con ondas (a) y solecito (b) — tools/gen_heat_icons.py"))
        emit_argb8888(f, "img_icon_heat_waves", waves)
        emit_argb8888(f, "img_icon_heat_sun", sun)
    write_header(os.path.join(ASSETS, "include", "assets_heat.h"), "Iconos de «Recibe calor» (gen_heat_icons.py)",
                 ["img_icon_heat_waves", "img_icon_heat_sun"])
    if args.png:
        os.makedirs(args.png, exist_ok=True)
        for name, im in (("heat_a_waves", waves), ("heat_b_sun", sun)):
            im.save(os.path.join(args.png, f"{name}.png"))
            im.resize((W * 8, H * 8), Image.NEAREST).save(os.path.join(args.png, f"{name}_x8.png"))
    print("img_heat.c escrito")


if __name__ == "__main__":
    main()
