#include "dbus.h"
#include "hyprland.h"
#include "main.h"
#include "panel.h"
#include "root.h"
#include "thread.h"

#include <stdio.h>
#include <stdlib.h>

#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>

#include <sys/statvfs.h>
#include <sys/timerfd.h>

#define frames_per_sample 30
#define frames_per_second 60
#define frames_per_minute (60 * frames_per_second)
#define frames_per_hour (60 * frames_per_minute)

void core_set_change(core_t *core, uint32_t i)
{
	core->change |= (1ul << i);
}
int  core_get_change(core_t *core, uint32_t i)
{
	uint64_t ret = core->change & (1ul << i);
	return ret != 0;
}

void button_set_activ(core_t *core, int i, int val)
{
	if (val)
	{
		core->button_activ |= (1u << i);
	}
	else
	{
		core->button_activ &= ~(1u << i);
	}
}
int  button_get_activ(core_t *core, int i)
{
	return (core->button_activ & (1u << i)) != 0;
}

void button_set_hover(core_t *core, int i, int val)
{
	if (val)
	{
		core->button_hover |= (1u << i);
	}
	else
	{
		core->button_hover &= ~(1u << i);
	}
}
int  button_get_hover(core_t *core, int i)
{
	return (core->button_hover & (1u << i)) != 0;
}

