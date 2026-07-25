#include "draw.h"
#include "menu.h"
#include "common/draw.h"

#define x_calendar 100.0
#define y_calendar 20.0

#define w_day 70.0
#define h_day 40.0

#define s_day 14.0
#define s_month 36.0

#define w_month 520.0
#define h_month 420.0

static void draw_calendar(menu_t *menu, cairo_t *cr, PangoLayout *font_layout)
{
	PangoFontDescription *font_desc = menu->draw.font;

	int first = 0; // 1st jan 1900 is Monday
	first += menu->date_year; // each year is 52 weeks and 1 day

	int is_leap_year;
	for (int year = 0; year <= menu->date_year; year++)
	{
		int r1 = (1900 + year) % 4;
		int r2 = (1900 + year) % 100;
		int r3 = (1900 + year) % 400;
		is_leap_year = (!r1 && r2) || !r3;
		if (is_leap_year) first++; // leap years are 1 day longer
	}

	if (is_leap_year) first--;
	first = first % 7;

	const char day_offset[] = { 6, 0, 1, 2, 3, 4, 5 };
	const char month_len[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	int days = -month_len[11];

	for (int month = 0; month < 12; month++)
	{
		int day = -days - day_offset[first] - 7;

		cairo_set_source_rgb(cr, rgb_create(0x89B4FA));

		for (int i = 0; i < 49; i++)
		{
			int color = 0;
			if (i == 7)
			{
				color = 0x585B70;
			}
			if (days < 0)
			{
				if (day > -days)
				{
					day = 1;
					days = month_len[month];
					if (month == 1) days -= !!is_leap_year;

					color = 0xCDD6F4;
				}
			}
			else if (day > days)
			{
				day = 1;
				color = 0x585B70;
			}
			if (color != 0)
			{
				cairo_set_source_rgb(cr, rgb_create(color));
			}

			day++;
			
			const char* str;
			char buf[3];

			if (i < 7)
			{
				const char *label[] = { "Mon", "Tue", "Wed", "Thr", "Fri", "Sat", "Sun" };
				str = label[i];
			}
			else
			{
				buf[0] = '0' + ((day - 1) / 10),
				buf[1] = '0' + ((day - 1) % 10),
				buf[2] = '\0';
				
				str = buf + ((buf[0] != '0') ? 0 : 1);
			}

			double x = x_calendar + (month % 4) * w_month + (i % 7) * w_day;
			double y = y_calendar + (month / 4) * h_month + (i / 7) * h_day;

			int size = i < 7 ? s_day * 1.2 : s_day;
			pango_font_description_set_absolute_size(font_desc, size * PANGO_SCALE);
			pango_font_description_set_weight(font_desc, PANGO_WEIGHT_SEMILIGHT);
			pango_layout_set_font_description(font_layout, font_desc);
			
			int _w, _h;
			pango_layout_set_text(font_layout, str, -1);
			pango_layout_get_size(font_layout, &_w, &_h);

			double dx = -(0.5 * _w) / PANGO_SCALE + w_day;
			double dy = -(0.5 * _h) / PANGO_SCALE + h_day;

			if (i < 7) dy += h_day * 0.1;

			cairo_move_to(cr, x + dx, y + dy);
			pango_cairo_show_layout(cr, font_layout);
			cairo_new_path(cr);
		}
		first = (first + days) % 7;
		days = -days;
	}

}

static void draw_create_surf(menu_t *menu, uint32_t w, uint32_t h, void* data)
{
	menu->draw.surf = cairo_image_surface_create_for_data(
		data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	cairo_t *cr = cairo_create(menu->draw.surf);

	cairo_rectangle(cr, 0.0, 0.0, w, h);
	cairo_grad(cr, h, 0.9, 0.9);

	cairo_destroy(cr);
}
static void draw_create_font(menu_t *menu)
{
    menu->draw.font = pango_font_description_from_string("Sans");
}

void menu_draw_create(menu_t *menu, uint32_t w, uint32_t h, void *data)
{
    draw_create_surf(menu, w, h, data);
	draw_create_font(menu);
}
void menu_draw_delete(menu_t *menu, void **data)
{
    if (!menu->draw.font) return;

	*data = cairo_image_surface_get_data(menu->draw.surf);

    pango_font_description_free(menu->draw.font);

    cairo_surface_destroy(menu->draw.surf);

    menu->draw = (typeof(menu->draw)){};
}

void menu_draw_update(menu_t *menu, double x, double y)
{

}
void menu_draw_render(menu_t *menu)
{
	cairo_t *cr = cairo_create(menu->draw.surf);



	PangoLayout *font_layout = pango_cairo_create_layout(cr);

	draw_calendar(menu, cr, font_layout);

	cairo_destroy(cr);
}
