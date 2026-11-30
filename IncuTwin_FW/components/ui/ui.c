#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "assets.h"
#include "baby_widget.h"
#include "board.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_lvgl_port.h"
#include "event_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "rewards.h"
#include "settings.h"
#include "sound.h"
#include "tel_logic.h"
#include "telemetry.h"
#include "twin_model.h"
#include "ui_internal.h"
#include "ui_name.h"
#include "ui_toy.h"

static const char *TAG = "ui";

#define SPLASH_MS 2500

static lv_obj_t *s_scr_splash, *s_scr_home, *s_scr_notices, *s_scr_shop, *s_scr_history, *s_scr_settings;
static lv_obj_t *s_scr_hearts;              /* Corazones: se abre desde el contador de Inicio */
static ui_tab_t s_tab = UI_TAB_HOME;        /* pantalla de la barra que se ve (o se esta cargando) */
static bool s_hearts_on;                    /* Corazones a la vista (o cargandose), sobre Inicio */
static uint8_t s_lang_shown;                /* idioma de los textos de Notificaciones e Historial */
static uint32_t s_notices_ms;               /* lv_tick del ultimo repintado de Notificaciones */
static uint32_t s_history_ms;               /* lv_tick del ultimo repintado del Historial */
#define HISTORY_TICK_MS 60000               /* «hace N min» al dia mientras se mira */

/* dato pendiente de aplicar (lo escribe el bus de eventos, lo lee la tarea LVGL) */
static SemaphoreHandle_t s_mutex;
static twin_snapshot_t s_pending;
static bool s_state_dirty;
static app_evt_settings_t s_settings_pending;
static bool s_settings_dirty;
static bool s_log_dirty;   /* TWIN_EVT_LOG_CHANGED: las notificaciones han cambiado */
static bool s_stays_dirty; /* TWIN_EVT_STAYS_CHANGED: los bebes de las IncuNest han cambiado */
static uint32_t s_notice_pending; /* bits de TWIN_EVT_NOTICE aun sin pasar a la franja (con demo) */
static uint8_t s_notice_sex;      /* twin_sex_t del ultimo aviso (icono de la franja) */
static bool s_rewards_dirty;      /* TWIN_EVT_REWARDS_CHANGED */
static app_evt_rewards_t s_rewards_news; /* novedades acumuladas (bits OR) para la franja */

/* ------------------------------------------------------------- navigation */

static const char *const TAB_NAME[UI_TAB_COUNT] = { "inicio", "notificaciones", "tienda", "historial", "ajustes" };

static void notices_show(void)
{
    if (event_log_unseen() > 0) event_log_mark_seen(); /* publica LOG_CHANGED: repinta el punto */
    ui_notices_refresh();
    s_notices_ms = lv_tick_get();
    ui_nav_set_unread(false);
}

static void history_show(void)
{
    ui_history_reset(); /* desde la barra se entra siempre por la lista de IncuNest */
    ui_history_refresh();
    s_history_ms = lv_tick_get();
}

/* Telemetria `screen`: un solo filtro para pestañas y paneles (no repite la misma en < 5 s).
 * id: UI_TAB_* (0..4) o UI_TEL_MAP / UI_TEL_STREAK / UI_TEL_HEARTS; el panel del bebe es la pestaña
 * Inicio. Los nombres siguen siendo los de antes: «shop» la Tienda y «hearts» Corazones. */
void ui_tel_screen(int id)
{
    static const char *const names[] = { "home", "notices", "shop", "history", "settings" };
    static int s_last_page = -1;
    static uint32_t s_last_ms;
    const char *name = id >= 0 && id < UI_TAB_COUNT ? names[id] : id == UI_TEL_MAP ? "map" :
                       id == UI_TEL_STREAK ? "streak" :
                       id == UI_TEL_SHOP ? "shop" :
                       id == UI_TEL_HEARTS ? "hearts" : NULL;
    if (!name || !tel_screen_should_log(id, lv_tick_get(), &s_last_page, &s_last_ms)) return;
    char d[32];
    snprintf(d, sizeof d, "{\"p\":\"%s\"}", name);
    telemetry_log("screen", d);
}

