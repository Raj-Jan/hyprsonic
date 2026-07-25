#pragma once
#include <stdint.h>

typedef struct core_s core_t;

void core_draw_create(core_t *core, uint32_t w, uint32_t h, void *data);
void core_draw_delete(core_t *core, void **data);

void core_draw_update(core_t *core, double x, double y);
void core_draw_render(core_t *core);

void core_draw_load_song(core_t *core, const char* name);
void core_draw_conv_song(
	core_t *core, const char* name, void* data, uint32_t w, uint32_t h);