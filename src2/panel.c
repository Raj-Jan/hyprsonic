#include "panel.h"

#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include "gen/svg-icon.h"

#include <sys/mman.h>

#define rgb_create(hex) \
	((double)((hex >> 0x10) & 0xFF) / 0xFF), \
	((double)((hex >> 0x08) & 0xFF) / 0xFF), \
	((double)((hex >> 0x00) & 0xFF) / 0xFF)

#define OFFSET_POWER 18.0
#define OFFSET_APPS 90.0
#define OFFSET_PLAYER 30.0
#define OFFSET_CLOCK 28.0
#define OFFSET_METERS 12.0

#define SPACING_APPS 16.0
#define SPACING_WORKSPACES 12.0
#define SPACING_METERS 12.0

typedef enum {
	panel_dirty_power,

	panel_dirty_apps,
	panel_dirty_apps_0 = panel_dirty_apps + 0,
	panel_dirty_apps_1 = panel_dirty_apps + 1,
	panel_dirty_apps_2 = panel_dirty_apps + 2,
	panel_dirty_apps_3 = panel_dirty_apps + 3,
	panel_dirty_apps_4 = panel_dirty_apps + 4,
	panel_dirty_apps_5 = panel_dirty_apps + 5,
	panel_dirty_apps_6 = panel_dirty_apps + 6,
	panel_dirty_apps_7 = panel_dirty_apps + 7,

	panel_dirty_player,
	panel_dirty_player_l = panel_dirty_player + 0,
	panel_dirty_player_m = panel_dirty_player + 1,
	panel_dirty_player_r = panel_dirty_player + 2,

	panel_dirty_ws,
	panel_dirty_ws_0 = panel_dirty_ws + 0,
	panel_dirty_ws_1 = panel_dirty_ws + 1,
	panel_dirty_ws_2 = panel_dirty_ws + 2,
	panel_dirty_ws_3 = panel_dirty_ws + 3,
	panel_dirty_ws_4 = panel_dirty_ws + 4,
	panel_dirty_ws_5 = panel_dirty_ws + 5,
	panel_dirty_ws_6 = panel_dirty_ws + 6,
	panel_dirty_ws_7 = panel_dirty_ws + 7,
	panel_dirty_ws_8 = panel_dirty_ws + 8,
	panel_dirty_ws_9 = panel_dirty_ws + 9,

	panel_dirty_meter_usage,
	panel_dirty_meter_usage_home	= (panel_dirty_meter_usage + 0),
	panel_dirty_meter_usage_root	= (panel_dirty_meter_usage + 1),
	panel_dirty_meter_usage_ram		= (panel_dirty_meter_usage + 2),
	panel_dirty_meter_usage_cpu		= (panel_dirty_meter_usage + 3),
	panel_dirty_meter_usage_gpu		= (panel_dirty_meter_usage + 4),

	panel_dirty_meter_value,
	panel_dirty_meter_value_home	= (panel_dirty_meter_value + 0),
	panel_dirty_meter_value_root	= (panel_dirty_meter_value + 1),
	panel_dirty_meter_value_ram		= (panel_dirty_meter_value + 2),
	panel_dirty_meter_value_cpu		= (panel_dirty_meter_value + 3),
	panel_dirty_meter_value_gpu		= (panel_dirty_meter_value + 4),

	panel_dirty_time,
	panel_dirty_date,
	
} panel_dirty_t;

static double panel_get_color(panel_t *panel, panel_button_t i,
	double color, double hover, double press, double activ)
{
	const double r_activ = (panel->ratio_activ[i] / 255.0);
	const double r_hover = (panel->ratio_hover[i] / 255.0);
	const double r_press = (panel->ratio_press[i] / 255.0);

	color = (1 - r_activ) * color + r_activ * activ;
	color = (1 - r_hover) * color + r_hover * hover;
	color = (1 - r_press) * color + r_press * press;
	return color;
}

static void cairo_set_font(panel_t *panel, double size, PangoWeight weight)
{
	pango_font_description_set_absolute_size(panel->font_desc, size * PANGO_SCALE);
	pango_font_description_set_weight(panel->font_desc, weight);
	pango_layout_set_font_description(panel->font_layout, panel->font_desc);
}

