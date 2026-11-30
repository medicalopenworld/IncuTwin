"""Enmarca los renders de LVGL (render.c) como la IncuTwin: pantalla 240x320 a x2 (vecino mas
proximo), marco del aparato y pie con lo que es."""
import glob, os, sys
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import topng
OUT = sys.argv[1]
A = sys.argv[2] if len(sys.argv) > 2 else "out"   # render por defecto
B = sys.argv[3] if len(sys.argv) > 3 else "outb"  # con CONFIG_INCUTWIN_HEAT_ICON_SUN=1
os.makedirs(OUT, exist_ok=True)
try:
    FONT = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 15)
    FONT_B = ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf", 17)
except Exception:
    FONT = FONT_B = ImageFont.load_default()
NOTE = "Render en el PC: LVGL 9.6 y el código real del firmware" + chr(10) + "2.1.0 (feat/manita), 240×320 a ×2"

def device(scr, title=None, caption=True):
    s = scr.resize((480, 640), Image.NEAREST)
    pad, top, bottom = 34, 34, 58
    W, H = 480 + 2 * pad, 640 + top + bottom
    im = Image.new("RGB", (W + 40, H + (84 if caption else 44)), (255, 255, 255))
    d = ImageDraw.Draw(im)
    x0, y0 = 20, 10
    d.rounded_rectangle((x0 + 6, y0 + 8, x0 + W + 6, y0 + H + 8), radius=42, fill=(210, 210, 216))
    d.rounded_rectangle((x0, y0, x0 + W, y0 + H), radius=42, fill=(43, 45, 56))
    d.rounded_rectangle((x0 + pad - 6, y0 + top - 6, x0 + pad + 486, y0 + top + 646), radius=8, fill=(18, 19, 24))
    im.paste(s, (x0 + pad, y0 + top))
    d.ellipse((x0 + W / 2 - 5, y0 + 13, x0 + W / 2 + 5, y0 + 23), fill=(70, 72, 84))  # USB arriba
    if caption:
        y = y0 + H + 14
        if title:
            d.text((x0, y), title, fill=(31, 42, 90), font=FONT_B)
            y += 22
        d.text((x0, y), NOTE, fill=(110, 110, 125), font=FONT)
    return im

def save(img, name):
    p = os.path.join(OUT, name)
    img.save(p)
    print(p)

L = lambda d, n: topng.load(os.path.join(d, n + ".rgb565"))
save(device(L(A, "home"), "1 · Inicio: «?» arriba a la derecha, bandera en la pantallita, calor (a) termómetro con ondas, llama de racha"), "device-1-inicio-calor-a.png")
save(device(L(B, "home"), "2 · Inicio con el calor (b): solecito"), "device-2-inicio-calor-b.png")
save(device(L(A, "hearts"), "3 · Corazones: racha de 4 días con la llama y «¡En racha!»"), "device-3-corazones-racha.png")
save(device(L(A, "hearts_2dias"), "3b · Corazones con 2 días: la explicación de los 3 días (sin llama)"), "device-3b-corazones-2-dias.png")
save(device(L(A, "home_2dias"), "3c · Inicio con 2 días: contador sin llama"), "device-3c-inicio-2-dias.png")
save(device(L(A, "shop"), "4 · Tienda en la pestaña del centro (carrito) con «Una IncuNest con tu nombre»"), "device-4-tienda.png")
save(device(L(A, "home_en"), "7 · Inicio en inglés"), "device-7-inicio-en.png")
save(device(L(A, "hearts_en"), "8 · Corazones en inglés"), "device-8-corazones-en.png")

KEYS = [120, 300, 520, 820, 1150, 1800]
for kind, n, title in (("sello", 5, "5 · Sello nuevo («Una semana», +5): fotogramas clave"),
                       ("pasaporte_pais", 6, "6 · País nuevo en el pasaporte (Ghana, +3): fotogramas clave")):
    frames = [device(L(A, f"fx_{kind.split('_')[-1]}_{k:04d}"), f"{k} ms", caption=False) for k in KEYS]
    fw, fh = frames[0].size
    for i, f in enumerate(frames):
        ImageDraw.Draw(f).text((24, fh - 28), f"{KEYS[i]} ms", fill=(31, 42, 90), font=FONT_B)
    strip = Image.new("RGB", (fw * 3, fh * 2 + 70), (255, 255, 255))
    for i, f in enumerate(frames):
        strip.paste(f, ((i % 3) * fw, (i // 3) * fh))
    d = ImageDraw.Draw(strip)
    d.text((20, fh * 2 + 10), title, fill=(31, 42, 90), font=FONT_B)
    d.text((20, fh * 2 + 36), NOTE.replace(chr(10), " ") + " · +N solo se enseña: rewards aún no lo suma", fill=(110, 110, 125), font=FONT)
    save(strip, f"device-{n}-{kind.split('_')[0]}.png")
    gif = sorted(glob.glob(os.path.join(A, f"gif_{kind.split('_')[-1]}_*.rgb565")))
    gframes = [device(topng.load(g), None, caption=False).resize((330, 425), Image.LANCZOS).convert("P", palette=Image.ADAPTIVE)
               for g in gif]
    gframes[0].save(os.path.join(OUT, f"device-{n}-{kind.split('_')[0]}.gif"), save_all=True, append_images=gframes[1:] + [gframes[-1]] * 12,
                    duration=40, loop=0)
    print(f"device-{n}-{kind}.gif", len(gframes))
