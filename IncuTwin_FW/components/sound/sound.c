#include "sound.h"

#include <stdatomic.h>

#include "app_events.h"
#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "quiet_hours.h"
#include "sdkconfig.h"
#include "settings.h"
#include "twin_types.h"

static const char *TAG = "sound";

typedef struct {
    uint16_t freq;   /* Hz, 0 = silencio */
    uint16_t dur_ms;
} note_t;

/* C4 262 · E4 330 · C5 523 · E5 659 · G5 784 · A5 880 · C6 1047 · E6 1319 · G6 1568 · C7 2093 */
static const note_t BOOT_MELODY[] = { {523, 70}, {659, 70}, {784, 70}, {1047, 180} };
static const note_t BABY_MELODY[] = { {784, 90}, {1047, 90}, {1319, 220} };
static const note_t PARENTS_MELODY[] = {
    {523, 80},  {659, 80},  {784, 80},  {1047, 80},
    {659, 80},  {784, 80},  {1047, 80}, {1319, 80},
    {784, 80},  {1047, 80}, {1319, 80}, {1568, 200},
    {0, 60},    {1568, 80}, {0, 40},    {2093, 400},
};
static const note_t TEST_MELODY[] = { {1047, 120} };
static const note_t CLICK_MELODY[] = { {1760, 25} }; /* A6, feedback tactil */
/* Fin de «Coge mi manita» (~1,6 s): sube, se mece y se posa en el Do. Notas de la escala de Do de las
 * demas melodias, ninguna por encima de C6 ni un pitido repetido: nada que recuerde a una alarma. */
static const note_t HAND_MELODY[] = {
    {659, 140}, {784, 140}, {1047, 220}, {0, 60},
    {880, 140}, {784, 140}, {659, 140},  {784, 180},
    {0, 60},    {1047, 420},
};

#define N(a) ((uint8_t)(sizeof(a) / sizeof((a)[0])))

#define HB_LUB_HZ    330
#define HB_LUB_MS    50
#define HB_GAP_MS    110
#define HB_DUB_HZ    262
#define HB_DUB_MS    40
#define HB_REST_MIN  50
#define HB_TAP_MS    10000 /* latido al tocar el icono del corazon */

/* La maquina de estados va en su propia tarea, no en un lv_timer de la de LVGL: alli una nota duraba
 * lo que tardara LVGL en volver a mirar (el tic de 25 ms salia de 30 a 100 ms segun lo que se
 * estuviera pintando). Con 5 ms y prioridad por encima de LVGL las duraciones son las de la tabla. */
#define TICK_MS        5
#define TASK_PRIO      5 /* LVGL va en la 4 */
#define TASK_STACK     2560

/* duty (10 bits) por nivel; a calibrar en hardware */
static const uint16_t VOLUME_DUTY[] = { 0, 8, 20, 512 };

/* peticiones desde otras tareas */
static atomic_int s_req = SOUND_NONE;
static atomic_bool s_click_req;  /* el tic va aparte: no pisa una melodia pedida a la vez */
static atomic_int s_hb_req = 0; /* 1 = abrir ventana de latido, 2 = cerrarla */
static atomic_uint s_bpm = 0;
static atomic_uint s_volume = 3;
static TaskHandle_t s_task;

/* estado de la tarea de sonido (solo ella toca el zumbador) */
static const note_t *s_seq;
static uint8_t s_seq_len, s_seq_idx;
static uint32_t s_note_end;
static uint32_t s_hb_until;   /* 0 = ventana cerrada */
static uint8_t s_hb_phase;
static uint32_t s_hb_next;
static bool s_hb_idle = true;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* Despierta la tarea (duerme mientras no suena nada) */
static void kick(void)
{
    if (s_task) xTaskNotifyGive(s_task);
}

/* ------------------------------------------------------------------ tonos */

