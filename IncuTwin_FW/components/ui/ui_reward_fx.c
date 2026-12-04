/* Celebracion de un sello o un pais nuevo del pasaporte (spec twin-display «Sello o pais nuevo»):
 * ~2 s en la capa superior, encima de Inicio.
 *   0-560 ms    la tarjeta sube y aparece; el sello (o la bandera) salta, se pasa un poco y se aprieta
 *               como un tampon
 *   600-1500 ms los corazones que da salen del «+N» y vuelan al contador de arriba, que da un saltito
 *               con cada uno
 *   1550-2000   la tarjeta se desvanece
 * Lo que se gana (+2 por sello, +5 «Se fue a casa», +1 por pais; Pablo, 30-nov-2026) lo suma `rewards`
 * (RW_BONUS_*); aqui solo se enseña. Nunca a mitad de «Coge mi manita» ni en su
 * agradecimiento: se encola y sale cuando Inicio esta en reposo (ui.c decide cuando, ui_reward_fx_poll).
 * Ligero para el ESP32-S3: una tarjeta, un icono escalado (56 px) y como mucho 5 corazones de 18x16. */
#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "esp_log.h"
#include "ui_internal.h"
#include "ui_toy.h"

static const char *TAG = "reward_fx";

#define Q_LEN       8
#define CARD_W      140
#define CARD_Y      78   /* dentro de la pantallita, debajo de la barra de arriba */
#define ICON_D      56
#define POP_MS      560
#define FLY_START   600
#define FLY_MS      600
#define FLY_GAP     90
#define FADE_START  1550
#define FADE_MS     450
#define TOTAL_MS    2000
#define MAX_HEARTS  5
#define N_SPARK     8    /* chispas que salen del sello al saltar */
#define SPARK_D     5
#define SPARK_R     22   /* lo que se alejan desde el borde del icono */

typedef struct {
    bool country;     /* false = sello */
    uint8_t seal;     /* rw_seal_t */
    char iso[3];
} fx_item_t;

static fx_item_t s_q[Q_LEN];
static uint8_t s_n;
static lv_obj_t *s_root, *s_card, *s_icon;
static lv_obj_t *s_fly[MAX_HEARTS];
static lv_obj_t *s_spark[N_SPARK];
static lv_point_t s_icon_c; /* centro del icono en la pantalla */
static lv_point_t s_from, s_to;
static lv_timer_t *s_end;

/* Lo que da (lo suma rewards; aqui solo se enseña) */
static uint8_t gives(const fx_item_t *it)
{
    if (it->country) return RW_BONUS_COUNTRY;
    return it->seal == RW_SEAL_HOME ? RW_BONUS_HOME : RW_BONUS_SEAL;
}

static void push(fx_item_t it)
{
    if (s_n >= Q_LEN) { /* no deberia pasar: se pierde el mas antiguo (sigue en Corazones) */
        memmove(&s_q[0], &s_q[1], sizeof(fx_item_t) * (Q_LEN - 1));
        s_n--;
    }
    s_q[s_n++] = it;
}

void ui_reward_fx_seal(uint8_t seal)
{
    if (seal >= RW_SEAL_COUNT) return;
    push((fx_item_t){ .seal = seal });
}

void ui_reward_fx_country(const char *iso)
{
    if (!iso || !iso[0] || !iso[1]) return;
    fx_item_t it = { .country = true };
    it.iso[0] = iso[0];
    it.iso[1] = iso[1];
    push(it);
}

bool ui_reward_fx_active(void) { return s_root != NULL; }

static void unclick_tree(lv_obj_t *o);

/* --------------------------------------------------------------- animaciones */

static void card_y_cb(void *var, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t *)var, v, 0); }
static void opa_cb(void *var, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0); }

