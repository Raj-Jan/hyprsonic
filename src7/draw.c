#include "context.h"
#include "draw.h"

#include <stdatomic.h>
#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include <sys/mman.h>

#include "gen/svg-icon.h"

static cairo_surface_t* cairo_tray[8];
static cairo_surface_t* cairo_cover;
static cairo_surface_t* cairo_cover_pending;
static cairo_surface_t* cairo_background;
static cairo_surface_t* cairo_surface;
static cairo_t* cr;

static PangoFontDescription* font_desc;
static PangoLayout* font_layout;

static double spread;
static double scale;

#define rgb_create(hex) \
	((double)((hex >> 0x10) & 0xFF) / 0xFF), \
	((double)((hex >> 0x08) & 0xFF) / 0xFF), \
	((double)((hex >> 0x00) & 0xFF) / 0xFF)

static void background_gradient(cairo_t* cr)
{
	cairo_pattern_t* pattern = cairo_pattern_create_linear(0.0, 0.0, 0.0, 40.0);

	cairo_pattern_add_color_stop_rgba(pattern, 0.0, rgb_create(0x232334), 1.0);
	cairo_pattern_add_color_stop_rgba(pattern, 1.0, rgb_create(0x313244), 1.0);

	cairo_rectangle(cr, 0, 0, spread * 2560.0, 40.0);

	cairo_set_source(cr, pattern);
	cairo_fill(cr);

	cairo_pattern_destroy(pattern);
}
static void background_player(cairo_t* cr)
{
	const double x = spread * (OFFSET_POWER + OFFSET_TRAY + OFFSET_PLAYER);
	cairo_translate(cr, x + 8 * (40.0 + SPACING_TRAY), 0.0);

	cairo_set_source_rgb(cr, rgb_create(0x585B70));
	cairo_svg_play_bg_1(cr);
	cairo_fill(cr);

	cairo_set_source_rgb(cr, rgb_create(0x45475A));
	cairo_set_line_width(cr, 8.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	cairo_new_path(cr);
	cairo_move_to(cr, 151.0, 28.0);
	cairo_line_to(cr, 151.0 + 200.0, 28.0);
	cairo_stroke(cr);
}
static void background_workspaces(cairo_t* cr)
{
	const double x = (spread * 2560.0 - (SPACING_WORKSPACES * 9 + 400.0)) / 2;

	cairo_set_source_rgb(cr, rgb_create(0x45475A));
	cairo_set_line_width(cr, 16.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	cairo_new_path(cr);
	cairo_move_to(cr, x + 8.0, 20.0);
	cairo_line_to(cr, x + 500.0, 20.0);
	cairo_stroke(cr);
}
static void background_diag(cairo_t* cr)
{
	const double x = spread * (OFFSET_POWER + OFFSET_TRAY + OFFSET_PLAYER - 2560.0);
	cairo_translate(cr, -x - 8 * (40.0 + SPACING_TRAY), 0.0);

	const double p = 1.5707963267948966;

	void (*diag_svg[])(cairo_t*) = {
		cairo_svg_home_1,
		cairo_svg_root_1,
		cairo_svg_ram_1,
		cairo_svg_cpu_1,
		cairo_svg_gpu_1,
	};
	double diag_width[] = { 160, 160, 160, 130, 130 };
	
	// ====================      diagnostics     ====================

	for (int i = 0; i < 5; i++)
	{
		cairo_translate(cr, -diag_width[i] - SPACING_DIAG, 0.0);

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
static void background()
{
	cairo_t* cr = cairo_create(cairo_background);

	cairo_identity_matrix(cr);
	cairo_scale(cr, scale, scale);

	background_gradient(cr);
	background_workspaces(cr);
	background_player(cr);
	background_diag(cr);

	cairo_destroy(cr);
}

static void draw_clear()
{
	cairo_identity_matrix(cr);
	cairo_scale(cr, scale, scale);

	cairo_set_source_surface(cr, cairo_background, 0.0, 0.0);
	cairo_paint(cr);
}
static void draw_power()
{
	cairo_translate(cr, spread * OFFSET_POWER, 0.0);

	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } press = { rgb_create(0xF38BA8) };
	struct { double r, g, b; } activ = { rgb_create(0x585B70) };
	cairo_set_source_rgb(cr
		, button_get_color(button_power, basic.r, hover.r, press.r, activ.r)
		, button_get_color(button_power, basic.g, hover.g, press.g, activ.g)
		, button_get_color(button_power, basic.b, hover.b, press.b, activ.b)
	);

	cairo_arc(cr, 20.0, 20.0, 17.0, 0.0, 6.283185307179586);
	cairo_fill(cr);

	cairo_set_source_rgb(cr, rgb_create(0x1E1E2E));
	cairo_set_line_width(cr, 1.5);
	cairo_arc(cr, 20.0, 20.0, 14.25, 0.0, 6.283185307179586);
	cairo_stroke(cr);

	cairo_svg_power_1(cr);
	cairo_fill(cr);
}
static void draw_tray()
{
	struct { double r, g, b; } basic = { rgb_create(0x585B70) };
	struct { double r, g, b; } hover = { rgb_create(0x9399b2) };
	struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
	struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };

	cairo_save(cr);
	cairo_identity_matrix(cr);

	double x0 = (OFFSET_TRAY + OFFSET_POWER) * spread;
	for (int i = 0; i < 8; i++)
	{
		cairo_set_source_rgb(cr
			, button_get_color(button_apps + i, basic.r, hover.r, press.r, activ.r)
			, button_get_color(button_apps + i, basic.g, hover.g, press.g, activ.g)
			, button_get_color(button_apps + i, basic.b, hover.b, press.b, activ.b)
		);

		double x = (x0 + i * (40.0 + SPACING_TRAY)) * scale;

		cairo_mask_surface(cr, cairo_tray[i], x, 0.0);
	}

	cairo_restore(cr);
	cairo_translate(cr, spread * OFFSET_TRAY, 0.0);
	cairo_translate(cr, 8 * (40.0 + SPACING_TRAY), 0.0);
}
static void draw_player()
{
	cairo_translate(cr, spread * OFFSET_PLAYER, 0.0);

	if (!button_get_activ(button_apps_4))
	{
		pango_font_description_set_absolute_size(font_desc, 16.0 * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_MEDIUM);
		pango_layout_set_font_description(font_layout, font_desc);

		pango_layout_set_text(font_layout, "Spotify is offline", -1);

		cairo_move_to(cr, 50.0, -2.0);
		cairo_set_source_rgb(cr, rgb_create(0xA6ADC8));
		pango_cairo_show_layout(cr, font_layout);
		cairo_new_path(cr);

		return;
	}

	double player_progress = context.player_current / context.player_target;

	void (*play_svg[])(cairo_t*) = {
		cairo_svg_play_bwd_1,
		button_get_activ(button_player_m)
			? cairo_svg_play_stop_1
			: cairo_svg_play_start_1,
		cairo_svg_play_fwd_1,
	};

	// ====================      player icon     ====================

	cairo_surface_t* pending = atomic_exchange(&cairo_cover_pending, 0);
	if (pending)
	{
		cairo_surface_destroy(cairo_cover);
		cairo_cover = pending;
	}

	cairo_set_source_surface(cr, cairo_cover, 0, 0);
	cairo_paint(cr);

	if (context.player_loading > 0)
	{
		const double p = 1.5707963267948966;
		cairo_arc(cr, 26.0, 26.0, 12.0, 0 * p, 1 * p);
		cairo_arc(cr, 14.0, 26.0, 12.0, 1 * p, 2 * p);
		cairo_arc(cr, 14.0, 14.0, 12.0, 2 * p, 3 * p);
		cairo_arc(cr, 26.0, 14.0, 12.0, 3 * p, 4 * p);
		cairo_close_path(cr);

		cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.4);
		cairo_fill(cr);

		double angle = context.player_loading;
		cairo_arc(cr, 20.0, 20.0, 10.0, angle, angle + 4);

		cairo_set_source_rgb(cr, rgb_create(0x45475A));

		cairo_set_line_width(cr, 4.0);
		cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
		cairo_stroke(cr);
	}

	// ====================      player text     ====================
	
	pango_font_description_set_absolute_size(font_desc, 16.0 * PANGO_SCALE);
	pango_font_description_set_weight(font_desc, PANGO_WEIGHT_MEDIUM);
	pango_layout_set_font_description(font_layout, font_desc);

	int w, h;
	pango_layout_set_text(font_layout, context.player_artist, -1);
	pango_layout_get_size(font_layout, &w, &h);

	cairo_move_to(cr, 50.0, -2.0);
	cairo_set_source_rgb(cr, rgb_create(0xA6ADC8));
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);

	cairo_move_to(cr, 58.0 + (double)w / PANGO_SCALE, 10.5);
	cairo_line_to(cr, 74.0 + (double)w / PANGO_SCALE, 10.5);
	cairo_set_line_width(cr, 1.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
	cairo_stroke(cr);

	pango_font_description_set_weight(font_desc, PANGO_WEIGHT_LIGHT);

	int lim = (360.0 - 84.0) * PANGO_SCALE - w;
	pango_layout_set_ellipsize(font_layout, PANGO_ELLIPSIZE_END);
	pango_layout_set_width(font_layout, lim);
	pango_layout_set_text(font_layout, context.player_title, -1);

	cairo_move_to(cr, 84.0 + (double)w / PANGO_SCALE, -2.0);
	cairo_set_source_rgb(cr, rgb_create(0xCDD6F4));
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);

	// ====================    player progress   ====================

	cairo_set_line_width(cr, 8.0);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

	cairo_new_path(cr);
	cairo_move_to(cr, 151.0, 28.0);
	cairo_line_to(cr, 151.0 + 200.0 * player_progress, 28.0);
	cairo_set_source_rgb(cr, rgb_create(0xA6E3A1));
	cairo_stroke(cr);

	// ====================    player buttons    ====================

	for (int i = 0; i < 3; i++)
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x1E1E2E) };
		cairo_set_source_rgb(cr
			, button_get_color(button_player + i, basic.r, hover.r, press.r, activ.r)
			, button_get_color(button_player + i, basic.g, hover.g, press.g, activ.g)
			, button_get_color(button_player + i, basic.b, hover.b, press.b, activ.b)
		);

		play_svg[i](cr);
		cairo_fill(cr);
	}
}
static void draw_workspaces()
{
	const double p = 1.5707963267948966;

	cairo_identity_matrix(cr);
	cairo_scale(cr, scale, scale);
	cairo_translate(cr, (spread * 2560.0 - (SPACING_WORKSPACES * 9 + 400.0)) / 2, 0.0);

	// ====================      workspaces      ====================

	for (int i = 0; i < 10; i++)
	{
		struct { double r, g, b; } basic = { rgb_create(0x1E1E2E) };
		struct { double r, g, b; } hover = { rgb_create(0x7f849c) };
		struct { double r, g, b; } press = { rgb_create(0xF9E2AF) };
		struct { double r, g, b; } activ = { rgb_create(0x89B4FA) };

		cairo_set_source_rgb(cr
			, button_get_color(button_ws + i, basic.r, hover.r, press.r, activ.r)
			, button_get_color(button_ws + i, basic.g, hover.g, press.g, activ.g)
			, button_get_color(button_ws + i, basic.b, hover.b, press.b, activ.b)
		);

		cairo_arc(cr, 20.0, 20.0, 6.0, 0.0, 4 * p);
		cairo_fill(cr);

		cairo_translate(cr, 40.0 + SPACING_WORKSPACES, 0.0);
	}

	// ====================  workspace selected  ====================

	cairo_translate(cr,
		(40.0 + SPACING_WORKSPACES) * (context.workspace_pos - 10.0), 0.0);

	cairo_arc(cr, 20.0, 20.0, 11.0, 0.0, 4 * p);
	cairo_set_source_rgb(cr, rgb_create(0xF5C2E7));
	cairo_fill(cr);

	cairo_arc(cr, 20.0, 20.0, 8.25, 0.0, 4 * p);
	cairo_set_source_rgb(cr, rgb_create(0x1E1E2E));
	cairo_set_line_width(cr, 1.5);
	cairo_stroke(cr);
}
static void draw_diagnostics()
{
	const double p = 1.5707963267948966;

	cairo_identity_matrix(cr);
	cairo_scale(cr, scale, scale);
	cairo_translate(cr, spread * 2560.0, 0.0);

	char buffer[5][9] = {
		"XXXXX KB",
		"XXXXX KB",
		"XXXXX KB",
		"XX °C",
		"XX °C"
	};

	for (int i = 0; i < 3; i++)
	{
		double value = context.value_current[i];

		if (value >= 1000)
		{
			value /= 1024;
			buffer[i][6] = 'M';
		}
		if (value >= 1000)
		{
			value /= 1024;
			buffer[i][6] = 'G';
		}
		if (value >= 1000)
		{
			value /= 1024;
			buffer[i][6] = 'T';
		}

		if (value < 10)
		{
			buffer[i][0] = '0' + (int)(value / 1) % 10;
			buffer[i][1] = '.';
			buffer[i][2] = '0' + (int)(value * 10) % 10;
			buffer[i][3] = '0' + (int)(value * 100) % 10;
			buffer[i][4] = '0' + (int)(value * 1000) % 10;
		}
		else if (value < 100)
		{
			buffer[i][0] = '0' + (int)(value / 10) % 10;
			buffer[i][1] = '0' + (int)(value / 1) % 10;
			buffer[i][2] = '.';
			buffer[i][3] = '0' + (int)(value * 10) % 10;
			buffer[i][4] = '0' + (int)(value * 100) % 10;
		}
		else
		{
			buffer[i][0] = '0' + (int)(value / 100) % 10;
			buffer[i][1] = '0' + (int)(value / 10) % 10;
			buffer[i][2] = '0' + (int)(value / 1) % 10;
			buffer[i][3] = '.';
			buffer[i][4] = '0' + (int)(value * 10) % 10;
		}
	}

	for (int i = 3; i < 5; i++)
	{
		buffer[i][0] = '0' + ((int)(context.value_current[i]) / 10);
		buffer[i][1] = '0' + ((int)(context.value_current[i]) % 10);
	}

	double diag_width[] = { 160, 160, 160, 130, 130 };
	uint32_t diag_color[] = { 0x94E2D5, 0x94E2D5, 0x89B4FA, 0xCBA6F7, 0xCBA6F7 };

	for (int i = 0; i < 5; i++)
	{
		cairo_translate(cr, -diag_width[i] - SPACING_DIAG, 0.0);

		double e = (1 + 2 * context.usage_current[i] / 100.0) * p;

		cairo_arc(cr, 56.0, 21.0, 14.0, 1.5 * p, 1.5 * e);
		cairo_set_source_rgb(cr, rgb_create(diag_color[i]));
		cairo_set_line_width(cr, 4.0);
		cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
		cairo_stroke(cr);

		const int val = (int)(context.usage_current[i]);
		char buf[] = {
			'1',
			'0' + (val / 10),
			'0' + (val % 10),
			'\0',
		};
		
		char* str = buf;
		if (val < 10) str++;
		if (val < 100) str++;

		pango_font_description_set_absolute_size(font_desc, 14.0 * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
		pango_layout_set_font_description(font_layout, font_desc);

		int w, h;
		pango_layout_set_text(font_layout, str, -1);
		pango_layout_get_size(font_layout, &w, &h);

		double x = (32.0 - (double)w / PANGO_SCALE) / 2 + 40.0;
		double y = (40.0 - (double)h / PANGO_SCALE) / 2 + 1.5;

		cairo_move_to(cr, x, y);
		pango_cairo_show_layout(cr, font_layout);
		cairo_new_path(cr);

		pango_font_description_set_absolute_size(font_desc, 18.0 * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
		pango_layout_set_font_description(font_layout, font_desc);

		pango_layout_set_text(font_layout, buffer[i], -1);

		cairo_move_to(cr, 80.0, 7.0);
		cairo_set_source_rgb(cr, rgb_create(0xA6ADC8));
		pango_cairo_show_layout(cr, font_layout);
		cairo_new_path(cr);
	}
}
static void draw_time()
{
	cairo_translate(cr, -spread * OFFSET_CLOCK, 0.0);

	uint32_t time_minutes = (context.clock_time / 60 / 60) % 60;
	uint32_t time_hours = (context.clock_time / 60 / 60) / 60;

	const char clock_time[] = {
		'0' + time_hours / 10,
		'0' + time_hours % 10,
		':',
		'0' + time_minutes / 10,
		'0' + time_minutes % 10,
		'\0'
	};

	pango_font_description_set_absolute_size(font_desc, 24.0 * PANGO_SCALE);
	pango_font_description_set_weight(font_desc, PANGO_WEIGHT_SEMIBOLD);
	pango_layout_set_font_description(font_layout, font_desc);
	
	int w, h;
	pango_layout_set_text(font_layout, clock_time, -1);
	pango_layout_get_size(font_layout, &w, &h);

	cairo_move_to(cr, -(double)w / PANGO_SCALE, -6.0);
	cairo_set_source_rgb(cr, rgb_create(0xCDD6F4));
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);
}
static void draw_date()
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
		clock_date[i] = clock_days[context.clock_date_weekday][i];
	}

	clock_date[sizeof(clock_date) - 6] = '0' + ((context.clock_date_day / 10));
	clock_date[sizeof(clock_date) - 5] = '0' + ((context.clock_date_day % 10));
	clock_date[sizeof(clock_date) - 3] = '0' + ((context.clock_date_month) / 10);
	clock_date[sizeof(clock_date) - 2] = '0' + ((context.clock_date_month) % 10);

	pango_font_description_set_absolute_size(font_desc, 14.0 * PANGO_SCALE);
	pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
	pango_layout_set_font_description(font_layout, font_desc);
	
	int w, h;
	pango_layout_set_text(font_layout, clock_date, -1);
	pango_layout_get_size(font_layout, &w, &h);

	cairo_move_to(cr, -(double)w / PANGO_SCALE, 19.0);
	cairo_set_source_rgb(cr, rgb_create(0xA6ADC8));
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);
}