static void tone(uint16_t freq)
{
    unsigned vol = atomic_load(&s_volume);
#if CONFIG_INCUTWIN_BUZZER_MUTE
    vol = 0; /* build de pruebas en silencio (spec sound) */
#endif
    if (freq == 0 || vol == 0) {
        board_buzzer_tone(0, 0);
        return;
    }
    board_buzzer_tone(freq, VOLUME_DUTY[vol > 3 ? 3 : vol]);
}

static void seq_start(const note_t *seq, uint8_t len, uint32_t now)
{
    if (atomic_load(&s_volume) == 0) return;
    s_seq = seq;
    s_seq_len = len;
    s_seq_idx = 0;
    s_note_end = now + seq[0].dur_ms;
    tone(seq[0].freq);
}

static void seq_stop(void)
{
    s_seq = NULL;
    tone(0);
}

static void play(sound_melody_t m, uint32_t now)
{
    switch (m) {
    case SOUND_BOOT:    seq_start(BOOT_MELODY, N(BOOT_MELODY), now); break;
    case SOUND_BABY:    seq_start(BABY_MELODY, N(BABY_MELODY), now); break;
    case SOUND_PARENTS: seq_start(PARENTS_MELODY, N(PARENTS_MELODY), now); break;
    case SOUND_TEST:    seq_start(TEST_MELODY, N(TEST_MELODY), now); break;
    case SOUND_HAND:    seq_start(HAND_MELODY, N(HAND_MELODY), now); break;
    case SOUND_CLICK:
        if (s_seq) break; /* no cortar una melodia por un tic */
        seq_start(CLICK_MELODY, N(CLICK_MELODY), now);
        break;
    default: break;
    }
}

static bool hb_active(uint32_t now)
{
    if (atomic_load(&s_volume) == 0 || atomic_load(&s_bpm) == 0) return false;
    return s_hb_until != 0 && (int32_t)(now - s_hb_until) < 0;
}

static void hb_step(uint32_t now)
{
    if ((int32_t)(now - s_hb_next) < 0) return;
    unsigned bpm = atomic_load(&s_bpm);
    uint32_t period = bpm ? 60000UL / bpm : 1000;
    switch (s_hb_phase) {
    case 0: tone(HB_LUB_HZ); s_hb_next = now + HB_LUB_MS; break;
    case 1: tone(0);         s_hb_next = now + HB_GAP_MS; break;
    case 2: tone(HB_DUB_HZ); s_hb_next = now + HB_DUB_MS; break;
    default: {
        tone(0);
        uint32_t used = HB_LUB_MS + HB_GAP_MS + HB_DUB_MS;
        s_hb_next = now + (period > used + HB_REST_MIN ? period - used : HB_REST_MIN);
        break;
    }
    }
    s_hb_phase = (s_hb_phase + 1) & 3;
}

/* ------------------------------------------------------------------- tick */

/* Devuelve true si algo suena o espera su turno (la tarea sigue cada TICK_MS); false = a dormir */
static bool sound_tick(uint32_t now)
{
    int req = atomic_exchange(&s_req, SOUND_NONE);
    bool click = atomic_exchange(&s_click_req, false);
    if (req == SOUND_NONE && click) req = SOUND_CLICK; /* una melodia pedida a la vez gana al tic */
    if (req != SOUND_NONE) {
        play((sound_melody_t)req, now);
        s_hb_idle = true;
        s_hb_phase = 0;
    }
    int hb = atomic_exchange(&s_hb_req, 0);
    if (hb == 1) {
        s_hb_until = now + HB_TAP_MS;
        if (s_hb_until == 0) s_hb_until = 1;
    } else if (hb == 2) {
        s_hb_until = 0;
    }
    if (atomic_load(&s_volume) == 0 && (s_seq || !s_hb_idle)) {
        seq_stop(); /* apagado: cortar lo que suene */
        s_hb_until = 0;
        s_hb_idle = true;
    }

    if (s_seq) { /* una melodia tiene prioridad sobre el latido */
        if ((int32_t)(now - s_note_end) < 0) return true;
        s_seq_idx++;
        if (s_seq_idx >= s_seq_len) {
            seq_stop();
            s_hb_idle = true; /* reanudar el latido desde un "lub" limpio */
            s_hb_phase = 0;
        } else {
            tone(s_seq[s_seq_idx].freq);
            s_note_end = now + s_seq[s_seq_idx].dur_ms;
            return true;
        }
    }

    if (hb_active(now)) {
        if (s_hb_idle) {
            s_hb_idle = false;
            s_hb_phase = 0;
            s_hb_next = now;
        }
        hb_step(now);
        return true;
    }
    if (!s_hb_idle) {
        s_hb_idle = true;
        s_hb_phase = 0;
        tone(0);
    }
    return false;
}

