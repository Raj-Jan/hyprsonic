#include "dbus.h"
#include "hyprland.h"
#include "main.h"
#include "panel.h"
#include "sample.h"
#include "thread.h"
#include "wayland.h"

#include <stdio.h>
#include <stdlib.h>

#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/timerfd.h>

#define frames_per_second 60
#define frames_per_minute (frames_per_second * 60)
#define frames_per_hour (frames_per_minute * 60)
#define frames_per_day (frames_per_hour * 24)
#define frames_per_sample (frames_per_second / 2)

static void set_directory(const char* path)
{
	struct stat sb;
	if (stat(path, &sb) != 0)
	{
		mkdir(path, 0700);
	}
	chdir(path);
}

static void launch_application(const char *app_path)
{
    pid_t pid = fork();
      
    if (pid != 0) return;
    
    setsid();

	int nullfd = open("/dev/null", O_RDWR);
    dup2(nullfd, STDIN_FILENO);
    dup2(nullfd, STDOUT_FILENO);
    dup2(nullfd, STDERR_FILENO);

    if (nullfd > STDERR_FILENO)
        close(nullfd);

    execl(app_path, app_path, (char*)0);
    exit(EXIT_FAILURE);
}

static int frame_panel(wayland_core_t *core, wayland_tile_t* tile, panel_t *panel)
{
	int s = wayland_tile_state(tile);

	if (s < 0) return 0;
	if (s > 0)
	{
		panel_delete(panel);

		uint32_t w, h;
		void* data = wayland_tile_configure(core, tile, &w, &h, 1);
		panel_create(panel, data, w, h);
	}
	
	double x = 0;
	double y = 0;
	long e = wayland_tile_events(core, tile, &x, &y);
	if (e & wayland_input_press)
	{
		panel_set_press(panel, 1);
	}
	if (e & wayland_input_release)
	{
		panel_set_press(panel, 0);

		const char* apps_cmd[] =
		{
			"/usr/bin/code",
			"/usr/bin/firefox",
			"/usr/bin/vesktop",
			"/usr/bin/steam",
			"/usr/bin/spotify-launcher",
			"/usr/bin/blender",
			"/usr/bin/krita",
			"/usr/bin/osu-lazer"
		};

		for (int i = 0; i < 8; i++)
		{
			if (panel->button_activ & (1ul << (panel_button_apps + i))) continue;
			if (panel->button_hover & (1ul << (panel_button_apps + i)))
			{
				launch_application(apps_cmd[i]);
			}
		}
		for (int i = 0; i < 10; i++)
		{
			if (panel->button_hover & (1ul << (panel_button_ws + i)))
			{
				hyprland_move_to(i);
			}
		}

		if (panel->button_hover & (1ul << panel_button_player_l))
		{
			dbus_send(panel, "Previous");
		}
		if (panel->button_hover & (1ul << panel_button_player_m))
		{
			dbus_send(panel, "PlayPause");
		}
		if (panel->button_hover & (1ul << panel_button_player_r))
		{
			dbus_send(panel, "Next");
		}
	}
	
	if (panel_render(panel, x, y))
	{
		wayland_tile_frame(core, tile);
		return 1;
	}
	return 0;
}

static int timer_make()
{
	const int fd = timerfd_create(CLOCK_REALTIME, 0);
	struct itimerspec time = { .it_value = { .tv_nsec = 1 } };
	timerfd_settime(fd, 0, &time, 0);
	return fd;
}

static long time_measure(struct timespec* tm)
{
	struct timespec tp;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

	long dif_nsec = tp.tv_nsec - tm->tv_nsec;
	long dif_sec = tp.tv_sec - tm->tv_sec;
	long dif = dif_sec * 1000000 + dif_nsec / 1000;
	*tm = tp;
	return dif; 
}