static void background_gradient(cairo_t *cr, uint32_t w, uint32_t h)
{
	cairo_pattern_t* pattern = cairo_pattern_create_linear(0.0, 0.0, 0.0, h);

	cairo_pattern_add_color_stop_rgba(pattern, 0.0, rgb_create(0x232334), 1.0);
	cairo_pattern_add_color_stop_rgba(pattern, 1.0, rgb_create(0x313244), 1.0);

	cairo_rectangle(cr, 0, 0, w, h);

	cairo_set_source(cr, pattern);
	cairo_fill(cr);

	cairo_pattern_destroy(pattern);
}
static void background_player(cairo_t *cr, double spread)
{
	double x = spread * (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER)
		+ 8 * (40 + SPACING_APPS);

	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	cairo_set_source_rgb(cr, rgb_create(0x585B70));
	cairo_set_line_width(cr, 16.0);

	cairo_move_to(cr, x + 47.0 + 8.0, 28.0);
	cairo_line_to(cr, x + 47.0 - 8.0 + 96.0, 28.0);
	cairo_stroke(cr);

	cairo_set_source_rgb(cr, rgb_create(0x1E1E2E));
	cairo_set_line_width(cr, 2.0);

	cairo_move_to(cr, x + 47.0 + 32.0, 22.0);
	cairo_line_to(cr, x + 47.0 + 32.0, 34.0);
	cairo_move_to(cr, x + 47.0 + 64.0, 22.0);
	cairo_line_to(cr, x + 47.0 + 64.0, 34.0);
	cairo_stroke(cr);

	cairo_set_source_rgb(cr, rgb_create(0x45475A));
	cairo_set_line_width(cr, 8.0);

	cairo_move_to(cr, x + 153.0 + 4.0, 28.0);
	cairo_line_to(cr, x + 153.0 - 4.0 + 200.0, 28.0);
	cairo_stroke(cr);
}
static void background_workspaces(cairo_t *cr, double spread)
{
	cairo_set_source_rgb(cr, rgb_create(0x45475A));
	cairo_set_line_width(cr, 16.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	const double x1 = (spread * 2560.0 - (SPACING_WORKSPACES * 9 + 400.0)) / 2.0;
	const double x2 = (spread * 2560.0 + (SPACING_WORKSPACES * 9 + 400.0)) / 2.0;
	cairo_new_path(cr);
	cairo_move_to(cr, x1, 20.0);
	cairo_line_to(cr, x2, 20.0);
	cairo_stroke(cr);
}
static void background_meters(cairo_t *cr, double spread)
{
	const double p = 1.5707963267948966;

	void (*const diag_svg[])(cairo_t*) = {
		cairo_svg_home_1,
		cairo_svg_root_1,
		cairo_svg_ram_1,
		cairo_svg_cpu_1,
		cairo_svg_gpu_1,
	};
	const uint32_t diag_width[] = { 160, 160, 160, 130, 130 };

	cairo_translate(cr, spread * 2560.0 + SPACING_METERS - OFFSET_METERS, 0.0);

	for (int i = 0; i < 5; i++)
	{
		cairo_translate(cr, -SPACING_METERS - diag_width[i], 0.0);

		diag_svg[i](cr);
		cairo_set_source_rgb(cr, rgb_create(0x6C7086));
		cairo_fill(cr);

		cairo_arc(cr, 56.0, 21.0, 14.0, 1.5 * p, 4.5 * p);
		cairo_set_source_rgb(cr, rgb_create(0x45475A));
		cairo_set_line_width(cr, 4.0);
		cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
		cairo_stroke(cr);
	}
}
static void background(cairo_surface_t *cr_back, uint32_t w, uint32_t h)
{
	cairo_t* cr = cairo_create(cr_back);

	background_gradient(cr, w, h);

	const double scale = h / 40.0;
	const double spread = w / 2560 / scale;

	cairo_identity_matrix(cr);
	cairo_scale(cr, scale, scale);

	background_player(cr, spread);
	background_workspaces(cr, spread);
	background_meters(cr, spread);

	cairo_destroy(cr);
}

static void clear_apps(cairo_t *cr, uint64_t dirty, double spread)
{
	double x = spread * (OFFSET_POWER + OFFSET_APPS);

	for (int i = 0; i < 8; i++)
	{
		if (dirty & (1ul <<panel_dirty_apps))
		{
			cairo_rectangle(cr, x + i * (40.0 + SPACING_APPS), 0.0, 40.0, 40.0);
		}
	}
}
static void clear_meters(cairo_t *cr, uint64_t dirty, double spread)
{
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	cairo_translate(cr, 2560.0 * spread - SPACING_METERS + OFFSET_METERS, 0.0);
	for (int i = 0; i < 5; i++)
	{
		cairo_translate(cr, -SPACING_METERS - width[i], 0.0);

		if (dirty & (1ul << (panel_dirty_meter_usage + i)))
		{
			cairo_rectangle(cr, 36.0, 0, 40.0, 40.0);
		}
		if (dirty & (1ul << (panel_dirty_meter_value + i)))
		{
			cairo_rectangle(cr, 76.0, 0, width[i] - 76.0, 40.0);
		}
	}
}
static void clear_time(cairo_t *cr, uint64_t dirty, double spread)
{
	cairo_translate(cr, -OFFSET_CLOCK * spread, 0.0);

	if (dirty & (1ul << panel_dirty_time))
	{
		cairo_rectangle(cr, 0.0, 0.0, -70.0, 21.0);
	}
}
static void clear_date(cairo_t *cr, uint64_t dirty, double spread)
{
	if (dirty & (1ul << panel_dirty_date))
	{
		cairo_rectangle(cr, 0.0, 21.0, -120.0, 40.0);
	}
}
static void clear(panel_t *panel, double spread)
{
	clear_apps(panel->cr, panel->dirty, spread);
	clear_meters(panel->cr, panel->dirty, spread);
	clear_time(panel->cr, panel->dirty, spread);
	clear_date(panel->cr, panel->dirty, spread);

	cairo_identity_matrix(panel->cr);

	cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	// cairo_set_source_rgb(panel->cr, 1.0, 0.0, 0.0);
	cairo_clip(panel->cr);
	cairo_paint(panel->cr);
	cairo_reset_clip(panel->cr);
}

static void render_power(panel_t *panel, double spread)
{
	cairo_translate(panel->cr, spread * OFFSET_POWER, 0.0);
}
static void render_apps(panel_t *panel, double spread, double scale)
{
	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0x9399b2) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };

	double x0 = (OFFSET_APPS + OFFSET_POWER) * spread;
	for (int i = 0; i < 8; i++)
	{
		if (panel->dirty & (1ul << (panel_dirty_apps + i)))
		{
			cairo_set_source_rgb(panel->cr
				, panel_get_color(panel, panel_button_apps + i,
					basic.r, hover.r, press.r, activ.r)
				, panel_get_color(panel, panel_button_apps + i,
					basic.g, hover.g, press.g, activ.g)
				, panel_get_color(panel, panel_button_apps + i,
					basic.b, hover.b, press.b, activ.b)
			);

			double x = (x0 + i * (40.0 + SPACING_APPS)) * scale;

			cairo_mask_surface(panel->cr, panel->cr_icon[i], x, 0.0);
		}
	}
}
static void render_meters(panel_t *panel, double spread)
{
	const uint32_t color[] = { 0x94E2D5, 0x94E2D5, 0x89B4FA, 0xCBA6F7, 0xCBA6F7 };
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	double dx = spread * (2560.0 - OFFSET_METERS) + SPACING_METERS;
	cairo_translate(panel->cr, dx, 0.0);

	for (int i = 0; i < 5; i++)
	{
		cairo_translate(panel->cr, -SPACING_METERS - width[i], 0.0);

		if (panel->dirty & (1ul << (panel_dirty_meter_value + i)))
		{
			char buffer[9] = {};
			if (i <= 2)
			{
				double value = panel->value_current[i];

				int u = 0;
				for (u = 0; value >= 1000.0; u++)
				{
					value /= 1024.0;
				}

				const char units[] = { 'K', 'M', 'G', 'T' };

				buffer[5] = ' ';
				buffer[6] = units[u];
				buffer[7] = 'B';

				if (value >= 100.0)
				{
					const int v = (int)(value * 10.0);

					buffer[0] = '0' + (v / 1000) % 10;
					buffer[1] = '0' + (v / 100) % 10;
					buffer[2] = '0' + (v / 10) % 10;
					buffer[3] = '.';
					buffer[4] = '0' + v % 10;
				}
				else if (value >= 10.0)
				{
					const int v = (int)(value * 100.0);

					buffer[0] = '0' + (v / 1000) % 10;
					buffer[1] = '0' + (v / 100) % 10;
					buffer[2] = '.';
					buffer[3] = '0' + (v / 10) % 10;
					buffer[4] = '0' + v % 10;
				}
				else
				{
					const int v = (int)(value * 1000.0);

					buffer[0] = '0' + (v / 1000) % 10;
					buffer[1] = '.';
					buffer[2] = '0' + (v / 100) % 10;
					buffer[3] = '0' + (v / 10) % 10;
					buffer[4] = '0' + v % 10;
				}
			}
			else
			{
				buffer[2] = " °C"[0];
				buffer[3] = " °C"[1];
				buffer[4] = " °C"[2];
				buffer[5] = " °C"[3];

				buffer[0] = '0' + ((int)(panel->value_current[i]) / 10);
				buffer[1] = '0' + ((int)(panel->value_current[i]) % 10);
			}

			cairo_set_font(panel, 18.0, PANGO_WEIGHT_NORMAL);

			pango_layout_set_text(panel->font_layout, buffer, -1);

			cairo_move_to(panel->cr, 80.0, 7.0);
			cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
			pango_cairo_show_layout(panel->cr, panel->font_layout);
			cairo_new_path(panel->cr);
		}
		if (panel->dirty & (1ul << (panel_dirty_meter_usage + i)))
		{
			double p = 1.5707963267948966;
			double e = (1 + 2 * panel->usage_current[i] / 100.0) * p;
			cairo_arc(panel->cr, 56.0, 21.0, 14.0, 1.5 * p, 1.5 * e);
			cairo_set_source_rgb(panel->cr, rgb_create(color[i]));
			cairo_set_line_width(panel->cr, 4.0);
			cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_ROUND);
			cairo_stroke(panel->cr);

			const int val = (int)(panel->usage_current[i]);
			char buf[] = {
				'1',
				'0' + (val / 10),
				'0' + (val % 10),
				'\0',
			};
			
			char* str = buf;
			if (val < 10) str++;
			if (val < 100) str++;

			cairo_set_font(panel, 14.0, PANGO_WEIGHT_NORMAL);

			int _w, _h;
			pango_layout_set_text(panel->font_layout, str, -1);
			pango_layout_get_size(panel->font_layout, &_w, &_h);

			double _x = (32.0 - (double)_w / PANGO_SCALE) / 2 + 40.0;
			double _y = (40.0 - (double)_h / PANGO_SCALE) / 2 + 1.5;

			cairo_move_to(panel->cr, _x, _y);
			pango_cairo_show_layout(panel->cr, panel->font_layout);
			cairo_new_path(panel->cr);
		}
	}
}
static void render_time(panel_t *panel, double spread)
{
	cairo_translate(panel->cr, -spread * OFFSET_CLOCK, 0.0);

	if (panel->dirty & (1ul << panel_dirty_time))
	{
		const char time[] = {
			'0' + (panel->time_hour / 10),
			'0' + (panel->time_hour % 10),
			':',
			'0' + (panel->time_minute / 10),
			'0' + (panel->time_minute % 10),
			'\0'
		};

		cairo_set_font(panel, 24.0, PANGO_WEIGHT_SEMIBOLD);
		
		int w, h;
		pango_layout_set_text(panel->font_layout, time, -1);
		pango_layout_get_size(panel->font_layout, &w, &h);

		cairo_move_to(panel->cr, -(double)w / PANGO_SCALE, -6.0);
		cairo_set_source_rgb(panel->cr, rgb_create(0xCDD6F4));
		pango_cairo_show_layout(panel->cr, panel->font_layout);
		cairo_new_path(panel->cr);
	}
}
static void render_date(panel_t *panel, double spread)
{
	if (panel->dirty & (1ul << panel_dirty_date))
	{
		const char clock_days[][8] = {
			"     Sun", 
			"     Mon", 
			"    Tues", 
			"  Wednes", 
			"   Thurs", 
			"     Fri", 
			"   Satur"
		};

		char clock_date[] = "________day, XX/XX";
		for (int i = 0; i < sizeof(*clock_days); i++)
		{
			clock_date[i] = clock_days[panel->date_weekday][i];
		}

		clock_date[sizeof(clock_date) - 6] = '0' + ((panel->date_day / 10));
		clock_date[sizeof(clock_date) - 5] = '0' + ((panel->date_day % 10));
		clock_date[sizeof(clock_date) - 3] = '0' + ((panel->date_month) / 10);
		clock_date[sizeof(clock_date) - 2] = '0' + ((panel->date_month) % 10);

		cairo_set_font(panel, 14.0, PANGO_WEIGHT_NORMAL);
		
		int w, h;
		pango_layout_set_text(panel->font_layout, clock_date, -1);
		pango_layout_get_size(panel->font_layout, &w, &h);

		cairo_move_to(panel->cr, -(double)w / PANGO_SCALE, 19.0);
		cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
		pango_cairo_show_layout(panel->cr, panel->font_layout);
		cairo_new_path(panel->cr);
	}
}
static void render(panel_t *panel, uint32_t w, uint32_t h)
{
	const double scale = h / 40.0;
	const double spread = w / 2560.0 / scale;

	cairo_identity_matrix(panel->cr);
	cairo_scale(panel->cr, scale, scale);
	clear(panel, spread);

	cairo_identity_matrix(panel->cr);
	render_apps(panel, spread, scale);

	cairo_identity_matrix(panel->cr);
	cairo_scale(panel->cr, scale, scale);

	render_power(panel, spread);

	cairo_identity_matrix(panel->cr);
	cairo_scale(panel->cr, scale, scale);

	render_meters(panel, spread);
	render_time(panel, spread);
	render_date(panel, spread);
}

