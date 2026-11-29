#include "draw.h"
#include "menu.h"
#include "common/draw.h"

#define x_calendar 60.0
#define y_calendar 60.0

#define w_calendar (1400.0 - 80.0)
#define h_calendar (1400.0 - 120.0)

#define num_month_cols 3
#define num_month_rows 4

#define num_day_cols 9
#define num_day_rows 10

#define w_day (w_calendar / (num_day_cols * num_month_cols - 1))
#define h_day (h_calendar / (num_day_rows * num_month_rows - 0))

#define w_month (w_day * num_day_cols)
#define h_month (h_day * num_day_rows)

#define font_month 28.0
#define font_day 16.0

#define x_list (3 * x_calendar + w_calendar)
#define y_list (y_calendar + 50.0)

#define w_list (2560.0 - x_list - 40.0)

#define m_button 60.0

#define w_button 120.0
#define h_button 120.0

#define x_button (2560.0 - w_button * 5 - m_button * 4 - 120.0)
#define y_button (1400.0 - h_button - 80.0)

static double draw_list_title(double x, double y, double w,
	cairo_t *cr, PangoFontDescription *font_desc, PangoLayout *font_layout,
	const char *title)
{
	int _w, _h;

	pango_layout_set_text(font_layout, "AIRING THIS WEEK", -1);
	pango_layout_get_size(font_layout, &_w, &_h);

	cairo_move_to(cr, x, y);
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);

	return (double)_h / PANGO_SCALE;
}
static double draw_list_entry(double x, double y, double w,
	cairo_t *cr, PangoFontDescription *font_desc, PangoLayout *font_layout,
	const char *title)
{
	int _w, _h;

	pango_layout_set_text(font_layout, title, -1);
	pango_layout_set_width(font_layout, w * PANGO_SCALE);
	pango_layout_set_wrap(font_layout, PANGO_WRAP_WORD);
	pango_layout_get_size(font_layout, &_w, &_h);

	cairo_move_to(cr, x, y);
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);

	return (double)_h / PANGO_SCALE;
}
static void draw_list_pill(double x, double y, double w,
	cairo_t *cr, PangoFontDescription *font_desc, PangoLayout *font_layout,
	double Y)
{
	double p = 1.5707963267948966;
	double r = 0.5 * w;
	cairo_arc(cr, x, y - r, r, 0 * p, 2 * p);
	cairo_arc(cr, x, Y + r, r, 2 * p, 4 * p);
	cairo_fill(cr);
}
static void draw_list_day(double x, double y,
	cairo_t *cr, PangoFontDescription *font_desc, PangoLayout *font_layout,
	double Y, const char *day)
{
	int _w, _h;
	pango_layout_set_text(font_layout, day, -1);
	pango_layout_get_size(font_layout, &_w, &_h);

	double dx = (1.0 * _w) / PANGO_SCALE;
	double dy = (0.5 * _h) / PANGO_SCALE;

	cairo_move_to(cr, x - dx, (y + Y) * 0.5 - dy);
	pango_cairo_show_layout(cr, font_layout);
	cairo_new_path(cr);
}

