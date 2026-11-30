import sys, os, struct
from PIL import Image
def load(p):
    b = open(p, "rb").read()
    im = Image.new("RGB", (240, 320))
    px = im.load()
    for i in range(240 * 320):
        v = b[2 * i] | (b[2 * i + 1] << 8)
        r, g, bl = (v >> 11) & 31, (v >> 5) & 63, v & 31
        px[i % 240, i // 240] = ((r * 527 + 23) >> 6, (g * 259 + 33) >> 6, (bl * 527 + 23) >> 6)
    return im
if __name__ == "__main__":
    d = sys.argv[1]
    for n in sys.argv[2:]:
        load(os.path.join(d, n + ".rgb565")).resize((480, 640), Image.NEAREST).save(os.path.join(d, n + "_x2.png"))
