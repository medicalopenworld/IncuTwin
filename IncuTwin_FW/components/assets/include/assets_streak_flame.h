/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Un fotograma: filas de caracteres ('.' transparente, 'o' contorno, 'O' llama, 'Y' nucleo) */
typedef struct { uint8_t w, h; const char *const *rows; } streak_flame_frame_t;
typedef struct { uint8_t min_days; uint8_t n; streak_flame_frame_t frames[4]; } streak_flame_size_t;

#define STREAK_FLAME_N_SIZES 3 /* S, M, L */
#define STREAK_FLAME_N_SPARK 3
#define STREAK_FLAME_N_ORDER 10
#define STREAK_FLAME_BOTTOM_Y 12 /* ultima fila, en px del corazon de 18x16 */
#define STREAK_FLAME_CENTER_X 9
#define STREAK_FLAME_COL_OUTLINE 0xFFFFF8ECu
#define STREAK_FLAME_COL_FLAME   0xFFF28C28u
#define STREAK_FLAME_COL_CORE    0xFFFFD45Cu
/* Aspecto (paleta de STREAK_FLAME_PAL: contorno, llama, nucleo) */
typedef enum { STREAK_LOOK_GREY = 0, STREAK_LOOK_ORANGE, STREAK_LOOK_BLUE, STREAK_LOOK_PERFECT, STREAK_FLAME_N_LOOKS } streak_flame_look_t;
#define STREAK_FLAME_N_SPARKLE 2 /* destellos de la semana perfecta: 3x3, 'g' oro, 'w' claro */
#define STREAK_FLAME_COL_GOLD    0xFFF5B700u
#define STREAK_FLAME_COL_GLINT   0xFFFFF4C2u
#define STREAK_FLAME_SPARKLE_MS 280
#define STREAK_FLAME_GLOW_MS 1600 /* azul: alterna STREAK_FLAME_GLOW muy despacio */
#define STREAK_FLAME_FRAME_MS 140
#define STREAK_FLAME_NIGHT_MS 300
#define STREAK_FLAME_JUMP_SCALE_X10 14
#define STREAK_FLAME_JUMP_UP_MS 200
#define STREAK_FLAME_JUMP_DOWN_MS 300
#define STREAK_FLAME_TEXT_MS 1200
#define STREAK_FLAME_SPARK_MS 120

extern const streak_flame_size_t STREAK_FLAME_SIZES[STREAK_FLAME_N_SIZES];
extern const streak_flame_frame_t STREAK_FLAME_SPARK[STREAK_FLAME_N_SPARK];
extern const uint8_t STREAK_FLAME_ORDER[STREAK_FLAME_N_ORDER];
extern const int8_t STREAK_FLAME_JITTER[STREAK_FLAME_N_ORDER];
extern const uint32_t STREAK_FLAME_PAL[STREAK_FLAME_N_LOOKS][3];
extern const char *const *const STREAK_FLAME_SPARKLE[STREAK_FLAME_N_SPARKLE];
/* centro de cada destello (x, y) en px del corazon de 18x16, por tamaño */
extern const int8_t STREAK_FLAME_SPARKLE_POS[STREAK_FLAME_N_SIZES][2][2];
extern const uint8_t STREAK_FLAME_GLOW[2];

#ifdef __cplusplus
}
#endif
