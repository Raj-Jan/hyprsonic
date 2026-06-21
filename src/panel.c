#include <stdatomic.h>
#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include <stdio.h>

#include "panel.h"
#include "gen/svg-icon.h"

#define rgb_create(hex) \
	((double)((hex >> 0x10) & 0xFF) / 0xFF), \
	((double)((hex >> 0x08) & 0xFF) / 0xFF), \
	((double)((hex >> 0x00) & 0xFF) / 0xFF)

#define OFFSET_POWER 18.0
#define OFFSET_APPS 90.0
#define OFFSET_PLAYER 30.0
#define OFFSET_CLOCK 28.0
#define OFFSET_METERS 12.0

#define SPACING_APPS 56.0
#define SPACING_WORKSPACES 52.0
#define SPACING_METERS 12.0

#define PLAYER_BUFFER_LENGTH 4096
#define PLAYER_BUFFER_SPLIT 1024

typedef enum {
	panel_dirty_button,
	panel_dirty_power = panel_dirty_button,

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

	panel_dirty_player_text,
	panel_dirty_player_progress,
	panel_dirty_player_cover,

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

	panel_dirty_count,

	panel_dirty_ws_all =
		(1u << panel_dirty_ws_0) |
		(1u << panel_dirty_ws_1) |
		(1u << panel_dirty_ws_2) |
		(1u << panel_dirty_ws_3) |
		(1u << panel_dirty_ws_4) |
		(1u << panel_dirty_ws_5) |
		(1u << panel_dirty_ws_6) |
		(1u << panel_dirty_ws_7) |
		(1u << panel_dirty_ws_8) |
		(1u << panel_dirty_ws_9),
	
} panel_dirty_t;

