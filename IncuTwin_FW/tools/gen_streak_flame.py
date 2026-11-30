#!/usr/bin/env python3
"""Llama de racha animada dentro del corazon del contador: de tools/data/streak_flame.json (fuente unica, la
copia la app) a components/assets/streak_flame.c y su cabecera, y una vista previa en PNG.

  S 3-6 dias (~50 % del corazon), M 7-13 (~62 %), L 14+ (~75 %, la punta asoma por la muesca): 4 fotogramas
  cada una (la punta se mece y el nucleo respira) y la chispa que la enciende al llegar a 3 dias.

Uso: python tools/gen_streak_flame.py [--png <fichero.png>] [--scale 6]
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(HERE, "data", "streak_flame.json")
ASSETS = os.path.join(ROOT, "components", "assets")


def argb(hexcol):
    return 0xFF000000 | int(hexcol[1:], 16)


def check(data):
    for name, s in list(data["sizes"].items()) + [("spark", data["spark"])]:
        for i, f in enumerate(s["frames"]):
            if len({len(r) for r in f}) != 1 or not set("".join(f)) <= set(data["palette"]):
                sys.exit(f"{name}[{i}]: filas de distinto ancho o color fuera de la paleta")
            if len(f[0]) % 2 == 0:
                sys.exit(f"{name}[{i}]: el ancho tiene que ser impar (columna central)")


def emit(data):
    pal = data["palette"]
    keys = [k for k in pal if pal[k]]
    out = ['/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */',
           '#include "assets_streak_flame.h"', '']
    def frame(name, f):
        out.append(f"static const char *const {name}[] = {{ " + ", ".join(f'"{r}"' for r in f) + " };")
    sizes = data["sizes"]
    for sname in ("S", "M", "L"):
        for i, f in enumerate(sizes[sname]["frames"]):
            frame(f"SF_{sname}{i}", f)
    for i, f in enumerate(data["spark"]["frames"]):
        frame(f"SF_K{i}", f)
    out.append("")
    out.append("const streak_flame_size_t STREAK_FLAME_SIZES[STREAK_FLAME_N_SIZES] = {")
    for sname in ("S", "M", "L"):
        s = sizes[sname]
        fr = ", ".join(f"{{ {len(f[0])}, {len(f)}, SF_{sname}{i} }}" for i, f in enumerate(s["frames"]))
        out.append(f"    {{ {s['days'][0]}, {len(s['frames'])}, {{ {fr} }} }}, /* {sname} */")
    out.append("};")
    kf = ", ".join(f"{{ {len(f[0])}, {len(f)}, SF_K{i} }}" for i, f in enumerate(data["spark"]["frames"]))
    out.append(f"const streak_flame_frame_t STREAK_FLAME_SPARK[STREAK_FLAME_N_SPARK] = {{ {kf} }};")
    t = data["timing"]
    out.append(f"const uint8_t STREAK_FLAME_ORDER[STREAK_FLAME_N_ORDER] = {{ {', '.join(map(str, t['order']))} }};")
    out.append(f"const int8_t STREAK_FLAME_JITTER[STREAK_FLAME_N_ORDER] = {{ {', '.join(map(str, t['jitter_ms']))} }};")
    out.append("")
    with open(os.path.join(ASSETS, "streak_flame.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    nmax = max(len(s["frames"]) for s in sizes.values())
    h = ['/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */',
         "#pragma once", "#include <stdint.h>", "",
         "#ifdef __cplusplus", 'extern "C" {', "#endif", "",
         "/* Un fotograma: filas de caracteres ('.' transparente, 'o' contorno, 'O' llama, 'Y' nucleo) */",
         "typedef struct { uint8_t w, h; const char *const *rows; } streak_flame_frame_t;",
         f"typedef struct {{ uint8_t min_days; uint8_t n; streak_flame_frame_t frames[{nmax}]; }} streak_flame_size_t;",
         "",
         f"#define STREAK_FLAME_N_SIZES 3 /* S, M, L */",
         f"#define STREAK_FLAME_N_SPARK {len(data['spark']['frames'])}",
         f"#define STREAK_FLAME_N_ORDER {len(t['order'])}",
         f"#define STREAK_FLAME_BOTTOM_Y {data['anchor']['bottom_y']} /* ultima fila, en px del corazon de 18x16 */",
         f"#define STREAK_FLAME_CENTER_X {data['anchor']['center_x']}",
         f"#define STREAK_FLAME_COL_OUTLINE 0x{argb(pal['o']):08X}u",
         f"#define STREAK_FLAME_COL_FLAME   0x{argb(pal['O']):08X}u",
         f"#define STREAK_FLAME_COL_CORE    0x{argb(pal['Y']):08X}u",
         f"#define STREAK_FLAME_FRAME_MS {t['frame_ms']}",
         f"#define STREAK_FLAME_NIGHT_MS {t['night_frame_ms']}",
         f"#define STREAK_FLAME_JUMP_SCALE_X10 {round(data['jump']['scale'] * 10)}",
         f"#define STREAK_FLAME_JUMP_UP_MS {data['jump']['up_ms']}",
         f"#define STREAK_FLAME_JUMP_DOWN_MS {data['jump']['down_ms']}",
         f"#define STREAK_FLAME_TEXT_MS {data['jump']['text_ms']}",
         f"#define STREAK_FLAME_SPARK_MS {data['jump']['spark_frame_ms']}",
         "",
         "extern const streak_flame_size_t STREAK_FLAME_SIZES[STREAK_FLAME_N_SIZES];",
         "extern const streak_flame_frame_t STREAK_FLAME_SPARK[STREAK_FLAME_N_SPARK];",
         "extern const uint8_t STREAK_FLAME_ORDER[STREAK_FLAME_N_ORDER];",
         "extern const int8_t STREAK_FLAME_JITTER[STREAK_FLAME_N_ORDER];",
         "", "#ifdef __cplusplus", "}", "#endif", ""]
    with open(os.path.join(ASSETS, "include", "assets_streak_flame.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(h))


def heart_with(data, f):
    from PIL import Image
    hw, hh = data["heart"]["px"]
    cell = data["heart"]["cell"]
    im = Image.new("RGBA", (hw, hh), (0, 0, 0, 0))
    px = im.load()
    hc = tuple(int(data["heart"]["color"][i:i + 2], 16) for i in (1, 3, 5)) + (255,)
    for y in range(hh):
        for x in range(hw):
            if data["heart"]["grid"][y // cell][x // cell] == "1":
                px[x, y] = hc
    if f:
        x0 = data["anchor"]["center_x"] - (len(f[0]) - 1) // 2
        y0 = data["anchor"]["bottom_y"] - len(f) + 1
        for j, r in enumerate(f):
            for i, c in enumerate(r):
                col = data["palette"][c]
                if col and 0 <= x0 + i < hw and 0 <= y0 + j < hh:
                    px[x0 + i, y0 + j] = tuple(int(col[k:k + 2], 16) for k in (1, 3, 5)) + (255,)
    return im


def preview(data, path, scale):
    from PIL import Image, ImageDraw
    rows = [("S", data["sizes"]["S"]["frames"]), ("M", data["sizes"]["M"]["frames"]),
            ("L", data["sizes"]["L"]["frames"]), ("chispa", data["spark"]["frames"])]
    hw, hh = data["heart"]["px"]
    cw, ch = hw * scale + 16, hh * scale + 16
    lab = 90
    im = Image.new("RGB", (lab + cw * 5, ch * len(rows) + 10), (255, 253, 248))
    d = ImageDraw.Draw(im)
    for r, (name, frames) in enumerate(rows):
        d.text((10, r * ch + ch // 2 - 6), name, fill=(31, 42, 90))
        for c, f in enumerate([None] + frames if name != "chispa" else frames):
            h = heart_with(data, f).resize((hw * scale, hh * scale), Image.NEAREST)
            im.paste(h, (lab + c * cw + 8, r * ch + 8), h)
    im.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--png")
    ap.add_argument("--scale", type=int, default=6)
    a = ap.parse_args()
    data = json.load(open(DATA, encoding="utf-8"))
    check(data)
    emit(data)
    if a.png:
        preview(data, a.png, a.scale)
    print("streak_flame.c escrito")


if __name__ == "__main__":
    main()