static void sound_task(void *arg)
{
    (void)arg;
    for (;;) {
        bool busy = sound_tick(now_ms());
        /* sonando: otra vuelta en TICK_MS (o antes si llega una peticion); en silencio, hasta la
         * siguiente peticion */
        ulTaskNotifyTake(pdTRUE, busy ? pdMS_TO_TICKS(TICK_MS) : portMAX_DELAY);
    }
}

/* Horario nocturno en el momento de la peticion (sin hora valida: no es de noche). */
static bool quiet_now(void)
{
    return quiet_hours_active(settings_local_hour(), settings_quiet_on(), settings_quiet_from(),
                              settings_quiet_to());
}

/* ----------------------------------------------------------------- events */

static void on_notice(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    const app_evt_notice_t *n = data;
    /* solo suenan el ingreso y el paso con sus papas; el latido solo al tocar el corazon */
    sound_melody_t m = SOUND_NONE;
    if (n->mask & TWIN_NOTICE_ADMISSION) {
        m = SOUND_BABY;
    } else if (n->mask & TWIN_NOTICE_PARENTS) {
        m = SOUND_PARENTS;
    }
    if (m == SOUND_NONE) return;
    ESP_LOGI(TAG, "aviso 0x%02lx -> melodia %d%s", (unsigned long)n->mask, (int)m,
             quiet_now() ? " (se silencia si es de noche)" : "");
    sound_request_auto(m);
}

static void on_state(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    const twin_snapshot_t *s = data;
    atomic_store(&s_bpm, s->show_baby ? s->inc.bpm : 0); /* el latido audible sigue al visible */
    kick(); /* una ventana de latido abierta con bpm 0 empieza a sonar en cuanto llega el pulso */
}

static void on_settings(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    const app_evt_settings_t *st = data;
    atomic_store(&s_volume, st->volume);
    kick(); /* a Apagado: cortar ya lo que suene */
}

/* -------------------------------------------------------------------- API */

void sound_init(void)
{
    atomic_store(&s_volume, settings_volume());
    board_buzzer_tone(0, 0);
    if (xTaskCreate(sound_task, "sound", TASK_STACK, NULL, TASK_PRIO, &s_task) != pdPASS) {
        s_task = NULL;
        ESP_LOGE(TAG, "sin tarea de sonido: sonido deshabilitado");
    }
    app_events_subscribe(TWIN_EVT_NOTICE, on_notice, NULL);
    app_events_subscribe(TWIN_EVT_STATE_CHANGED, on_state, NULL);
    app_events_subscribe(TWIN_EVT_SETTINGS_CHANGED, on_settings, NULL);
}

void sound_request(sound_melody_t m)
{
    if (m == SOUND_CLICK) atomic_store(&s_click_req, true);
    else atomic_store(&s_req, (int)m);
    kick();
}

void sound_request_auto(sound_melody_t m)
{
    if (quiet_now()) {
        ESP_LOGI(TAG, "melodia %d silenciada (horario nocturno)", (int)m);
        return;
    }
    sound_request(m);
}

void sound_heartbeat(bool on)
{
    atomic_store(&s_hb_req, on ? 1 : 2);
    kick();
}