void ui_go(ui_tab_t tab)
{
    if (tab >= UI_TAB_COUNT || (tab == s_tab && !s_hearts_on)) return; /* la de ahora no hace nada */
    lv_obj_t *scr[UI_TAB_COUNT] = { s_scr_home, s_scr_notices, s_scr_shop, s_scr_history, s_scr_settings };
    /* Corazones cuelga de Inicio (s_tab sigue en Inicio): volver a Inicio desde ella va hacia la derecha */
    lv_screen_load_anim_t anim = tab > s_tab ? LV_SCR_LOAD_ANIM_MOVE_LEFT : LV_SCR_LOAD_ANIM_MOVE_RIGHT;
    ESP_LOGI(TAG, "pantalla: %s -> %s", s_hearts_on ? "corazones" : TAB_NAME[s_tab], TAB_NAME[tab]);
    if (s_tab == UI_TAB_SHOP && tab != UI_TAB_SHOP) ui_shop_leave();
    s_tab = tab;
    s_hearts_on = false;
    ui_tel_screen(tab == UI_TAB_HOME ? ui_tel_home_id() : tab == UI_TAB_SHOP ? UI_TEL_SHOP : (int)tab);
    ui_nav_set_active(tab);
    if (tab == UI_TAB_NOTICES) notices_show();
    if (tab == UI_TAB_HISTORY) history_show();
    if (tab == UI_TAB_SHOP) ui_shop_enter();
    lv_screen_load_anim(scr[tab], anim, 220, 0, false);
}

void ui_hearts_open(void)
{
    if (s_hearts_on) return;
    ESP_LOGI(TAG, "pantalla: %s -> corazones", TAB_NAME[s_tab]);
    if (s_tab == UI_TAB_SHOP) ui_shop_leave();
    /* desde Inicio entra por la derecha; desde otra pestaña (franja de un sello), hacia Inicio */
    lv_screen_load_anim_t anim = s_tab == UI_TAB_HOME ? LV_SCR_LOAD_ANIM_MOVE_LEFT : LV_SCR_LOAD_ANIM_MOVE_RIGHT;
    s_tab = UI_TAB_HOME; /* Corazones cuelga de Inicio: la barra se queda en la casa */
    s_hearts_on = true;
    ui_tel_screen(UI_TEL_HEARTS);
    ui_nav_set_active(UI_TAB_HOME);
    ui_hearts_refresh();
    lv_screen_load_anim(s_scr_hearts, anim, 220, 0, false);
}

void ui_nav_update(void)
{
    lv_obj_t *act = lv_screen_active();
    bool ours = act == s_scr_home || act == s_scr_notices || act == s_scr_hearts || act == s_scr_shop ||
                act == s_scr_history || act == s_scr_settings;
    ui_nav_set_visible(ours && !(act == s_scr_home && ui_home_overlay_active()));
}

/* ----------------------------------------------------------------- dialogs */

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

/* Cualquier pulsacion: cierra la despedida de Inicio y deja de ser «recien arrancado» (OTA) */
static void screen_pressed_cb(lv_event_t *e)
{
    (void)e;
    if (lv_screen_active() == s_scr_home) ui_home_screen_pressed();
    ui_ota_note_touch();
}

/* Feedback sonoro solo al pulsar un boton (spec sound): enganchado al indev, no a cada widget.
 * Cuenta como boton un lv_button, un interruptor (horario nocturno), lo marcado con
 * UI_FLAG_CLICK_SOUND (botones del msgbox, simbolos de tratamiento) o una imagen pulsable.
 * Tocar el bebe o una zona vacia no suena: el tactil da a veces pulsaciones fantasma y no deben
 * oirse (Pablo, 21-nov-2026).
 * Suena cuando la pulsacion cuenta como clic (SHORT_CLICKED, al soltar sin haber deslizado) o al
 * cumplirse la pulsacion larga (LONG_PRESSED: el borrado de fabrica de Ajustes), una sola vez por
 * pulsacion. Antes sonaba en PRESSED: empezar a deslizar una lista (Tienda, Corazones, Historial)
 * con el dedo sobre una tarjeta sonaba como un clic aunque no se pulsara nada. */
