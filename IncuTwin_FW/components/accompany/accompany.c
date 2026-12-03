#include "accompany.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "acc_logic.h"
#include "app_events.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "identity.h"
#include "net_wifi.h"
#include "settings.h"
#include "sound.h"
#include "storage.h"
#include "telemetry.h"
#include "twin_logic.h"
#include "twin_model.h"

static const char *TAG = "acc";

#define PICK_WAIT_S    5 /* tras conectar: dejar llegar todos los retenidos antes de elegir */
#define KEY_MODE       "acc_mode"
#define KEY_STATE      "state"
#define KEY_ENDING     "ending_at" /* hora real (unix, s) en que empezo el fin de estancia actual */
#define KEY_SHOWCASE   "showcase"  /* 1 = unidad de muestra (acc_t.showcase) */

typedef struct {
    uint16_t len;
    char json[APP_EVT_PAYLOAD_MAX + 1];
} stored_t;

static SemaphoreHandle_t s_mutex;
static bool s_enabled;
static bool s_started;
static bool s_showcase; /* unidad de muestra: se vuelve a poner en s_acc tras cada init/restore */
static acc_t s_acc;
static stored_t *s_store; /* ACC_MAX_INC entradas en PSRAM, mismo indice que s_acc.seen */

#define LOCK()   xSemaphoreTake(s_mutex, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(s_mutex)

static uint32_t now_s(void) { return (uint32_t)(esp_timer_get_time() / 1000000); }

/* Dias desde 1970-01-01 de una fecha civil (algoritmo de H. Hinnant). */
static int32_t days_from_civil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

static int32_t local_day_of(time_t t, int *hour)
{
    struct tm tm;
    localtime_r(&t, &tm);
    if (hour) *hour = tm.tm_hour;
    return days_from_civil(tm.tm_year + 1900, (unsigned)tm.tm_mon + 1, (unsigned)tm.tm_mday);
}

/* Dia y hora locales (España); ACC_NO_DAY / -1 sin hora SNTP. */
static void local_now(int32_t *day, int *hour)
{
    *day = ACC_NO_DAY;
    *hour = -1;
    if (!net_wifi_time_valid()) return;
    *day = local_day_of(time(NULL), hour);
}

/* "Coge mi mano" hecho sin hora SNTP: se apunta en su dia en cuanto llega la hora */
static bool s_gesture_pending, s_super_pending;
static uint32_t s_gesture_at; /* now_s() del gesto */

/* Fin de estancia frente a reinicios: su comienzo en hora real va en KEY_ENDING (aparte del blob,
 * que no cambia de forma). Sin esto cada reinicio volvia a contar las 2 h desde cero. */
static bool s_ending_stored;   /* hay KEY_ENDING en NVS */
static uint32_t s_ending_mark; /* ending_since del fin de estancia guardado */
static uint32_t s_resume_at;   /* KEY_ENDING leido al arrancar, aun por aplicar (0 = nada) */

/* ------------------------------------------------------------- con el mutex */

static void save_locked(void)
{
    if (!storage_set_blob(STORAGE_NS_ACC, KEY_STATE, &s_acc.p, sizeof(s_acc.p))) {
        ESP_LOGW(TAG, "no se pudo guardar el historial");
    }
}

static void publish_ui_locked(void)
{
    if (!s_enabled) {
        twin_model_set_acc(TWIN_ACC_OFF, false, 0, 0, 0);
        return;
    }
    int32_t day;
    int hour;
    local_now(&day, &hour);
    twin_model_set_acc(acc_phase(&s_acc), acc_remind_active(&s_acc, day, hour), acc_week_mask(&s_acc, day),
                       acc_super_mask(&s_acc, day), acc_rest_mask(&s_acc, day));
}

/* La IncuNest actual ha cambiado: el gemelo pasa a ella con su ultimo estado guardado. */
static void apply_current_locked(void)
{
    const char *cur = acc_current(&s_acc);
    ESP_LOGI(TAG, "acompañando a %s", cur[0] ? cur : "(ninguna: buscando)");
    twin_model_set_pairing(cur);
    app_evt_pairing_t ev = { 0 };
    strncpy(ev.incubator_id, cur, TWIN_INCUBATOR_ID_LEN - 1);
    app_events_post(TWIN_EVT_PAIRING_CHANGED, &ev, sizeof(ev)); /* status; mqtt_link lo ignora */
    if (!cur[0] || !s_store) return;
    int i = acc_seen_index(&s_acc, cur);
    if (i >= 0 && s_store[i].len) twin_model_ingest(s_store[i].json, s_store[i].len);
}

