#include "panel.h"

#include <stdatomic.h>
#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include "gen/svg-icon.h"

#define OFFSET_POWER 18.0
#define OFFSET_APPS 90.0
#define OFFSET_PLAYER 30.0
#define OFFSET_CLOCK 28.0
#define OFFSET_METERS 12.0

#define SPACING_APPS 56.0
#define SPACING_WORKSPACES 52.0
#define SPACING_METERS 12.0

#define rgb_create(hex) \
	((double)((hex >> 0x10) & 0xFF) / 0xFF), \
	((double)((hex >> 0x08) & 0xFF) / 0xFF), \
	((double)((hex >> 0x00) & 0xFF) / 0xFF)

double button_lerp(core_t *core, int i,
	double basic, double hover, double press, double activ)
{
	const double r_activ = (core->ratio_activ[i] / 255.0);
	const double r_hover = (core->ratio_hover[i] / 255.0);
	const double r_press = (core->ratio_press[i] / 255.0);

	double color = basic;
	color = (1 - r_activ) * color + r_activ * activ;
	color = (1 - r_hover) * color + r_hover * hover;
	color = (1 - r_press) * color + r_press * press;
	return color;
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
static void background_apps(cairo_t *cr)
{
	cairo_set_source_rgb(cr, rgb_create(0x1E1E2E));
	for (int i = 0; i < 8; i++)
	{
		double p = 1.5707963267948966;
		double x = (OFFSET_APPS + OFFSET_POWER) + (i * SPACING_APPS);
		cairo_arc(cr, x + 20.0, 20.0, 13.0, 0.0, 4.0 * p);
		cairo_fill(cr);
	}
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
	background_apps(cr);
	background_player(cr);
	background_workspaces(cr);
	background_meters(cr);

	cairo_destroy(cr);
}

static void clear_power(cairo_t *cr, core_t *core)
{
	if (core_get_change(core, button_panel_power))
	{
		cairo_rectangle(cr, OFFSET_POWER, 0.0, 40.0, 40.0);
	}
}
static void clear_apps(cairo_t *cr, core_t *core)
{
	for (int i = 0; i < 8; i++)
	{
		if (core_get_change(core, button_panel_apps + i))
		{
			double x = (OFFSET_POWER + OFFSET_APPS) + i * SPACING_APPS;
			cairo_rectangle(cr, x, 0.0, 40.0, 40.0);
		}
	}
}
static void clear_player(cairo_t *cr, core_t *core)
{
	double x = (OFFSET_APPS + OFFSET_POWER + OFFSET_PLAYER)
		+ 8 * SPACING_APPS;

	if (core_get_change(core, ui_panel_player_text))
	{
		cairo_rectangle(cr, x + 49.0, 0.0, 322.0, 20.0);
	}
	if (core_get_change(core, ui_panel_player_progress))
	{
		cairo_rectangle(cr, x + 152.0, 23.0, 210.0, 10.0);
	}
	if (core_get_change(core, ui_panel_player_cover))
	{
		cairo_rectangle(cr, x, 0.0, 40.0, 40.0);
	}
	if (core_get_change(core, button_panel_player_l))
	{
		cairo_rectangle(cr, x + 53.0, 20.0, 20.0, 40.0);
	}
	if (core_get_change(core, button_panel_player_m))
	{
		cairo_rectangle(cr, x + 84.0, 20.0, 20.0, 40.0);
	}
	if (core_get_change(core, button_panel_player_r))
	{
		cairo_rectangle(cr, x + 116.0, 20.0, 20.0, 40.0);
	}
}
static void clear_workspaces(cairo_t *cr, core_t *core)
{
	const double x = (2560.0 - (SPACING_WORKSPACES * 9)) / 2.0;

	int any = 0;
	for (int i = 0; i < 10; i++)
	{
		if (core_get_change(core, button_panel_ws + i))
		{
			double dx = SPACING_WORKSPACES * i - 11.0;
			cairo_rectangle(cr, x + dx, 9.0, 22.0, 22.0);
			any = 1;
		}
	}

	if (any)
	{
		double pos1 = SPACING_WORKSPACES * core->workspace_pre;
		double pos2 = SPACING_WORKSPACES * core->workspace_pos;
		cairo_rectangle(cr, x + pos1 - 12.0, 8.0, 24.0, 24.0);
		cairo_rectangle(cr, x + pos2 - 12.0, 8.0, 24.0, 24.0);
	}
}
static void clear_meters(cairo_t *cr, core_t *core)
{
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	double x = 2560.0 - SPACING_METERS + OFFSET_METERS;
	for (int i = 0; i < 5; i++)
	{
		x += -SPACING_METERS - width[i];

		if (core_get_change(core, ui_panel_meter_usage + i))
		{
			cairo_rectangle(cr, x + 36.0, 0, 40.0, 40.0);
		}
		if (core_get_change(core, ui_panel_meter_value + i))
		{
			cairo_rectangle(cr, x + 76.0, 0, width[i] - 76.0, 40.0);
		}
	}
}
static void clear_clock(cairo_t *cr, core_t *core)
{
	double x = 2560.0 - SPACING_METERS + OFFSET_METERS - 800;

	if (core_get_change(core, ui_panel_time))
	{
		cairo_rectangle(cr, x - OFFSET_CLOCK + 1.0, 0.0, -72.0, 21.0);
	}
	if (core_get_change(core, ui_panel_date))
	{
		cairo_rectangle(cr, x - OFFSET_CLOCK + 1.0, 21.0, -132.0, 40.0);
	}
}

static void clear_finish(cairo_t *cr, panel_t *panel)
{
	cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	// cairo_set_source_rgb(panel->cr, 0.5, 0.3, 0.0);
	cairo_clip(panel->cr);
	cairo_paint(panel->cr);
	cairo_reset_clip(panel->cr);
}

static void render_player_cover(core_t *core, panel_t *panel, double x)
{
	if (core_get_change(core, ui_panel_player_cover))
	{
		cairo_surface_t* cover = atomic_exchange(&panel->cr_cover, 0);
		if (cover)
		{
			cairo_set_source_surface(panel->cr, cover, x, 0);
			cairo_paint(panel->cr);

			cairo_surface_destroy(cover);
		}
	}
	else if (core_get_change(core, ui_panel_player_cover_new))
	{
		const double p = 1.5707963267948966;
		cairo_arc(panel->cr, x + 26.0, 26.0, 12.0, 0 * p, 1 * p);
		cairo_arc(panel->cr, x + 14.0, 26.0, 12.0, 1 * p, 2 * p);
		cairo_arc(panel->cr, x + 14.0, 14.0, 12.0, 2 * p, 3 * p);
		cairo_arc(panel->cr, x + 26.0, 14.0, 12.0, 3 * p, 4 * p);
		cairo_close_path(panel->cr);

		cairo_set_source_rgba(panel->cr, rgb_create(0x1E1E2E), 0.67);
		cairo_fill(panel->cr);
	}
}
static void render_player_left(core_t *core, panel_t *panel, double x)
{
	if (!core_get_change(core, button_panel_player_l)) return;

	struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
	struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_player_l,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_player_l,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_player_l,
			basic.b, hover.b, press.b, activ.b)
	);

	cairo_mask_surface(panel->cr, panel->cr_misc[0], x + 53.0, 20.0);
}
static void render_player_mid(core_t *core, panel_t *panel, double x)
{
	if (!core_get_change(core, button_panel_player_m)) return;

	struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
	struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_player_m,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_player_m,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_player_m,
			basic.b, hover.b, press.b, activ.b)
	);

	void* surf = button_get_activ(core, button_panel_player_m)
		? panel->cr_misc[3] : panel->cr_misc[2];
	cairo_mask_surface(panel->cr, surf, x + 84.0, 20.0);
}
static void render_player_right(core_t *core, panel_t *panel, double x)
{
	if (!core_get_change(core, button_panel_player_r)) return;

	struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
	struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_player_r,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_player_r,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_player_r,
			basic.b, hover.b, press.b, activ.b)
	);

	cairo_mask_surface(panel->cr, panel->cr_misc[1], x + 116.0, 20.0);
}
static void render_player_text(core_t *core, panel_t *panel, double x)
{
	if (!core_get_change(core, ui_panel_player_text)) return;

	pango_font_description_set_absolute_size(
		panel->font_desc, 16.0 * PANGO_SCALE);
	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_MEDIUM);
	pango_layout_set_font_description(
		panel->font_layout, panel->font_desc);

	const char* str = core->player_artist;

	if (!core->player_artist || !core->player_title)
	{
		str = "Spotify is offline";
	}

	int w, h;
	pango_layout_set_text(panel->font_layout, str, -1);
	pango_layout_get_size(panel->font_layout, &w, &h);

	cairo_move_to(panel->cr, x + 50.0, -3.0);
	cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);

	if (!core->player_artist || !core->player_title) return;

	cairo_move_to(panel->cr, 58.0 + x + (double)w / PANGO_SCALE, 9.5);
	cairo_line_to(panel->cr, 74.0 + x + (double)w / PANGO_SCALE, 9.5);
	cairo_set_line_width(panel->cr, 1.0);
	cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_BUTT);
	cairo_stroke(panel->cr);

	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_LIGHT);

	int lim = (360.0 - 84.0) * PANGO_SCALE - w + x;
	pango_layout_set_ellipsize(panel->font_layout, PANGO_ELLIPSIZE_END);
	pango_layout_set_width(panel->font_layout, lim);
	pango_layout_set_text(panel->font_layout, core->player_title, -1);

	cairo_move_to(panel->cr, 84.0 + x + (double)w / PANGO_SCALE, -3.0);
	cairo_set_source_rgb(panel->cr, rgb_create(0xCDD6F4));
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);
}
static void render_player_prog(core_t *core, panel_t *panel, double x)
{
	if (!core_get_change(core, ui_panel_player_progress)) return;

	double player_progress = (core->player_target > 0) ?
		(core->player_current / core->player_target) : 0;

	cairo_set_line_width(panel->cr, 8.0);
	cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_source_rgb(panel->cr, rgb_create(0xA6E3A1));

	cairo_new_path(panel->cr);
	cairo_move_to(panel->cr, x + 157.0, 28.0);
	cairo_line_to(panel->cr, x + 157.0 + 200.0 * player_progress, 28.0);
	cairo_stroke(panel->cr);
}