static void click_feedback_cb(lv_event_t *e)
{
    (void)e;
    lv_obj_t *obj = lv_indev_get_active_obj();
    if (!obj) return;
    bool is_button = lv_obj_has_class(obj, &lv_button_class) || lv_obj_has_class(obj, &lv_switch_class) ||
                     lv_obj_has_flag(obj, UI_FLAG_CLICK_SOUND);
    bool is_icon = lv_obj_check_type(obj, &lv_image_class) && lv_obj_has_flag(obj, LV_OBJ_FLAG_CLICKABLE) &&
                   obj != baby_widget_obj();
    if (is_button || is_icon) sound_request(SOUND_CLICK);
}

/* ----------------------------------------------------------------- splash */

static void build_splash(void)
{
    s_scr_splash = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_scr_splash, lv_color_white(), 0);
    lv_obj_t *logo = lv_image_create(s_scr_splash);
    lv_image_set_src(logo, &img_logo);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -10);
    lv_obj_t *spin = lv_spinner_create(s_scr_splash);
    lv_spinner_set_anim_params(spin, 1000, 60);
    lv_obj_set_size(spin, 28, 28);
    lv_obj_align(spin, LV_ALIGN_BOTTOM_MID, 0, -8);
    lv_obj_set_style_arc_color(spin, COL_CORAL, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(spin, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(spin, 4, LV_PART_MAIN);
}

static void splash_done_cb(lv_timer_t *t)
{
    lv_screen_load_anim(s_scr_home, LV_SCR_LOAD_ANIM_FADE_IN, 400, 0, false);
    lv_timer_delete(t);
}

/* ----------------------------------------------------------------- events */

static void on_state(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_pending = *(const twin_snapshot_t *)data;
    s_state_dirty = true;
    xSemaphoreGive(s_mutex);
}

static void on_settings(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_settings_pending = *(const app_evt_settings_t *)data;
    s_settings_dirty = true;
    xSemaphoreGive(s_mutex);
}

static void on_log_changed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id; (void)data;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_log_dirty = true;
    xSemaphoreGive(s_mutex);
}

static void on_stays_changed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id; (void)data;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_stays_dirty = true;
    xSemaphoreGive(s_mutex);
}

static void on_rewards(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    const app_evt_rewards_t *r = data;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_rewards_dirty = true;
    s_rewards_news.hearts += r->hearts;
    s_rewards_news.new_seals |= r->new_seals;
    s_rewards_news.level_up |= r->level_up;
    s_rewards_news.garland |= r->garland;
    xSemaphoreGive(s_mutex);
}

static void on_notice(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base; (void)id;
    const app_evt_notice_t *n = data;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_notice_pending |= n->mask; /* la franja sale tambien en la demo */
    s_notice_sex = n->sex;
    xSemaphoreGive(s_mutex);
}

/* La franja no sale en splash ni onboarding (no es una de nuestras pantallas), ni en la despedida
 * o el agradecimiento de «Coge mi mano», ni con el aviso, un dialogo o el teclado del nombre abiertos. */
static bool notice_blocked(void)
{
    lv_obj_t *act = lv_screen_active();
    bool ours = act == s_scr_home || act == s_scr_notices || act == s_scr_hearts || act == s_scr_shop ||
                act == s_scr_history || act == s_scr_settings;
    return !ours || ui_home_overlay_active() || ui_name_open() || ui_notice_layer_busy();
}

static bool s_catchup_checked; /* el aviso pendiente de nivel ya se miro en este arranque */

