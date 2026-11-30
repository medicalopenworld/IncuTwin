# hmi-manita — Tareas

Verificación: `idf.py build` del producto y de `test_apps`; la lógica tocada (`cmd_parse_melody`)
también en el PC con gcc. Sin IncuTwin enchufada por USB el 30-nov: lo de pantalla y sonido queda
por probar en la del banco (COM12).

## 1. Textos

- [x] 1.1 «Coge mi manita» / "Hold my little hand" en `ui_i18n.c` (4 textos), menú de Kconfig y consola
- [x] 1.2 Medir el botón con las fuentes generadas: «Coge mi» 50 px / «manita» 44 px; «Hold my» 51 px /
      «little hand» 66 px, en 84 px útiles: dos líneas, cabe

## 2. Sonido

- [x] 2.1 `SOUND_HAND` (E5 G5 C6 · A5 G5 E5 G5 · C6) al pasar el gesto a completado
- [x] 2.2 `test_melody` acepta `hand` (parser + test Unity)
- [x] 2.3 Tarea de sonido propia (5 ms, prioridad 5) en vez del `lv_timer` de 15 ms
- [x] 2.4 Clic en `SHORT_CLICKED` y `LONG_PRESSED` del indev en vez de `PRESSED`; el tic no pisa una
      melodía pedida a la vez
- [x] 2.5 Táctil: un error I2C repite la última lectura buena en vez de soltar
- [ ] 2.6 En COM12: oír la melodía al completar el gesto (Bajo, Medio, Alto y Apagado), el tic igual
      de corto pasando de pestaña, sin tic al deslizar la Tienda o Corazones

## 3. Navegación

- [x] 3.1 Contador de corazones arriba en el centro de Inicio (oculto en la despedida y el final del
      gesto); el nombre del país solo si cabe a su lado
- [x] 3.2 Corazones fuera de la barra: se abre desde el contador, la franja de un sello y la consola
      (`ir corazones`, `ir camino`); «‹» vuelve a Inicio
- [x] 3.3 Tienda como pestaña del centro con carrito de píxeles; «‹» solo en Probar; suelta los bebés
      de las tarjetas al salir
- [x] 3.4 «Una IncuNest con tu nombre» lo primero de la rejilla de la Tienda
- [ ] 3.5 Capturas en COM12 (`tools/screenshot.py`): Inicio con el contador (país corto y largo),
      Corazones, Tienda con el canje especial, barra con el carrito

## 4. Segunda ronda (30-nov, borradores para Pablo)

- [x] 4.1 «?» arriba a la derecha y bandera en la esquina de la pantallita
- [x] 4.2 Icono de calor: el termómetro de la app (Pablo, 30-nov), generado de su diseño; fuera el solecito
- [x] 4.3 Llama de racha (Inicio y tarjeta), sin tocar `rewards`
- [x] 4.4 Celebración de sello o país nuevo (`ui_reward_fx.c`, consola `fx`)
- [x] 4.5 Render en el PC con LVGL y el código real (`tools/pc_render`): capturas de Inicio (a y b),
      Corazones, Tienda, ES y EN, y fotogramas y GIF de las celebraciones
- [x] 4.6 Llama del contador en racha: quieta, a la derecha del número (Pablo, 30-nov; fuera la llama
      dentro del corazón y su animación); fotograma único en `streak_flame.json`, igual que la app
- [x] 4.6b Fuera el texto del doble (Pablo, 30-nov: la racha no dobla nada)
- [x] 4.6c Corazones por sello (+2), «Se fue a casa» (+5) y país nuevo (+1), sumados en `rewards` (Pablo, 30-nov)
- [ ] 4.7 Probar en COM12: celebración tras el agradecimiento, fluidez en el ESP32-S3

## 5. Versión

- [x] 5.1 `version.txt` 2.1.0
