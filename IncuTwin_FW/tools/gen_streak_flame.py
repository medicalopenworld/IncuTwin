#!/usr/bin/env python3
"""Llama de racha del contador de corazones (quieta, a la derecha del numero): de tools/data/streak_flame.json
(fuente unica, la copia la app) a components/assets/streak_flame.c y su cabecera, y una vista previa en PNG.

Uso: python tools/gen_streak_flame.py [--png <fichero.png>] [--scale 8]
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(HERE, "data", "streak_flame.json")
ASSETS = os.path.join(ROOT, "components", "assets")
HEAD = "/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */"


def argb(hexcol):
    return 0xFF000000 | int(hexcol[1:], 16)


def check(data):
    f = data["frame"]
    if len({len(r) for r in f}) != 1 or not set("".join(f)) <= set(data["palette"]):
        sys.exit("frame: filas de distinto ancho o color fuera de la paleta")


def emit(data):
    f, pal = data["frame"], data["palette"]
    rows = ", ".join(f'"{r}"' for r in f)
    c = [HEAD, '#include "assets_streak_flame.h"', "",
         f"const char *const STREAK_FLAME_ROWS[STREAK_FLAME_H] = {{ {rows} }};", ""]
    with open(os.path.join(ASSETS, "streak_flame.c"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(c))
    h = [HEAD, "#pragma once", "#include <stdint.h>", "",
         "#ifdef __cplusplus", 'extern "C" {', "#endif", "",
         "/* Filas de caracteres: '.' transparente, 'o' contorno, 'O' llama, 'Y' nucleo */",
         f"#define STREAK_FLAME_W {len(f[0])}",
         f"#define STREAK_FLAME_H {len(f)}",
         f"#define STREAK_FLAME_SCALE {data['device_scale']} /* px del aparato por pixel de la llama */",
         f"#define STREAK_FLAME_COL_OUTLINE 0x{argb(pal['o']):08X}u",
         f"#define STREAK_FLAME_COL_FLAME   0x{argb(pal['O']):08X}u",
         f"#define STREAK_FLAME_COL_CORE    0x{argb(pal['Y']):08X}u",
         "",
         "extern const char *const STREAK_FLAME_ROWS[STREAK_FLAME_H];",
         "", "#ifdef __cplusplus", "}", "#endif", ""]
    with open(os.path.join(ASSETS, "include", "assets_streak_flame.h"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(h))


def preview(data, path, scale):
    from PIL import Image
    f = data["frame"]
    im = Image.new("RGBA", (len(f[0]), len(f)), (0, 0, 0, 0))
    px = im.load()
    for j, r in enumerate(f):
        for i, c in enumerate(r):
            col = data["palette"][c]
            if col:
                px[i, j] = tuple(int(col[k:k + 2], 16) for k in (1, 3, 5)) + (255,)
    im = im.resize((im.width * scale, im.height * scale), Image.NEAREST)
    bg = Image.new("RGBA", (im.width + 16, im.height + 16), (255, 253, 248, 255))
    bg.alpha_composite(im, (8, 8))
    bg.convert("RGB").save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--png")
    ap.add_argument("--scale", type=int, default=8)
    a = ap.parse_args()
    data = json.load(open(DATA, encoding="utf-8"))
    check(data)
    emit(data)
    if a.png:
        preview(data, a.png, a.scale)
    print("streak_flame.c escrito")


if __name__ == "__main__":
    main()