static int  button_get_press(core_t *core, int i)
{
	return (core->button_press & (1u << i)) != 0;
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

static int create_interval(core_t *core, root_t *root)
{
	core->prev = frames_per_hour - 1;

	root_create(root);
	
	const int fd = timerfd_create(CLOCK_REALTIME, 0);
	struct itimerspec time = { .it_value = { .tv_nsec = 1 } };
	timerfd_settime(fd, 0, &time, 0);
	return fd;
}

static void animate_button(core_t *core)
{
	core->button_press = core->button_press & core->button_hover;
	
	for (int i = 0; i < 32; i++)
	{
		const int a_hover = core->button_hover & (1u << i) ? 262 : 0;
		const int a_activ = core->button_activ & (1u << i) ? 262 : 0;
		const int a_press = core->button_press & (1u << i) ? 262 : 0;

		const int d_hover = (a_hover - core->ratio_hover[i]) / 8u;
		const int d_activ = (a_activ - core->ratio_activ[i]) / 8u;
		const int d_press = a_press
				? (255 - core->ratio_press[i])
				: (0 - core->ratio_press[i]) / 8u;

		core->ratio_hover[i] += d_hover;
		core->ratio_activ[i] += d_activ;
		core->ratio_press[i] += d_press;

		if (d_hover || d_activ || d_press)
		{
			core_set_change(core, i);
		}
	}
}
static void animate_system(core_t *core)
{
	for (int i = 0; i < 5; i++)
	{
		float change = core->usage_target[i] - core->usage_current[i];
		core->usage_current[i] += change / 16.0f;
		float dif = core->usage_last[i] - core->usage_current[i];
		if (dif < -0.8f || dif > 0.8f)
		{
			core->usage_last[i] = core->usage_current[i];
			core_set_change(core, ui_panel_meter_usage + i);
		}
	}
	for (int i = 0; i < 3; i++)
	{
		float change = core->value_target[i] - core->value_current[i];
		core->value_current[i] += change / 32.0f;

		float dif = core->value_last[i] - core->value_current[i];
		if (core->value_current[i] == 0) dif = 0;
		else dif /= core->value_current[i];

		if (dif < -0.0002f || dif > 0.0002f)
		{
			core->value_last[i] = core->value_current[i];
			core_set_change(core, ui_panel_meter_value + i);
		}
	}
	for (int i = 3; i < 5; i++)
	{
		float change = core->value_target[i] - core->value_current[i];
		core->value_current[i] += change / 16.0f;

		float dif = core->value_last[i] - core->value_current[i];
		if (dif < -0.4f || dif > 0.4f)
		{
			core->value_last[i] = core->value_current[i];
			core_set_change(core, ui_panel_meter_value + i);
		}
	}
}
static void animate_player(core_t *core, panel_t *panel)
{
	// download cover asynchronously 
	if (core->player_url)
	{
		handle_thread(core, panel, core->player_url);
		core->player_url = 0;
	}
	if (panel->cr_cover)
	{
		core_set_change(core, ui_panel_player_cover);
	}
}
static void animate_workspace(core_t *core)
{
	const double dif = core->workspace_dst - core->workspace_pos;
	const double acc = 0.1 * dif;
	core->workspace_pre = core->workspace_pos;
	core->workspace_pos += 1.0 * core->workspace_vel;
	core->workspace_vel *= 0.5;
	core->workspace_vel += acc;

	if ((dif > 0.025) || (dif < -0.025))
	{
		int i = core->workspace_pre;
		int j = core->workspace_pos;
		int u = i + 1;
		int v = j + 1;

		if (i >= 0 && i <= 10)
			core_set_change(core, button_panel_ws + i);
		if (j >= 0 && j <= 10)
			core_set_change(core, button_panel_ws + j);
		if (u >= 0 && u <= 10)
			core_set_change(core, button_panel_ws + u);
		if (v >= 0 && v <= 10)
			core_set_change(core, button_panel_ws + v);
	}
}

static uint64_t read_time(core_t *core, int fd)
{
	uint64_t tmp;
	read(fd, &tmp, sizeof(tmp));
	return core->prev + tmp;
}

static void update_player(core_t *core)
{
	if (button_get_activ(core, button_panel_player_m))
	{
		core->player_current += 1000;
		if (core->player_current > core->player_target)
		{
			core->player_current = core->player_target;
		}
		core_set_change(core, ui_panel_player_progress);
	}
}
static void update_sample(core_t *core)
{
	char buffer[4096];

	{
		int file = open("/sys/class/hwmon/hwmon1/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		core->value_target[4] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon2/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		core->value_target[3] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon1/device/gpu_busy_percent", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		core->usage_target[4] = strtof(buffer, 0);
	}
	{
		int file = open("/proc/stat", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		char* str = buffer;
		while (*str != ' ') str++;
		while (*str == ' ') str++;

		uint64_t x[7];

		x[0] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[1] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[2] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[3] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[4] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[5] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[6] = strtoul(str, &str, 0);

		const uint64_t new_total = x[0] + x[1] + x[2] + x[3] + x[4] + x[5] + x[6];
		const uint64_t new_used = x[0] + x[1] + x[2] + x[4] + x[5] + x[6];

		core->usage_target[3]
			= ((new_used - core->cpu_used) * 100.0f)
			/ (new_total - core->cpu_total);

		core->cpu_used = new_used;
		core->cpu_total = new_total;
	}
	{
		int file = open("/proc/meminfo", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		char* str = buffer;

		while (*str != ' ') str++;
		while (*str == ' ') str++;
		const uint64_t total = strtoul(str, &str, 0);

		while (*str++ != '\n');
		while (*str++ != '\n');

		while (*str != ' ') str++;
		while (*str == ' ') str++;
		const uint64_t available = strtoul(str, &str, 0);
		const uint64_t used = total - available;

		core->usage_target[2] = (100.0f * used) / total;
		core->value_target[2] = used;
	}
	{
		struct statvfs stat = {};
		statvfs("/", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		core->usage_target[1] = (100.0f * (total_space - free_space)) / total_space;
		core->value_target[1] = free_space / 1024;
	}
	{
		struct statvfs stat = {};
		statvfs("/home", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		core->usage_target[0] = (100.0f * (total_space - free_space)) / total_space;
		core->value_target[0] = free_space / 1024;
	}
}

static void update_hour(core_t *core, int fd, uint64_t *time_now)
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

	core->date_weekday = tm.tm_wday;
	core->date_month = tm.tm_mon + 1;
	core->date_day = tm.tm_mday;
	core_set_change(core, ui_panel_date);
}
static void update_minute(core_t *core, uint64_t time_now)
{
	core->time_minute = (time_now / frames_per_minute) % 60;
	core->time_hour = (time_now / frames_per_hour);
	core_set_change(core, ui_panel_time);
}
static void update_second(core_t *core, uint64_t time_now, 
	uint32_t *debug_dur, uint16_t *debug_cnt)
{
	update_player(core);

	const uint32_t second = (time_now / frames_per_second) % 60;
	const uint32_t minute = (time_now / frames_per_minute) % 60;
	const uint32_t hour = (time_now / frames_per_hour);
	
	uint32_t total = 0;
	for (int i = 0; i < 7; i++)
	{
		total += debug_dur[i];
	}

	printf("%02u:%02u:%02u | %5.2f%% %7u"
		" | %3u: %6u %6u %6u | %3u: %6u | %3u: %6u | %3u: %6u | %3u: %6u\n"
		, hour, minute, second
		, total / 1e+4f, total
		, debug_cnt[0], debug_dur[0], debug_dur[1], debug_dur[2]
		, debug_cnt[1], debug_dur[3]
		, debug_cnt[2], debug_dur[4]
		, debug_cnt[3], debug_dur[5]
		, debug_cnt[4], debug_dur[6]
	);

	for (int i = 0; i < 7; i++)
	{
		debug_dur[i] = 0;
	}
	for (int i = 0; i < 5; i++)
	{
		debug_cnt[i] = 0;
	}
}

static long render_panel(core_t *core, root_t *root, panel_t *panel)
{
	int s = tile_state(root, 0);
	if (s > 0)
	{
		panel_delete(core, panel);

		uint32_t w, h;
		void* data = tile_configure(root, 0, &w, &h, 1);
		panel_create(core, panel, data, w, h);

		core->change = (core->change & ~mask_panel) | mask_panel;
	}
	if (s >= 0)
	{
		if (panel_render(core, panel))
		{
			tile_frame(root, 0);
			return 1;
		}
	}
	return 0;
}

static void input_panel(core_t *core, root_t *root, panel_t *panel,
	double x, double y)
{
	uint32_t e;
	tile_events(root, 0, &e);

	if (e & wl_event_focus)
	{
		core->button_hover = core->button_hover & ~mask_panel_button;

		panel_update(core, panel, x, y);
	}
	if (e & wl_event_leave)
	{
		core->button_press = core->button_press & ~mask_panel_button;
		core->button_hover = core->button_hover & ~mask_panel_button;
	}
	if (e & wl_event_press)
	{
		core->button_press = core->button_hover & mask_panel_button;
	}
	if (e & wl_event_release)
	{
		const char* method[] = { "Previous", "PlayPause", "Next" };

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
			if (button_get_press(core, button_panel_apps + i))
			{
				launch_application(apps_cmd[i]);
			}
		}
		for (int i = 0; i < 10; i++)
		{
			if (button_get_press(core, button_panel_ws + i))
			{
				hyprland_move_to(core, i);
			}
		}
		for (int i = 0; i < 3; i++)
		{
			if (button_get_press(core, button_panel_player + i))
			{
				dbus_send(core, method[i]);
			}
		}

		core->button_press = core->button_press & ~mask_panel_button;
	}
}

static int time_passed(uint64_t now, uint64_t old, uint64_t cnt)
{
	return (now / cnt) != (old / cnt);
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
	printf(
		" time    | "
		" overall       | "
		" main loop                | "
		" panel draw | "
		" other draw | "
		" hyprland   | "
		" dbus "
		"\n");

	uint32_t debug_dur[7] = {};
	uint16_t debug_cnt[5] = {};

	root_t root = {};
	core_t core = {};

	panel_t panel = {};

	struct pollfd fds[] = {
		{ create_interval(&core, &root), POLLIN },
		{ create_hyprland(&core), POLLIN },
		{ create_dbus(&core), POLLIN },
	};

	create_thread(&core);

	tile_create(&root, 0, 1, 0, 40);

	while (poll(fds, sizeof(fds) / sizeof(*fds), -1) > 0)
	{
		struct timespec tp;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

		if (fds[0].revents & POLLIN)
		{
			uint64_t time_old = core.prev;
			uint64_t time_now = read_time(&core, fds[0].fd);

			root_dispatch(&root);

			debug_cnt[0] += 1;
			debug_dur[0] += time_measure(&tp);

			if (time_passed(time_now, time_old, frames_per_hour))
			{
				update_hour(&core, fds[0].fd, &time_now);
			}
			if (time_passed(time_now, time_old, frames_per_minute))
			{
				update_minute(&core, time_now);
			}
			if (time_passed(time_now, time_old, frames_per_second))
			{
				update_second(&core, time_now, debug_dur, debug_cnt);
			}
			if (time_passed(time_now, time_old, frames_per_sample))
			{
				update_sample(&core);
			}

			debug_dur[1] += time_measure(&tp);

			core.prev = time_now;

			double x, y;
			root_pointer(&root, &x, &y);

			input_panel(&core, &root, &panel, x, y);

			animate_button(&core);
			animate_system(&core);
			animate_player(&core, &panel);
			animate_workspace(&core);

			debug_dur[2] += time_measure(&tp);

			if (render_panel(&core, &root, &panel))
			{
				debug_cnt[1] += 1;
				debug_dur[3] += time_measure(&tp);
			}
		}
		if (fds[1].revents & POLLIN)
		{
			handle_hyprland(&core, fds[1].fd);
			debug_cnt[3] += 1;
			debug_dur[5] += time_measure(&tp);
		}
		if (fds[2].revents & POLLIN)
		{
			handle_dbus(&core);
			debug_cnt[4] += 1;
			debug_dur[6] += time_measure(&tp);
		}
	}

	return 0;
}