static void update_power(double x, double y)
{
	const double start = spread * (OFFSET_POWER);
	const double width = WIDTH_POWER;

	if ((start <= x) && (x <= start + width))
	{
		button_flip_hover(button_power);
	}
}
static void update_tray(double x, double y)
{
	const double start = spread * (OFFSET_POWER + OFFSET_TRAY);
	const double width = 8 * (SPACING_TRAY + 40.0);
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width))
	{
		const int n = delta / (SPACING_TRAY + 40.0);
		const double _x = delta - n * (SPACING_TRAY + 40.0) - 20.0;
		const double _y = y - 20.0;
		if ((_x * _x) + (_y * _y) <= (17.0 * 17.0))
		{
			button_flip_hover(button_apps + n);
		}
	}
}
static void update_player(double x, double y)
{
	const double start = spread * (OFFSET_POWER + OFFSET_TRAY + OFFSET_PLAYER)
		+ 8 * (40.0 + SPACING_TRAY);
	const double width = 142.0;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width) && (y > 16.0))
	{
		if (delta > 109.0)
		{
			button_flip_hover(button_player_r);
		}
		else if (delta > 79.0)
		{
			button_flip_hover(button_player_m);
		}
		else if (delta > 47.0)
		{
			button_flip_hover(button_player_l);
		}
	}
}
static void update_workspaces(double x, double y)
{
	const double width = (SPACING_WORKSPACES * 9 + 400.0);
	const double start = (spread * 2560.0 - width) / 2;
	const double delta = (x - start);

	if ((0 <= delta) && (delta <= width))
	{
		const int n = delta / (SPACING_WORKSPACES + 40.0);
		const double _x = delta - n * (SPACING_WORKSPACES + 40.0) - 20.0;
		const double _y = y - 20.0;
		if ((_x * _x) + (_y * _y) <= (15.0 * 15.0))
		{
			button_flip_hover(button_ws + n);
		}
	}
}

