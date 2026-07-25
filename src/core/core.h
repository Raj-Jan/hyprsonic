#pragma once
#include <stdint.h>

typedef struct _cairo_surface cairo_surface_t;
typedef struct _PangoFontDescription PangoFontDescription;
typedef struct DBusConnection DBusConnection;

typedef enum {

    button_menu,

	button_apps,
	button_apps_0 = button_apps + 0,
	button_apps_1 = button_apps + 1,
	button_apps_2 = button_apps + 2,
	button_apps_3 = button_apps + 3,
	button_apps_4 = button_apps + 4,
	button_apps_5 = button_apps + 5,
	button_apps_6 = button_apps + 6,
	button_apps_7 = button_apps + 7,

    button_song,
    button_song_left = button_song + 0,
    button_song_right = button_song + 1,
    button_song_middle = button_song + 2,

	button_ws,
	button_ws_0 = button_ws + 0,
	button_ws_1 = button_ws + 1,
	button_ws_2 = button_ws + 2,
	button_ws_3 = button_ws + 3,
	button_ws_4 = button_ws + 4,
	button_ws_5 = button_ws + 5,
	button_ws_6 = button_ws + 6,
	button_ws_7 = button_ws + 7,
	button_ws_8 = button_ws + 8,
	button_ws_9 = button_ws + 9,

    button_count,
    ui_start = button_count - 1,

    ui_song_text,
    ui_song_cover,
    ui_song_cover_over,
    ui_song_position,

	ui_ws_current,

    ui_system_usage,
    ui_system_usage_home = ui_system_usage + 0,
    ui_system_usage_root = ui_system_usage + 1,
    ui_system_usage_ram = ui_system_usage + 2,
    ui_system_usage_cpu = ui_system_usage + 3,
    ui_system_usage_gpu = ui_system_usage + 4,

    ui_system_value,
    ui_system_value_home = ui_system_value + 0,
    ui_system_value_root = ui_system_value + 1,
    ui_system_value_ram = ui_system_value + 2,
    ui_system_value_cpu = ui_system_value + 3,
    ui_system_value_gpu = ui_system_value + 4,

    ui_time,
    ui_date,

	ui_count,

} core_ui_t;

typedef struct core_s {

/* =================== timings  32B =================== */

	struct {
		uint32_t dur_wayland;
		uint32_t dur_input;
		uint32_t dur_update_tick1;
		uint32_t dur_update_tick2;
		uint32_t dur_drawing;
		uint32_t dur_hyprland;
		uint32_t dur_dbus;

		uint8_t cnt_process;
		uint8_t cnt_drawing;
		uint8_t cnt_hyprland;
		uint8_t cnt_dbus;
	} debug;

/* =================== dirty     8B =================== */

	uint64_t dirty;

/* =================== buttons  78B =================== */

	uint32_t button_press;
	uint32_t button_hover;
	uint32_t button_activ;

	uint8_t ratio_press[button_count];
	uint8_t ratio_hover[button_count];
	uint8_t ratio_activ[button_count];

/* =================== system  132B =================== */

	float system_value[5];
	float system_usage[5];

	float system_value_last[5];
	float system_usage_last[5];

	float system_value_curr[5];
	float system_usage_curr[5];

	uint64_t system_cpu_total;
	uint64_t system_cpu_used;

/* =================== song    256B =================== */

    DBusConnection *player_conn;

	uint32_t player_duration;
	uint32_t player_position;

	char player_text[248];

/* =================== time+date 4B =================== */

	uint8_t time_minute;
	uint8_t time_hour;

	uint8_t date_weekday : 4;
	uint8_t date_month : 4;
	uint8_t date_day;

/* =================== worker   12B =================== */

	int task_read;
	int task_write;
	void* task_result;

/* =================== cairo   XXB =================== */

	struct {
		PangoFontDescription *font;

		cairo_surface_t *surf;
		cairo_surface_t *icon[13];
		cairo_surface_t *song;
	} draw;

/* =================== hyprland XB =================== */

	float workspace_dst;
	float workspace_pos;
	float workspace_vel;
	
	uint32_t hyprland_open_count[10];
	uint32_t hyprland_apps_count[8];

	uint32_t hyprland_count;
	uint32_t hyprland_limit;

	struct {
		uint64_t addr;
		uint8_t application;
		uint8_t workspace;
	} *hyprland_list;

} core_t;

void core_set_dirty(core_t *core, int i);
void core_set_hover(core_t *core, int i);
void core_set_activ(core_t *core, int i, int val);
void core_nul_activ(core_t *core, int i);

int    core_get_dirty(core_t *core, int i);
double core_get_press(core_t *core, int i);
double core_get_hover(core_t *core, int i);
double core_get_activ(core_t *core, int i);
int    core_get_playing(core_t *core);