static double color_of(panel_t *panel, panel_button_t i,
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

static void background_gradient(cairo_t *cr)
{
	cairo_pattern_t* pattern = cairo_pattern_create_linear(0.0, 0.0, 0.0, 40.0);

	cairo_pattern_add_color_stop_rgba(pattern, 0.0, rgb_create(0x232334), 1.0);
	cairo_pattern_add_color_stop_rgba(pattern, 1.0, rgb_create(0x313244), 1.0);

	cairo_rectangle(cr, 0, 0, 2560.0, 40.0);

	cairo_set_source(cr, pattern);
	cairo_fill(cr);

	cairo_pattern_destroy(pattern);
}
static void background_power(cairo_t *cr)
{
	const double p = 1.5707963267948966;
	const double x = OFFSET_POWER;

	cairo_set_source_rgb(cr, rgb_create(0x1E1E2E));
	cairo_arc(cr, x + 20.0, 20.0, 16.0, 0, 4 * p);
	cairo_fill(cr);
}
static void background_player(cairo_t *cr)
{
	double x = (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER) + 8 * SPACING_APPS;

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

	cairo_move_to(cr, x + 157.0, 28.0);
	cairo_line_to(cr, x + 157.0 + 200.0, 28.0);
	cairo_stroke(cr);
}
static void background_workspaces(cairo_t *cr)
{
	cairo_set_source_rgb(cr, rgb_create(0x45475A));
	cairo_set_line_width(cr, 16.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	const double x1 = (2560.0 - (SPACING_WORKSPACES * 9 + 40.0)) / 2.0;
	const double x2 = (2560.0 + (SPACING_WORKSPACES * 9 + 40.0)) / 2.0;
	cairo_new_path(cr);
	cairo_move_to(cr, x1, 20.0);
	cairo_line_to(cr, x2, 20.0);
	cairo_stroke(cr);
}
static void background_meters(cairo_t *cr)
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

	cairo_translate(cr, 2560.0 + SPACING_METERS - OFFSET_METERS, 0.0);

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
static void background(cairo_surface_t *cr_back)
{
	cairo_t* cr = cairo_create(cr_back);

	background_gradient(cr);
	background_power(cr);
	background_player(cr);
	background_workspaces(cr);
	background_meters(cr);

	cairo_destroy(cr);
}

static void clear_left(cairo_t *cr, uint64_t dirty)
{
	if (dirty & (1ul << (panel_dirty_power)))
	{
		cairo_rectangle(cr, OFFSET_POWER, 0.0, 40.0, 40.0);
	}
	for (int i = 0; i < 8; i++)
	{
		if (dirty & (1ul << (panel_dirty_apps + i)))
		{
			double x = (OFFSET_POWER + OFFSET_APPS) + i * SPACING_APPS;
			cairo_rectangle(cr, x, 0.0, 40.0, 40.0);
		}
	}
	
	double x = (OFFSET_APPS + OFFSET_POWER + OFFSET_PLAYER) + 8 * SPACING_APPS;

	if (dirty & (1ul << panel_dirty_player_text))
	{
		cairo_rectangle(cr, x + 49.0, 0.0, 322.0, 20.0);
	}
	if (dirty & (1ul << panel_dirty_player_progress))
	{
		cairo_rectangle(cr, x + 152.0, 23.0, 210.0, 10.0);
	}
	if (dirty & (1ul << panel_dirty_player_cover))
	{
		cairo_rectangle(cr, x, 0.0, 40.0, 40.0);
	}
	if (dirty & (1ul << panel_dirty_player_l))
	{
		cairo_rectangle(cr, x + 53.0, 20.0, 20.0, 40.0);
	}
	if (dirty & (1ul << panel_dirty_player_m))
	{
		cairo_rectangle(cr, x + 84.0, 20.0, 20.0, 40.0);
	}
	if (dirty & (1ul << panel_dirty_player_r))
	{
		cairo_rectangle(cr, x + 116.0, 20.0, 20.0, 40.0);
	}
}
static void clear_middle(cairo_t *cr, uint64_t dirty, double pos)
{
	if (!(dirty & panel_dirty_ws_all)) return;

	const double x = (2560.0 - (SPACING_WORKSPACES * 9)) / 2.0;
	for (int i = 0; i < 10; i++)
	{
		cairo_rectangle(cr, x + SPACING_WORKSPACES * i - 11, 9.0, 22.0, 22.0);
	}

	cairo_rectangle(cr, x + SPACING_WORKSPACES * pos - 12.0, 8.0, 24.0, 24.0);
}
static void clear_right(cairo_t *cr, uint64_t dirty)
{
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	double x = 2560.0 - SPACING_METERS + OFFSET_METERS;
	for (int i = 0; i < 5; i++)
	{
		x += -SPACING_METERS - width[i];

		if (dirty & (1ul << (panel_dirty_meter_usage + i)))
		{
			cairo_rectangle(cr, x + 36.0, 0, 40.0, 40.0);
		}
		if (dirty & (1ul << (panel_dirty_meter_value + i)))
		{
			cairo_rectangle(cr, x + 76.0, 0, width[i] - 76.0, 40.0);
		}
	}
	if (dirty & (1ul << panel_dirty_time))
	{
		cairo_rectangle(cr, x - OFFSET_CLOCK + 1.0, 0.0, -72.0, 21.0);
	}
	if (dirty & (1ul << panel_dirty_date))
	{
		cairo_rectangle(cr, x - OFFSET_CLOCK + 1.0, 21.0, -132.0, 40.0);
	}
}
static void clear(panel_t *panel)
{
	cairo_identity_matrix(panel->cr);

	clear_left(panel->cr, panel->dirty);
	clear_middle(panel->cr, panel->dirty, panel->workspace_pre);
	clear_right(panel->cr, panel->dirty);

	cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	// cairo_set_source_rgb(panel->cr, 0.5, 0.3, 0.0);
	cairo_clip(panel->cr);
	cairo_paint(panel->cr);
	cairo_reset_clip(panel->cr);
}

static void render_power(panel_t *panel)
{
	if (!(panel->dirty & (1ul << panel_dirty_power))) return;
	
	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } press = { rgb_create(0xF38BA8) };
	struct { double r, g, b; } activ = { rgb_create(0x585B70) };
	cairo_set_source_rgb(panel->cr
		, color_of(panel, panel_dirty_power, basic.r, hover.r, press.r, activ.r)
		, color_of(panel, panel_dirty_power, basic.g, hover.g, press.g, activ.g)
		, color_of(panel, panel_dirty_power, basic.b, hover.b, press.b, activ.b)
	);

	double x = OFFSET_POWER;
	cairo_mask_surface(panel->cr, panel->cr_icon[8], x, 0.0);
}
static void render_apps(panel_t *panel)
{
	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0x9399b2) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };

	for (int i = 0; i < 8; i++)
	{
		if (!(panel->dirty & (1ul << (panel_dirty_apps + i)))) continue;
		
		cairo_set_source_rgb(panel->cr
			, color_of(panel, panel_button_apps + i, basic.r, hover.r, press.r, activ.r)
			, color_of(panel, panel_button_apps + i, basic.g, hover.g, press.g, activ.g)
			, color_of(panel, panel_button_apps + i, basic.b, hover.b, press.b, activ.b)
		);

		double x = (OFFSET_APPS + OFFSET_POWER) + (i * SPACING_APPS);
		cairo_mask_surface(panel->cr, panel->cr_icon[i], x, 0.0);
	}
}
static void render_player(panel_t *panel)
{
	double x = (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER) + 8 * SPACING_APPS;

	// if (panel->dirty & (1ul << panel_dirty_player_off))
	// {
	// 	const char* text = "Spotify is offline";

	// 	pango_font_description_set_absolute_size(panel->font_desc, 16.0 * PANGO_SCALE);
	// 	pango_font_description_set_weight(panel->font_desc, PANGO_WEIGHT_MEDIUM);
	// 	pango_layout_set_font_description(panel->font_layout, panel->font_desc);

	// 	pango_layout_set_text(panel->font_layout, text, -1);

	// 	cairo_move_to(panel->cr, x + 50.0, -2.0);
	// 	cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
	// 	pango_cairo_show_layout(panel->cr, panel->font_layout);
	// 	cairo_new_path(panel->cr);

	// 	return;
	// }
	if (panel->dirty & (1ul << panel_dirty_player_cover))
	{
		cairo_surface_t* cover = atomic_exchange(&panel->cr_cover_pending, 0);
		if (cover)
		{
			cairo_set_source_surface(panel->cr, cover, x, 0);
			cairo_paint(panel->cr);

			cairo_surface_destroy(cover);
		}
	}
	if (panel->dirty & (1ul << panel_dirty_player_l))
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
		cairo_set_source_rgb(panel->cr
			, color_of(panel, panel_dirty_player_l, basic.r, hover.r, press.r, activ.r)
			, color_of(panel, panel_dirty_player_l, basic.g, hover.g, press.g, activ.g)
			, color_of(panel, panel_dirty_player_l, basic.b, hover.b, press.b, activ.b)
		);

		cairo_mask_surface(panel->cr, panel->cr_misc[0], x + 53.0, 20.0);
	}
	if (panel->dirty & (1ul << panel_dirty_player_m))
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
		cairo_set_source_rgb(panel->cr
			, color_of(panel, panel_dirty_player_m, basic.r, hover.r, press.r, activ.r)
			, color_of(panel, panel_dirty_player_m, basic.g, hover.g, press.g, activ.g)
			, color_of(panel, panel_dirty_player_m, basic.b, hover.b, press.b, activ.b)
		);

		void* surf = (panel->button_activ & (1ul << panel_button_player_m))
			? panel->cr_misc[3] : panel->cr_misc[2];
		cairo_mask_surface(panel->cr, surf, x + 84.0, 20.0);
	}
	if (panel->dirty & (1ul << panel_dirty_player_r))
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
		cairo_set_source_rgb(panel->cr
			, color_of(panel, panel_dirty_player_r, basic.r, hover.r, press.r, activ.r)
			, color_of(panel, panel_dirty_player_r, basic.g, hover.g, press.g, activ.g)
			, color_of(panel, panel_dirty_player_r, basic.b, hover.b, press.b, activ.b)
		);

		cairo_mask_surface(panel->cr, panel->cr_misc[1], x + 116.0, 20.0);
	}
	if (panel->dirty & (1ul << panel_dirty_player_text))
	{
		pango_font_description_set_absolute_size(panel->font_desc, 16.0 * PANGO_SCALE);
		pango_font_description_set_weight(panel->font_desc, PANGO_WEIGHT_MEDIUM);
		pango_layout_set_font_description(panel->font_layout, panel->font_desc);

		int w, h;
		pango_layout_set_text(panel->font_layout, panel->player_artist, -1);
		pango_layout_get_size(panel->font_layout, &w, &h);

		cairo_move_to(panel->cr, x + 50.0, -2.0);
		cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
		pango_cairo_show_layout(panel->cr, panel->font_layout);
		cairo_new_path(panel->cr);

		cairo_move_to(panel->cr, 58.0 + x + (double)w / PANGO_SCALE, 10.5);
		cairo_line_to(panel->cr, 74.0 + x + (double)w / PANGO_SCALE, 10.5);
		cairo_set_line_width(panel->cr, 1.0);
		cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_BUTT);
		cairo_stroke(panel->cr);

		pango_font_description_set_weight(panel->font_desc, PANGO_WEIGHT_LIGHT);

		int lim = (360.0 - 84.0) * PANGO_SCALE - w + x;
		pango_layout_set_ellipsize(panel->font_layout, PANGO_ELLIPSIZE_END);
		pango_layout_set_width(panel->font_layout, lim);
		pango_layout_set_text(panel->font_layout, panel->player_title, -1);

		cairo_move_to(panel->cr, 84.0 + x + (double)w / PANGO_SCALE, -2.0);
		cairo_set_source_rgb(panel->cr, rgb_create(0xCDD6F4));
		pango_cairo_show_layout(panel->cr, panel->font_layout);
		cairo_new_path(panel->cr);
	}
	if (panel->dirty & (1ul << panel_dirty_player_progress))
	{
		double player_progress = (panel->player_target > 0) ?
			(panel->player_current / panel->player_target) : 0;

		cairo_set_line_width(panel->cr, 8.0);
		cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_ROUND);
		cairo_set_source_rgb(panel->cr, rgb_create(0xA6E3A1));

		cairo_new_path(panel->cr);
		cairo_move_to(panel->cr, x + 157.0, 28.0);
		cairo_line_to(panel->cr, x + 157.0 + 200.0 * player_progress, 28.0);
		cairo_stroke(panel->cr);
	}
}
static void render_workspace(panel_t *panel)
{
	const double p = 1.5707963267948966;
	const double x1 = (2560.0 - SPACING_WORKSPACES * 9) / 2.0;

	if (!(panel->dirty & panel_dirty_ws_all)) return;

	for (int i = 0; i < 10; i++)
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };
		cairo_set_source_rgb(panel->cr
			, color_of(panel, panel_button_ws + i, basic.r, hover.r, press.r, activ.r)
			, color_of(panel, panel_button_ws + i, basic.g, hover.g, press.g, activ.g)
			, color_of(panel, panel_button_ws + i, basic.b, hover.b, press.b, activ.b)
		);

		cairo_arc(panel->cr, x1 + SPACING_WORKSPACES * i, 20.0, 6.0, 0.0, 4 * p);
		cairo_fill(panel->cr);
	}

	const double x = x1 + SPACING_WORKSPACES * panel->workspace_pos;

	cairo_arc(panel->cr, x, 20.0, 11.0, 0.0, 4 * p);
	cairo_set_source_rgb(panel->cr, rgb_create(0xF5C2E7));
	cairo_fill(panel->cr);

	cairo_arc(panel->cr, x, 20.0, 8.25, 0.0, 4 * p);
	cairo_set_source_rgb(panel->cr, rgb_create(0x1E1E2E));
	cairo_set_line_width(panel->cr, 1.5);
	cairo_stroke(panel->cr);
}
static void render_meters(panel_t *panel)
{
	const uint32_t color[] = { 0x94E2D5, 0x94E2D5, 0x89B4FA, 0xCBA6F7, 0xCBA6F7 };
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	double dx = (2560.0 - OFFSET_METERS) + SPACING_METERS;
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
static void render_time(panel_t *panel)
{
	cairo_translate(panel->cr, -OFFSET_CLOCK, 0.0);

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
static void render_date(panel_t *panel)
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
static void render(panel_t *panel)
{
	render_power(panel);
	render_apps(panel);
	render_player(panel);
	render_workspace(panel);

	render_meters(panel);
	render_time(panel);
	render_date(panel);
}

static void animate_buttons(panel_t *panel)
{
	for (int i = 0; i < panel_button_count; i++)
	{
		const int a_hover = panel->button_hover & (1u << i) ? 262 : 0;
		const int a_activ = panel->button_activ & (1u << i) ? 262 : 0;

		const int d_hover = (a_hover - panel->ratio_hover[i]) / 8u;
		const int d_activ = (a_activ - panel->ratio_activ[i]) / 8u;
		const int d_press =
			(panel->button_hover & (1u << panel_button_pressed)) && a_hover
				? (255 - panel->ratio_press[i])
				: (0 - panel->ratio_press[i]) / 8u;

		panel->ratio_hover[i] += d_hover;
		panel->ratio_activ[i] += d_activ;
		panel->ratio_press[i] += d_press;

		if (d_hover || d_activ || d_press)
		{
			panel->dirty |= (1ul << (panel_dirty_button + i));
		}
	}
}
static void animate_player(panel_t *panel)
{
	if (atomic_load(&panel->cr_cover_pending) != 0)
	{
		panel->dirty |= (1ul << panel_dirty_player_cover);
	}
}
static void animate_meters(panel_t *panel)
{
	for (int i = 0; i < 5; i++)
	{
		float change = panel->usage_target[i] - panel->usage_current[i];
		panel->usage_current[i] += change / 16.0f;
		float dif = panel->usage_last[i] - panel->usage_current[i];
		if (dif < -0.8f || dif > 0.8f)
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
static void animate_workspace(panel_t *panel)
{
	const double dif = panel->workspace_dst - panel->workspace_pos;
	const double acc = 0.1 * dif;
	panel->workspace_pre = panel->workspace_pos;
	panel->workspace_pos += 1.0 * panel->workspace_vel;
	panel->workspace_vel *= 0.5;
	panel->workspace_vel += acc;

	if ((dif > 0.025) || (dif < -0.025))
	{
		panel->dirty |= panel_dirty_ws_all;
	}
}
static void animate(panel_t *panel)
{
	animate_buttons(panel);
	animate_player(panel);
	animate_meters(panel);
	animate_workspace(panel);
}

static void input_power(panel_t *panel, double x, double y)
{
	const double start = OFFSET_POWER;
	const double width = 40.0;
	const double delta = (x - start);
	if ((0 <= delta) && (delta <= width))
	{
		const double _x = delta - 20.0;
		const double _y = y - 20.0;
		if ((_x * _x) + (_y * _y) <= (19.0 * 19.0))
		{
			panel->button_hover |= (1u << panel_button_power);
		}
	}
}
static void input_apps(panel_t *panel, double x, double y)
{
	const double start = (OFFSET_POWER + OFFSET_APPS);
	const double width = 8 * SPACING_APPS;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width))
	{
		const int n = delta / SPACING_APPS;
		const double _x = delta - n * SPACING_APPS - 20.0;
		const double _y = y - 20.0;
		if ((_x * _x) + (_y * _y) <= (17.0 * 17.0))
		{
			panel->button_hover |= (1u << (panel_button_apps + n));
		}
	}
}
static void input_player(panel_t *panel, double x, double y)
{
	const double start = (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER) + 8 * SPACING_APPS;
	const double width = 142.0;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width) && (y > 16.0))
	{
		if (delta > 109.0)
		{
			panel->button_hover |= (1ul << panel_button_player_r);
		}
		else if (delta > 79.0)
		{
			panel->button_hover |= (1ul << panel_button_player_m);
		}
		else if (delta > 47.0)
		{
			panel->button_hover |= (1ul << panel_button_player_l);
		}
	}
}
static void input_workspace(panel_t *panel, double x, double y)
{
	const double width = SPACING_WORKSPACES * 9 + 40.0;
	const double start = (2560.0 - width) / 2;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width))
	{
		const int n = delta / SPACING_WORKSPACES;
		const double _x = delta - n * SPACING_WORKSPACES - 20.0;
		const double _y = y - 20.0;
		if ((_x * _x) + (_y * _y) <= (15.0 * 15.0))
		{
			panel->button_hover |= 1ul << (panel_button_ws + n);
		}
	}
}
static void input(panel_t *panel, double x, double y)
{
	panel->button_hover &= ~((1u << panel_button_count) - 1);

	if (x == 0 && y == 0) return;
	
	input_power(panel, x, y);
	input_apps(panel, x, y);
	input_player(panel, x, y);
	input_workspace(panel, x, y);
}

