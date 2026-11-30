/* Render en el PC de la UI real de la IncuTwin (components/ui) con LVGL 9.6 y la misma configuracion
 * que el firmware (sdkconfig.h): pantalla 240x320 RGB565, sin SDL. Escribe cada escena en out/<n>.rgb565
 * (240*320*2 bytes, little-endian) para que mock.py la convierta en PNG.
 * Uso: render.exe <carpeta de salida> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lvgl.h"
#include "rewards_logic.h"
#include "twin_types.h"
#include "ui_internal.h"

#define W 240
#define H 320

static uint32_t s_ms = 1000;
static uint16_t s_fb[W * H];
static uint16_t s_buf[W * H];
static const char *s_out = ".";
rw_state_t g_rw; /* lo que devuelve rewards_copy (stubs.c) */

static uint32_t tick_cb(void) { return s_ms; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    int32_t w = lv_area_get_width(a);
    for (int32_t y = a->y1; y <= a->y2; y++) {
        memcpy(&s_fb[y * W + a->x1], px + (size_t)(y - a->y1) * w * 2, (size_t)w * 2);
    }
    lv_display_flush_ready(d);
}

static void step(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        s_ms += 5;
        lv_timer_handler();
    }
}

static void shot(const char *name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(NULL);
    char p[512];
    snprintf(p, sizeof p, "%s/%s.rgb565", s_out, name);
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(1); }
    fwrite(s_fb, 2, W * H, f);
    fclose(f);
    printf("escena %s\n", name);
}

static twin_snapshot_t snap(void)
{
    twin_snapshot_t s;
    memset(&s, 0, sizeof s);
    s.link.wifi = true;
    s.link.has_creds = true;
    s.link.broker_connected = true;
    s.link.broker_once = true;
    s.link.paired = true;
    s.link.state_rx = true;
    strcpy(s.link.incubator_id, "IncuNest-KE_1");
    s.inc.online = true;
    s.inc.baby = TWIN_BABY_IN;
    s.inc.thermo = TWIN_THERMO_HEATING;
    s.inc.photo = false;
    s.inc.pulseox = true;
    s.inc.bpm = 142;
    s.inc.skin = 3;
    s.inc.skin_set = true;
    strcpy(s.inc.country, "KE");
    s.inc.sex = TWIN_SEX_FEMALE;
    s.inc.age_d = -1;
    s.acc = TWIN_ACC_WITH;
    s.acc_week = 0x0F; /* hoy y los tres dias de antes */
    s.link_ok = true;
    s.show_baby = true;
    return s;
}

static int32_t today(void)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    return rw_day_of(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

int main(int argc, char **argv)
{
    if (argc > 1) s_out = argv[1];
    rw_init(&g_rw);
    g_rw.balance = 37;
    g_rw.earned = 52;
    g_rw.streak = 4;
    g_rw.total_days = 9;
    g_rw.last_day = today();
    g_rw.super_day = today() - 1;
    g_rw.seals = (1u << RW_SEAL_FIRST) | (1u << RW_SEAL_SUPER);
    g_rw.n_countries = 2;
    memcpy(g_rw.passport[0].iso, "KE", 2);
    memcpy(g_rw.passport[1].iso, "GH", 2);
    g_rw.passport[1].star = 1;

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(d, s_buf, NULL, sizeof s_buf, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush_cb);

    ui_rewards_refresh();
    lv_obj_t *home = ui_home_create();
    lv_obj_t *hearts = ui_hearts_create();
    lv_obj_t *shop = ui_shop_create();
    ui_home_rewards_apply();
    ui_nav_create();
    ui_nav_set_visible(true);
    twin_snapshot_t s = snap();
    ui_home_apply(&s);

    lv_screen_load(home);
    ui_nav_set_active(UI_TAB_HOME);
    step(1400);
    ui_home_apply(&s);
    step(600);
    shot("home");

    lv_screen_load(hearts);
    ui_hearts_refresh();
    step(200);
    lv_obj_t *list = lv_obj_get_child(hearts, 3);
    lv_obj_scroll_to_y(list, 98, LV_ANIM_OFF);
    step(200);
    shot("hearts");
    /* racha de 2: sin llama, la explicacion */
    g_rw.streak = 2;
    ui_rewards_refresh();
    ui_hearts_refresh();
    ui_home_rewards_apply();
    lv_obj_scroll_to_y(list, 98, LV_ANIM_OFF);
    step(200);
    shot("hearts_2dias");
    lv_screen_load(home);
    step(200);
    shot("home_2dias");
    /* el contador con 4 cifras, sin racha y en racha (con la llama a la derecha) */
    g_rw.balance = 9999;
    ui_rewards_refresh();
    ui_home_rewards_apply();
    step(200);
    shot("home_9999_2dias");
    g_rw.streak = 4;
    ui_rewards_refresh();
    ui_home_rewards_apply();
    step(200);
    shot("home_9999");
    g_rw.balance = 37;
    ui_rewards_refresh();
    ui_hearts_refresh();
    ui_home_rewards_apply();

    lv_screen_load(shop);
    ui_nav_set_active(UI_TAB_SHOP);
    ui_shop_enter();
    step(400);
    shot("shop");

    /* celebraciones sobre Inicio: fotogramas clave */
    static const uint32_t KEY[] = { 120, 300, 520, 820, 1150, 1500, 1800 };
    const char *kinds[2] = { "sello", "pais" };
    for (int k = 0; k < 2; k++) {
        ui_shop_leave();
        lv_screen_load(home);
        ui_nav_set_active(UI_TAB_HOME);
        step(300);
        if (k == 0) ui_reward_fx_seal(RW_SEAL_WEEK);
        else ui_reward_fx_country("GH");
        ui_reward_fx_poll(true);
        uint32_t t0 = 0;
        for (unsigned i = 0; i < sizeof KEY / sizeof KEY[0]; i++) {
            step(KEY[i] - t0);
            t0 = KEY[i];
            char n[32];
            snprintf(n, sizeof n, "fx_%s_%04u", kinds[k], (unsigned)KEY[i]);
            shot(n);
        }
        /* y una pasada entera a 25 fps para el GIF */
        step(2300 - t0);
        if (k == 0) ui_reward_fx_seal(RW_SEAL_WEEK);
        else ui_reward_fx_country("GH");
        ui_reward_fx_poll(true);
        for (uint32_t t = 0; t <= 2080; t += 40) {
            char n[32];
            snprintf(n, sizeof n, "gif_%s_%04u", kinds[k], (unsigned)t);
            shot(n);
            step(40);
        }
        step(400);
    }
    /* en ingles: que «Hold my little hand» y el resto quepan */
    extern int g_lang;
    g_lang = 1;
    ui_home_retranslate();
    ui_home_apply(&s);
    lv_screen_load(home);
    step(300);
    shot("home_en");
    lv_screen_load(hearts);
    ui_hearts_refresh();
    lv_obj_scroll_to_y(list, 98, LV_ANIM_OFF);
    step(200);
    shot("hearts_en");
    return 0;
}
