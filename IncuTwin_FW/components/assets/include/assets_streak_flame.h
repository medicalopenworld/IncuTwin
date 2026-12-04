/* Llama de racha (tools/data/streak_flame.json) — Generado por tools/gen_streak_flame.py, NO editar. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Filas de caracteres: '.' transparente, 'o' contorno, 'O' llama, 'Y' nucleo */
#define STREAK_FLAME_W 7
#define STREAK_FLAME_H 10
#define STREAK_FLAME_SCALE 2 /* px del aparato por pixel de la llama */
#define STREAK_FLAME_COL_OUTLINE 0xFFFFF8ECu
#define STREAK_FLAME_COL_FLAME   0xFFF28C28u
#define STREAK_FLAME_COL_CORE    0xFFFFD45Cu

extern const char *const STREAK_FLAME_ROWS[STREAK_FLAME_H];

#ifdef __cplusplus
}
#endif