void panel_create(panel_t *panel, void* data, uint32_t w, uint32_t h)
{
	panel->dirty = (1ul << panel_dirty_count) - 1;

	panel->cr_back = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	background(panel->cr_back);

	panel->cr_surf = cairo_image_surface_create_for_data(
        data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	panel->cr = cairo_create(panel->cr_surf);

	if (panel->font_desc) return;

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
		cairo_svg_power_1,
	};

	for (int i = 0; i < 9; i++)
	{
		panel->cr_icon[i] = cairo_image_surface_create(CAIRO_FORMAT_A8, h, h);
		cairo_t* cr = cairo_create(panel->cr_icon[i]);

		cairo_scale(cr, h / 40.0, h / 40.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);

		apps_svg[i](cr);
		cairo_fill(cr);
		cairo_destroy(cr);
	}

	void (*const misc_svg[])(cairo_t*) = {
		cairo_svg_play_bwd_1,
		cairo_svg_play_fwd_1,
		cairo_svg_play_start_1,
		cairo_svg_play_stop_1,
	};

	for (int i = 0; i < 4; i++)
	{
		uint32_t s = h / 2;
		panel->cr_misc[i] = cairo_image_surface_create(CAIRO_FORMAT_A8, s, s);
		cairo_t* cr = cairo_create(panel->cr_misc[i]);

		cairo_scale(cr, h / 40.0, h / 40.0);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);

		misc_svg[i](cr);
		cairo_fill(cr);
		cairo_destroy(cr);
	}
}
void panel_delete(panel_t *panel)
{
	if (!panel->cr) return;

	cairo_destroy(panel->cr);
	cairo_surface_destroy(panel->cr_back);
	cairo_surface_destroy(panel->cr_surf);

	panel->cr_surf = 0;
	panel->cr_back = 0;
	panel->cr = 0;
}