static void render_meters_value(core_t *core, panel_t *panel, int i)
{
	if (!core_get_change(core, ui_panel_meter_value + i)) return;

	char buffer[9] = {};
	if (i <= 2)
	{
		double value = core->value_current[i];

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

		buffer[0] = '0' + ((int)(core->value_current[i]) / 10);
		buffer[1] = '0' + ((int)(core->value_current[i]) % 10);
	}

	pango_font_description_set_absolute_size(
		panel->font_desc, 18.0 * PANGO_SCALE);
	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_NORMAL);
	pango_layout_set_font_description(
		panel->font_layout, panel->font_desc);

	pango_layout_set_text(panel->font_layout, buffer, -1);

	cairo_move_to(panel->cr, 80.0, 7.0);
	cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);
}
static void render_meters_usage(core_t *core, panel_t *panel, int i)
{
	if (!core_get_change(core, ui_panel_meter_usage + i)) return;

	const uint32_t color[] = {
		0x94E2D5, 0x94E2D5, 0x89B4FA, 0xCBA6F7, 0xCBA6F7 };
	
	double p = 1.5707963267948966;
	double e = (1 + 2 * core->usage_current[i] / 100.0) * p;
	cairo_arc(panel->cr, 56.0, 21.0, 14.0, 1.5 * p, 1.5 * e);
	cairo_set_source_rgb(panel->cr, rgb_create(color[i]));
	cairo_set_line_width(panel->cr, 4.0);
	cairo_set_line_cap(panel->cr, CAIRO_LINE_CAP_ROUND);
	cairo_stroke(panel->cr);

	const int val = (int)(core->usage_current[i]);
	char buf[] = {
		'1',
		'0' + (val / 10),
		'0' + (val % 10),
		'\0',
	};
	
	char* str = buf;
	if (val < 10) str++;
	if (val < 100) str++;

	pango_font_description_set_absolute_size(
		panel->font_desc, 14.0 * PANGO_SCALE);
	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_NORMAL);
	pango_layout_set_font_description(
		panel->font_layout, panel->font_desc);

	int _w, _h;
	pango_layout_set_text(panel->font_layout, str, -1);
	pango_layout_get_size(panel->font_layout, &_w, &_h);

	double _x = (32.0 - (double)_w / PANGO_SCALE) / 2 + 40.0;
	double _y = (40.0 - (double)_h / PANGO_SCALE) / 2 + 1.5;

	cairo_move_to(panel->cr, _x, _y);
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);
}

