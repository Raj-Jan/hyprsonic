#pragma once
#include <stdint.h>

void update(double x, double y);
void draw();

void draw_cover_load(const char* name);
void draw_cover_conv(const char* name, void* data, uint32_t w, uint32_t h);
void create_draw(uint32_t w, uint32_t h, int fd);
