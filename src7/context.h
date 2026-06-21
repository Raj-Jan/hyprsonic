#pragma once
#include <stdint.h>

#define WIDTH_POWER 40.0

#define OFFSET_POWER 18.0
#define OFFSET_TRAY 90.0
#define OFFSET_PLAYER 30.0
#define OFFSET_CLOCK 28.0
#define OFFSET_DIAG 28.0

#define SPACING_TRAY 16.0
#define SPACING_WORKSPACES 12.0
#define SPACING_DIAG 12.0

typedef enum {
	button_power,

	button_apps,
	button_apps_0 = button_apps + 0,
	button_apps_1 = button_apps + 1,
	button_apps_2 = button_apps + 2,
	button_apps_3 = button_apps + 3,
	button_apps_4 = button_apps + 4,
	button_apps_5 = button_apps + 5,
	button_apps_6 = button_apps + 6,
	button_apps_7 = button_apps + 7,

	button_player,
	button_player_l = button_player + 0,
	button_player_m = button_player + 1,
	button_player_r = button_player + 2,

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

	button_pressed = button_count + 0,

} button_t;

typedef enum {
	metric_home,
	metric_root,
	metric_ram,
	metric_cpu,
	metric_gpu,

	metric_count,
} metric_t;

typedef struct {
	uint32_t button_hover;
	uint32_t button_activ;

	uint8_t ratio_hover[button_count];
	uint8_t ratio_press[button_count];
	uint8_t ratio_activ[button_count];

	float usage_current[metric_count];
	float value_current[metric_count];
	float usage_target[metric_count];
	float value_target[metric_count];

	float player_loading;
	float player_current;
	float player_target;
	char* player_artist;
	char* player_title;

	uint64_t cpu_used;
	uint64_t cpu_total;

	float workspace_dst;
	float workspace_pos;
	float workspace_vel;

	uint32_t clock_time;

	uint8_t clock_time_second;
	uint8_t clock_time_minute;
	uint8_t clock_time_hour;
	uint8_t clock_date_weekday;
	uint8_t clock_date_month;
	uint8_t clock_date_day;
} context_t;

extern context_t context;

static inline void button_flip_hover(button_t i)
{
	context.button_hover ^= (1u << i);
}
static inline void button_flip_activ(button_t i)
{
	context.button_activ ^= (1u << i);
}

static inline int button_get_hover(button_t i)
{
	return context.button_hover & (1u << i);
}
static inline int button_get_activ(button_t i)
{
	return context.button_activ & (1u << i);
}

static inline double button_get_color(button_t i,
	double color, double hover, double press, double activ)
{
	const double r_activ = (context.ratio_activ[i] / 255.0);
	const double r_hover = (context.ratio_hover[i] / 255.0);
	const double r_press = (context.ratio_press[i] / 255.0);

	color = (1 - r_activ) * color + r_activ * activ;
	color = (1 - r_hover) * color + r_hover * hover;
	color = (1 - r_press) * color + r_press * press;
	return color;
}