static void render_app(core_t *core, panel_t *panel, int i)
{
	if (!core_get_change(core, button_panel_apps + i)) return;

	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0x9399b2) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };

	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_apps + i,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_apps + i,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_apps + i,
			basic.b, hover.b, press.b, activ.b)
	);

	double x = (OFFSET_APPS + OFFSET_POWER) + (i * SPACING_APPS);
	cairo_mask_surface(panel->cr, panel->cr_icon[i], x, 0.0);
}

static int  render_ws(core_t *core, panel_t *panel, int i)
{
	if (!core_get_change(core, button_panel_ws + i)) return 0;

	struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
	struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };
	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_ws + i,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_ws + i,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_ws + i,
			basic.b, hover.b, press.b, activ.b)
	);

	const double p = 1.5707963267948966;
	const double x = (2560.0 - SPACING_WORKSPACES * 9) / 2.0;
	cairo_arc(panel->cr, x + SPACING_WORKSPACES * i, 20.0, 6.0, 0.0, 4 * p);
	cairo_fill(panel->cr);

	return 1;
}
static void render_ws_curr(core_t *core, panel_t *panel)
{
	const double p = 1.5707963267948966;
	const double x1 = (2560.0 - SPACING_WORKSPACES * 9) / 2.0;
	const double x = x1 + SPACING_WORKSPACES * core->workspace_pos;

	cairo_arc(panel->cr, x, 20.0, 11.0, 0.0, 4 * p);
	cairo_set_source_rgb(panel->cr, rgb_create(0xF5C2E7));
	cairo_fill(panel->cr);

	cairo_arc(panel->cr, x, 20.0, 8.25, 0.0, 4 * p);
	cairo_set_source_rgb(panel->cr, rgb_create(0x1E1E2E));
	cairo_set_line_width(panel->cr, 1.5);
	cairo_stroke(panel->cr);
}

