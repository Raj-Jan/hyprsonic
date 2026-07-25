#pragma once
#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#define rgb_create(hex) \
	(((hex >> 0x10) & 0xFF) / 255.0), \
	(((hex >> 0x08) & 0xFF) / 255.0), \
	(((hex >> 0x00) & 0xFF) / 255.0)

typedef struct { float r, g, b, a; } color_t;

static void color_lerp(color_t* color, const uint32_t target, float t)
{
	const color_t c1 = { rgb_create(target) };

	float f = 1.0 - t;
	color->r = f * color->r + t * c1.r;
	color->g = f * color->g + t * c1.g;
	color->b = f * color->b + t * c1.b;
	color->a = f * color->a + t * c1.a;
}

static void cairo_path(cairo_t *cr, const char* path)
{
	double x = 0, y = 0;
	char* str = (char*)path;
	char t;
	while ((t = *str))
	{
		if (t == 'M')
		{
			x = strtod(++str, &str);
			y = strtod(++str, &str);
			cairo_move_to(cr, x, y);
			continue;
		}
		if (t == 'L')
		{
			x = strtod(++str, &str);
			y = strtod(++str, &str);
			cairo_line_to(cr, x, y);
			continue;
		}
		if (t == 'H')
		{
			x = strtod(++str, &str);
			cairo_line_to(cr, x, y);
			continue;
		}
		if (t == 'V')
		{
			y = strtod(++str, &str);
			cairo_line_to(cr, x, y);
			continue;
		}
		if (t == 'C')
		{
			double x1 = strtod(++str, &str);
			double y1 = strtod(++str, &str);
			double x2 = strtod(++str, &str);
			double y2 = strtod(++str, &str);
			x = strtod(++str, &str);
			y = strtod(++str, &str);
			cairo_curve_to(cr, x1, y1, x2, y2, x, y);
			continue;
		}
		if (t == 'Z')
		{
			++str;
			cairo_close_path(cr);
			continue;
		}
	}
}
static void cairo_grad(cairo_t *cr, double h, double a1, double a2)
{
	cairo_pattern_t* pattern = cairo_pattern_create_linear(0.0, 0.0, 0.0, h);
	cairo_pattern_add_color_stop_rgba(pattern, 0.0, rgb_create(0x232334), a1);
	cairo_pattern_add_color_stop_rgba(pattern, 1.0, rgb_create(0x313244), a2);
	cairo_set_source(cr, pattern);
	cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
	cairo_fill(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	cairo_pattern_destroy(pattern);
}
