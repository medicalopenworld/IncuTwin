/* Llama de racha animada dentro del corazon del contador de Inicio (fotogramas en
 * tools/data/streak_flame.json, los mismos que la app).
 *   tamaño: S 3-6 dias, M 7-13, L 14+; con menos de 3, el corazon solo
 *   parpadeo: 4 fotogramas en un orden y con tiempos algo irregulares, 140 ms (300 de noche, el horario de
 *             silencio del zumbador); el lv_timer solo corre con Inicio a la vista, la pantalla encendida y
 *             la llama puesta
 *   salto:    al subir la racha (el primer «Coge mi manita» del dia), la llama crece a x1,4 en 200 ms y vuelve
 *             en 300, y «+1 dia» sube desde el contador y se desvanece (1,2 s). Al llegar a 3, se enciende de
 *             una chispa y dice «¡En racha!». Sale con Inicio en reposo (ui.c), antes que la celebracion de
 *             sellos y paises.
 * Solo se pinta: los dias los da rewards (ui_streak_run) y aqui no se cambia nada de las recompensas. */
#include <stdlib.h>

#include "assets.h"
#include "assets_streak_flame.h"
#include "board.h"
#include "esp_log.h"
#include "quiet_hours.h"
#include "settings.h"
#include "ui_internal.h"
#include "ui_toy.h"

static const char *TAG = "llama";

static lv_obj_t *s_scr, *s_pill, *s_flame;
static lv_timer_t *s_timer;
static int s_size = -1;        /* 0 S, 1 M, 2 L; -1 sin llama */
static uint16_t s_days;        /* dias que se enseñan */
static uint8_t s_ord;          /* posicion en STREAK_FLAME_ORDER */
static bool s_running;
static bool s_pending;         /* hay un salto por enseñar */
static uint16_t s_from, s_to;
static uint32_t s_busy_until;  /* lv_tick hasta el que el salto esta en pantalla (0 = no) */
static lv_obj_t *s_text;
static lv_timer_t *s_spark_timer;
static uint8_t s_spark_i;

static int size_of(uint16_t days)
{
    int s = -1;
    for (int i = 0; i < STREAK_FLAME_N_SIZES; i++) {
        if (days >= STREAK_FLAME_SIZES[i].min_days) s = i;
    }
    return s;
}

static bool night(void)
{
    return quiet_hours_active(settings_local_hour(), settings_quiet_on(), settings_quiet_from(), settings_quiet_to());
}

static void show_frame(int size, int frame)
{
    const lv_image_dsc_t *d = toy_flame_layer_dsc(size, frame);
    if (d && lv_image_get_src(s_flame) != d) lv_image_set_src(s_flame, d);
}

/* Parpadeo: el siguiente fotograma del orden, con su tiempo un poco distinto cada vez */
static void tick_cb(lv_timer_t *t)
{
    if (s_size < 0 || s_spark_timer) return;
    s_ord = (uint8_t)((s_ord + 1) % STREAK_FLAME_N_ORDER);
    show_frame(s_size, STREAK_FLAME_ORDER[s_ord] % STREAK_FLAME_SIZES[s_size].n);
    bool n = night();
    int32_t ms = (n ? STREAK_FLAME_NIGHT_MS : STREAK_FLAME_FRAME_MS) + STREAK_FLAME_JITTER[s_ord] * (n ? 2 : 1);
    lv_timer_set_period(t, (uint32_t)(ms < 60 ? 60 : ms));
}

static void apply_size(void)
{
    int sz = size_of(s_days);
    if (sz == s_size) return;
    s_size = sz;
    lv_obj_set_hidden(s_flame, sz < 0);
    if (sz >= 0) show_frame(sz, 0);
    ESP_LOGI(TAG, "%u dias: %s", (unsigned)s_days, sz < 0 ? "sin llama" : sz == 0 ? "S" : sz == 1 ? "M" : "L");
}

void ui_streak_flame_init(lv_obj_t *scr, lv_obj_t *pill, lv_obj_t *heart)
{
    s_scr = scr;
    s_pill = pill;
    /* la llama es una capa hija del corazon (18x16): crece desde su base sin mover el numero */
    lv_obj_add_flag(pill, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_add_flag(heart, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    s_flame = lv_image_create(heart);
    lv_image_set_antialias(s_flame, false);
    lv_obj_set_clickable(s_flame, false);
    lv_obj_set_pos(s_flame, 0, 0);
    lv_obj_set_size(s_flame, 18, 16);
    lv_image_set_pivot(s_flame, STREAK_FLAME_CENTER_X, STREAK_FLAME_BOTTOM_Y);
    lv_obj_set_hidden(s_flame, true);
    s_timer = lv_timer_create(tick_cb, STREAK_FLAME_FRAME_MS, NULL);
    lv_timer_pause(s_timer);
}

bool ui_streak_flame_busy(void);

void ui_streak_flame_set_days(uint16_t days)
{
    if (!s_flame || ui_streak_flame_busy()) return; /* el salto enseña el cambio a su tiempo */
    s_days = days;
    apply_size();
}

/* ------------------------------------------------------------------ salto */

static void scale_cb(void *var, int32_t v) { lv_image_set_scale((lv_obj_t *)var, (uint32_t)v); }
static void text_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, v); }
static void text_opa_cb(void *var, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0); }

static void text_done(lv_anim_t *a)
{
    lv_obj_delete((lv_obj_t *)a->var);
    if (a->var == s_text) s_text = NULL;
}