void update(double x, double y)
{
	x /= scale;
	y /= scale;

	context.button_hover &= ~((1u << button_count) - 1);

	update_power(x, y);
	update_tray(x, y);
	update_player(x, y);
	update_workspaces(x, y);

	{
		const double acc = 0.1 * (context.workspace_dst - context.workspace_pos);
		context.workspace_pos += 1.0 * context.workspace_vel;
		context.workspace_vel *= 0.5;
		context.workspace_vel += acc;
	}

	for (int i = 0; i < button_count; i++)
	{
		const uint32_t a_hover = button_get_hover(i) ? 262 : 0;
		const uint32_t a_press = 0;
		const uint32_t a_activ = button_get_activ(i) ? 262 : 0;

		context.ratio_hover[i] += (a_hover - context.ratio_hover[i]) / 8u;
		context.ratio_press[i] += (a_press - context.ratio_press[i]) / 8u;
		context.ratio_activ[i] += (a_activ - context.ratio_activ[i]) / 8u;

		if (button_get_hover(button_pressed) && a_hover)
		{
			context.ratio_press[i] = 255;
		}
	}
	for (int i = 0; i < metric_count; i++)
	{
		context.usage_current[i] += 
			(context.usage_target[i] - context.usage_current[i]) / 64.0f;
	}
	for (int i = 0; i < metric_count; i++)
	{
		context.value_current[i] += 
			(context.value_target[i] - context.value_current[i]) / 32.0f;
	}
	if (context.player_loading > 0)
	{
		context.player_loading += 0.02;
	}
}
void draw()
{
	draw_clear();
	draw_power();
	draw_tray();
	draw_player();
	draw_workspaces();
	draw_diagnostics();
	draw_time();
	draw_date();
}

