/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */
#include "assets_streak_flame.h"

static const char *const SF_S0[] = { "..o..", ".oOo.", ".oOo.", "oOOOo", "oOYOo", "oOYOo", "oOYOo", ".ooo." };
static const char *const SF_S1[] = { ".o...", "oOo..", ".oOo.", "oOOOo", "oOYOo", "oOYOo", "oOYOo", ".ooo." };
static const char *const SF_S2[] = { "..o..", ".oOo.", ".oYo.", "oOYOo", "oOYOo", "oOYOo", "oOYOo", ".ooo." };
static const char *const SF_S3[] = { "...o.", "..oOo", ".oOo.", "oOOOo", "oOYOo", "oOYOo", "oOYOo", ".ooo." };
static const char *const SF_M0[] = { "...o...", "..oOo..", "..oOo..", ".oOOOo.", ".oOYOo.", "oOOYOOo", "oOYYYOo", "oOYYYOo", ".oOYOo.", "..ooo.." };
static const char *const SF_M1[] = { "..o....", ".oOo...", "..oOo..", ".oOOOo.", ".oOOOo.", "oOOYOOo", "oOOYYOo", "oOYYYOo", ".oOYOo.", "..ooo.." };
static const char *const SF_M2[] = { "...o...", "..oOo..", "..oOo..", ".oOYOo.", ".oOYOo.", "oOYYYOo", "oOYYYOo", "oOYYYOo", ".oOYOo.", "..ooo.." };
static const char *const SF_M3[] = { "....o..", "...oOo.", "..oOo..", ".oOOOo.", ".oOYOo.", "oOOYOOo", "oOYYOOo", "oOYYYOo", ".oOYOo.", "..ooo.." };
static const char *const SF_L0[] = { "....o....", "...oOo...", "...oOo...", "..oOOOo..", "..oOYOo..", ".oOOYOOo.", ".oOYYYOo.", "oOOYYYOOo", "oOYYYYYOo", "oOYYYYYOo", ".oOYYYOo.", "..ooooo.." };
static const char *const SF_L1[] = { "...o.....", "..oOo....", "...oOo...", "..oOOOo..", "..oOOOo..", ".oOOYOOo.", ".oOOYYOo.", "oOOYYYOOo", "oOYYYYYOo", "oOYYYYYOo", ".oOYYYOo.", "..ooooo.." };
static const char *const SF_L2[] = { "....o....", "...oOo...", "...oOo...", "..oOYOo..", "..oOYOo..", ".oOYYYOo.", ".oOYYYOo.", "oOYYYYYOo", "oOYYYYYOo", "oOYYYYYOo", ".oOYYYOo.", "..ooooo.." };
static const char *const SF_L3[] = { ".....o...", "....oOo..", "...oOo...", "..oOOOo..", "..oOYOo..", ".oOOYOOo.", ".oOYYOOo.", "oOOYYYOOo", "oOYYYYYOo", "oOYYYYYOo", ".oOYYYOo.", "..ooooo.." };
static const char *const SF_K0[] = { ".o.", "oYo", ".o." };
static const char *const SF_K1[] = { "..o..", ".oYo.", "oYYYo", ".oYo.", "..o.." };
static const char *const SF_K2[] = { "o...o", ".oYo.", "oYYYo", ".oOo.", "..o.." };

const streak_flame_size_t STREAK_FLAME_SIZES[STREAK_FLAME_N_SIZES] = {
    { 3, 4, { { 5, 8, SF_S0 }, { 5, 8, SF_S1 }, { 5, 8, SF_S2 }, { 5, 8, SF_S3 } } }, /* S */
    { 7, 4, { { 7, 10, SF_M0 }, { 7, 10, SF_M1 }, { 7, 10, SF_M2 }, { 7, 10, SF_M3 } } }, /* M */
    { 14, 4, { { 9, 12, SF_L0 }, { 9, 12, SF_L1 }, { 9, 12, SF_L2 }, { 9, 12, SF_L3 } } }, /* L */
};
const streak_flame_frame_t STREAK_FLAME_SPARK[STREAK_FLAME_N_SPARK] = { { 3, 3, SF_K0 }, { 5, 5, SF_K1 }, { 5, 5, SF_K2 } };
const uint8_t STREAK_FLAME_ORDER[STREAK_FLAME_N_ORDER] = { 0, 1, 0, 2, 3, 2, 0, 3, 1, 2 };
const int8_t STREAK_FLAME_JITTER[STREAK_FLAME_N_ORDER] = { 0, 20, -10, 30, -20, 10, 0, -30, 20, -10 };