static void animate_buttons(panel_t *panel)
{
	for (int i = 0; i < panel_button_count; i++)
	{
		const int a_hover = panel_get_hover(panel, i) ? 262 : 0;
		const int a_activ = panel_get_activ(panel, i) ? 262 : 0;

		const int d_hover = (a_hover - panel->ratio_hover[i]) / 8u;
		const int d_activ = (a_activ - panel->ratio_hover[i]) / 8u;
		const int d_press =
			(panel_get_hover(panel, panel_button_pressed) && a_hover)
				? (255 - panel->ratio_hover[i])
				: (0 - panel->ratio_hover[i]) / 8u;

		panel->ratio_hover[i] += d_hover;
		panel->ratio_activ[i] += d_activ;
		panel->ratio_press[i] += d_press;

		if (d_hover || d_activ || d_press)
		{
			panel->dirty |= (1ul << i);
		}
	}
}
static void animate_meters(panel_t *panel)
{
	for (int i = 0; i < 5; i++)
	{
		float change = panel->usage_target[i] - panel->usage_current[i];
		panel->usage_current[i] += change / 16.0f;
		float dif = panel->usage_last[i] - panel->usage_current[i];
		if (dif < -0.7f || dif > 0.7f)
		{
			panel->usage_last[i] = panel->usage_current[i];
			panel->dirty |= 1ul << (panel_dirty_meter_usage + i);
		}
	}
	for (int i = 0; i < 3; i++)
	{
		float change = panel->value_target[i] - panel->value_current[i];
		panel->value_current[i] += change / 32.0f;

		float dif = panel->value_last[i] - panel->value_current[i];
		if (panel->value_current[i] == 0) dif = 0;
		else dif /= panel->value_current[i];

		if (dif < -0.0002f || dif > 0.0002f)
		{
			panel->value_last[i] = panel->value_current[i];
			panel->dirty |= 1ul << (panel_dirty_meter_value + i);
		}
	}
	for (int i = 3; i < 5; i++)
	{
		float change = panel->value_target[i] - panel->value_current[i];
		panel->value_current[i] += change / 16.0f;

		float dif = panel->value_last[i] - panel->value_current[i];
		if (dif < -0.4f || dif > 0.4f)
		{
			panel->value_last[i] = panel->value_current[i];
			panel->dirty |= 1ul << (panel_dirty_meter_value + i);
		}
	}
}
static void animate(panel_t *panel)
{
	animate_buttons(panel);
	animate_meters(panel);
}