void draw_cover_load(const char* name)
{
	cairo_surface_t* cover = cairo_image_surface_create_from_png(name);
	cairo_surface_t* prev = atomic_exchange(&cairo_cover_pending, cover);
	if (prev) cairo_surface_destroy(prev);
}
void draw_cover_conv(const char* name, void* data, uint32_t w, uint32_t h)
{
	cairo_surface_t* image = cairo_image_surface_create_for_data(
		data, CAIRO_FORMAT_ARGB32, w, h, w * 4);
	
	int height = cairo_image_surface_get_height(cairo_surface);
	const double p = 1.5707963267948966;
	cairo_surface_t* cover = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, height, height);

	cairo_t* cr = cairo_create(cover);

	cairo_scale(cr, scale, scale);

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

	cairo_surface_t* prev = atomic_exchange(&cairo_cover_pending, cover);
	if (prev) cairo_surface_destroy(prev);
}
void create_draw(uint32_t w, uint32_t h, int fd)
{
	size_t size = w * h * 4;
	
	void* data = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	cairo_surface = cairo_image_surface_create_for_data(
        data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	cairo_background = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	cairo_cover = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, h, h);
	
	scale = h / 40.0;
	spread = w / 2560.0 / scale;

	void (*const tray_svg[])(cairo_t*) = {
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
		cairo_tray[i] = cairo_image_surface_create(CAIRO_FORMAT_A8, h, h);
		cairo_t* cr = cairo_create(cairo_tray[i]);

		cairo_scale(cr, scale, scale);
		cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 1.0);

		tray_svg[i](cr);
		cairo_fill(cr);
	}

	background();

	cr = cairo_create(cairo_surface);
	font_desc = pango_font_description_from_string("Sans");
	font_layout = pango_cairo_create_layout(cr);
}
