#include "core.h"
#include "dbus.h"
#include "draw.h"
#include "hyprland.h"
#include "task.h"
#include "root.h"

#include <stdio.h>
#include <stdlib.h>

#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/timerfd.h>
#include <sys/statvfs.h>

#define frames_per_second 60
#define frames_per_minute (60 * frames_per_second)
#define frames_per_hour (60 * frames_per_minute)
#define frames_per_sample (frames_per_second / 2)

void core_set_dirty(core_t *core, int i)
{
	core->dirty |= (1ul << i);
}
void core_set_hover(core_t *core, int i)
{
	core->button_hover |= (1u << i);
}
void core_set_activ(core_t *core, int i, int val)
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
void core_nul_activ(core_t *core, int i)
{
	core->button_activ &= ~(1u << i);
}

int    core_get_dirty(core_t *core, int i)
{
	return (core->dirty >> i) & 1ul;
}
double core_get_press(core_t *core, int i)
{
	return core->ratio_press[i] / 255.0;
}
double core_get_hover(core_t *core, int i)
{
	return core->ratio_hover[i] / 255.0;
}
double core_get_activ(core_t *core, int i)
{
	return core->ratio_activ[i] / 255.0;
}
int    core_get_playing(core_t *core)
{
	return (core->button_activ >> button_song_middle) & 1u;
}

static void launch_application(const char *path, const char* argv[])
{
    pid_t pid = fork();
    if (pid != 0) return;
    
    setsid();

	int nullfd = open("/dev/null", O_RDWR);
    dup2(nullfd, STDIN_FILENO);
    dup2(nullfd, STDOUT_FILENO);
    dup2(nullfd, STDERR_FILENO);

	const char* argv_default[] = { path, 0 };
	if (argv == 0) argv = argv_default;

    execv(path, (char *const*)argv);
    exit(EXIT_FAILURE);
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

static void sample_slow1(core_t *core)
{
	char buf[8] = {};
	int file = open("/sys/class/hwmon/hwmon1/temp1_input", O_RDONLY);
	read(file, buf, sizeof(buf));
	close(file);

	core->system_value[4] = strtof(buf, 0) * 0.001;
}
static void sample_slow2(core_t *core)
{
	char buf[8] = {};
	int file = open("/sys/class/hwmon/hwmon2/temp1_input", O_RDONLY);
	read(file, buf, sizeof(buf));
	close(file);

	core->system_value[3] = strtof(buf, 0) * 0.001;
}
static void sample_slow3(core_t *core)
{
	char buf[8] = {};
	int file = open("/sys/class/hwmon/hwmon1/device/gpu_busy_percent", O_RDONLY);
	read(file, buf, sizeof(buf));
	close(file);

	core->system_usage[4] = strtof(buf, 0);
}

static void sample_fast1(core_t *core, void *buf, int len)
{
	int file = open("/proc/stat", O_RDONLY);
	read(file, buf, len);
	close(file);

	char* str = buf;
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

	core->system_usage[3]
		= ((new_used - core->system_cpu_used) * 100.0f)
		/ (new_total - core->system_cpu_total);

	core->system_cpu_used = new_used;
	core->system_cpu_total = new_total;
}
static void sample_fast2(core_t *core, void *buf, int len)
{
	int file = open("/proc/meminfo", O_RDONLY);
	read(file, buf, len);
	close(file);

	char* str = buf;

	while (*str != ' ') str++;
	while (*str == ' ') str++;
	const uint64_t total = strtoul(str, &str, 0);

	while (*str++ != '\n');
	while (*str++ != '\n');

	while (*str != ' ') str++;
	while (*str == ' ') str++;
	const uint64_t available = strtoul(str, &str, 0);
	const uint64_t used = total - available;

	core->system_usage[2] = (100.0f * used) / total;
	core->system_value[2] = used;
}
static void sample_fast3(core_t *core, void *buf, int len)
{
	struct statvfs stat = {};
	statvfs("/", &stat);

	uint64_t free_space = stat.f_bsize * stat.f_bavail;
	uint64_t total_space = stat.f_blocks * stat.f_frsize;

	core->system_usage[1] = (100.0f * (total_space - free_space)) / total_space;
	core->system_value[1] = free_space / 1024;
}
static void sample_fast4(core_t *core, void *buf, int len)
{
	struct statvfs stat = {};
	statvfs("/home", &stat);

	uint64_t free_space = stat.f_bsize * stat.f_bavail;
	uint64_t total_space = stat.f_blocks * stat.f_frsize;

	core->system_usage[0] = (100.0f * (total_space - free_space)) / total_space;
	core->system_value[0] = free_space / 1024;
}

static void animate_button(core_t *core)
{
	core->button_press = core->button_press & core->button_hover;
	
	for (int i = 0; i < button_count; i++)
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
			core_set_dirty(core, i);
		}
	}
}
static void animate_system(core_t *core)
{
	double usage_speed[] = { 16.0f, 16.0f, 16.0f, 16.0f, 128.0f };
	double value_speed[] = { 32.0f, 32.0f, 32.0f, 64.0f, 64.0f };

	for (int i = 0; i < 5; i++)
	{
		float change = core->system_usage[i] - core->system_usage_curr[i];
		core->system_usage_curr[i] += change / usage_speed[i];
		float dif = core->system_usage_last[i] - core->system_usage_curr[i];
		if (dif < -0.8f || dif > 0.8f)
		{
			core->system_usage_last[i] = core->system_usage_curr[i];
			core_set_dirty(core, ui_system_usage + i);
		}
	}
	
	for (int i = 0; i < 3; i++)
	{
		float change = core->system_value[i] - core->system_value_curr[i];
		core->system_value_curr[i] += change / value_speed[i];

		float dif = core->system_value_last[i] - core->system_value_curr[i];
		if (core->system_value_curr[i] == 0) dif = 0;
		else dif /= core->system_value_curr[i];

		if (dif < -0.0002f || dif > 0.0002f)
		{
			core->system_value_last[i] = core->system_value_curr[i];
			core_set_dirty(core, ui_system_value + i);
		}
	}
	for (int i = 3; i < 5; i++)
	{
		float change = core->system_value[i] - core->system_value_curr[i];
		core->system_value_curr[i] += change / value_speed[i];

		float dif = core->system_value_last[i] - core->system_value_curr[i];
		if (dif < -0.4f || dif > 0.4f)
		{
			core->system_value_last[i] = core->system_value_curr[i];
			core_set_dirty(core, ui_system_value + i);
		}
	}
}
static void animate_player(core_t *core)
{
	if (core->draw.song)
	{
		core_set_dirty(core, ui_song_cover);
	}
}
static void animate_hyprland(core_t *core)
{
	if (core->workspace_pos != core->workspace_dst)
	{
		core_set_dirty(core, ui_ws_current);

		const double pre = core->workspace_pos;
		const double dif = core->workspace_dst - core->workspace_pos;
		if ((dif > 0.005) || (dif < -0.005))
		{
			const double acc = 0.1 * dif;
			core->workspace_pos += 1.0 * core->workspace_vel;
			core->workspace_vel *= 0.5;
			core->workspace_vel += acc;

			int i = pre;
			int j = core->workspace_pos;
			int u = i + 1;
			int v = j + 1;

			if (i >= 0 && i <= 9) core_set_dirty(core, button_ws + i);
			if (j >= 0 && j <= 9) core_set_dirty(core, button_ws + j);
			if (u >= 0 && u <= 9) core_set_dirty(core, button_ws + u);
			if (v >= 0 && v <= 9) core_set_dirty(core, button_ws + v);
		}
		else
		{
			core->workspace_pos = core->workspace_dst;

			int i = pre;
			int j = core->workspace_pos;

			if (i >= 0 && i <= 9) core_set_dirty(core, button_ws + i);
			if (j >= 0 && j <= 9) core_set_dirty(core, button_ws + j);
		}
	}
}