void panel_create(panel_t *panel, uint32_t w, uint32_t h, int fd)
{
	for (int i = 0; i < 8; i++)
	{
		panel->dirty |= (1ul << (panel_dirty_apps + i));
	}

	panel->cr_back = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	background(panel->cr_back, w, h);

	size_t size = w * h * 4;
	void* data = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	panel->cr_surf = cairo_image_surface_create_for_data(
        data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	panel->cr = cairo_create(panel->cr_surf);

	panel->font_desc = pango_font_description_from_string("Sans");
	panel->font_layout = pango_cairo_create_layout(panel->cr);

	cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	cairo_paint(panel->cr);

	void (*const apps_svg[])(cairo_t*) = {
		cairo_svg_vscode_1,
		cairo_svg_firefox_1,
		cairo_svg_discord_1,
		cairo_svg_steam_1,
		cairo_svg_spotify_1,
		cairo_svg_blender_1,
		cairo_svg_krita_1,
		cairo_svg_osu_1,
	};

	for (int i = 0; i < 8; i++)
	{
		panel->cr_icon[i] = cairo_image_surface_create(CAIRO_FORMAT_A8, h, h);
		cairo_t* cr = cairo_create(panel->cr_icon[i]);

		cairo_scale(cr, h / 40.0, h / 40.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);

		apps_svg[i](cr);
		cairo_fill(cr);
		cairo_destroy(cr);
	}
}
void panel_delete(panel_t *panel)
{
	int w = cairo_image_surface_get_width(panel->cr_surf);
	int h = cairo_image_surface_get_height(panel->cr_surf);
	void* data = cairo_image_surface_get_data(panel->cr_surf);

	size_t size = w * h * 4;

	cairo_destroy(panel->cr);
	cairo_surface_destroy(panel->cr_back);
	cairo_surface_destroy(panel->cr_surf);

	munmap(data, size);

	panel->cr_surf = 0;
	panel->cr_back = 0;
	panel->cr = 0;
}

int panel_render(panel_t *panel, uint32_t w, uint32_t h)
{
	animate(panel);
	render(panel, w, h);

	int ret = panel->dirty != 0;
	panel->dirty = 0;
	return ret;
}
void panel_update(panel_t *panel, double x, double y)
{

}

void panel_set_time(panel_t *panel, uint8_t minute, uint8_t hour)
{
	panel->time_minute = minute;
	panel->time_hour = hour;
	panel->dirty |= (1ul << panel_dirty_time);
}
void panel_set_date(panel_t *panel, uint8_t weekday, uint8_t month, uint8_t day)
{
	panel->date_weekday = weekday;
	panel->date_month = month + 1;
	panel->date_day = day;
	panel->dirty |= (1ul << panel_dirty_date);
}

void panel_flip_hover(panel_t *panel, panel_button_t i)
{
	panel->button_hover ^= (1u << i);
}
void panel_flip_activ(panel_t *panel, panel_button_t i)
{
	panel->button_activ ^= (1u << i);
}

int panel_get_hover(panel_t *panel, panel_button_t i)
{
	return panel->button_hover & (1u << i);
}
int panel_get_activ(panel_t *panel, panel_button_t i)
{
	return panel->button_activ & (1u << i);
}
