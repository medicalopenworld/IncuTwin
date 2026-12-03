/* Spec accompany: elegir IncuNest, no abandonar, fin de estancia, tiempo, recordatorio, dias.
 * Relojes sinteticos: s monotonos, dias desde 1970 y hora local. */
#include <stdio.h>
#include <string.h>

#include "acc_logic.h"
#include "unity.h"

#define DAY 20000 /* un dia cualquiera */

static acc_t a;

/* panel nuevo, sin espera para elegir */
static void fresh(void)
{
    acc_init(&a, acc_hash("incutwin-TEST01"));
}

/* historial sembrado: n segundos acompañados a `id` (gesto hoy, bebe a la vista) */
static void seed_hist(const char *id, uint32_t secs)
{
    for (int i = 0; i < a.p.n_hist; i++) {
        if (!strcmp(a.p.hist[i].id, id)) { a.p.hist[i].secs = secs; return; }
    }
    strcpy(a.p.hist[a.p.n_hist].id, id);
    a.p.hist[a.p.n_hist].secs = secs;
    a.p.n_hist++;
}

static void baby(const char *id, uint32_t now) { acc_seen_update(&a, id, true, false, now); }
static void free_(const char *id, uint32_t now) { acc_seen_update(&a, id, false, false, now); }

/* ------------------------------------------------------------------ elegir */

TEST_CASE("acc: prefiere la IncuNest que mas ha acompañado", "[acc]")
{
    fresh();
    seed_hist("353", 100);
    seed_hist("297", 5000);
    acc_hold_pick(&a, 5); /* llegan los retenidos de golpe */
    baby("353", 1);
    baby("297", 1);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a)); /* aun no elige */
    uint32_t r = acc_tick(&a, 5, DAY, 10, false);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}

TEST_CASE("acc: sin conexion no elige (espera muy larga, con desbordamiento)", "[acc]")
{
    fresh();
    acc_hold_pick(&a, 0xFFFFFF00u + 0x70000000u); /* "nunca" calculado cerca del desbordamiento */
    acc_seen_update(&a, "353", true, false, 0xFFFFFF00u);
    acc_tick(&a, 0xFFFFFF10u, DAY, 10, false);
    acc_tick(&a, 0x00000100u, DAY, 10, false); /* el reloj de 32 bits da la vuelta */
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    acc_hold_pick(&a, 0x00000200u); /* conecta */
    acc_tick(&a, 0x00000200u, DAY, 10, false);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
}