/* id de IncuNest apto para ir en un JSON sin escapar ([A-Za-z0-9._-]); si no, el campo va vacio */
static const char *tel_id(const char *id, char *out, size_t n)
{
    size_t i = 0;
    for (; id[i]; i++) {
        char c = id[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
                  c == '_' || c == '-';
        if (!ok || i + 1 >= n) {
            out[0] = '\0';
            return out;
        }
        out[i] = c;
    }
    out[i] = '\0';
    return out;
}

/* Ultimo estado de `acc` registrado (o el guardado al arrancar, que no se registra) */
static int s_last_phase = -1;
static char s_last_cur[TWIN_INCUBATOR_ID_LEN];

static void tel_acc_remember(int ph, const char *cur)
{
    s_last_phase = ph;
    strncpy(s_last_cur, cur, sizeof s_last_cur - 1);
    s_last_cur[sizeof s_last_cur - 1] = '\0';
}

/* Telemetria `acc`: una vez por cambio real de fase o de IncuNest actual (PHASE/SWITCH tambien
 * saltan por cambios de lo que se presenta, sin cambio de fase). El estado con el que se arranca
 * no es un cambio: accompany_init lo anota sin registrarlo. */
static void tel_acc_locked(uint32_t r)
{
    static const char *const names[] = { "off", "searching", "waiting", "with", "ending", "farewell" };
    if (!(r & (ACC_R_PHASE | ACC_R_SWITCH))) return;
    if (twin_model_demo_active()) return; /* en la demo no se anota ni se actualiza lo ultimo visto */
    int ph = (int)acc_phase(&s_acc);
    const char *cur = acc_current(&s_acc);
    if (ph == s_last_phase && strcmp(cur, s_last_cur) == 0) return;
    char a[TWIN_INCUBATOR_ID_LEN + 1], b[TWIN_INCUBATOR_ID_LEN + 1];
    char d[128];
    snprintf(d, sizeof d, "{\"phase\":\"%s\",\"inc\":\"%s\",\"prev_inc\":\"%s\"}",
             ph >= 0 && ph < 6 ? names[ph] : "off", tel_id(cur, a, sizeof a), tel_id(s_last_cur, b, sizeof b));
    telemetry_log("acc", d);
    tel_acc_remember(ph, cur);
}

static void handle_locked(uint32_t r)
{
    tel_acc_locked(r);
    if (r & ACC_R_SWITCH) apply_current_locked();
    if (r & ACC_R_SAVE) save_locked();
    if (r & ACC_R_REMIND) {
        ESP_LOGI(TAG, "recordatorio: hoy aun no le has dado la mano");
        sound_request_auto(SOUND_BABY); /* en horario de silencio no suena */
    }
    if (r & (ACC_R_PHASE | ACC_R_SWITCH | ACC_R_REMIND)) {
        ESP_LOGI(TAG, "fase %d, actual '%s'", acc_phase(&s_acc), acc_current(&s_acc));
    }
    publish_ui_locked();
}

/* El fin de estancia de antes de reiniciar sigue contando desde que empezo, no desde el arranque.
 * Espera a la hora SNTP y a los retenidos (si el bebe ha vuelto, se descarta). */
static void ending_resume_locked(void)
{
    if (!s_resume_at) return;
    bool wall_ok = net_wifi_time_valid();
    if (!wall_ok && acc_phase(&s_acc) == TWIN_ACC_ENDING) return;
    time_t w = time(NULL);
    uint32_t elapsed = wall_ok && w > (time_t)s_resume_at ? (uint32_t)(w - (time_t)s_resume_at) : 0;
    if (!acc_ending_resume(&s_acc, now_s(), elapsed)) return;
    s_resume_at = 0;
    if (acc_phase(&s_acc) == TWIN_ACC_ENDING) {
        s_ending_mark = s_acc.ending_since; /* lo guardado sigue valiendo */
        ESP_LOGI(TAG, "fin de estancia de antes de reiniciar: lleva %lu s",
                 (unsigned long)acc_ending_elapsed(&s_acc, now_s()));
    }
}

/* Guarda la hora real en que empieza cada fin de estancia y la borra al salir de el. */
static void ending_save_locked(void)
{
    bool ending = acc_phase(&s_acc) == TWIN_ACC_ENDING;
    if (!ending) {
        if (s_ending_stored && storage_erase_key(STORAGE_NS_ACC, KEY_ENDING)) s_ending_stored = false;
        return;
    }
    if (s_resume_at || !net_wifi_time_valid()) return; /* no pisar el de antes de reiniciar */
    if (s_ending_stored && s_ending_mark == s_acc.ending_since) return;
    uint32_t at = (uint32_t)(time(NULL) - (time_t)acc_ending_elapsed(&s_acc, now_s()));
    if (storage_set_u32(STORAGE_NS_ACC, KEY_ENDING, at)) {
        s_ending_stored = true;
        s_ending_mark = s_acc.ending_since;
    } else {
        ESP_LOGW(TAG, "no se pudo guardar el comienzo del fin de estancia");
    }
}

/* ------------------------------------------------------------------ eventos */

static void on_mqtt(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    if (!((const app_evt_mqtt_t *)data)->connected) return;
    LOCK();
    acc_hold_pick(&s_acc, now_s() + PICK_WAIT_S);
    UNLOCK();
}

static void on_input(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    if (!s_enabled) return;
    app_evt_acc_input_t in = *(const app_evt_acc_input_t *)data;
    int32_t day;
    int hour;
    local_now(&day, &hour);
    LOCK();
    uint32_t r = 0;
    if (in == APP_ACC_GESTURE) {
        r = acc_gesture(&s_acc, day);
        if (r && day == ACC_NO_DAY) {
            s_gesture_pending = true;
            s_gesture_at = now_s();
            ESP_LOGI(TAG, "gesto completado sin hora: se apuntara al llegar la hora");
        } else if (r) {
            ESP_LOGI(TAG, "gesto completado: hoy cuenta como dia acompañado");
        }
    } else if (in == APP_ACC_SUPER) {
        r = acc_super(&s_acc, day);
        if (r && day == ACC_NO_DAY) {
            s_gesture_pending = s_super_pending = true;
            s_gesture_at = now_s();
        }
        if (r) ESP_LOGI(TAG, "3 minutos de mano: super corazon%s", day == ACC_NO_DAY ? " (al llegar la hora)" : "");
    } else if (in == APP_ACC_TOUCH) {
        r = acc_touch(&s_acc, now_s());
    }
    handle_locked(r);
    UNLOCK();
}

/* -------------------------------------------------------------------- API */

void accompany_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    uint8_t mode = 0;
    s_enabled = storage_get_u8(STORAGE_NS_MQTT, KEY_MODE, &mode) && mode == 1;
    uint32_t seed = acc_hash(identity_mqtt_user());
    acc_persist_t p;
    if (storage_get_blob(STORAGE_NS_ACC, KEY_STATE, &p, sizeof(p))) {
        acc_restore(&s_acc, &p, seed, now_s());
    } else {
        acc_init(&s_acc, seed);
    }
    uint8_t sc = 0;
    s_showcase = storage_get_u8(STORAGE_NS_ACC, KEY_SHOWCASE, &sc) && sc == 1;
    acc_set_showcase(&s_acc, s_showcase);
    uint32_t ending_at = 0;
    s_ending_stored = storage_get_u32(STORAGE_NS_ACC, KEY_ENDING, &ending_at);
    if (s_ending_stored && acc_phase(&s_acc) == TWIN_ACC_ENDING) s_resume_at = ending_at;
    /* no elegir hasta conectar con el broker (on_mqtt pone la espera de verdad); el reloj se
     * compara con desbordamiento, asi que "nunca" es media vuelta por delante, no 0xFFFFFFFF */
    acc_hold_pick(&s_acc, now_s() + 0x70000000u);
    tel_acc_remember((int)acc_phase(&s_acc), acc_current(&s_acc)); /* sin evento al arrancar */
    s_store = heap_caps_calloc(ACC_MAX_INC, sizeof(stored_t), MALLOC_CAP_SPIRAM);
    if (!s_store) ESP_LOGE(TAG, "sin PSRAM para los estados de las IncuNest");
    ESP_LOGI(TAG, "modo acompañar %s%s (fase %d, actual '%s', %u IncuNest en el historial)",
             s_enabled ? "ENCENDIDO" : "apagado", s_showcase ? " (unidad de muestra)" : "",
             acc_phase(&s_acc), acc_current(&s_acc), (unsigned)s_acc.p.n_hist);
}

