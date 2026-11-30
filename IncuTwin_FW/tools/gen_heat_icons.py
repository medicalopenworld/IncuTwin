#!/usr/bin/env python3
"""Icono de «Recibe calor» de la IncuTwin (LVGL 9, ARGB8888): el termometro con ondas de calor de la app.

Pablo eligio el termometro (30-nov-2026) y que la IncuTwin lo enseñe igual que la app: no hay dibujo propio.
Las formas y colores salen de tools/data/heat_icon_app.json, copia de
incutwin-app/apps/mobile/src/features/home/icons/heatIcons.json (variante «a» y colores de la etiqueta), y se
pintan como lo hace incutwin-app/tools/gen_heat_icons.py: viewBox de 24 x 24, trazo centrado en el borde y
puntas redondeadas, a 16x y reducido con antialias.

Tamaño: el circulo de la etiqueta de la app ocupa el viewBox entero; en la IncuTwin ese circulo es el hueco
de 32 px del simbolo (36 px menos el borde tinta de 2), asi que el icono se pinta a 32 x 32 y guarda las
mismas proporciones. El fondo del circulo (calentando / estable) lo pone ui_home.c con los colores de
`badge`.

Uso: python tools/gen_heat_icons.py [--app <heatIcons.json de la app>] [--png <carpeta>]
  --app  vuelve a copiar el diseño de la app en tools/data/heat_icon_app.json antes de generar
"""
import argparse
import json
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ASSETS = os.path.join(ROOT, "components", "assets")
DATA = os.path.join(HERE, "data", "heat_icon_app.json")
sys.path.insert(0, HERE)
from lvgl9_c import c_header, emit_argb8888, write_header  # noqa: E402

PX = 32   # el circulo de la etiqueta de la app = el hueco del simbolo en la IncuTwin
SS = 16   # supermuestreo, como la app


def render(shapes, px, badge=None):
    """El png() de incutwin-app/tools/gen_heat_icons.py, tal cual."""
    big = px * SS
    k = big / 24
    im = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    def round_cap(x, y, w, color):
        d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=color)

    if badge:
        d.ellipse([0, 0, big - 1, big - 1], fill=badge)
    for s in shapes:
        t = s["type"]
        sw = s.get("sw", 0) * k
        if t == "circle":
            cx, cy, r = s["cx"] * k, s["cy"] * k, s["r"] * k
            if s.get("stroke"):
                d.ellipse([cx - r - sw / 2, cy - r - sw / 2, cx + r + sw / 2, cy + r + sw / 2], fill=s["stroke"])
                if s.get("fill", "none") != "none":
                    d.ellipse([cx - r + sw / 2, cy - r + sw / 2, cx + r - sw / 2, cy + r - sw / 2], fill=s["fill"])
            else:
                d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=s.get("fill"))
        elif t == "rect":
            x, y, w, h, rx = s["x"] * k, s["y"] * k, s["w"] * k, s["h"] * k, s.get("rx", 0) * k
            if s.get("stroke"):
                d.rounded_rectangle([x - sw / 2, y - sw / 2, x + w + sw / 2, y + h + sw / 2], radius=rx + sw / 2,
                                    fill=s["stroke"])
                if s.get("fill", "none") != "none":
                    d.rounded_rectangle([x + sw / 2, y + sw / 2, x + w - sw / 2, y + h - sw / 2],
                                        radius=max(0, rx - sw / 2), fill=s["fill"])
            else:
                d.rounded_rectangle([x, y, x + w, y + h], radius=rx, fill=s.get("fill"))
        elif t in ("line", "polyline"):
            pts = ([(s["x1"] * k, s["y1"] * k), (s["x2"] * k, s["y2"] * k)] if t == "line"
                   else [(x * k, y * k) for x, y in s["points"]])
            d.line(pts, fill=s["stroke"], width=max(1, round(sw)), joint="curve")
            for x, y in pts:
                round_cap(x, y, sw, s["stroke"])
    return im.resize((px, px), Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", help="heatIcons.json de la app: se copia antes en tools/data/heat_icon_app.json")
    ap.add_argument("--png", help="carpeta donde dejar tambien los PNG (32 px, x8 y sobre la etiqueta)")
    args = ap.parse_args()
    if args.app:
        src = json.load(open(args.app, encoding="utf-8"))
        prev = json.load(open(DATA, encoding="utf-8"))
        out = {"_": prev["_"], "a": src["a"], "badge": src["badge"]}
        json.dump(out, open(DATA, "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1)
    data = json.load(open(DATA, encoding="utf-8"))
    icon = render(data["a"], PX)
    with open(os.path.join(ASSETS, "img_heat.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write(c_header("Icono de «Recibe calor»: el termometro con ondas de la app — tools/gen_heat_icons.py"))
        emit_argb8888(f, "img_icon_heat", icon)
    b = data["badge"]
    write_header(os.path.join(ASSETS, "include", "assets_heat.h"), "Icono de «Recibe calor» (gen_heat_icons.py)",
                 ["img_icon_heat"],
                 extra=(f"/* Fondo del circulo, los de la etiqueta de la app */\n"
                        f"#define HEAT_BADGE_HEATING 0x{b['heating'][1:].upper()}\n"
                        f"#define HEAT_BADGE_STABLE  0x{b['stable'][1:].upper()}\n"))
    if args.png:
        os.makedirs(args.png, exist_ok=True)
        icon.save(os.path.join(args.png, "heat_32.png"))
        icon.resize((PX * 8, PX * 8), Image.NEAREST).save(os.path.join(args.png, "heat_32_x8.png"))
        render(data["a"], PX, b["heating"]).save(os.path.join(args.png, "heat_32_badge_heating.png"))
    print("img_heat.c escrito")


if __name__ == "__main__":
    main()
