#pragma once
#include <stdint.h>

typedef struct menu_s menu_t;

void menu_draw_create(menu_t *menu, uint32_t w, uint32_t h, void *data);
void menu_draw_delete(menu_t *menu, void **data);

void menu_draw_update(menu_t *menu, double x, double y);
void menu_draw_render(menu_t *menu);