/* v 0..POP_MS: salta hasta 112 %, vuelve a 100, se aprieta a 88 (el tampon) y vuelve a 100 */
static void icon_scale_cb(void *var, int32_t v)
{
    int32_t s;
    if (v < 320) {
        int32_t t = v * 1024 / 320; /* 0..1024, salida rapida que frena */
        int32_t e = 1024 - (1024 - t) * (1024 - t) / 1024;
        s = 287 * e / 1024; /* hasta 112 % (256 = 100 %) */
    } else if (v < 400) {
        s = 287 - (287 - 256) * (v - 320) / 80;
    } else if (v < 470) {
        s = 256 - (256 - 225) * (v - 400) / 70;
    } else {
        s = 225 + (256 - 225) * (v - 470) / (POP_MS - 470);
    }
    lv_obj_set_style_transform_scale((lv_obj_t *)var, s < 1 ? 1 : s, 0);
}

/* Corazon que vuela del «+N» al contador: v 0..1024, recto en x y con un arco hacia arriba */
static void fly_cb(void *var, int32_t v)
{
    lv_obj_t *h = var;
    int32_t x = s_from.x + (s_to.x - s_from.x) * v / 1024;
    int32_t y = s_from.y + (s_to.y - s_from.y) * v / 1024 - 46 * v * (1024 - v) / (1024 * 256);
    lv_obj_set_pos(h, x - 9, y - 8);
    if (v >= 1024) {
        lv_obj_set_hidden(h, true);
        ui_home_counter_bump();
    }
}

static void fly_start_cb(lv_anim_t *a) { lv_obj_set_hidden((lv_obj_t *)a->var, false); }

/* La sombra dura de la tarjeta solo con la tarjeta opaca: a medio fundido se veria el bloque tinta a
 * traves de ella (tarjeta gris) */
static void card_shown_cb(lv_anim_t *a) { toy_shadow((lv_obj_t *)a->var, TOY_SHADOW_M); }
static void card_fading_cb(lv_anim_t *a) { toy_shadow((lv_obj_t *)a->var, 0); }

/* Chispa que sale del centro del icono en su direccion y se apaga: v 0..1024 */
static void spark_cb(void *var, int32_t v)
{
    lv_obj_t *o = var;
    int32_t k = (int32_t)(intptr_t)lv_obj_get_user_data(o);
    int32_t ang = k * 3600 / N_SPARK + 225; /* decimas de grado */
    int32_t r = ICON_D / 2 + 2 + SPARK_R * v / 1024;
    int32_t x = s_icon_c.x + r * lv_trigo_cos((int16_t)(ang / 10)) / 32767;
    int32_t y = s_icon_c.y + r * lv_trigo_sin((int16_t)(ang / 10)) / 32767;
    lv_obj_set_pos(o, x - SPARK_D / 2, y - SPARK_D / 2);
    lv_obj_set_style_opa(o, (lv_opa_t)(v < 600 ? 255 : 255 * (1024 - v) / 424), 0);
}

static void anim(void *var, lv_anim_exec_xcb_t cb, int32_t from, int32_t to, uint32_t delay, uint32_t ms,
                 lv_anim_path_cb_t path)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, var);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_duration(&a, ms);
    if (path) lv_anim_set_path_cb(&a, path);
    lv_anim_start(&a);
}

static void finish(void)
{
    if (!s_root) return;
    for (int i = 0; i < MAX_HEARTS; i++) {
        if (s_fly[i]) lv_anim_delete(s_fly[i], NULL);
        s_fly[i] = NULL;
    }
    for (int i = 0; i < N_SPARK; i++) {
        if (s_spark[i]) lv_anim_delete(s_spark[i], NULL);
        s_spark[i] = NULL;
    }
    if (s_card) lv_anim_delete(s_card, NULL);
    if (s_icon) lv_anim_delete(s_icon, NULL);
    lv_obj_delete(s_root);
    s_root = s_card = s_icon = NULL;
}

static void end_cb(lv_timer_t *t)
{
    (void)t;
    s_end = NULL; /* el timer de una vez se borra solo */
    finish();
}

/* --------------------------------------------------------------- tarjeta */