void accompany_start(void)
{
    app_events_subscribe(TWIN_EVT_MQTT, on_mqtt, NULL);
    app_events_subscribe(TWIN_EVT_ACC_INPUT, on_input, NULL);
    LOCK();
    s_started = true;
    if (s_enabled) publish_ui_locked(); /* el gemelo ya arranco con la actual; el estado llegara
                                         * con los retenidos */
    UNLOCK();
}

bool accompany_enabled(void) { return s_enabled; }

void accompany_current(char out[TWIN_INCUBATOR_ID_LEN])
{
    LOCK();
    strncpy(out, acc_current(&s_acc), TWIN_INCUBATOR_ID_LEN - 1);
    out[TWIN_INCUBATOR_ID_LEN - 1] = '\0';
    UNLOCK();
}

void accompany_set_enabled(bool on)
{
    LOCK();
    if (on == s_enabled) {
        UNLOCK();
        return;
    }
    s_enabled = on;
    if (on) {
        storage_set_u8(STORAGE_NS_MQTT, KEY_MODE, 1);
        /* empieza buscando, con el historial de antes */
        acc_persist_t p = s_acc.p;
        p.cur[0] = '\0';
        p.phase = TWIN_ACC_SEARCHING;
        p.engaged = 0;
        acc_restore(&s_acc, &p, s_acc.seed, now_s());
        acc_set_showcase(&s_acc, s_showcase);
        acc_hold_pick(&s_acc, now_s() + PICK_WAIT_S);
        save_locked();
        twin_model_set_pairing("");
        ESP_LOGI(TAG, "modo acompañar encendido");
    } else {
        storage_erase_key(STORAGE_NS_MQTT, KEY_MODE);
        s_acc.n_seen = 0;
        ESP_LOGI(TAG, "modo acompañar apagado");
    }
    publish_ui_locked();
    UNLOCK();
}

