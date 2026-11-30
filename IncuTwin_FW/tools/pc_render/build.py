#!/usr/bin/env python3
"""Render en el PC de la UI real de la IncuTwin (sin placa): LVGL 9.6 con la configuracion del firmware
(build/config/sdkconfig.h) y los .c de components/ui, assets y la logica pura, con stubs para lo demas.

  python tools/pc_render/build.py [-DOPCION=1 ...]                         # compila (gcc de MSYS2/MinGW)
  build-pc/render_<variante>.exe build-pc/out_<variante>                  # escribe cada escena en .rgb565
  python tools/pc_render/mock.py <carpeta de PNG> [out]                    # PNG a x2 con el marco del aparato

Antes: `idf.py build` (para build/config/sdkconfig.h y managed_components). Las escenas estan en render.c.
"""
import glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/")
FW = os.path.dirname(os.path.dirname(HERE))
EXTRA = sys.argv[1:]
LV = FW + "/managed_components/lvgl__lvgl"
C = FW + "/components"
OBJ = FW + "/build-pc"
CFG = FW + "/build/config"
BASE = ["-std=gnu11", "-O1", "-g0", '-DLV_CONF_KCONFIG_EXTERNAL_INCLUDE="sdkconfig.h"', "-DLV_CONF_SKIP",
        "-D_POSIX_THREAD_SAFE_FUNCTIONS", "-I" + HERE + "/shim", "-I" + CFG, "-I" + LV, "-I" + LV + "/src",
        "-I" + FW + "/managed_components"]


def compile_all(srcs, od, flags):
    os.makedirs(od, exist_ok=True)

    def cc(src):
        src = src.replace("\\", "/")
        obj = od + "/" + os.path.basename(os.path.dirname(src)) + "__" + os.path.basename(src) + ".o"
        if os.path.exists(obj) and os.path.getmtime(obj) > os.path.getmtime(src) and "lvgl" in od:
            return obj, ""
        r = subprocess.run(["gcc", "-c", src, "-o", obj] + flags, capture_output=True, text=True)
        return obj, (src + chr(10) + r.stderr) if r.returncode else ""
    with ThreadPoolExecutor(16) as ex:
        res = list(ex.map(cc, srcs))
    bad = [e for _, e in res if e]
    for e in bad[:6]:
        print(e[:2500])
    if bad:
        sys.exit(1)
    return [o for o, _ in res]


# LVGL (una vez)
lib = OBJ + "/liblvgl.a"
lv_srcs = [os.path.join(r, f) for r, _, fs in os.walk(LV + "/src") for f in fs if f.endswith(".c")]
lv_objs = compile_all(lv_srcs, OBJ + "/lvgl", BASE + ["-w"])
if not os.path.exists(lib):
    open(OBJ + "/lvgl.rsp", "w").write(chr(10).join(lv_objs))
    subprocess.run(["ar", "rcs", lib, "@" + OBJ + "/lvgl.rsp"], check=True)

# UI real y logica pura
UI = ["ui_home", "ui_hearts", "ui_shop", "ui_nav", "ui_toy", "ui_i18n", "ui_rewards", "ui_reward_fx", "ui_streak_flame", "baby_widget",
      "ui_pages", "ui_streak_fx", "ui_nowifi", "ui_rel_time"]
srcs = [C + "/ui/" + u + ".c" for u in UI]
srcs += glob.glob(C + "/assets/*.c") + glob.glob(C + "/assets/fonts/*.c")
srcs += [C + "/world_map/world_map.c", C + "/world_map/map_land.c", C + "/hand_hold/hand_hold.c",
         C + "/accompany/acc_logic.c", C + "/baby_name/name_logic.c", C + "/rewards/rewards_logic.c",
         C + "/twin_model/twin_logic.c", C + "/twin_model/twin_geo.c", C + "/affection/affection.c",
         HERE + "/stubs.c", HERE + "/render.c"]
inc = ["-I" + C + "/ui"] + ["-I" + d.replace("\\", "/") for d in glob.glob(C + "/*/include")]
flags = BASE + ["-Wall", "-Wno-unused-function", "-Wno-unused-variable", "-Wno-deprecated-declarations",
                "-Wno-unused-but-set-variable", "-Wno-missing-braces", "-DHOST_RENDER", "-DHOST_LANG=0"] + EXTRA + inc
tag = "_".join(e.lstrip("-D").replace("=", "") for e in EXTRA) or "def"
objs = compile_all(srcs, OBJ + "/ui_" + tag, flags)
exe = OBJ + "/render_" + tag + ".exe"
r = subprocess.run(["gcc", "-o", exe] + objs + [lib, "-lm"], capture_output=True, text=True)
print(r.stderr[:4000] or exe)
sys.exit(r.returncode)