static lv_obj_t *label(lv_obj_t *parent, const char *t, const lv_font_t *f, lv_color_t col)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, col, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void play(const fx_item_t *it)
{
    ESP_LOGI(TAG, "%s %s: +%u", it->country ? "pais" : "sello",
             it->country ? it->iso : ui_seal_name((rw_seal_t)it->seal), (unsigned)gives(it));
    s_root = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_root);
    lv_obj_set_size(s_root, 240, UI_NAV_Y);
    lv_obj_set_clickable(s_root, false); /* los toques pasan a Inicio */
    lv_obj_set_scrollable(s_root, false);

    s_card = lv_obj_create(s_root);
    lv_obj_set_size(s_card, CARD_W, LV_SIZE_CONTENT);
    toy_box(s_card, TOY_R_CARD, 0); /* la sombra, al acabar de aparecer (card_shown_cb) */
    lv_obj_set_style_pad_ver(s_card, 10, 0);
    lv_obj_set_style_pad_hor(s_card, 8, 0);
    lv_obj_set_style_pad_row(s_card, 4, 0);
    lv_obj_set_flex_flow(s_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s_card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(s_card, false);
    lv_obj_set_clickable(s_card, false);
    lv_obj_align(s_card, LV_ALIGN_TOP_MID, 0, CARD_Y);

    /* el sello o la bandera en un hueco de ICON_D, escalado desde su centro */
    s_icon = lv_obj_create(s_card);
    lv_obj_remove_style_all(s_icon);
    lv_obj_set_size(s_icon, ICON_D, ICON_D);
    lv_obj_set_style_transform_pivot_x(s_icon, ICON_D / 2, 0);
    lv_obj_set_style_transform_pivot_y(s_icon, ICON_D / 2, 0);
    lv_obj_set_style_transform_scale(s_icon, 1, 0);
    if (it->country) {
        lv_obj_t *fr = lv_obj_create(s_icon); /* bandera en su marco tinta, como en la pantallita */
        lv_obj_set_size(fr, 48 + 2 * TOY_BORDER, 32 + 2 * TOY_BORDER);
        toy_box(fr, 4, TOY_SHADOW_S);
        lv_obj_set_style_pad_all(fr, 0, 0);
        lv_obj_set_style_clip_corner(fr, true, 0);
        lv_obj_set_scrollable(fr, false);
        lv_obj_set_clickable(fr, false);
        lv_obj_center(fr);
        lv_obj_t *f = lv_image_create(fr);
        const lv_image_dsc_t *flag = flag_image(it->iso);
        if (flag) lv_image_set_src(f, flag);
        lv_image_set_inner_align(f, LV_IMAGE_ALIGN_STRETCH);
        lv_obj_set_size(f, 48, 32);
        lv_obj_center(f);
    } else {
        lv_obj_t *seal = ui_seal_icon(s_icon, (rw_seal_t)it->seal, true, ICON_D - 4);
        lv_obj_center(seal);
    }

    label(s_card, tr(it->country ? STR_FX_COUNTRY : STR_FX_SEAL), &lv_font_title_16, COL_INK);
    char iso[3] = { it->iso[0], it->iso[1], 0 };
    lv_obj_t *name = label(s_card, it->country ? tr_country(iso) : ui_seal_name((rw_seal_t)it->seal), &lv_font_es_14,
                           COL_MUTED);
    lv_obj_set_width(name, CARD_W - 20);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_WRAP);

    lv_obj_t *row = lv_obj_create(s_card); /* «+5» con su corazon */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 4, 0);
    char buf[8];
    snprintf(buf, sizeof(buf), "+%u", (unsigned)gives(it));
    label(row, buf, &lv_font_title_20, COL_INK);
    toy_heart_img(row, TOY_HEART_FULL, 2);

    /* de donde salen y a donde van los corazones */
    lv_obj_update_layout(s_root);
    lv_area_t ra;
    lv_obj_get_coords(row, &ra);
    s_from.x = (ra.x1 + ra.x2) / 2;
    s_from.y = (ra.y1 + ra.y2) / 2;
    ui_home_counter_center(&s_to);
    lv_area_t ia;
    lv_obj_get_coords(s_icon, &ia);
    s_icon_c.x = (ia.x1 + ia.x2) / 2;
    s_icon_c.y = (ia.y1 + ia.y2) / 2;

    /* la tarjeta sube 14 px y aparece; al final se desvanece */
    lv_obj_set_style_opa(s_card, LV_OPA_TRANSP, 0);
    anim(s_card, card_y_cb, 14, 0, 0, 260, lv_anim_path_ease_out);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_card);
    lv_anim_set_exec_cb(&a, opa_cb);
    lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&a, 200);
    lv_anim_set_completed_cb(&a, card_shown_cb);
    lv_anim_start(&a);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_delay(&a, FADE_START);
    lv_anim_set_duration(&a, FADE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, NULL);
    lv_anim_set_start_cb(&a, card_fading_cb);
    lv_anim_start(&a);
    anim(s_icon, icon_scale_cb, 0, POP_MS, 60, POP_MS, lv_anim_path_linear);

    /* chispas ambar y coral que salen del icono cuando salta */
    for (int i = 0; i < N_SPARK; i++) {
        lv_obj_t *o = lv_obj_create(s_root);
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, SPARK_D, SPARK_D);
        lv_obj_set_style_radius(o, 1, 0);
        lv_obj_set_style_bg_color(o, i % 2 ? COL_CORAL : COL_WARM, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_opa(o, LV_OPA_TRANSP, 0);
        lv_obj_set_user_data(o, (void *)(intptr_t)i);
        lv_obj_set_clickable(o, false);
        s_spark[i] = o;
        anim(o, spark_cb, 0, 1024, 260, 520, lv_anim_path_ease_out);
    }

    /* los corazones: tantos como da, hasta 5 */
    int n = gives(it) < MAX_HEARTS ? gives(it) : MAX_HEARTS;
    for (int i = 0; i < n; i++) {
        lv_obj_t *h = toy_heart_img(s_root, TOY_HEART_FULL, 2);
        lv_obj_set_hidden(h, true);
        s_fly[i] = h;
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, h);
        lv_anim_set_exec_cb(&a, fly_cb);
        lv_anim_set_values(&a, 0, 1024);
        lv_anim_set_delay(&a, FLY_START + (uint32_t)i * FLY_GAP);
        lv_anim_set_duration(&a, FLY_MS);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
        lv_anim_set_start_cb(&a, fly_start_cb);
        lv_anim_start(&a);
    }
    unclick_tree(s_root);
    s_end = lv_timer_create(end_cb, TOTAL_MS, NULL);
    lv_timer_set_repeat_count(s_end, 1);
}

/* Nada de la celebracion recoge toques: los objetos hechos con lv_obj_create (el hueco del sello, el
 * propio sello, la fila del «+N») lo hacian y se comian los toques sobre el bebe unos 2 s */
static void unclick_tree(lv_obj_t *o)
{
    lv_obj_set_clickable(o, false);
    uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) unclick_tree(lv_obj_get_child(o, (int32_t)i));
}

/* Desde el refresco de ui.c: `ready` = Inicio a la vista, en reposo y sin nada encima; `on_home` = Inicio
 * a la vista (aunque haya algo encima) */
void ui_reward_fx_poll(bool ready, bool on_home)
{
    if (s_root) {
        /* empieza un gesto o se sale de Inicio (Corazones, otra pestaña): fuera, sin esperar */
        if (!ready && (!ui_home_gesture_idle() || !on_home)) {
            if (s_end) {
                lv_timer_delete(s_end);
                s_end = NULL;
            }
            finish();
        }
        return;
    }
    if (!s_n || !ready) return;
    fx_item_t it = s_q[0];
    memmove(&s_q[0], &s_q[1], sizeof(fx_item_t) * (Q_LEN - 1));
    s_n--;
    play(&it);
}