static void render_power(core_t *core, panel_t *panel)
{
	if (!core_get_change(core, button_panel_power)) return;
	
	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } press = { rgb_create(0xF38BA8) };
	struct { double r, g, b; } activ = { rgb_create(0x585B70) };
	cairo_set_source_rgb(panel->cr
		, button_lerp(core, button_panel_power,
			basic.r, hover.r, press.r, activ.r)
		, button_lerp(core, button_panel_power,
			basic.g, hover.g, press.g, activ.g)
		, button_lerp(core, button_panel_power,
			basic.b, hover.b, press.b, activ.b)
	);

	double x = OFFSET_POWER;
	cairo_mask_surface(panel->cr, panel->cr_icon[8], x, 0.0);
}
static void render_apps(core_t *core, panel_t *panel)
{
	for (int i = 0; i < 8; i++)
	{
		render_app(core, panel, i);
	}
}
static void render_player(core_t *core, panel_t *panel)
{
	double x = (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER) + 8 * SPACING_APPS;
	
	render_player_cover(core, panel, x);
	render_player_left(core, panel, x);
	render_player_mid(core, panel, x);
	render_player_right(core, panel, x);
	render_player_text(core, panel, x);
	render_player_prog(core, panel, x);
}
static void render_workspaces(core_t *core, panel_t *panel)
{
	int any = 0;
	for (int i = 0; i < 10; i++)
	{
		if (render_ws(core, panel, i)) any = 1;
	}
	if (any)
	{
		render_ws_curr(core, panel);
	}
}
static void render_meters(core_t *core, panel_t *panel)
{
	const uint32_t width[] = { 160, 160, 160, 130, 130 };

	double dx = (2560.0 - OFFSET_METERS) + SPACING_METERS;
	cairo_translate(panel->cr, dx, 0.0);

	for (int i = 0; i < 5; i++)
	{
		cairo_translate(panel->cr, -SPACING_METERS - width[i], 0.0);

		render_meters_value(core, panel, i);
		render_meters_usage(core, panel, i);
	}
}
static void render_time(core_t *core, panel_t *panel)
{
	cairo_translate(panel->cr, -OFFSET_CLOCK, 0.0);

	if (!core_get_change(core, ui_panel_time)) return;

	const char time[] = {
		'0' + (core->time_hour / 10),
		'0' + (core->time_hour % 10),
		':',
		'0' + (core->time_minute / 10),
		'0' + (core->time_minute % 10),
		'\0'
	};

	pango_font_description_set_absolute_size(
		panel->font_desc, 24.0 * PANGO_SCALE);
	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_SEMIBOLD);
	pango_layout_set_font_description(
		panel->font_layout, panel->font_desc);
	
	int w, h;
	pango_layout_set_text(panel->font_layout, time, -1);
	pango_layout_get_size(panel->font_layout, &w, &h);

	cairo_move_to(panel->cr, -(double)w / PANGO_SCALE, -6.0);
	cairo_set_source_rgb(panel->cr, rgb_create(0xCDD6F4));
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);
}
static void render_date(core_t *core, panel_t *panel)
{
	if (!core_get_change(core, ui_panel_date)) return;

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
		clock_date[i] = clock_days[core->date_weekday][i];
	}

	int n = sizeof(clock_date);
	clock_date[n - 6] = '0' + ((core->date_day / 10));
	clock_date[n - 5] = '0' + ((core->date_day % 10));
	clock_date[n - 3] = '0' + ((core->date_month) / 10);
	clock_date[n - 2] = '0' + ((core->date_month) % 10);

	pango_font_description_set_absolute_size(
		panel->font_desc, 14.0 * PANGO_SCALE);
	pango_font_description_set_weight(
		panel->font_desc, PANGO_WEIGHT_NORMAL);
	pango_layout_set_font_description(
		panel->font_layout, panel->font_desc);
	
	int w, h;
	pango_layout_set_text(panel->font_layout, clock_date, -1);
	pango_layout_get_size(panel->font_layout, &w, &h);

	cairo_move_to(panel->cr, -(double)w / PANGO_SCALE, 19.0);
	cairo_set_source_rgb(panel->cr, rgb_create(0xA6ADC8));
	pango_cairo_show_layout(panel->cr, panel->font_layout);
	cairo_new_path(panel->cr);
}

