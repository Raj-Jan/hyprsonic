#pragma once
#include <stdint.h>

typedef enum {
	panel_button_power,

	panel_button_apps,
	panel_button_apps_0 = panel_button_apps + 0,
	panel_button_apps_1 = panel_button_apps + 1,
	panel_button_apps_2 = panel_button_apps + 2,
	panel_button_apps_3 = panel_button_apps + 3,
	panel_button_apps_4 = panel_button_apps + 4,
	panel_button_apps_5 = panel_button_apps + 5,
	panel_button_apps_6 = panel_button_apps + 6,
	panel_button_apps_7 = panel_button_apps + 7,

	panel_button_player,
	panel_button_player_l = panel_button_player + 0,
	panel_button_player_m = panel_button_player + 1,
	panel_button_player_r = panel_button_player + 2,

	panel_button_ws,
	panel_button_ws_0 = panel_button_ws + 0,
	panel_button_ws_1 = panel_button_ws + 1,
	panel_button_ws_2 = panel_button_ws + 2,
	panel_button_ws_3 = panel_button_ws + 3,
	panel_button_ws_4 = panel_button_ws + 4,
	panel_button_ws_5 = panel_button_ws + 5,
	panel_button_ws_6 = panel_button_ws + 6,
	panel_button_ws_7 = panel_button_ws + 7,
	panel_button_ws_8 = panel_button_ws + 8,
	panel_button_ws_9 = panel_button_ws + 9,

	panel_button_count,

	panel_button_pressed = panel_button_count + 0,

} panel_button_t;

typedef struct {

	void *cr_surf;
	void *cr_back;
	void *cr_icon[8];
	void *cr;

	void *font_desc;
	void *font_layout;

	uint64_t cpu_used;
	uint64_t cpu_total;

	uint64_t dirty;

	uint32_t button_hover;
	uint32_t button_activ;

	uint8_t ratio_hover[panel_button_count];
	uint8_t ratio_press[panel_button_count];
	uint8_t ratio_activ[panel_button_count];

	uint8_t time_minute;
	uint8_t time_hour;

	uint8_t date_weekday : 4;
	uint8_t date_month : 4;
	uint8_t date_day;

	float usage_target[5];
	float value_target[5];

	float usage_last[5];
	float value_last[5];

	float usage_current[5];
	float value_current[5];
} panel_t;

void panel_create(panel_t *panel, uint32_t w, uint32_t h, int fd);
void panel_delete(panel_t *panel);

int panel_render(panel_t *panel, uint32_t w, uint32_t h);
void panel_update(panel_t *panel, double x, double y);

void panel_set_time(panel_t *panel, uint8_t minute, uint8_t hour);
void panel_set_date(panel_t *panel, uint8_t weekday, uint8_t month, uint8_t day);

void panel_flip_hover(panel_t *panel, panel_button_t i);
void panel_flip_activ(panel_t *panel, panel_button_t i);

int panel_get_hover(panel_t *panel, panel_button_t i);
int panel_get_activ(panel_t *panel, panel_button_t i);
