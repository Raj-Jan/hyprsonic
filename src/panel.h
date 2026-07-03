#pragma once
#include "main.h"

typedef struct {

    void *cr_back;
    void *cr_surf;
	void *cr_misc[4];
	void *cr_icon[9];
    void *cr_cover;
    void *cr;
    
	void *font_desc;
	void *font_layout;

} panel_t;

void panel_create(core_t *core, panel_t* panel,
    void* data, uint32_t w, uint32_t h);
void panel_delete(core_t *core, panel_t* panel);

long panel_render(core_t *core, panel_t* panel);
void panel_update(core_t *core, panel_t* panel, double x, double y);

void panel_load_cover(panel_t *panel, const char* name);
void panel_conv_cover(
	panel_t *panel, const char* name, void* data, uint32_t w, uint32_t h);
