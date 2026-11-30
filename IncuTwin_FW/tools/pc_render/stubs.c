/* Lo que la UI pide fuera de components/ui (red, sonido, NVS...): en el PC no hace nada, salvo
 * rewards_copy, que da el estado de recompensas de la escena (g_rw de render.c), y la hora. */
#include <string.h>
#include <time.h>

#include "affection.h"
#include "assets.h"
#include "app_events.h"
#include "rewards.h"
#include "settings.h"
#include "twin_types.h"
#include "ui_internal.h"
#include "ui_toy.h"

extern rw_state_t g_rw;
int64_t esp_timer_get_time(void) { return (int64_t)lv_tick_get() * 1000; }
esp_err_t app_events_post(app_event_id_t id, const void *data, size_t size) { (void)id; (void)data; (void)size; return 0; }
void baby_name_observe(const twin_snapshot_t *s) { (void)s; }
bool baby_name_should_ask(void) { return false; }
const char *baby_name_local(void) { return "Amani"; }
const char *baby_name_key(void) { return "stay"; }
void demo_mode_factory_reset(void) {}
bool net_wifi_time_valid(void) { return true; }
void rewards_copy(rw_state_t *out, bool *demo) { *out = g_rw; if (demo) *demo = false; }
rw_unlock_t rewards_unlock(rw_item_t item, uint16_t *missing) { (void)item; if (missing) *missing = 0; return (rw_unlock_t)0; }
bool rewards_local_md(int *month, int *mday)
{
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    *month = tm->tm_mon + 1;
    *mday = tm->tm_mday;
    return true;
}
void rewards_demo_gesture(const char *country) { (void)country; }
int g_lang = HOST_LANG;
uint8_t settings_lang(void) { return (uint8_t)g_lang; }
void telemetry_log(const char *kind, const char *d_json) { (void)kind; (void)d_json; }
void usage_hand_set(bool holding) { (void)holding; }
void usage_affection(aff_kind_t kind) { (void)kind; }
void sound_request(int m) { (void)m; }
void sound_heartbeat(bool on) { (void)on; }
void ui_incupray_open(void) {}
void ui_name_edit(void) {}
void ui_name_ask(void) {}
void ui_name_close(void) {}
bool ui_name_open(void) { return false; }
const char *ui_name_open_key(void) { return ""; }
void ui_name_on_done(void (*cb)(void)) { (void)cb; }
void ui_nav_update(void) {}
void ui_go(ui_tab_t tab) { (void)tab; }
void ui_hearts_open(void) {}
void ui_tel_screen(int id) { (void)id; }
uint8_t board_backlight_get(void) { return 100; }
int g_night = 0; /* render.c: 1 = horario nocturno */
bool quiet_hours_active(int hour, bool on, uint8_t from, uint8_t to) { (void)hour; (void)on; (void)from; (void)to; return g_night; }
int settings_local_hour(void) { return 12; }
uint8_t settings_quiet_on(void) { return 1; }
uint8_t settings_quiet_from(void) { return 21; }
uint8_t settings_quiet_to(void) { return 9; }

/* copia de ui.c */
lv_obj_t *ui_msgbox(const char *title, const char *text, const char *btn_text, lv_color_t btn_color,
                    lv_event_cb_t btn_cb, void *user_data)
{
    lv_obj_t *mb = lv_msgbox_create(NULL);
    lv_obj_set_width(mb, 208);
    /* estilo de la app: tarjeta crema con borde tinta, esquinas 16 y sombra dura de 4, sobre un velo
     * tinta al 40 % */
    toy_box(mb, 16, 4);
    lv_obj_t *veil = lv_obj_get_parent(mb);
    if (veil && veil != lv_layer_top()) {
        lv_obj_set_style_bg_color(veil, COL_INK, 0);
        lv_obj_set_style_bg_opa(veil, LV_OPA_40, 0);
    }
    lv_obj_set_style_text_font(mb, &lv_font_es_14, 0); /* heredada por titulo, texto y botones */
    lv_obj_t *t = lv_msgbox_add_title(mb, title);
    lv_obj_set_style_text_font(t, &lv_font_title_16, 0);
    lv_obj_set_style_text_color(t, COL_INK, 0);
    lv_obj_t *txt = lv_msgbox_add_text(mb, text);
    lv_obj_set_style_text_color(txt, COL_INK, 0);
    lv_obj_t *hdr = lv_msgbox_get_header(mb);
    if (hdr) lv_obj_set_style_bg_opa(hdr, LV_OPA_TRANSP, 0);
    lv_obj_t *ftr = lv_msgbox_get_footer(mb);
    if (ftr) lv_obj_set_style_bg_opa(ftr, LV_OPA_TRANSP, 0);
    /* los botones del msgbox no derivan de lv_button_class: se marcan para el tic tactil */
    lv_obj_t *close = lv_msgbox_add_close_button(mb);
    lv_obj_add_flag(close, UI_FLAG_CLICK_SOUND);
    toy_box(close, LV_RADIUS_CIRCLE, TOY_SHADOW_S); /* la cruz en un circulo de juguete */
    lv_obj_set_size(close, 28, 28);
    lv_obj_set_style_text_color(close, COL_INK, 0);
    for (uint32_t i = 0; i < lv_obj_get_child_count(close); i++) {
        lv_obj_set_style_text_color(lv_obj_get_child(close, (int32_t)i), COL_INK, 0);
        lv_obj_set_style_image_recolor(lv_obj_get_child(close, (int32_t)i), COL_INK, 0);
        lv_obj_set_style_image_recolor_opa(lv_obj_get_child(close, (int32_t)i), LV_OPA_COVER, 0);
    }
    lv_obj_t *btn = lv_msgbox_add_footer_button(mb, btn_text);
    lv_obj_add_flag(btn, UI_FLAG_CLICK_SOUND);
    /* coral = la accion principal (comprar, borrar); el resto (Vale, Cambiar), boton crema */
    toy_button(btn, lv_color_eq(btn_color, COL_CORAL));
    lv_obj_add_event_cb(btn, btn_cb, LV_EVENT_CLICKED, user_data ? user_data : mb);
    lv_obj_center(mb);
    return mb;
}
