/* IncuTwin — notificaciones retro por el zumbador (spec sound).
 *
 * Melodias de onda cuadrada, latido "lub-dub" al ritmo del bebe y 4 niveles de
 * volumen (settings). La maquina de estados corre en su propia tarea (cada 5 ms
 * mientras suena algo, dormida si no), por encima de la de LVGL: las notas duran
 * lo que dice la tabla aunque la pantalla este ocupada pintando. Las peticiones
 * desde cualquier tarea se dejan de forma atomica y la despiertan.
 *
 * Escucha TWIN_EVT_NOTICE (ingreso -> "Bebe detectado";
 * pasa con sus papas -> fanfarria; el resto de avisos no suenan), TWIN_EVT_STATE_CHANGED (bpm visible) y
 * TWIN_EVT_SETTINGS_CHANGED (volumen).
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SOUND_NONE = 0,
    SOUND_BOOT,    /* C5 E5 G5 C6 */
    SOUND_BABY,    /* G5 C6 E6 + 3 s de latido */
    SOUND_PARENTS, /* fanfarria */
    SOUND_TEST,    /* C6 120 ms */
    SOUND_CLICK,   /* tic de 25 ms al pulsar un boton (no pisa una melodia pedida a la vez) */
    SOUND_HAND,    /* fin de «Coge mi manita»: E5 G5 C6 · A5 G5 E5 G5 · C6 (~1,6 s) */
} sound_melody_t;

/* Llamar tras board_init (el zumbador ya configurado). */
void sound_init(void);

/* Pide una melodia; segura desde cualquier tarea. Sustituye a la que suene. Para lo que el
 * usuario provoca tocando la pantalla (clic, tono de prueba, botones de la demo) y para el arranque al enchufar. */
void sound_request(sound_melody_t m);

/* Igual, pero para melodias que nadie ha pedido tocando (avisos, recordatorios, comandos
 * remotos): en horario nocturno se descartan. */
void sound_request_auto(sound_melody_t m);

/* Latido al ritmo real del bebe: on = suena 10 s (o hasta off); al tocar el icono del corazon.
 * Con bpm 0 o volumen Apagado no suena. */
void sound_heartbeat(bool on);

#ifdef __cplusplus
}
#endif