int panel_render(panel_t *panel, double x, double y)
{
	// const uint32_t w = cairo_image_surface_get_width(panel->cr_surf);
	// const uint32_t h = cairo_image_surface_get_height(panel->cr_surf);

	// cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	// cairo_paint(panel->cr);

	input(panel, x, y);
	animate(panel);
	clear(panel);
	render(panel);

	int ret = panel->dirty != 0;
	panel->dirty = 0;
	return ret;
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

void panel_load_cover(panel_t *panel, const char* name)
{
	cairo_surface_t* cover = cairo_image_surface_create_from_png(name);
	cairo_surface_t* prev = atomic_exchange(&panel->cr_cover_pending, cover);
	if (prev) cairo_surface_destroy(prev);
}
void panel_conv_cover(
	panel_t *panel, const char* name, void* data, uint32_t w, uint32_t h)
{
	cairo_surface_t* image = cairo_image_surface_create_for_data(
		data, CAIRO_FORMAT_ARGB32, w, h, w * 4);
	
	int height = cairo_image_surface_get_height(panel->cr_surf);
	const double p = 1.5707963267948966;
	cairo_surface_t* cover = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, height, height);

	cairo_t* cr = cairo_create(cover);

	cairo_arc(cr, 26.0, 26.0, 12.0, 0 * p, 1 * p);
	cairo_arc(cr, 14.0, 26.0, 12.0, 1 * p, 2 * p);
	cairo_arc(cr, 14.0, 14.0, 12.0, 2 * p, 3 * p);
	cairo_arc(cr, 26.0, 14.0, 12.0, 3 * p, 4 * p);
	cairo_close_path(cr);
	cairo_clip(cr);

	const double s_x = 36.0 / w;
	const double s_y = 36.0 / h;
	cairo_scale(cr, s_x, s_y);
	cairo_set_source_surface(cr, image, 2.0 / s_x, 2.0 / s_x);

	cairo_paint(cr);
	cairo_destroy(cr);
	cairo_surface_destroy(image);
	// cairo_surface_write_to_png(cover, name);

	cairo_surface_t* prev = atomic_exchange(&panel->cr_cover_pending, cover);
	if (prev) cairo_surface_destroy(prev);
}