TEST_CASE("acc: sin bebes sigue buscando y elige al primero que llegue", "[acc]")
{
    fresh();
    free_("353", 0);
    acc_seen_update(&a, "297", false, false, 0); /* desconectada */
    acc_tick(&a, 1, DAY, 10, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("", acc_current(&a));
    uint32_t r = acc_seen_update(&a, "297", true, false, 2);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_TRUE(r & ACC_R_FORWARD);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc: solo paises conocidos y nunca España", "[acc]")
{
    TEST_ASSERT_TRUE(acc_country_ok("TG"));
    TEST_ASSERT_TRUE(acc_country_ok("ET"));
    TEST_ASSERT_FALSE(acc_country_ok("ES")); /* las de España son de muestra o de fabrica */
    TEST_ASSERT_FALSE(acc_country_ok("XX")); /* sin geolocalizar: podria ser España */
    TEST_ASSERT_FALSE(acc_country_ok(""));
    TEST_ASSERT_FALSE(acc_country_ok(NULL));
    TEST_ASSERT_FALSE(acc_country_ok("TGO"));
}

TEST_CASE("acc: la actual resulta excluida, se deja al momento y se busca otra", "[acc]")
{
    fresh();
    baby("353", 0);
    baby("297", 0);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    uint32_t r = acc_exclude(&a, "353", 10);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_FALSE(r & ACC_R_FORWARD);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
    acc_exclude(&a, "353", 20); /* otra vez: no cambia nada */
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc: excluida tambien saca de la despedida, aunque no haya otra", "[acc]")
{
    fresh();
    baby("TEST-acc", 0);
    acc_seen_update(&a, "TEST-acc", false, true, 10); /* se va a casa */
    TEST_ASSERT_EQUAL(TWIN_ACC_FAREWELL, acc_phase(&a));
    uint32_t r = acc_exclude(&a, "TEST-acc", 20);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("", acc_current(&a));
    baby("297", 30);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc: un bebe que se va a casa no se elige", "[acc]")
{
    fresh();
    acc_seen_update(&a, "353", false, true, 0);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
}

TEST_CASE("acc: los empates se reparten por panel y no dependen del orden", "[acc]")
{
    int pick_353 = 0;
    for (int p = 0; p < 8; p++) {
        char cid[24], first[TWIN_INCUBATOR_ID_LEN];
        snprintf(cid, sizeof(cid), "incutwin-P%d", p);
        acc_init(&a, acc_hash(cid));
        acc_hold_pick(&a, 1);
        baby("297", 0);
        baby("353", 0);
        acc_tick(&a, 1, DAY, 10, false);
        strcpy(first, acc_current(&a));
        acc_init(&a, acc_hash(cid));
        acc_hold_pick(&a, 1);
        baby("353", 0);
        baby("297", 0);
        acc_tick(&a, 1, DAY, 10, false);
        TEST_ASSERT_EQUAL_STRING(first, acc_current(&a));
        if (!strcmp(first, "353")) pick_353++;
    }
    TEST_ASSERT_TRUE(pick_353 > 0 && pick_353 < 8);
}

/* --------------------------------------------------------- no abandonar */

TEST_CASE("acc: la favorita recibe un bebe y se sigue con el actual", "[acc]")
{
    fresh();
    seed_hist("297", 5000);
    baby("353", 0);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    acc_gesture(&a, DAY);
    uint32_t r = acc_seen_update(&a, "297", true, false, 10);
    TEST_ASSERT_FALSE(r & ACC_R_SWITCH);
    TEST_ASSERT_FALSE(r & ACC_R_FORWARD);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
}

TEST_CASE("acc: esperando tambien es pegajoso", "[acc]")
{
    fresh();
    seed_hist("297", 5000);
    baby("353", 0);
    baby("297", 1);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}

TEST_CASE("acc: los estados de la actual se aplican al gemelo", "[acc]")
{
    fresh();
    baby("353", 0);
    TEST_ASSERT_TRUE(acc_seen_update(&a, "353", true, false, 5) & ACC_R_FORWARD);
    TEST_ASSERT_FALSE(acc_seen_update(&a, "297", true, false, 5) & ACC_R_FORWARD);
}

/* ------------------------------------------------------ fin de estancia */

TEST_CASE("acc: se va a casa, despedida congelada hasta tocar", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY);
    baby("297", 0);
    uint32_t r = acc_seen_update(&a, "353", false, true, 100);
    TEST_ASSERT_TRUE(r & ACC_R_FORWARD); /* el "home" si se aplica: vista de casa y fanfarria */
    TEST_ASSERT_EQUAL(TWIN_ACC_FAREWELL, acc_phase(&a));
    r = acc_seen_update(&a, "353", false, false, 200); /* luego queda libre */
    TEST_ASSERT_FALSE(r & ACC_R_FORWARD);             /* no: la despedida sigue en pantalla */
    acc_tick(&a, 300, DAY, 12, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_FAREWELL, acc_phase(&a));
    r = acc_touch(&a, 400);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}

TEST_CASE("acc: la despedida termina al cambiar el dia", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_seen_update(&a, "353", false, true, 10);
    acc_tick(&a, 11, DAY, 20, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_FAREWELL, acc_phase(&a));
    acc_tick(&a, 20000, DAY + 1, 8, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("", acc_current(&a));
}

TEST_CASE("acc: corte corto, sigue con la misma", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY);
    baby("297", 0);
    uint32_t r = acc_seen_update(&a, "353", false, false, 1000); /* offline */
    TEST_ASSERT_TRUE(r & ACC_R_FORWARD);
    TEST_ASSERT_EQUAL(TWIN_ACC_ENDING, acc_phase(&a));
    acc_tick(&a, 1000 + 1800, DAY, 12, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_ENDING, acc_phase(&a));
    baby("353", 1000 + 1800);
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
}

TEST_CASE("acc: estancia terminada sin alta, a las 2 h elige otra", "[acc]")
{
    fresh();
    baby("353", 0);
    baby("297", 0);
    free_("353", 1000);
    acc_tick(&a, 1000 + ACC_ENDING_S - 1, DAY, 12, false);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    uint32_t r = acc_tick(&a, 1000 + ACC_ENDING_S, DAY, 12, false);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a)); /* sin gesto aun con el nuevo bebe */
}

TEST_CASE("acc: vuelve sin gesto previo, sigue esperando", "[acc]")
{
    fresh();
    baby("353", 0);
    free_("353", 10);
    baby("353", 20);
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}

TEST_CASE("acc: la actual no llega tras reiniciar, cuenta como fin de estancia", "[acc]")
{
    fresh();
    baby("TEST-x", 0); /* sin retenido: tras reiniciar ya no se vuelve a ver */
    acc_gesture(&a, DAY);
    acc_persist_t p = a.p;
    acc_restore(&a, &p, 7, 100);
    acc_hold_pick(&a, 100 + 0x70000000u); /* sin conexion: se espera */
    acc_tick(&a, 200, DAY, 10, true);
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    acc_hold_pick(&a, 305); /* conecta; llegan los retenidos, pero no el suyo */
    baby("297", 301);
    acc_tick(&a, 304, DAY, 10, true);
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    uint32_t r = acc_tick(&a, 305, DAY, 10, true);
    TEST_ASSERT_TRUE(r & ACC_R_PHASE);
    TEST_ASSERT_EQUAL(TWIN_ACC_ENDING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("TEST-x", acc_current(&a)); /* el margen de 2 h de siempre */
    acc_tick(&a, 305 + ACC_ENDING_S, DAY, 10, false);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

/* Reinicio en fin de estancia: el panel arranca con el reloj a 50 s; el fin de estancia
 * empezo (por la hora real) hace elapsed s. */
static void restart_ending(void)
{
    fresh();
    baby("353", 0);
    free_("353", 1000);
    TEST_ASSERT_EQUAL(TWIN_ACC_ENDING, acc_phase(&a));
    TEST_ASSERT_EQUAL_UINT32(600, acc_ending_elapsed(&a, 1600));
    acc_persist_t p = a.p;
    acc_restore(&a, &p, 7, 50);
    acc_hold_pick(&a, 50 + 0x70000000u); /* sin conexion */
}

TEST_CASE("acc: reiniciar en fin de estancia no vuelve a contar las 2 h", "[acc]")
{
    restart_ending();
    TEST_ASSERT_FALSE(acc_ending_resume(&a, 60, 5455)); /* sin los retenidos aun: no toca */
    acc_hold_pick(&a, 105);                             /* conecta; llegan los retenidos */
    baby("297", 101);
    free_("353", 101);
    acc_tick(&a, 104, DAY, 10, false);
    TEST_ASSERT_TRUE(acc_ending_resume(&a, 105, 5455));
    TEST_ASSERT_EQUAL_UINT32(5455, acc_ending_elapsed(&a, 105));
    acc_tick(&a, 105 + (ACC_ENDING_S - 5455) - 1, DAY, 10, false);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    acc_tick(&a, 105 + (ACC_ENDING_S - 5455), DAY, 10, false);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc: apagada mas de 2 h en fin de estancia, al conectar elige otra", "[acc]")
{
    restart_ending();
    acc_hold_pick(&a, 105);
    baby("297", 101);
    free_("353", 101);
    TEST_ASSERT_TRUE(acc_ending_resume(&a, 105, 5 * 3600));
    TEST_ASSERT_EQUAL_UINT32(ACC_ENDING_S, acc_ending_elapsed(&a, 105)); /* con tope */
    uint32_t r = acc_tick(&a, 105, DAY, 10, false);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc: el bebe vuelve tras reiniciar, el fin de estancia guardado no cuenta", "[acc]")
{
    restart_ending();
    acc_hold_pick(&a, 105);
    baby("297", 101);
    baby("353", 101); /* su retenido ya tiene bebe */
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
    TEST_ASSERT_TRUE(acc_ending_resume(&a, 105, 9000)); /* no hace falta: se descarta */
    TEST_ASSERT_EQUAL_UINT32(0, acc_ending_elapsed(&a, 105));
    acc_tick(&a, 106, DAY, 10, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
}

TEST_CASE("acc: una hora real mas corta no acorta lo ya contado", "[acc]")
{
    restart_ending();
    acc_hold_pick(&a, 105);
    TEST_ASSERT_TRUE(acc_ending_resume(&a, 1050, 10)); /* reloj mal puesto: lleva 1000 s contados */
    TEST_ASSERT_EQUAL_UINT32(1000, acc_ending_elapsed(&a, 1050));
}

/* ------------------------------------------------------ tiempo acompañado */

TEST_CASE("acc: sin gesto hoy no cuenta", "[acc]")
{
    fresh();
    baby("353", 0);
    for (uint32_t t = 1; t <= 3600; t++) acc_tick(&a, t, DAY, 10, true);
    TEST_ASSERT_EQUAL_UINT32(0, acc_hist_secs(&a, "353"));
}

TEST_CASE("acc: el gesto vale para el dia y solo con el bebe a la vista", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY);
    for (uint32_t t = 1; t <= 3600; t++) acc_tick(&a, t, DAY, 10, true);
    for (uint32_t t = 3601; t <= 3700; t++) acc_tick(&a, t, DAY, 11, false); /* en otra pagina */
    TEST_ASSERT_EQUAL_UINT32(3600, acc_hist_secs(&a, "353"));
    for (uint32_t t = 4000; t < 4100; t++) acc_tick(&a, t, DAY + 1, 10, true); /* dia siguiente */
    TEST_ASSERT_EQUAL_UINT32(3600, acc_hist_secs(&a, "353"));
    acc_gesture(&a, DAY + 1);
    acc_tick(&a, 4200, DAY + 1, 10, true);
    TEST_ASSERT_EQUAL_UINT32(3601, acc_hist_secs(&a, "353"));
}

TEST_CASE("acc: guarda cada 10 min mientras cuenta", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY);
    int saves = 0;
    for (uint32_t t = 1; t <= ACC_SAVE_S * 2; t++) {
        if (acc_tick(&a, t, DAY, 10, true) & ACC_R_SAVE) saves++;
    }
    TEST_ASSERT_EQUAL(3, saves); /* 2 periodicos + "hoy hay bebe" (dias sin bebes), una vez */
}

TEST_CASE("acc: historial lleno descarta la de menos tiempo", "[acc]")
{
    fresh();
    char id[8];
    for (int i = 0; i < ACC_HIST_MAX; i++) {
        snprintf(id, sizeof(id), "I%02d", i);
        seed_hist(id, 100 + (uint32_t)i);
    }
    baby("NEW", 0);
    acc_gesture(&a, DAY);
    acc_tick(&a, 1, DAY, 10, true);
    TEST_ASSERT_EQUAL(ACC_HIST_MAX, a.p.n_hist);
    TEST_ASSERT_EQUAL_UINT32(1, acc_hist_secs(&a, "NEW"));
    TEST_ASSERT_EQUAL_UINT32(0, acc_hist_secs(&a, "I00"));
    TEST_ASSERT_EQUAL_UINT32(101, acc_hist_secs(&a, "I01"));
    acc_tick(&a, 2, DAY, 10, true); /* la actual no se descarta aunque sea la que menos tiene */
    TEST_ASSERT_EQUAL_UINT32(2, acc_hist_secs(&a, "NEW"));
}

/* ------------------------------------------------------------ recordatorio */

TEST_CASE("acc: recordatorio a las 19:00, una sola llamada", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY - 1); /* ayer si */
    TEST_ASSERT_FALSE(acc_tick(&a, 10, DAY, 18, true) & ACC_R_REMIND);
    TEST_ASSERT_FALSE(acc_remind_active(&a, DAY, 18));
    TEST_ASSERT_TRUE(acc_tick(&a, 11, DAY, 19, true) & ACC_R_REMIND);
    TEST_ASSERT_TRUE(acc_remind_active(&a, DAY, 19));
    TEST_ASSERT_FALSE(acc_tick(&a, 12, DAY, 20, true) & ACC_R_REMIND);
    acc_gesture(&a, DAY);
    TEST_ASSERT_FALSE(acc_remind_active(&a, DAY, 20));
}

TEST_CASE("acc: sin recordatorio si hoy ya hubo gesto, sin bebe o sin hora", "[acc]")
{
    fresh();
    TEST_ASSERT_FALSE(acc_tick(&a, 1, DAY, 19, false) & ACC_R_REMIND); /* buscando */
    baby("353", 0);
    TEST_ASSERT_FALSE(acc_tick(&a, 2, ACC_NO_DAY, -1, true) & ACC_R_REMIND);
    acc_gesture(&a, DAY);
    TEST_ASSERT_FALSE(acc_tick(&a, 3, DAY, 19, true) & ACC_R_REMIND);
}

/* -------------------------------------------------------- dias acompañados */

TEST_CASE("acc: corazones de los ultimos 7 dias", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY - 3);
    acc_gesture(&a, DAY - 1);
    acc_gesture(&a, DAY);
    acc_gesture(&a, DAY); /* dos veces el mismo dia: igual */
    TEST_ASSERT_EQUAL_HEX8(0x0B, acc_week_mask(&a, DAY)); /* hoy, ayer y hace 3 */
    TEST_ASSERT_EQUAL_HEX8(0x16, acc_week_mask(&a, DAY + 1)); /* mañana se desplaza */
    TEST_ASSERT_EQUAL_HEX8(0x00, acc_week_mask(&a, DAY + 10));
    acc_gesture(&a, DAY + 10);
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_week_mask(&a, DAY + 10));
}

TEST_CASE("acc: texto de la racha segun los corazones", "[acc]")
{
    int n = -1;
    TEST_ASSERT_EQUAL(ACC_SM_NONE, acc_streak_msg(0x00, 0, &n));
    TEST_ASSERT_EQUAL(ACC_SM_TODAY1, acc_streak_msg(0x01, 0, &n));
    TEST_ASSERT_EQUAL(1, n);
    TEST_ASSERT_EQUAL(ACC_SM_TODAY1, acc_streak_msg(0x05, 0, &n)); /* hoy, ayer no, antier si */
    TEST_ASSERT_EQUAL(ACC_SM_RUN, acc_streak_msg(0x07, 0, &n));
    TEST_ASSERT_EQUAL(3, n);
    TEST_ASSERT_EQUAL(ACC_SM_WEEK, acc_streak_msg(0x7F, 0, &n));
    TEST_ASSERT_EQUAL(7, n);
    TEST_ASSERT_EQUAL(ACC_SM_KEEP1, acc_streak_msg(0x02, 0, &n)); /* ayer si, hoy aun no */
    TEST_ASSERT_EQUAL(ACC_SM_KEEP, acc_streak_msg(0x0E, 0, &n));
    TEST_ASSERT_EQUAL(3, n);
    TEST_ASSERT_EQUAL(ACC_SM_START, acc_streak_msg(0x14, 0, &n)); /* ni hoy ni ayer */
}

TEST_CASE("acc: un dia sin bebes no rompe la racha", "[acc]")
{
    int n = -1;
    /* hoy si, ayer sin bebes, antier y el anterior si: 3 seguidos (el de descanso no suma) */
    TEST_ASSERT_EQUAL(ACC_SM_RUN, acc_streak_msg(0x0D, 0x02, &n));
    TEST_ASSERT_EQUAL(3, n);
    /* hoy aun sin bebes, ayer si: no se rompe */
    TEST_ASSERT_EQUAL(ACC_SM_REST, acc_streak_msg(0x02, 0x01, &n));
    TEST_ASSERT_EQUAL(1, n);
    /* un dia sin nada (ni corazon ni descanso) si la rompe */
    TEST_ASSERT_EQUAL(ACC_SM_TODAY1, acc_streak_msg(0x05, 0x00, &n));
}

TEST_CASE("acc: dia sin bebes = encendido buscando y nunca con bebe", "[acc]")
{
    fresh();
    baby("297", 0);
    acc_gesture(&a, DAY);                        /* DAY: corazon */
    free_("297", 10);                            /* DAY+1: su bebe se fue, nadie mas */
    acc_tick(&a, 10 + ACC_ENDING_S, DAY + 1, 10, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    acc_tick(&a, 10 + ACC_ENDING_S + 1, DAY + 1, 11, false);
    /* DAY+2: aparece un bebe pero no hay gesto ese dia; DAY+3 apagado; DAY+4 hoy */
    baby("353", 20000);
    acc_tick(&a, 20001, DAY + 2, 12, false);
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
    uint8_t rest = acc_rest_mask(&a, DAY + 4);
    TEST_ASSERT_EQUAL_HEX8(0x08, rest);          /* solo DAY+1 (hace 3 dias) */
    TEST_ASSERT_EQUAL_HEX8(0x10, acc_week_mask(&a, DAY + 4));

    /* un dia con bebe disponible un rato no es de descanso aunque tambien buscara */
    fresh();
    acc_tick(&a, 1, DAY, 9, false);              /* buscando */
    baby("297", 2);
    acc_tick(&a, 3, DAY, 23, false);             /* a ultima hora, un bebe */
    TEST_ASSERT_EQUAL_HEX8(0x00, acc_rest_mask(&a, DAY));
}

TEST_CASE("acc: super corazon con 3 minutos de mano", "[acc]")
{
    fresh();
    baby("297", 0);
    acc_gesture(&a, DAY); /* a los 20 s */
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_week_mask(&a, DAY));
    TEST_ASSERT_EQUAL_HEX8(0x00, acc_super_mask(&a, DAY));
    uint32_t r = acc_super(&a, DAY); /* a los 3 min */
    TEST_ASSERT_TRUE(r & ACC_R_SAVE);
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_super_mask(&a, DAY));
    /* dos dias despues: se desplaza con los corazones; ese dia sin super */
    acc_gesture(&a, DAY + 2);
    TEST_ASSERT_EQUAL_HEX8(0x05, acc_week_mask(&a, DAY + 2));
    TEST_ASSERT_EQUAL_HEX8(0x04, acc_super_mask(&a, DAY + 2));
    TEST_ASSERT_EQUAL_HEX8(0x00, acc_super_mask(&a, DAY + 9)); /* mas de una semana */
}