static void update_input(core_t *core, root_t *root)
{
	uint8_t e;
	double x, y;
	root_events(root, &e, &x, &y);

	if (x > 0 && y > 0)
	{
		core->button_hover = 0;
		core_draw_update(core, x, y);
	}
	if (e & wl_event_press)
	{
		core->button_press = core->button_hover;
	}
	if (e & wl_event_release)
	{
		const char* method[] = { "Previous", "Next", "PlayPause" };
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

		if ((core->button_hover >> button_menu) & 1u)
		{
			const char* argv[] = { "/usr/bin/hyprsonic", "--menu", 0 };
			launch_application(argv[0], argv);
		}
		for (int i = 0; i < 8; i++)
		{
			if ((core->button_hover >> (button_apps + i)) & 1u)
			{
				launch_application(apps_cmd[i], 0);
			}
		}
		for (int i = 0; i < 10; i++)
		{
			if ((core->button_hover >> (button_ws + i)) & 1u)
			{
				hyprland_move_to(core, i);
			}
		}
		for (int i = 0; i < 3; i++)
		{
			if ((core->button_hover >> (button_song + i)) & 1u)
			{
				dbus_send(core, method[i]);
			}
		}

		core->button_press = 0;
	}
	if (e & wl_event_leave)
	{
		core->button_press = 0;
		core->button_hover = 0;
	}
}
static void update_tick(core_t *core)
{
	animate_button(core);
	animate_system(core);
	animate_player(core);
	animate_hyprland(core);
}
static void update_hour(core_t *core, uint32_t* time_now, int fd)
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
	core_set_dirty(core, ui_date);
}
static void update_minute(core_t *core, uint32_t time_now)
{
	core->time_minute = (time_now / frames_per_minute) % 60;
	core->time_hour = (time_now / frames_per_hour);
	core_set_dirty(core, ui_time);
}
static void update_second(core_t *core, uint32_t time_now)
{
	if (core_get_playing(core))
	{
		core->player_position += 1000;
		if (core->player_position > core->player_duration)
		{
			core->player_position = core->player_duration;
		}
		core_set_dirty(core, ui_song_position);
	}

	const uint32_t second = (time_now / frames_per_second) % 60;
	const uint32_t minute = (time_now / frames_per_minute) % 60;
	const uint32_t hour = (time_now / frames_per_hour);
	
	uint64_t total = 0
		+ (uint64_t)core->debug.dur_wayland
		+ (uint64_t)core->debug.dur_input
		+ (uint64_t)core->debug.dur_update_tick1
		+ (uint64_t)core->debug.dur_update_tick2
		+ (uint64_t)core->debug.dur_drawing
		+ (uint64_t)core->debug.dur_hyprland
		+ (uint64_t)core->debug.dur_dbus
	;

	sample_slow1(core);
	sample_slow2(core);
	sample_slow3(core);

	printf("%02u:%02u:%02u %7luus"
		" | %3u: %6u %6u %6u %6u | %3u: %6u | %3u: %6u | %3u: %6u\n"
		, hour, minute, second
		, total / 1000
		, core->debug.cnt_process
		, core->debug.dur_wayland / 1000
		, core->debug.dur_input / 1000
		, core->debug.dur_update_tick1 / 1000
		, core->debug.dur_update_tick2 / 1000
		, core->debug.cnt_drawing
		, core->debug.dur_drawing / 1000
		, core->debug.cnt_hyprland
		, core->debug.dur_hyprland / 1000
		, core->debug.cnt_dbus
		, core->debug.dur_dbus / 1000
	);

	core->debug = (typeof(core->debug)){};
}
static void update_sample(core_t *core, uint32_t time_now)
{
	const int size = 1ul << 20; // 1MB
	const int flag = MAP_PRIVATE | MAP_NORESERVE | MAP_ANONYMOUS;
	void *buf = mmap(0, size, PROT_READ | PROT_WRITE, flag, -1, 0);
	if (buf != MAP_FAILED)
	{
		sample_fast1(core, buf, size);
		sample_fast2(core, buf, size);
		sample_fast3(core, buf, size);
		sample_fast4(core, buf, size);

		munmap(buf, size);
	}
}