static void input_power(core_t *core, double x, double y)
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
			button_set_hover(core, button_panel_power, 1);
		}
	}
}
static void input_apps(core_t *core, double x, double y)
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
			button_set_hover(core, button_panel_apps + n, 1);
		}
	}
}
static void input_player(core_t *core, double x, double y)
{
	const double start = (OFFSET_POWER + OFFSET_APPS + OFFSET_PLAYER) + 8 * SPACING_APPS;
	const double width = 142.0;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width) && (y > 16.0))
	{
		if (delta > 109.0)
		{
			button_set_hover(core, button_panel_player_r, 1);
		}
		else if (delta > 79.0)
		{
			button_set_hover(core, button_panel_player_m, 1);
		}
		else if (delta > 47.0)
		{
			button_set_hover(core, button_panel_player_l, 1);
		}
	}
}
static void input_workspace(core_t *core, double x, double y)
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
			button_set_hover(core, button_panel_ws + n, 1);
		}
	}
}

static void panel_create_misc(panel_t *panel, uint32_t h)
{
	void (*const misc_svg[])(cairo_t*) = {
		cairo_svg_play_bwd_1,
		cairo_svg_play_fwd_1,
		cairo_svg_play_start_1,
		cairo_svg_play_stop_1,
	};

	for (int i = 0; i < 4; i++)
	{
		uint32_t s = h / 2;
		panel->cr_misc[i] = cairo_image_surface_create(
			CAIRO_FORMAT_A8, s, s);
		cairo_t* cr = cairo_create(panel->cr_misc[i]);

		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);

		misc_svg[i](cr);
		cairo_fill(cr);
		cairo_destroy(cr);
	}
}
static void panel_create_icon(panel_t *panel, uint32_t h)
{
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
}