TEST_CASE("acc: super corazon tambien cuenta como gesto, y sin bebe nada", "[acc]")
{
    fresh();
    TEST_ASSERT_EQUAL_UINT32(0, acc_super(&a, DAY)); /* buscando: no hay a quien */
    baby("297", 0);
    acc_super(&a, DAY);
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_week_mask(&a, DAY));
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_super_mask(&a, DAY));
}

TEST_CASE("acc: el gesto sin hora cuenta en su dia cuando llega la hora", "[acc]")
{
    fresh();
    baby("297", 0);
    acc_gesture(&a, ACC_NO_DAY); /* sin SNTP: pasa a "con el bebe" pero sin dia */
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    TEST_ASSERT_EQUAL_HEX8(0, acc_week_mask(&a, DAY));
    acc_gesture(&a, DAY); /* llega la hora: el pegamento repite el gesto con su dia */
    TEST_ASSERT_EQUAL_HEX8(0x01, acc_week_mask(&a, DAY));
    acc_tick(&a, 10, DAY, 10, true);
    TEST_ASSERT_EQUAL_UINT32(1, acc_hist_secs(&a, "297")); /* y hoy cuenta */
}

/* --------------------------------------------------------------- guardar */

TEST_CASE("acc: restaurar lo guardado; basura = estado inicial", "[acc]")
{
    fresh();
    baby("353", 0);
    acc_gesture(&a, DAY);
    acc_tick(&a, 1, DAY, 10, true);
    acc_persist_t p = a.p;
    acc_restore(&a, &p, 7, 100);
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WITH, acc_phase(&a));
    TEST_ASSERT_EQUAL_UINT32(1, acc_hist_secs(&a, "353"));
    TEST_ASSERT_EQUAL(0, a.n_seen); /* la tabla se rellena con los retenidos */

    p.version = 99;
    acc_restore(&a, &p, 7, 100);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    TEST_ASSERT_EQUAL(0, a.p.n_hist);

    p = a.p;
    p.phase = 77;
    acc_restore(&a, &p, 7, 100);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
}

