#include "draw.h"
#include "root.h"
#include "menu.h"

#include <stdio.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/timerfd.h>

#define frames_per_second 60
#define frames_per_minute (60 * frames_per_second)
#define frames_per_hour (60 * frames_per_minute)

void menu_set_dirty(menu_t *menu, int i)
{
	menu->dirty |= (1ul << i);
}
void menu_set_hover(menu_t *menu, int i)
{
	menu->button_hover |= (1u << i);
}

int    menu_get_dirty(menu_t *menu, int i)
{
	return (menu->dirty >> i) & 1ul;
}
double menu_get_press(menu_t *menu, int i)
{
	return menu->ratio_press[i] / 255.0;
}
double menu_get_hover(menu_t *menu, int i)
{
	return menu->ratio_hover[i] / 255.0;
}

static int time_create()
{
    const int fd = timerfd_create(CLOCK_REALTIME, 0);
    struct itimerspec time = { .it_value = { .tv_nsec = 1 } };
    timerfd_settime(fd, 0, &time, 0);
    return fd;
}
static int time_passed(uint32_t now, uint32_t old, uint64_t cnt)
{
    return (now / cnt) != (old / cnt);
}

static void animate_button(menu_t *menu)
{
	menu->button_press = menu->button_press & menu->button_hover;
	
	for (int i = 0; i < button_count; i++)
	{
		const int a_hover = menu->button_hover & (1u << i) ? 262 : 0;
		const int a_press = menu->button_press & (1u << i) ? 262 : 0;

		const int d_hover = (a_hover - menu->ratio_hover[i]) / 8u;
		const int d_press = a_press
				? (255 - menu->ratio_press[i])
				: (0 - menu->ratio_press[i]) / 8u;

		menu->ratio_hover[i] += d_hover;
		menu->ratio_press[i] += d_press;

		if (d_hover || d_press)
		{
			menu_set_dirty(menu, i);
		}
	}
}

static int  update_input(menu_t *menu, root_t *root)
{
	uint8_t e;
	double x, y;
	root_events(root, &e, &x, &y);

	if (x > 0 && y > 0)
	{
		menu->button_hover = 0;
		menu_draw_update(menu, x, y);
	}
	if (e & wl_event_press)
	{
		menu->button_press = menu->button_hover;
	}
	if (e & wl_event_release)
	{


		menu->button_press = 0;
	}
	if (e & wl_event_leave)
	{
		menu->button_press = 0;
		menu->button_hover = 0;
		return 0;
	}

    return 1;
}
static void update_tick(menu_t *menu)
{
	animate_button(menu);
}
static void update_hour(menu_t *menu, uint32_t* time_now, int fd)
{
	const uint32_t period = 1e+9 / frames_per_second + 1;
	struct timespec now;
	clock_gettime(CLOCK_REALTIME, &now);

	uint32_t frames = now.tv_nsec / period + 1;
	if (frames >= frames_per_second)
	{
		frames -= frames_per_second;
		now.tv_sec += 1;
	}

	struct tm tm;
	localtime_r(&now.tv_sec, &tm);
	*time_now = frames
		+ (frames_per_second * tm.tm_sec)
		+ (frames_per_minute * tm.tm_min)
		+ (frames_per_hour * tm.tm_hour);

	struct itimerspec time;
	time.it_interval.tv_sec = 0;
	time.it_interval.tv_nsec = period;
	time.it_value.tv_sec = now.tv_sec;
	time.it_value.tv_nsec = frames * period + 1000000;
	timerfd_settime(fd, TFD_TIMER_ABSTIME, &time, 0);

	menu->date_weekday = tm.tm_wday;
	menu->date_month = tm.tm_mon + 1;
	menu->date_day = tm.tm_mday;
	menu->date_year = tm.tm_year;
}
static void update_second(menu_t *menu, uint32_t time_now)
{
	const uint32_t second = (time_now / frames_per_second) % 60;
	const uint32_t minute = (time_now / frames_per_minute) % 60;
	const uint32_t hour = (time_now / frames_per_hour);
	
	uint64_t total = 0
		+ (uint64_t)menu->debug.dur_wayland
		+ (uint64_t)menu->debug.dur_input
		+ (uint64_t)menu->debug.dur_update_tick1
		+ (uint64_t)menu->debug.dur_update_tick2
		+ (uint64_t)menu->debug.dur_drawing
	;

	printf("%02u:%02u:%02u %7luus"
		" | %3u: %6u %6u %6u %6u | %3u: %6u\n"
		, hour, minute, second
		, total / 1000
		, menu->debug.cnt_process
		, menu->debug.dur_wayland / 1000
		, menu->debug.dur_input / 1000
		, menu->debug.dur_update_tick1 / 1000
		, menu->debug.dur_update_tick2 / 1000
		, menu->debug.cnt_drawing
		, menu->debug.dur_drawing / 1000
	);

	menu->debug = (typeof(menu->debug)){};
}

static int render(menu_t *menu, root_t *root)
{
	uint32_t w, h;
	int s = root_states(root, &w, &h);
	if (s < 0) return 0;
	if (s > 0)
	{
		void* data = 0;
		menu_draw_delete(menu, &data);
		root_config(root, w, h, &data);
		menu_draw_create(menu, w, h, data);
		
		menu->dirty = UINT64_MAX;
	}
	if (menu->dirty)
	{
		menu_draw_render(menu);
		root_commit(root);

		menu->dirty = 0;
		return 1;
	}
	return 0;
}

static uint32_t time_measure(struct timespec* tm)
{
	struct timespec tp;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

	uint64_t dif_nsec = tp.tv_nsec - tm->tv_nsec;
	uint64_t dif_sec = tp.tv_sec - tm->tv_sec;
	uint64_t dif = dif_sec * 1000000000 + dif_nsec;
	*tm = tp;
	return (uint32_t)dif;
}

void menu_launch(root_t *root)
{
    menu_t menu = {};
    uint32_t time = -1;

    int fd = time_create();

	while (1)
    {
		struct timespec tp;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

        menu.debug.cnt_process++;

        root_dispatch(root);
		menu.debug.dur_wayland += time_measure(&tp);
    
        if (!update_input(&menu, root)) break;
        menu.debug.dur_input += time_measure(&tp);

        uint64_t times;
        read(fd, &times, sizeof(times));

        for (uint64_t i = 0; i < times; i++)
            update_tick(&menu);
        
        menu.debug.dur_update_tick1 += time_measure(&tp);

        uint32_t time_old = time;
        uint32_t time_now = time_old + times;
        if (time_passed(time_now, time_old, frames_per_hour))
        {
            update_hour(&menu, &time_now, fd);
        }
        if (time_passed(time_now, time_old, frames_per_second))
        {
            update_second(&menu, time_now);
        }

        time = time_now;
        menu.debug.dur_update_tick2 += time_measure(&tp);

        menu.debug.cnt_drawing += render(&menu, root);
        menu.debug.dur_drawing += time_measure(&tp);
    }
}