static void refresh_cb(lv_timer_t *t)
{
    (void)t;
    twin_snapshot_t snap;
    app_evt_settings_t st;
    bool do_state, do_settings, do_log, do_stays, do_rewards;
    app_evt_rewards_t news;
    uint32_t notices;
    uint8_t notice_sex;

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    do_state = s_state_dirty;
    do_settings = s_settings_dirty;
    do_log = s_log_dirty;
    do_stays = s_stays_dirty;
    do_rewards = s_rewards_dirty;
    news = s_rewards_news;
    s_rewards_dirty = false;
    s_rewards_news = (app_evt_rewards_t){ 0 };
    snap = s_pending;
    st = s_settings_pending;
    notices = s_notice_pending;
    notice_sex = s_notice_sex;
    s_notice_pending = 0;
    s_state_dirty = s_settings_dirty = s_log_dirty = s_stays_dirty = false;
    xSemaphoreGive(s_mutex);

    /* event_log y stays toman un mutex (y una escritura a NVS lo retiene unos ms): solo se leen
     * aqui cuando han cambiado, y una vez por minuto mientras se ve su pantalla */
    bool notices_on = s_tab == UI_TAB_NOTICES && lv_screen_active() == s_scr_notices;
    if (do_log) {
        if (notices_on && event_log_unseen() > 0) event_log_mark_seen(); /* lo esta viendo */
        ui_notices_refresh();
        s_notices_ms = lv_tick_get();
        ui_nav_set_unread(event_log_unseen() > 0);
    } else if (notices_on && lv_tick_elaps(s_notices_ms) >= HISTORY_TICK_MS) {
        ui_notices_refresh();
        s_notices_ms = lv_tick_get();
    }
    bool history_on = s_tab == UI_TAB_HISTORY && lv_screen_active() == s_scr_history;
    if (do_stays || (history_on && lv_tick_elaps(s_history_ms) >= HISTORY_TICK_MS)) {
        ui_history_refresh();
        s_history_ms = lv_tick_get();
    }

    if (do_settings) {
        ui_home_retranslate();
        ui_settings_retranslate();
        ui_settings_update(&st);
        if (st.lang != s_lang_shown) { /* no con cada paso del brillo: relee las listas */
            s_lang_shown = st.lang;
            ui_notices_retranslate();
            ui_history_retranslate();
            ui_hearts_refresh();
            ui_shop_refresh();
        }
        do_state = true; /* los textos de Inicio cambian de idioma */
    }
    if (do_state) {
        ui_home_apply(&snap);
        ui_settings_apply(&snap);
        ui_history_apply(&snap);
    }
    if (do_rewards) { /* corazones, sellos o lo elegido */
        bool demo_before = ui_rewards_demo();
        uint8_t countries_before = ui_rewards()->n_countries;
        uint16_t run_before = ui_streak_run();
        ui_rewards_refresh();
        ui_home_rewards_apply();
        ui_hearts_refresh();
        ui_shop_refresh();
        /* sellos y paises nuevos: su celebracion (ui_reward_fx); el pasaporte crece por el final. Al
         * entrar o salir de la demo cambia el pasaporte que se ve: eso no es un pais nuevo. */
        for (uint8_t i = 0; i < RW_SEAL_COUNT; i++) {
            if (news.new_seals & (1u << i)) ui_reward_fx_seal(i);
        }
        const rw_state_t *r = ui_rewards();
        if (ui_rewards_demo() == demo_before) {
            /* la racha ha subido (el primer «Coge mi manita» del dia): salto de la llama, antes que los sellos */
            uint16_t run_after = ui_streak_run();
            if (run_after > run_before) ui_streak_flame_jump(run_before, run_after);
            for (uint8_t i = countries_before; i < r->n_countries; i++) ui_reward_fx_country(r->passport[i].iso);
        }
        if (news.level_up || news.garland) {
            ui_notice_push_reward(0, news.level_up, (uint8_t)rw_level(r->earned), news.garland);
        }
    }
    /* Aviso pendiente de los niveles de afecto: una vez, con Inicio a la vista y sin demo (con la demo no
     * se gasta). La tarjeta espera en la cola a que no haya un «Coge mi mano» en marcha. */
    if (!s_catchup_checked && lv_screen_active() == s_scr_home && !snap.demo) {
        s_catchup_checked = true;
        rw_level_t lv;
        if (rewards_catchup_take(&lv) && lv >= RW_LEVEL_CARESS) ui_level_card_show(lv, true);
    }
    ui_ota_poll(); /* ventana de la actualizacion: cuando toca, y su barra de progreso */
    ui_incupray_poll(); /* IncuPray: avisos, boton de Inicio y su pantalla (nada sin horario) */
    ui_nav_update(); /* tras el splash, el cambio de WiFi o el final del gesto */
    if (notices) ui_notice_push(notices, notice_sex);
    /* celebracion de sellos y paises: solo con Inicio (el bebe, no Corazones) en reposo, nunca a mitad
     * de «Coge mi manita» ni en su agradecimiento, ni con la franja, un dialogo o el teclado abiertos */
    bool home_on = lv_screen_active() == s_scr_home && !s_hearts_on;
    bool home_idle = home_on && ui_home_gesture_idle() && !ui_home_overlay_active() && !ui_name_open() &&
                     !ui_notice_showing();
    /* llama del contador: parpadea con el contador a la vista; su salto, con Inicio en reposo y lo primero */
    ui_streak_flame_poll(home_on && !ui_home_overlay_active(), home_idle && !ui_reward_fx_active() && !ui_notice_layer_busy());
    bool fx_ready = home_idle && !ui_streak_flame_busy() && (ui_reward_fx_active() || !ui_notice_layer_busy());
    ui_reward_fx_poll(fx_ready);
    ui_notice_poll(notice_blocked()); /* tras ui_home_apply: overlay_active ya esta al dia */
}

