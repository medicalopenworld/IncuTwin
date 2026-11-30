# hmi-manita — «Coge mi manita», su melodía, el clic y la barra como la app (firmware 2.1.0)

## Why

Pablo pidió el 30-nov-2026 los mismos cambios en la app y en la IncuTwin: el gesto se llama
«Coge mi manita», al terminarlo suena algo alegre, el clic de los botones no funcionaba bien y la
navegación se reparte como en la app (los corazones arriba en Inicio y la Tienda en el centro de la
barra). La IncuTwin hace lo mismo donde tiene la función.

## What Changes

- **«Coge mi manita»** en todos los textos que se ven (botón, burbuja de ayuda, sello «Primera
  mano», «Tu camino»); en inglés "Hold my little hand". En el botón (84 px útiles, Fredoka 14) sigue
  en dos líneas en los dos idiomas.
- **Melodía al terminar** (zumbador de la placa, GPIO 8): E5 G5 C6 · A5 G5 E5 G5 · C6, ~1,6 s, al
  completarse el gesto. Al volumen de Ajustes; la ha provocado el dedo, así que suena también de
  noche. `cmd/test_melody {"melody":"hand"}` la reproduce.
- **Clic**: suena al soltar una pulsación que cuenta como clic (o al cumplirse la pulsación larga),
  ya no al apoyar el dedo, así que deslizar una lista con el dedo sobre una tarjeta no suena. El
  sonido va en su propia tarea (cada 5 ms mientras suena algo), no en un temporizador de LVGL: el
  tic dura sus 25 ms aunque la pantalla esté pintando (antes salía de 30 a 100 ms). Un error de
  lectura del táctil a mitad de una pulsación ya no cuenta como soltar (clic doble).
- **Navegación**: contador de corazones arriba en el centro de Inicio que abre Corazones (nivel y
  «Tu camino», racha, sellos, pasaporte; vuelve con «‹»); la Tienda pasa a la pestaña del centro de
  la barra con un carrito de píxeles en vez del corazón; «Una IncuNest con tu nombre» va dentro de la
  Tienda, lo primero de la rejilla. Nada se quita; la IncuPray sigue apagada.
- **Versión** 2.1.0.

## Capabilities

### Modified Capabilities

- `twin-display`: contador de corazones en Inicio, Corazones sin la tienda, Tienda en la barra con el
  canje especial, nombre «Coge mi manita».
- `sound`: melodía «Coge mi manita» y clic al soltar con duración exacta.
- `device-commands`: `test_melody` acepta `hand`.

## Impact

- `components/ui` (ui.c, ui_nav.c, ui_home.c, ui_hearts.c, ui_shop.c, ui_toy.c, ui_i18n.c, ui_debug.c),
  `components/sound`, `components/board` (lectura del táctil), `components/commands`, consola `ir`.
- Telemetría `screen`: los nombres no cambian («shop», «hearts»).
- Sin cambios en el broker, ThingsBoard ni el guardado de recompensas.
