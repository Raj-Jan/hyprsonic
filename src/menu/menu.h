#pragma once
#include <stdint.h>

typedef struct _cairo_surface cairo_surface_t;
typedef struct _PangoFontDescription PangoFontDescription;

typedef enum {

	button_firmware,
	button_logout,
	button_hibernate,
	button_reboot,
	button_shutdown,

    button_count,
    ui_start = button_count - 1,

	ui_calendar,
	ui_list,

	ui_count,

} menu_ui_t;

typedef struct menu_s {

/* =================== timings      =================== */

    struct {
		uint32_t dur_wayland;
		uint32_t dur_input;
		uint32_t dur_update_tick1;
		uint32_t dur_update_tick2;
		uint32_t dur_drawing;

		uint16_t cnt_process;
		uint16_t cnt_drawing;

    } debug;

/* =================== dirty        =================== */

	uint64_t dirty;

/* =================== buttons      =================== */

	uint32_t button_press;
	uint32_t button_hover;

	uint8_t ratio_press[button_count];
	uint8_t ratio_hover[button_count];

/* =================== show list    =================== */

	char* show_titles;

/* =================== cairo   XXB =================== */

	struct {
		PangoFontDescription *font;

		cairo_surface_t *surf;
	} draw;

	uint8_t date_weekday : 4;
	uint8_t date_month : 4;
	uint8_t date_day;
	uint16_t date_year;

} menu_t;

void menu_set_dirty(menu_t *menu, int i);
void menu_set_hover(menu_t *menu, int i);
void menu_set_activ(menu_t *menu, int i, int val);

int    menu_get_dirty(menu_t *menu, int i);
double menu_get_press(menu_t *menu, int i);
double menu_get_hover(menu_t *menu, int i);