/* ------------------------------------------------------------------- init */

void ui_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    s_pending = twin_model_get();
    s_state_dirty = false;

    if (!lvgl_port_lock(2000)) {
        ESP_LOGE(TAG, "sin lock de LVGL");
        return;
    }
    if (board_touch_indev()) {
        lv_indev_set_long_press_time(board_touch_indev(), 1000); /* factory reset: 1 s */
        lv_indev_add_event_cb(board_touch_indev(), screen_pressed_cb, LV_EVENT_PRESSED, NULL);
        lv_indev_add_event_cb(board_touch_indev(), click_feedback_cb, LV_EVENT_SHORT_CLICKED, NULL);
        lv_indev_add_event_cb(board_touch_indev(), click_feedback_cb, LV_EVENT_LONG_PRESSED, NULL);
    }
    build_splash();
    s_lang_shown = settings_lang();
    ui_rewards_refresh(); /* el tema elegido, antes de pintar Inicio */
    s_scr_home = ui_home_create();
    s_scr_notices = ui_notices_create();
    s_scr_history = ui_history_create();
    s_scr_hearts = ui_hearts_create();
    s_scr_shop = ui_shop_create();
    s_scr_settings = ui_settings_create();
    ui_home_rewards_apply();
    ui_nav_create(); /* antes de la franja: los dialogos que se abran luego quedan encima */
    ui_nav_set_unread(event_log_unseen() > 0);
    ui_notice_init();
    ui_home_apply(&s_pending);
    ui_settings_apply(&s_pending);
    ui_history_apply(&s_pending);

    lv_screen_load(s_scr_splash);
    lv_timer_create(splash_done_cb, SPLASH_MS, NULL);
    lv_timer_create(refresh_cb, 50, NULL);
    lvgl_port_unlock();

    app_events_subscribe(TWIN_EVT_STATE_CHANGED, on_state, NULL);
    app_events_subscribe(TWIN_EVT_SETTINGS_CHANGED, on_settings, NULL);
    app_events_subscribe(TWIN_EVT_LOG_CHANGED, on_log_changed, NULL);
    app_events_subscribe(TWIN_EVT_STAYS_CHANGED, on_stays_changed, NULL);
    app_events_subscribe(TWIN_EVT_REWARDS_CHANGED, on_rewards, NULL);
    app_events_subscribe(TWIN_EVT_NOTICE, on_notice, NULL);
    /* el jingle solo al enchufar: un reinicio sin nadie delante (OTA, comando, watchdog) no suena */
    esp_reset_reason_t rr = esp_reset_reason();
    if (rr == ESP_RST_POWERON) {
        sound_request(SOUND_BOOT);
    }
    ESP_LOGI(TAG, "motivo de reinicio %d: %s", (int)rr, rr == ESP_RST_POWERON ? "suena el arranque" : "sin melodia de arranque");
    ESP_LOGI(TAG, "ui lista");
}
