"""GIF de la llama de racha del contador (escenas `racha` de render.c), a tiempo real (40 ms por fotograma).
Uso: build-pc/render_def.exe build-pc/racha racha && python tools/pc_render/racha_gifs.py build-pc/racha <salida>"""
import glob, os, sys
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import topng
IN, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "mock.py"), encoding="utf-8").read()
sys.argv = [sys.argv[0], OUT, IN]
exec(src[:src.index("def save(")])  # FONT, FONT_B, device()


def frames(name):
    return [topng.load(p) for p in sorted(glob.glob(os.path.join(IN, name + "_*.rgb565")))]


def gif(ims, path, hold=0):
    pal = [i.convert("P", palette=Image.ADAPTIVE, colors=128) for i in ims]
    pal[0].save(path, save_all=True, append_images=pal[1:] + [pal[-1]] * hold, duration=40, loop=0, disposal=1)
    print(path, len(ims))


def full(name, title, path, hold=0):
    gif([device(f, title) for f in frames(name)], path, hold)


full("titila", "Llama M (8 días) titilando, a tiempo real", os.path.join(OUT, "device-1-titila.gif"))
BOX = (82, 2, 158, 34)
cols = [frames(f"tam{i}") for i in range(3)]
n = min(len(c) for c in cols)
labels = ["S · 4 días", "M · 8 días", "L · 15 días"]
out = []
for k in range(n):
    w = (BOX[2] - BOX[0]) * 4
    h = (BOX[3] - BOX[1]) * 4
    im = Image.new("RGB", (3 * w + 4 * 16, h + 70), "white")
    d = ImageDraw.Draw(im)
    for i in range(3):
        c = cols[i][k].crop(BOX).resize((w, h), Image.NEAREST)
        im.paste(c, (16 + i * (w + 16), 16))
        d.text((16 + i * (w + 16), h + 24), labels[i], fill=(31, 42, 90), font=FONT_B)
    d.text((16, h + 46), "Contador de Inicio a ×4 (vecino más próximo), render LVGL en el PC, 40 ms por fotograma",
           fill=(110, 110, 125), font=FONT)
    out.append(im)
gif(out, os.path.join(OUT, "device-2-tamanos.gif"))
full("salto", "Salto de 7 a 8 días: la llama crece y «+1 día»", os.path.join(OUT, "device-3-salto.gif"), hold=10)
full("enciende", "De 2 a 3 días: se enciende de una chispa, «¡En racha!»", os.path.join(OUT, "device-4-enciende.gif"), hold=10)