int main(int argc, char* argv[], char* envp[])
{
	set_directory("/home/remi/.cache/hyprsonic");

	wayland_core_t core;
	wayland_core_create(&core);

	hyprland_t* hyprland = 0;
	panel_t panel = { };

	create_thread(&panel);

	struct pollfd fds[] = {
		{ .fd = timer_make(), .events = POLLIN },
		{ .fd = create_hyprland(&hyprland, &panel), .events = POLLIN },
		{ .fd = create_dbus(&panel), .events = POLLIN }
	};

	uint32_t time_total[6] = {};
	uint32_t time_count[6] = {};

	uint8_t tile_opening = window_panel;
	wayland_tile_t *tile_panel = 0;

	uint32_t time_old;
	uint32_t time_new = frames_per_hour - 1;

	while (poll(fds, sizeof(fds) / sizeof(*fds), -1) > 0)
	{
		struct timespec tp;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

		if (fds[2].revents & POLLIN) // dbus
		{
			handle_dbus(&panel);

			time_total[4] += time_measure(&tp);
			time_count[4] += 1;
		}
		if (fds[1].revents & POLLIN)
		{
			handle_hyprland(hyprland, &panel, fds[1].fd);

			time_total[5] += time_measure(&tp);
			time_count[5] += 1;
		}
		if (fds[0].revents & POLLIN)
		{
			{
				uint64_t times;
				read(fds[0].fd, &times, sizeof(times));

				time_old = time_new;
				time_new += times;
			}

			wayland_core_dispatch(&core);

			while (tile_opening)
			{
				wayland_tile_t *tile = 0;
				if (!wayland_tile_search(&core, &tile)) break;

				if (tile_opening & window_panel)
				{
					tile_opening ^= window_panel;
					wayland_tile_create(&core, tile_panel = tile, 1, 0, 40);
					continue;
				}
			}

			if ((time_old / frames_per_hour) != (time_new / frames_per_hour))
			{
				const uint32_t period = 1e+9 / frames_per_second + 1;
				struct timespec now;
				clock_gettime(CLOCK_REALTIME, &now);

				uint32_t frames = now.tv_nsec / period + 1;
				if (frames > frames_per_second)
				{
					frames -= frames_per_second;
					now.tv_sec += 1;
				}

				struct tm tm;
				localtime_r(&now.tv_sec, &tm);
				time_new = frames
					+ (frames_per_second * tm.tm_sec)
					+ (frames_per_minute * tm.tm_min)
					+ (frames_per_hour * tm.tm_hour);
				time_new = time_new % frames_per_day;

				struct itimerspec time;
				time.it_interval.tv_sec = 0;
				time.it_interval.tv_nsec = period;
				time.it_value.tv_sec = now.tv_sec;
				time.it_value.tv_nsec = frames * period + 10000;
				timerfd_settime(fds[0].fd, TFD_TIMER_ABSTIME, &time, 0);

				panel_set_date(&panel, tm.tm_wday, tm.tm_mon + 1, tm.tm_mday);
			}
			if ((time_new / frames_per_minute) != (time_old / frames_per_minute))
			{
				const uint32_t minute = (time_new / frames_per_minute) % 60;
				const uint32_t hour = (time_new / frames_per_hour);
				panel_set_time(&panel, minute, hour);
			}
			if ((time_new / frames_per_second) != (time_old / frames_per_second))
			{
				panel_inc_progress(&panel, 1000.0);

				const uint32_t num = sizeof(time_total) / sizeof(*time_total);
				const uint32_t second = (time_new / frames_per_second) % 60;
				const uint32_t minute = (time_new / frames_per_minute) % 60;
				const uint32_t hour = (time_new / frames_per_hour);
				
				uint32_t total = 0;
				for (int i = 0; i < num; i++)
				{
					total += time_total[i];
				}

				printf("%02u:%02u:%02u | %5.2f%% %7uus"
					" | %3u %6uus | %3u %6uus | %3u %6uus | %3u %6uus | %3u %6uus | %3u %6uus\n"
					, hour, minute, second
					, total / 1e+4f, total
					, time_count[0], time_total[0]
					, time_count[1], time_total[1]
					, time_count[2], time_total[2]
					, time_count[3], time_total[3]
					, time_count[4], time_total[4]
					, time_count[5], time_total[5]
				);

				for (int i = 0; i < num; i++)
				{
					time_total[i] = 0;
					time_count[i] = 0;
				}
			}

			time_total[0] += time_measure(&tp);
			time_count[0] += 1;

			if ((time_new / frames_per_sample) != (time_old / frames_per_sample))
			{
				meters_sample(&panel);

				time_total[1] += time_measure(&tp);
				time_count[1] += 1;
			}

			if (tile_panel)
			{
				if (frame_panel(&core, tile_panel, &panel))
				{
					time_total[2] += time_measure(&tp);
					time_count[2] += 1;
				}
			}
		}
	}

	return 0;    
}