static int render(core_t *core, root_t *root)
{
	uint32_t w, h;
	int s = root_states(root, &w, &h);
	if (s < 0) return 0;
	if (s > 0)
	{
		void *data = 0;
		core_draw_delete(core, &data);
		root_config(root, w, h, &data);
		core_draw_create(core, w, h, data);
		
		core->dirty = UINT64_MAX;
	}
	if (core->dirty)
	{
		core_draw_render(core);
		root_commit(root);

		core->dirty = 0;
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

void core_launch(root_t *root)
{
    core_t core = {};
    uint32_t time = -1;

	task_create(&core);

    struct pollfd fds[] = {
        { .fd = time_create(),          .events = POLLIN },
        { .fd = dbus_create(&core),     .events = POLLIN },
		{ .fd = create_hyprland(&core), .events = POLLIN }
    };

    while (poll(fds, sizeof(fds) / sizeof(*fds), -1) > 0)
    {
		struct timespec tp;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tp);

        if (fds[0].revents & POLLIN)
        {
			core.debug.cnt_process++;

            root_dispatch(root);
			core.debug.dur_wayland += time_measure(&tp);

			update_input(&core, root);
			core.debug.dur_input += time_measure(&tp);

			uint64_t times;
			read(fds[0].fd, &times, sizeof(times));

			for (uint64_t i = 0; i < times; i++)
				update_tick(&core);

			core.debug.dur_update_tick1 += time_measure(&tp);

			uint32_t time_old = time;
			uint32_t time_now = time_old + times;
			if (time_passed(time_now, time_old, frames_per_hour))
			{
				update_hour(&core, &time_now, fds[0].fd);
			}
			if (time_passed(time_now, time_old, frames_per_minute))
			{
				update_minute(&core, time_now);
			}
			if (time_passed(time_now, time_old, frames_per_second))
			{
				update_second(&core, time_now);
			}
			if (time_passed(time_now, time_old, frames_per_sample))
			{
				update_sample(&core, time_now);
			}

            time = time_now;
			core.debug.dur_update_tick2 += time_measure(&tp);

            core.debug.cnt_drawing += render(&core, root);
			core.debug.dur_drawing += time_measure(&tp);
        }
        if (fds[1].revents & POLLIN)
        {
			core.debug.cnt_dbus++;
            dbus_handle(&core);
			core.debug.dur_dbus += time_measure(&tp);
        }
		if (fds[2].revents & POLLIN)
		{
			core.debug.cnt_hyprland++;
			handle_hyprland(&core, fds[2].fd);
			core.debug.dur_hyprland += time_measure(&tp);
		}
    }
}