void panel_set_artist(panel_t *panel, const char *str)
{
	panel->dirty |= (1ul << panel_dirty_player_text);

	for (int i = 0; i < sizeof(panel->player_artist); i++)
	{
		panel->player_artist[i] = str[i];
		if (!str[i]) return;
	}
}
void panel_set_title(panel_t *panel, const char *str)
{
	panel->dirty |= (1ul << panel_dirty_player_text);

	for (int i = 0; i < sizeof(panel->player_title); i++)
	{
		panel->player_title[i] = str[i];
		if (!str[i]) return;
	}
}
void panel_set_progress(panel_t *panel, float val)
{
	panel->player_target = val;
	panel->player_current = 0;

	panel->dirty |= (1ul << panel_dirty_player_progress);
}
void panel_inc_progress(panel_t *panel, float val)
{
	if (panel->button_activ & (1u << panel_button_player_m))
	{
		panel->player_current += val;
		if (panel->player_current > panel->player_target)
		{
			panel->player_current = panel->player_target;
		}
		panel->dirty |= (1ul << panel_dirty_player_progress);
	}
}

void panel_set_activ(panel_t *panel, panel_button_t i, int val)
{
	if (val)
	{
		panel->button_activ |= 1u << i;
	}
	else
	{
		panel->button_activ &= ~(1u << i);
	}
}
void panel_set_press(panel_t *panel, int press)
{
	if (press)
	{
		panel->button_hover |= (1u << panel_button_pressed);
	}
	else
	{
		panel->button_hover &= ~(1u << panel_button_pressed);
	}
}