static void draw_calendar(menu_t *menu, cairo_t *cr, PangoLayout *font_layout)
{
	if (!menu_get_dirty(menu, ui_calendar)) return;

	const char *month_name[] = {
		"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
		"JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"
	};
	const char *weekday_name[] = {
		"MON", "TUE", "WED", "THR", "FRI", "SAT", "SUN"
	};

	const uint8_t month_len[] = {
		31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	PangoFontDescription *font_desc = menu->draw.font;

	uint32_t beg = 0; // 1st jan 1900 is Monday
	beg += menu->date_year; // each year is 52 weeks and 1 day

	uint32_t is_leap_year;
	for (uint16_t year = 0; year <= menu->date_year; year++)
	{
		int r1 = (1900 + year) % 4;
		int r2 = (1900 + year) % 100;
		int r3 = (1900 + year) % 400;
		is_leap_year = (!r1 && r2) || !r3;
	
		if (is_leap_year) beg++; // leap years are 1 day longer
	}

	if (is_leap_year) beg--;

	// a leap year can have 54 weeks, but it will end on Monday so 1 is set instead
	uint32_t week_index = (beg % 7) ? 1 : 53;
	uint32_t days_last_month = 31;
	for (int month = 0; month < 12; month++)
	{
		uint32_t days = month_len[month];
		if (month == 1 && is_leap_year) days++;

		beg = beg % 7;
		if (beg == 0) beg = 7;
		uint32_t end = beg + days;

		double x = x_calendar + (month % num_month_cols) * w_month;
		double y = y_calendar + (month / num_month_cols) * h_month;

		int _w, _h;
		double dx;
		double dy;

		uint32_t season_color;
		if (month < 3) season_color = 0x89b4fa; // winter
		else if (month < 6) season_color = 0xa6e3a1; // spring
		else if (month < 9) season_color = 0xf2cdcd; // summer
		else season_color = 0xfab387; // fall

		cairo_set_source_rgb(cr, rgb_create(season_color));

		pango_font_description_set_absolute_size(font_desc, font_month * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
		pango_layout_set_font_description(font_layout, font_desc);

		pango_layout_set_text(font_layout, month_name[month], -1);
		pango_layout_get_size(font_layout, &_w, &_h);

		dx = -(0.5 * _w) / PANGO_SCALE + w_month * 0.45;
		dy = -(0.5 * _h) / PANGO_SCALE + h_day * 1.3;

		cairo_move_to(cr, x + dx, y + dy);
		pango_cairo_show_layout(cr, font_layout);
		cairo_new_path(cr);

		pango_font_description_set_absolute_size(font_desc, font_day * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
		pango_layout_set_font_description(font_layout, font_desc);

		for (int day = 0; day < 7; day++)
		{
			uint32_t color = (day < 6) ? season_color : 0xEBA0AC;
			cairo_set_source_rgb(cr, rgb_create(color));

			pango_layout_set_text(font_layout, weekday_name[day], -1);
			pango_layout_get_size(font_layout, &_w, &_h);

			dx = -(0.5 * _w) / PANGO_SCALE + (day + 1.5) * w_day;
			dy = -(0.5 * _h) / PANGO_SCALE + (2.5) * h_day;

			cairo_move_to(cr, x + dx, y + dy);
			pango_cairo_show_layout(cr, font_layout);
			cairo_new_path(cr);
		}

		cairo_set_source_rgb(cr, rgb_create(0x6C7086));

		for (int week = 0 ; week < 6; week++)
		{
			if (month == 0 && week == 1 && beg == 7) week_index = 1;
			if (month == 11 && week == 5 && beg < 4) week_index = -4;
			int i = week_index + week;

			char buf[3];
			if (i < 10)
			{
				buf[0] = '0' + i;
				buf[1] = '\0';
			}
			else
			{
				buf[0] = '0' + (i / 10);
				buf[1] = '0' + (i % 10);
				buf[2] = '\0';
			}

			pango_layout_set_text(font_layout, buf, -1);
			pango_layout_get_size(font_layout, &_w, &_h);
			dx = -(0.5 * _w) / PANGO_SCALE + w_day * 0.5;
			dy = -(0.5 * _h) / PANGO_SCALE + h_day * (3.5 + week);

			cairo_move_to(cr, x + dx, y + dy);
			pango_cairo_show_layout(cr, font_layout);
			cairo_new_path(cr);
		}

		for (int i = 0; i < 42; i++)
		{
			int active = (i >= beg && i < end);
			uint32_t color = active
				? (((i % 7) == 6) ? 0xEBA0AC : 0xCDD6F4) : 0x6C7086;

			if (active && i % 7 == 0) week_index++;

			int day;
			if (i < beg) day = days_last_month - beg + i + 1;
			else if (i < end) day = i - beg + 1;
			else day = i - end + 1;

			char buf[3];
			if (day < 10)
			{
				buf[0] = '0' + day;
				buf[1] = '\0';
			}
			else
			{
				buf[0] = '0' + (day / 10);
				buf[1] = '0' + (day % 10);
				buf[2] = '\0';
			}

			if (active &&
				day == (menu->date_day - 0) &&
				month == (menu->date_month - 1))
			{
				cairo_set_source_rgb(cr, rgb_create(season_color));

				double p = 1.5707963267948966;
				double px = w_day * (1.5 + (i % 7));
				double py = h_day * (3.5 + (i / 7));
				double r = h_day * 0.5;
				cairo_arc(cr, x + px, y + py, r, 0 * p, 4 * p);
				cairo_fill(cr);

				cairo_set_source_rgb(cr, rgb_create(0x11111B));

				cairo_arc(cr, x + px, y + py, r - 3.0, 0 * p, 4 * p);
				cairo_set_line_width(cr, 2.0);
				cairo_stroke(cr);

				pango_layout_set_text(font_layout, buf, -1);
				pango_layout_get_size(font_layout, &_w, &_h);
				dx = -(0.5 * _w) / PANGO_SCALE + w_day * (1.5 + (i % 7));
				dy = -(0.5 * _h) / PANGO_SCALE + h_day * (3.5 + (i / 7));

				cairo_move_to(cr, x + dx, y + dy);
				pango_cairo_show_layout(cr, font_layout);
				cairo_new_path(cr);
			}
			else
			{
				cairo_set_source_rgb(cr, rgb_create(color));
			}

			pango_layout_set_text(font_layout, buf, -1);
			pango_layout_get_size(font_layout, &_w, &_h);
			dx = -(0.5 * _w) / PANGO_SCALE + w_day * (1.5 + (i % 7));
			dy = -(0.5 * _h) / PANGO_SCALE + h_day * (3.5 + (i / 7));

			cairo_move_to(cr, x + dx, y + dy);
			pango_cairo_show_layout(cr, font_layout);
			cairo_new_path(cr);
		}

		beg += days;
		days_last_month = days;
	}
}
static void draw_list(menu_t *menu, cairo_t *cr, PangoLayout *font_layout)
{
	if (!menu_get_dirty(menu, ui_list)) return;

	PangoFontDescription *font_desc = menu->draw.font;

	cairo_set_source_rgb(cr, rgb_create(0x94E2D5));

	pango_font_description_set_absolute_size(font_desc, 40.0 * PANGO_SCALE);
	pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
	pango_layout_set_font_description(font_layout, font_desc);

	double x = x_list;
	double y = y_list;

	y += draw_list_title(
		x, y, w_list, cr, font_desc, font_layout, "WATCHING THIS WEEK");
	y += 40.0;

	cairo_set_source_rgb(cr, rgb_create(0x9399B2));


	const char *titles[] = {
		/* monday */

		/* tuesday */

		/* wednesday */

		/* thursday */

		/* friday */

		/* saturday */
		"Black Clover 2nd Season",
		"Tokyo Revengers: Santen Sensou-hen",

		/* sunday */
		"Kashita Maryoku wa \"Revo Barai\" de Kyousei Choushuu"
	};

	uint32_t num_titles[] = { 0, 0, 0, 0, 0, 1, 2 };

	const char *days[] = { "MON", "TUE", "WED", "THR", "FRI", "SAT", "SUN" };

	double Y;
	
	int k = 0;
	for (int i = 0; i < 7; i++)
	{
		if (num_titles[i] == 0) continue;

		int today = (menu->date_weekday - 1) % 7;
		int tomorrow = (menu->date_weekday - 0) % 7;
		int yesterday = (menu->date_weekday - 2) % 7;
		if (i == today)
		{
			cairo_set_source_rgb(cr, rgb_create(0xcdd6f4));
		}
		else
		{
			cairo_set_source_rgb(cr, rgb_create(0x9399B2));
		}

		pango_font_description_set_absolute_size(font_desc, 24.0 * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_NORMAL);
		pango_layout_set_font_description(font_layout, font_desc);

		Y = y;

		for (int j = 0; j < num_titles[i]; j++)
		{
			y += 10.0;
			y += draw_list_entry(
				x + 110.0, y, w_list - 110.0, cr, font_desc, font_layout, titles[k++]);
			y += 10.0;
		}

		pango_font_description_set_absolute_size(font_desc, 30.0 * PANGO_SCALE);
		pango_font_description_set_weight(font_desc, PANGO_WEIGHT_LIGHT);
		pango_layout_set_font_description(font_layout, font_desc);

		if (i == yesterday)
		{
			cairo_set_source_rgba(cr, rgb_create(0x94E2D5), 1.0);
		}
		else if (i == today)
		{
			cairo_set_source_rgba(cr, rgb_create(0xa6e3a1), 0.8);
		}
		else if (i == tomorrow)
		{
			cairo_set_source_rgba(cr, rgb_create(0x89dceb), 0.8);
		}
		else
		{
			cairo_set_source_rgba(cr, rgb_create(0xAC9FD1), 1.0);
		}
		

		draw_list_pill(x + 70.0, y, 24.0, cr, font_desc, font_layout, Y);
		draw_list_day(x + 30.0, y, cr, font_desc, font_layout, Y, days[i]);

		y += 40.0;
	}
}
static void draw_buttons(menu_t *menu, cairo_t *cr, PangoLayout *font_layout)
{
	PangoFontDescription *font_desc = menu->draw.font;

	const char *path[] = {
		"M86.0075 41.3775C86.8845 40.5005 88.3499 40.7197 88.7884 41.8736C89.5731 43.9161 90 46.1431 90 48.4624C90 58.6629 81.7381 66.9249 71.5376 66.9249C69.5182 66.9249 67.5682 66.6018 65.745 66.0017L44.1786 87.5682C40.9361 90.8106 35.6743 90.8106 32.4318 87.5682C29.1894 84.3257 29.1894 79.0639 32.4318 75.8214L53.9983 54.255C53.3982 52.4318 53.0751 50.4933 53.0751 48.4624C53.0751 38.2619 61.3371 30 71.5376 30C73.8569 30 76.0839 30.4269 78.1264 31.2116C79.2803 31.6501 79.488 33.1155 78.6225 33.9925L68.3874 44.2276C68.0413 44.5738 67.8451 45.0469 67.8451 45.5315V50.3087C67.8451 51.3241 68.6759 52.1549 69.6913 52.1549H74.4685C74.9531 52.1549 75.4262 51.9587 75.7724 51.6126L86.0075 41.3775Z",
		"M96.0312 61.756L72.6967 84.0648C70.6133 86.0567 67.002 84.6624 67.002 81.8074V69.0595H48.1122C46.2648 69.0595 44.7787 67.6386 44.7787 65.8725V53.1246C44.7787 51.3585 46.2648 49.9377 48.1122 49.9377H67.002V37.1898C67.002 34.3481 70.5994 32.9405 72.6967 34.9324L96.0312 57.2412C97.3229 58.4894 97.3229 60.5078 96.0312 61.756ZM53.668 83.4009V78.0893C53.668 77.2128 52.918 76.4958 52.0012 76.4958H40.334C37.8755 76.4958 35.8893 74.5969 35.8893 72.2465V46.7507C35.8893 44.4003 37.8755 42.5014 40.334 42.5014H52.0012C52.918 42.5014 53.668 41.7843 53.668 40.9079V35.5963C53.668 34.7199 52.918 34.0028 52.0012 34.0028H40.334C32.9725 34.0028 27 39.7128 27 46.7507V72.2465C27 79.2844 32.9725 84.9944 40.334 84.9944H52.0012C52.918 84.9944 53.668 84.2773 53.668 83.4009Z",
		"M50.5354 24.0594C31.46 29.4647 20.5246 49.8129 26.1073 69.5144C31.69 89.2159 51.6746 100.803 70.75 95.3972C80.0314 92.7672 87.389 86.5882 91.8494 78.6713C92.5579 77.4169 92.4108 75.8179 91.4945 74.6928C90.5781 73.5677 89.058 73.1405 87.7271 73.638C87.0818 73.8811 86.4287 74.0963 85.7542 74.2874C72.048 78.1713 57.6786 69.8402 53.6673 55.6841C50.8206 45.6383 53.9515 35.3436 60.9344 28.8193C61.9843 27.8444 62.2989 26.2802 61.7383 24.9188C61.1776 23.5574 59.8556 22.6978 58.4332 22.7697C55.8025 22.898 53.1525 23.3178 50.5354 24.0594Z",
		"M55.2611 56.7063H31.4276C30.6392 56.7063 30 56.0667 30 55.2777V31.4286C30 30.6396 30.6392 30 31.4276 30H37.1381C37.9266 30 38.5658 30.6396 38.5658 31.4286V40.7276C44.0113 34.6761 51.9212 30.8893 60.7148 30.9532C77.0024 31.0715 90.0345 44.2417 89.9999 60.5404C89.9653 76.8164 76.7691 90 60.4957 90C52.8711 90 45.9225 87.1056 40.6862 82.3554C40.0795 81.8051 40.0516 80.8608 40.6306 80.2815L44.6716 76.2379C45.2039 75.7052 46.059 75.6763 46.6228 76.1754C50.3152 79.4448 55.1715 81.4286 60.4957 81.4286C72.0676 81.4286 81.4343 72.0576 81.4343 60.4762C81.4343 48.8968 72.0695 39.5238 60.4957 39.5238C53.5365 39.5238 47.3758 42.9138 43.5695 48.1349H55.2611C56.0495 48.1349 56.6887 48.7745 56.6887 49.5635V55.2777C56.6887 56.0667 56.0495 56.7063 55.2611 56.7063Z",
		"M63.75 32.7059C63.75 30.6561 62.0742 29 60 29C57.9258 29 56.25 30.6561 56.25 32.7059V62.3529C56.25 64.4028 57.9258 66.0588 60 66.0588C62.0742 66.0588 63.75 64.4028 63.75 62.3529V32.7059ZM47.1445 44.1015C48.8438 42.9318 49.2539 40.6156 48.0703 38.9364C46.8867 37.2572 44.543 36.8518 42.8438 38.0215C35.0859 43.3719 30 52.2776 30 62.3529C30 78.7283 43.4297 92 60 92C76.5703 92 90 78.7283 90 62.3529C90 52.2776 84.9141 43.3719 77.1445 38.0215C75.4453 36.8518 73.1133 37.2572 71.918 38.9364C70.7227 40.6156 71.1445 42.9202 72.8438 44.1015C78.6797 48.1316 82.4883 54.8022 82.4883 62.3529C82.4883 74.6287 72.4102 84.5882 59.9883 84.5882C47.5664 84.5882 37.5 74.6287 37.5 62.3529C37.5 54.8022 41.3086 48.12 47.1445 44.1015Z",
	};
	uint32_t color[] = {
		0xCBA6F7, 0xF9E2AF, 0x74C7EC, 0xA6E3A1, 0xF38BA8
	};

	cairo_pattern_t *pattern = cairo_pattern_create_radial(
		60.0, 60.0, 30.0, 60.0, 60.0, 60.0);
	cairo_pattern_add_color_stop_rgba(pattern, 0.0, rgb_create(0x000000), 0.0);
	cairo_pattern_add_color_stop_rgba(pattern, 1.0, rgb_create(0x11111B), 0.7);

	double x = x_button;
	double y = y_button;

	cairo_translate(cr, x, y);

	for (int i = 0; i < 5; i++)
	{
		if (menu_get_dirty(menu, i))
		{
			double p = 1.5707963267948966;
			double r = 60.0;
			cairo_arc(cr, r, r, r, 0 * p, 4 * p);
			cairo_set_source(cr, pattern);
			cairo_fill_preserve(cr);

			double a = menu_get_hover(menu, i);
			a = 0.1 * (1.0 - a) + 1.0 * a;

			printf("darawing button %d with a=%f\n", i, a);

			cairo_set_source_rgba(cr, rgb_create(0xa6adc8), a);
			cairo_set_line_width(cr, 2.0);
			cairo_stroke(cr);

			cairo_path(cr, path[i]);

			cairo_set_source_rgba(cr, rgb_create(0x11111B), a);
			cairo_fill_preserve(cr);

			cairo_set_source_rgba(cr, rgb_create(color[i]), a);
			cairo_stroke(cr);
		}

		cairo_translate(cr, m_button + w_button, 0.0);
	}

	cairo_identity_matrix(cr);

	cairo_pattern_destroy(pattern);
}

static void draw_create_surf(menu_t *menu, uint32_t w, uint32_t h, void* data)
{
	menu->draw.surf = cairo_image_surface_create_for_data(
		data, CAIRO_FORMAT_ARGB32, w, h, 4 * w);
	cairo_t *cr = cairo_create(menu->draw.surf);

	cairo_rectangle(cr, 0.0, 0.0, w, h);
	cairo_grad(cr, h, 0.7, 1.0);

	cairo_destroy(cr);
}
static void draw_create_font(menu_t *menu)
{
    menu->draw.font = pango_font_description_from_string("Sans");
}

static void clear_buttons(menu_t *menu, cairo_t *cr)
{
	for (int i = 0; i < 5; i++)
	{
		if (menu_get_dirty(menu, i))
		{
			double x = x_button + (w_button + m_button) * i;
			double y = y_button;
			cairo_rectangle(cr, x, y, w_button, h_button);
		}
	}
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
	{
		const double width = 5 * w_button * 4 * m_button;
		const double delta = (x - x_button);

		if ((0 <= delta) && (delta <= width))
		{
			const int n = delta / (w_button + m_button);
			const double _x = delta - (n + 0.5) * w_button;
			const double _y = y - (y_button + 0.5 * h_button);
			if ((_x * _x) + (_y * _y) <= (60.0 * 60.0))
			{
				menu_set_hover(menu, n);
			}
		}
	}
	
}
void menu_draw_render(menu_t *menu)
{
	cairo_t *cr = cairo_create(menu->draw.surf);

	clear_buttons(menu, cr);
	cairo_grad(cr, 1400.0, 0.7, 1.0);

	PangoLayout *font_layout = pango_cairo_create_layout(cr);

	draw_calendar(menu, cr, font_layout);
	draw_list(menu, cr, font_layout);
	draw_buttons(menu, cr, font_layout);

	cairo_destroy(cr);
}