static void anim(void *var, lv_anim_exec_xcb_t cb, int32_t a, int32_t b, uint32_t delay, uint32_t ms,
                 lv_anim_path_cb_t path, lv_anim_completed_cb_t done)
{
    lv_anim_t x;
    lv_anim_init(&x);
    lv_anim_set_var(&x, var);
    lv_anim_set_exec_cb(&x, cb);
    lv_anim_set_values(&x, a, b);
    lv_anim_set_delay(&x, delay);
    lv_anim_set_duration(&x, ms);
    if (path) lv_anim_set_path_cb(&x, path);
    if (done) lv_anim_set_completed_cb(&x, done);
    lv_anim_start(&x);
}

/* La llama crece a x1,4 desde su base y vuelve */
static void pop(uint32_t delay)
{
    int32_t big = 256 * STREAK_FLAME_JUMP_SCALE_X10 / 10;
    lv_anim_delete(s_flame, scale_cb);
    anim(s_flame, scale_cb, 256, big, delay, STREAK_FLAME_JUMP_UP_MS, lv_anim_path_ease_out, NULL);
    anim(s_flame, scale_cb, big, 256, delay + STREAK_FLAME_JUMP_UP_MS, STREAK_FLAME_JUMP_DOWN_MS,
         lv_anim_path_ease_in_out, NULL);
}

/* «+1 dia» o «¡En racha!» en una etiqueta de juguete que sube desde debajo del contador y se desvanece */
static void float_text(const char *txt)
{
    if (s_text) {
        lv_anim_delete(s_text, NULL);
        lv_obj_delete(s_text);
    }
    lv_obj_t *l = lv_label_create(s_scr);
    s_text = l;
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, &lv_font_title_14, 0);
    lv_obj_set_style_text_color(l, COL_FLAME_INK, 0);
    toy_pill(l);
    lv_obj_set_style_pad_hor(l, 8, 0);
    lv_obj_set_style_pad_ver(l, 2, 0);
    lv_obj_set_clickable(l, false);
    lv_obj_update_layout(s_pill);
    lv_obj_update_layout(l);
    int32_t cx = lv_obj_get_x(s_pill) + lv_obj_get_width(s_pill) / 2;
    int32_t y0 = lv_obj_get_y(s_pill) + lv_obj_get_height(s_pill) + 14;
    lv_obj_set_x(l, cx - lv_obj_get_width(l) / 2);
    lv_obj_set_style_opa(l, LV_OPA_TRANSP, 0);
    uint32_t ms = STREAK_FLAME_TEXT_MS;
    anim(l, text_y_cb, y0, y0 - 12, 0, ms, lv_anim_path_ease_out, NULL);
    anim(l, text_opa_cb, LV_OPA_TRANSP, LV_OPA_COVER, 0, 150, NULL, NULL);
    anim(l, text_opa_cb, LV_OPA_COVER, LV_OPA_TRANSP, ms - 450, 450, lv_anim_path_ease_in, text_done);
}

/* Encenderse: la chispa (sus fotogramas) y despues la llama S, que da el salto */
static void spark_cb(lv_timer_t *t)
{
    s_spark_i++;
    if (s_spark_i < STREAK_FLAME_N_SPARK) {
        show_frame(-1, s_spark_i);
        return;
    }
    lv_timer_delete(t);
    s_spark_timer = NULL;
    s_size = -1;
    apply_size();
    pop(0);
}

static void play(void)
{
    uint16_t from = s_from, to = s_to;
    s_pending = false;
    s_days = to;
    ESP_LOGI(TAG, "salto de la racha: %u -> %u dias", (unsigned)from, (unsigned)to);
    bool lights = size_of(from) < 0 && size_of(to) >= 0; /* llega a 3: se enciende */
    uint32_t len = STREAK_FLAME_TEXT_MS;
    if (lights) {
        s_size = -1;
        lv_obj_set_hidden(s_flame, false);
        s_spark_i = 0;
        show_frame(-1, 0);
        if (s_spark_timer) lv_timer_delete(s_spark_timer);
        s_spark_timer = lv_timer_create(spark_cb, STREAK_FLAME_SPARK_MS, NULL);
        float_text(tr(STR_STREAK_LIT));
        len += STREAK_FLAME_SPARK_MS * STREAK_FLAME_N_SPARK;
    } else {
        apply_size(); /* puede cambiar de S a M o de M a L */
        if (s_size >= 0) pop(0);
        float_text(tr(STR_STREAK_PLUS_DAY));
    }
    s_busy_until = lv_tick_get() + len;
    if (s_busy_until == 0) s_busy_until = 1;
}

void ui_streak_flame_jump(uint16_t from, uint16_t to)
{
    if (!s_flame || to <= from) return;
    if (!s_pending) s_from = s_days; /* lo que se ve ahora (varios saltos seguidos: uno) */
    s_to = to;
    s_pending = true;
}

bool ui_streak_flame_busy(void)
{
    if (s_busy_until && (int32_t)(lv_tick_get() - s_busy_until) >= 0) s_busy_until = 0;
    return s_pending || s_busy_until;
}

void ui_streak_flame_poll(bool visible, bool ready)
{
    if (!s_flame) return;
    if (s_pending && ready && visible) play();
    bool run = visible && s_size >= 0 && board_backlight_get() > 0;
    if (run != s_running) {
        s_running = run;
        if (run) lv_timer_resume(s_timer);
        else lv_timer_pause(s_timer);
    }
}

/* Consola `fx racha <dias>`: enseña esos dias y el salto desde el dia anterior (no toca las recompensas) */
void ui_streak_flame_debug(uint16_t days)
{
    if (!s_flame || days == 0) return;
    s_pending = false;
    s_busy_until = 0;
    s_days = days - 1;
    s_size = -2; /* fuerza el repintado */
    apply_size();
    ui_streak_flame_jump(days - 1, days);
}
