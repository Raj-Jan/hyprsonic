#pragma once
#include <stdint.h>

typedef enum {

/* ------------------------------  button  ------------------------------ */

	button_panel_beg = -1,

	button_panel_power,

	button_panel_apps,
	button_panel_apps_0 = button_panel_apps + 0,
	button_panel_apps_1 = button_panel_apps + 1,
	button_panel_apps_2 = button_panel_apps + 2,
	button_panel_apps_3 = button_panel_apps + 3,
	button_panel_apps_4 = button_panel_apps + 4,
	button_panel_apps_5 = button_panel_apps + 5,
	button_panel_apps_6 = button_panel_apps + 6,
	button_panel_apps_7 = button_panel_apps + 7,

	button_panel_player,
	button_panel_player_l = button_panel_player + 0,
	button_panel_player_m = button_panel_player + 1,
	button_panel_player_r = button_panel_player + 2,

	button_panel_ws,
	button_panel_ws_0 = button_panel_ws + 0,
	button_panel_ws_1 = button_panel_ws + 1,
	button_panel_ws_2 = button_panel_ws + 2,
	button_panel_ws_3 = button_panel_ws + 3,
	button_panel_ws_4 = button_panel_ws + 4,
	button_panel_ws_5 = button_panel_ws + 5,
	button_panel_ws_6 = button_panel_ws + 6,
	button_panel_ws_7 = button_panel_ws + 7,
	button_panel_ws_8 = button_panel_ws + 8,
	button_panel_ws_9 = button_panel_ws + 9,

	button_panel_end,
	button_power_beg = button_panel_end - 1,

	button_power_firmware,
	button_power_reboot,
	button_power_shutdown,

	button_power_end,

	button_end = 32,

/* ------------------------------   rest   ------------------------------ */

	ui_panel_beg = button_end - 1,
	
	ui_panel_player_text,
	ui_panel_player_progress,
	ui_panel_player_cover,
	ui_panel_player_cover_new,

	ui_panel_meter_usage,
	ui_panel_meter_usage_home	= (ui_panel_meter_usage + 0),
	ui_panel_meter_usage_root	= (ui_panel_meter_usage + 1),
	ui_panel_meter_usage_ram	= (ui_panel_meter_usage + 2),
	ui_panel_meter_usage_cpu	= (ui_panel_meter_usage + 3),
	ui_panel_meter_usage_gpu	= (ui_panel_meter_usage + 4),

	ui_panel_meter_value,
	ui_panel_meter_value_home	= (ui_panel_meter_value + 0),
	ui_panel_meter_value_root	= (ui_panel_meter_value + 1),
	ui_panel_meter_value_ram	= (ui_panel_meter_value + 2),
	ui_panel_meter_value_cpu	= (ui_panel_meter_value + 3),
	ui_panel_meter_value_gpu	= (ui_panel_meter_value + 4),

	ui_panel_time,
	ui_panel_date,

	ui_panel_end,

/* ------------------------------   mask   ------------------------------ */

#define make_mask(beg, end) ((1ul << (end - beg - 1)) - 1) << (beg + 1)

	mask_panel_button = make_mask(button_panel_beg, button_panel_end),
	mask_panel_ui = make_mask(ui_panel_beg, ui_panel_end),
	mask_panel = mask_panel_button | mask_panel_ui,

#undef make_mask

} ui_t;

typedef struct {

    uint64_t change;
    uint64_t prev;

/* ------------------------------   time   ------------------------------ */

	uint8_t time_minute;
	uint8_t time_hour;

	uint8_t date_weekday : 4;
	uint8_t date_month : 4;
	uint8_t date_day;

/* ------------------------------  button  ------------------------------ */

	uint32_t button_press;
	uint32_t button_hover;
	uint32_t button_activ;

	uint8_t ratio_press[32];
	uint8_t ratio_hover[32];
	uint8_t ratio_activ[32];

/* ------------------------------  system  ------------------------------ */

	float usage_target[5];
	float usage_current[5];
	float usage_last[5];

	float value_target[5];
	float value_current[5];
	float value_last[5];

	uint64_t cpu_used;
	uint64_t cpu_total;

/* ------------------------------    ws    ------------------------------ */

	float workspace_dst;
	float workspace_pos;
	float workspace_vel;
	float workspace_pre;

/* ------------------------------  player  ------------------------------ */

	char *player_url;
	char *player_artist;
	char *player_title;

	float player_current;
	float player_target;

/* ------------------------------ hyprland ------------------------------ */

	uint32_t hyprland_open_count[10];
	uint32_t hyprland_apps_count[8];

	uint32_t hyprland_count;
	uint32_t hyprland_limit;

	struct {
		uint64_t addr;
		uint8_t application;
		uint8_t workspace;
	} *hyprland_list;
	
/* ------------------------------   dbus   ------------------------------ */

	void *dbus_conn;

/* ------------------------------  thread  ------------------------------ */

	int thread_write;
	int thread_read;

} core_t;

int  core_get_change(core_t *core, uint32_t i);
void core_set_change(core_t *core, uint32_t i);

void button_set_activ(core_t *core, int i, int val);
int  button_get_activ(core_t *core, int i);

void button_set_hover(core_t *core, int i, int val);
int  button_get_hover(core_t *core, int i);