void panel_create(core_t *core, panel_t *panel,
	void* data, uint32_t w, uint32_t h)
{
	panel->cr_back = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	panel->cr_surf = cairo_image_surface_create_for_data(
		data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	panel->cr = cairo_create(panel->cr_surf);

	panel_create_misc(panel, h);
	panel_create_icon(panel, h);

	panel->font_desc = pango_font_description_from_string("Sans");
	panel->font_layout = pango_cairo_create_layout(panel->cr);

	background(panel->cr_back);

	cairo_set_source_surface(panel->cr, panel->cr_back, 0.0, 0.0);
	cairo_paint(panel->cr);
}
void panel_delete(core_t *core, panel_t *panel)
{
	pango_font_description_free(panel->font_desc);

	for (int i = 0; i < 4; i++)
	{
		cairo_surface_destroy(panel->cr_misc[i]);
	}
	for (int i = 0; i < 9; i++)
	{
		cairo_surface_destroy(panel->cr_icon[i]);
	}

	cairo_destroy(panel->cr);
	cairo_surface_destroy(panel->cr_surf);
	cairo_surface_destroy(panel->cr_back);

	panel->font_desc = 0;
	panel->font_layout = 0;

	for (int i = 0; i < 4; i++)
	{
		panel->cr_misc[i] = 0;
	}
	for (int i = 0; i < 9; i++)
	{
		panel->cr_icon[i] = 0;
	}

	panel->cr = 0;
	panel->cr_surf = 0;
	panel->cr_back = 0;
}

long panel_render(core_t *core, panel_t *panel)
{
	if (!(core->change & mask_panel)) return 0;

	cairo_identity_matrix(panel->cr);

	clear_power(panel->cr, core);
	clear_apps(panel->cr, core);
	clear_player(panel->cr, core);
	clear_workspaces(panel->cr, core);
	clear_meters(panel->cr, core);
	clear_clock(panel->cr, core);
	clear_finish(panel->cr, panel);

	render_power(core, panel);
	render_apps(core, panel);
	render_player(core, panel);
	render_workspaces(core, panel);
	render_meters(core, panel);
	render_time(core, panel);
	render_date(core, panel);

	core->change &= ~mask_panel;
	return 1;
}
void panel_update(core_t *core, panel_t* panel, double x, double y)
{
	input_power(core, x, y);
	input_apps(core, x, y);
	input_player(core, x, y);
	input_workspace(core, x, y);
}

void panel_load_cover(panel_t *panel, const char* name)
{
	cairo_surface_t* cover = cairo_image_surface_create_from_png(name);
	cairo_surface_t* prev = atomic_exchange(&panel->cr_cover, cover);
	if (prev) cairo_surface_destroy(prev);
}
void panel_conv_cover(panel_t *panel, const char* name,
	void* data, uint32_t w, uint32_t h)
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

	cairo_surface_t* prev = atomic_exchange(&panel->cr_cover, cover);
	if (prev) cairo_surface_destroy(prev);
}