/* ------------------------------------------------------ unidad de muestra */

static void showcase(void)
{
    fresh();
    acc_set_showcase(&a, true);
}

TEST_CASE("acc muestra: el bebe sale y salta en el acto a otro", "[acc]")
{
    showcase();
    baby("353", 0);
    acc_gesture(&a, DAY);
    baby("297", 0);
    uint32_t r = acc_seen_update(&a, "353", false, false, 1000); /* sacan al bebe */
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}

TEST_CASE("acc muestra: se va a casa, sin despedida", "[acc]")
{
    showcase();
    baby("353", 0);
    baby("297", 0);
    uint32_t r = acc_seen_update(&a, "353", false, true, 100);
    TEST_ASSERT_TRUE(r & ACC_R_SWITCH);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc muestra: sin otro bebe busca y elige al primero que llegue", "[acc]")
{
    showcase();
    baby("353", 0);
    free_("353", 100);
    TEST_ASSERT_EQUAL(TWIN_ACC_SEARCHING, acc_phase(&a));
    TEST_ASSERT_EQUAL_STRING("", acc_current(&a));
    baby("353", 200); /* el mismo, si vuelve, tambien vale */
    TEST_ASSERT_EQUAL_STRING("353", acc_current(&a));
    baby("297", 300);
    free_("353", 400);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc muestra: nunca elige España", "[acc]")
{
    showcase();
    baby("353", 0);
    acc_exclude(&a, "ES1", 0); /* el pegamento la excluye por el pais antes de verla */
    free_("353", 100);
    TEST_ASSERT_EQUAL_STRING("", acc_current(&a));
}

TEST_CASE("acc muestra: al encenderla sale del fin de estancia y de la despedida", "[acc]")
{
    fresh();
    baby("353", 0);
    baby("297", 0);
    free_("353", 100);
    TEST_ASSERT_EQUAL(TWIN_ACC_ENDING, acc_phase(&a));
    acc_set_showcase(&a, true);
    acc_tick(&a, 101, DAY, 12, false);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));

    fresh();
    baby("353", 0);
    baby("297", 0);
    acc_seen_update(&a, "353", false, true, 100);
    TEST_ASSERT_EQUAL(TWIN_ACC_FAREWELL, acc_phase(&a));
    acc_set_showcase(&a, true);
    acc_tick(&a, 101, ACC_NO_DAY, -1, false); /* aunque no haya hora */
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
}

TEST_CASE("acc muestra: la actual no llega tras reiniciar, otra en el acto", "[acc]")
{
    fresh();
    baby("TEST-x", 0);
    acc_persist_t p = a.p;
    acc_restore(&a, &p, 7, 100);
    acc_set_showcase(&a, true);
    acc_hold_pick(&a, 105);
    baby("297", 101);
    acc_tick(&a, 105, DAY, 10, false);
    TEST_ASSERT_EQUAL_STRING("297", acc_current(&a));
    TEST_ASSERT_EQUAL(TWIN_ACC_WAITING, acc_phase(&a));
}