bool accompany_showcase(void) { return s_showcase; }

void accompany_set_showcase(bool on)
{
    LOCK();
    bool ok = on ? storage_set_u8(STORAGE_NS_ACC, KEY_SHOWCASE, 1) : storage_erase_key(STORAGE_NS_ACC, KEY_SHOWCASE);
    if (!ok) ESP_LOGW(TAG, "no se pudo guardar el modo muestra");
    s_showcase = on;
    acc_set_showcase(&s_acc, on);
    ESP_LOGI(TAG, "unidad de muestra %s", on ? "ENCENDIDA: siempre con un bebe" : "apagada");
    UNLOCK();
}

void accompany_ingest(const char *json, size_t len)
{
    if (!s_enabled || !s_started) return;
    twin_msg_t m;
    twin_parse_result_t pr = twin_parse(json, len, "", &m);
    if (pr != TWIN_PARSE_OK) {
        ESP_LOGW(TAG, "estado descartado: %s", twin_parse_result_str(pr));
        return;
    }
    if (!acc_country_ok(m.has_country ? m.country : "")) {
        /* España (muestra/fabrica) o sin pais: nunca se muestra; ni se guarda ni va al gemelo */
        LOCK();
        uint32_t r = acc_exclude(&s_acc, m.incubator_id, now_s());
        if (r & ACC_R_SWITCH) {
            ESP_LOGI(TAG, "%s excluida (pais '%s'): se busca otro bebe", m.incubator_id,
                     m.has_country ? m.country : "");
        }
        handle_locked(r);
        UNLOCK();
        return;
    }
    bool present = m.state == TWIN_MSG_STATE_BABY &&
                   (!m.has_baby || m.baby == TWIN_BABY_IN || m.baby == TWIN_BABY_PARENTS);
    bool home = m.has_baby && m.baby == TWIN_BABY_HOME;
    LOCK();
    uint32_t r = acc_seen_update(&s_acc, m.incubator_id, present, home, now_s());
    int i = acc_seen_index(&s_acc, m.incubator_id);
    if (i >= 0 && s_store && len <= APP_EVT_PAYLOAD_MAX) {
        memcpy(s_store[i].json, json, len);
        s_store[i].json[len] = '\0';
        s_store[i].len = (uint16_t)len;
    }
    if (!(r & ACC_R_SWITCH) && (r & ACC_R_FORWARD)) twin_model_ingest(json, len);
    handle_locked(r); /* con SWITCH aplica el guardado, que es este si es la nueva actual */
    UNLOCK();
}

void accompany_tick_1s(void)
{
    if (!s_enabled || !s_started) return;
    int32_t day;
    int hour;
    local_now(&day, &hour);
    twin_snapshot_t s = twin_model_get();
    bool shown = !s.demo && (s.show_baby || s.parents_view);
    LOCK();
    uint32_t r = 0;
    if (s_gesture_pending && day != ACC_NO_DAY) {
        s_gesture_pending = false;
        int32_t gday = local_day_of(time(NULL) - (time_t)(now_s() - s_gesture_at), NULL);
        r = s_super_pending ? acc_super(&s_acc, gday) : acc_gesture(&s_acc, gday);
        s_super_pending = false;
        ESP_LOGI(TAG, "hora disponible: el gesto pendiente cuenta para el dia %ld%s", (long)gday,
                 r ? "" : " (ya sin bebe: no)");
    }
    ending_resume_locked();
    handle_locked(r | acc_tick(&s_acc, now_s(), day, hour, shown));
    ending_save_locked();
    UNLOCK();
}
