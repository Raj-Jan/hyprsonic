#include "context.h"
#include "dbus.h"
#include "draw.h"
#include "hyprland.h"
#include "thread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/timerfd.h>

#include "gen/wlr-layer-shell.h"

// =======================================================================
//                                 wayland                                
// =======================================================================
#pragma region

typedef enum {
	canvas_state_configure				= (1u << 0),
	canvas_state_wait_callback_done		= (1u << 1),
	canvas_state_wait_buffer_release	= (1u << 2),
} wayland_canvas_state_t;

typedef struct {
	uint16_t width;
	uint16_t height;

	uint8_t state;

	struct wl_surface* surface;
	struct zwlr_layer_surface_v1* surface_v1;

	struct wl_callback* callback;
	struct wl_buffer* buffer;
} wayland_canvas_t;

typedef struct {
	struct {
		const struct wl_registry_listener registry;
		const struct wl_seat_listener seat;
		const struct wl_pointer_listener pointer;

		const struct zwlr_layer_surface_v1_listener surface;
		const struct wl_buffer_listener buffer;
		const struct wl_callback_listener callback;
	} listener;

	struct wl_pointer* pointer;
	struct wl_seat* seat;
	struct wl_shm *shm;
	struct wl_compositor* compositor;
	struct zwlr_layer_shell_v1* layer_shell;

	wl_fixed_t pointer_y;
	wl_fixed_t pointer_x;
	int pointer_pressed;
} wayland_global_t;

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

static void callback_done(void* data, struct wl_callback* callback, uint32_t time)
{
	wl_callback_destroy(callback);

	wayland_canvas_t* canvas = data;
	canvas->state &= ~canvas_state_wait_callback_done;
}
static void buffer_release(void *data, struct wl_buffer* buffer)
{
	wayland_canvas_t* canvas = data;
	canvas->state &= ~canvas_state_wait_buffer_release;
}

static void pointer_motion(void *data, struct wl_pointer* wl_pointer,
	uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
	wayland_global_t* global = data;
	global->pointer_x = x;
	global->pointer_y = y;
}
static void pointer_button(void* data, struct wl_pointer* wl_pointer,
	uint32_t serial, uint32_t time, uint32_t button, uint32_t states)
{
	wayland_global_t* global = data;
	global->pointer_pressed = (states != WL_POINTER_BUTTON_STATE_PRESSED);
}
static void pointer_axis(void* data, struct wl_pointer* wl_pointer,
	uint32_t time, uint32_t axis, wl_fixed_t value)
{

}
static void pointer_frame(void* data, struct wl_pointer* wl_pointer
	)
{

}
static void pointer_axis_source(void* data, struct wl_pointer* wl_pointer,
	uint32_t axis_source)
{

}
static void pointer_axis_stop(void* data,struct wl_pointer* wl_pointer,
	uint32_t time, uint32_t axis)
{
   
}
static void pointer_axis_discrete(void* data, struct wl_pointer* wl_pointer,
	uint32_t axis, int32_t discrete)
{
   
}
static void pointer_axis_value120(void* data, struct wl_pointer* wl_pointer,
	uint32_t axis, int32_t value120)
{
   
}
static void pointer_axis_relative_direction(void* data, struct wl_pointer* wl_pointer,
	uint32_t axis, uint32_t direction)
{

}
static void pointer_enter(void* data, struct wl_pointer* wl_pointer,
	uint32_t serial, struct wl_surface* surface, wl_fixed_t x, wl_fixed_t y)
{

}
static void pointer_leave(void* data, struct wl_pointer* wl_pointer,
	uint32_t serial, struct wl_surface* surface)
{
	wayland_global_t* global = data;
	global->pointer_x = 0;
	global->pointer_y = 0;
	context.button_hover = 0;
}

static void seat_capabilities(
   void* data, struct wl_seat* seat, uint32_t capabilities)
{
	wayland_global_t* global = data;
	if (capabilities & WL_SEAT_CAPABILITY_POINTER)
	{
		if (!global->pointer)
		{
			global->pointer = wl_seat_get_pointer(seat);
			wl_pointer_add_listener(global->pointer, &global->listener.pointer, data);
		}
	}
	else if (global->pointer)
	{
		wl_pointer_destroy(global->pointer);
		global->pointer = 0;
	}
}
static void seat_name(
   void* data, struct wl_seat* wl_seat, const char* name)
{
   
}

static void registry_global(void* data, struct wl_registry* registry,
   uint32_t name, const char* interface, uint32_t version)
{
	wayland_global_t* global = data;
	if (strcmp(interface, wl_seat_interface.name) == 0)
	{
		global->seat = wl_registry_bind(
			registry, name, &wl_seat_interface, 1);
		wl_seat_add_listener(global->seat, &global->listener.seat, data);
	}
	else if (!strcmp(interface, wl_shm_interface.name))
	{
		global->shm = wl_registry_bind(
			registry, name, &wl_shm_interface, 1);
		return;
	}
	if (!strcmp(interface, wl_compositor_interface.name))
	{
		global->compositor = wl_registry_bind(
			registry, name, &wl_compositor_interface, 4);
		return;
	}
	if (!strcmp(interface, zwlr_layer_shell_v1_interface.name))
	{
		global->layer_shell = wl_registry_bind(
			registry, name, &zwlr_layer_shell_v1_interface, 5);
		return;
	}
}
static void registry_remove(void* data, struct wl_registry* registry,
   uint32_t name)
{
   
}

static void layer_surface_config(
	void* data, struct zwlr_layer_surface_v1* layer_surface, 
	uint32_t serial, uint32_t width, uint32_t height)
{
	zwlr_layer_surface_v1_ack_configure(layer_surface, serial);

	wayland_canvas_t* canvas = data;
	canvas->state |= canvas_state_configure;
	canvas->width = width;
	canvas->height = height;
}
static void layer_surface_closed(
	void* data, struct zwlr_layer_surface_v1* layer_surface)
{

}

#pragma endregion

// =======================================================================
//                                  main                                 
// =======================================================================

#define frame_frequency 60
#define sample_frequency (frame_frequency / 2)

static int create_clock()
{
	const int fd = timerfd_create(CLOCK_REALTIME, 0);

	struct itimerspec time;
	time.it_interval.tv_sec = 0;
	time.it_interval.tv_nsec = 0;
	time.it_value.tv_sec = 0;
	time.it_value.tv_nsec = 1; // 10us offset

	timerfd_settime(fd, 0, &time, 0);
	return fd;
}

static uint32_t measure_metric(struct timespec* tm1)
{
	struct timespec tm2;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tm2);

	struct timespec diff =
	{
		.tv_sec = tm2.tv_sec - tm1->tv_sec,
		.tv_nsec = tm2.tv_nsec - tm1->tv_nsec,
	};
	if (diff.tv_nsec < 0)
	{
		diff.tv_nsec += 1000000000;
		diff.tv_sec--;
	}

	*tm1 = tm2;

	return diff.tv_sec * 1000000 + (diff.tv_nsec / 1000);
}

static void handle_sample()
{
	char buffer[4096];

	{
		int file = open("/sys/class/hwmon/hwmon1/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		context.value_target[metric_gpu] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon2/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		context.value_target[metric_cpu] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon1/device/gpu_busy_percent", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		context.usage_target[metric_gpu] = strtof(buffer, 0);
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

		context.usage_target[metric_cpu]
			= ((new_used - context.cpu_used) * 100.0f)
			/ (new_total - context.cpu_total);

		context.cpu_used = new_used;
		context.cpu_total = new_total;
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

		context.usage_target[metric_ram] = (100.0f * used) / total;
		context.value_target[metric_ram] = used;
	}
	{
		struct statvfs stat = {};
		statvfs("/", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		context.usage_target[metric_root] = (100.0f * (total_space - free_space)) / total_space;
		context.value_target[metric_root] = free_space / 1024;
	}
	{
		struct statvfs stat = {};
		statvfs("/home", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		context.usage_target[metric_home] = (100.0f * (total_space - free_space)) / total_space;
		context.value_target[metric_home] = free_space / 1024;
	}
}

static void set_working_directory(const char* path)
{
	struct stat sb;
	if (stat(path, &sb) != 0)
	{
		mkdir(path, 0700);
	}
	chdir(path);
}

int main(int argc, const char* argv[], const char* envp[])
{
	uint32_t metrics_total[6] = {};
	uint32_t metrics_count[6] = {};

	set_working_directory("/home/remi/.cache/status-bar-1");

	context.clock_time = (frame_frequency * 60 * 60) - 1;

	create_thread();

	wayland_global_t global = {
		.listener = {
			.registry = { 
				.global = registry_global,
				.global_remove = registry_remove,
			},
			.seat = {
				.capabilities = seat_capabilities,
				.name = seat_name,
			},
			.pointer = {
				.enter = pointer_enter,
				.leave = pointer_leave,
				.motion = pointer_motion,
				.button = pointer_button,
				.axis = pointer_axis,
				.frame = pointer_frame,
				.axis_source = pointer_axis_source,
				.axis_stop = pointer_axis_stop,
				.axis_discrete = pointer_axis_discrete,
				.axis_value120 = pointer_axis_value120,
				.axis_relative_direction = pointer_axis_relative_direction,
			},
			.surface = {
				.configure = layer_surface_config,
				.closed = layer_surface_closed,
			},
			.buffer = {
				.release = buffer_release,
			},
			.callback = {
				.done = callback_done,
			}
		}
	};

	wayland_canvas_t canvas = {};

	struct wl_display* display = 0;

	{
		display = wl_display_connect(0);

		struct wl_registry* registry = wl_display_get_registry(display);
		wl_registry_add_listener(registry, &global.listener.registry, &global);
		wl_display_roundtrip(display);
	}
	{
		canvas.surface = wl_compositor_create_surface(global.compositor);
		canvas.surface_v1 = zwlr_layer_shell_v1_get_layer_surface(global.layer_shell,
			canvas.surface, 0, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "hyprsonic");

		zwlr_layer_surface_v1_set_exclusive_zone(canvas.surface_v1, 40);
		zwlr_layer_surface_v1_set_size(canvas.surface_v1, 0, 40);
		zwlr_layer_surface_v1_set_anchor(canvas.surface_v1,
			ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
			ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
			ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
		);
		zwlr_layer_surface_v1_add_listener(
			canvas.surface_v1, &global.listener.surface, &canvas);

		wl_surface_commit(canvas.surface);
		wl_display_roundtrip(display);
	}
	{
		while (wl_display_prepare_read(display) != 0)
			wl_display_dispatch_pending(display);
	}

	struct pollfd fds[] = {
		{ .fd = create_hyprland(), .events = POLLIN },
		{ .fd = create_dbus(), .events = POLLIN },
		{ .fd = create_clock(), .events = POLLIN },
	};

	printf(" time    |  total        |  wayland   |  update    |"
		"  sampling  |  render    |  hyprland  |  dbus\n");

	while (poll(fds, sizeof(fds) / sizeof(*fds), -1) > 0)
	{
		struct timespec tm1;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tm1);

		if (fds[2].revents & POLLIN)
		{
			uint64_t num;
			read(fds[2].fd, &num, sizeof(num));

			const uint32_t time_old = context.clock_time;
			const uint32_t time_new = context.clock_time + num;
			context.clock_time = time_new;

			wl_display_read_events(display);
			wl_display_dispatch_pending(display);

			while (wl_display_prepare_read(display) != 0)
				wl_display_dispatch_pending(display);

			if (time_old / (frame_frequency * 60 * 60) != time_new / (frame_frequency * 60 * 60))
			{
				const int period = 1000000000 / frame_frequency;

				struct timespec now;
				clock_gettime(CLOCK_REALTIME, &now);

				int overhead_per = (now.tv_nsec / period) + 1;
				if (overhead_per >= frame_frequency)
				{
					overhead_per -= frame_frequency;
					now.tv_sec += 1;
				}

				struct tm tm;
				localtime_r(&now.tv_sec, &tm);
				context.clock_time = overhead_per
					+ tm.tm_sec * (frame_frequency)
					+ tm.tm_min * (frame_frequency * 60)
					+ tm.tm_hour * (frame_frequency * 60 * 60);

				context.clock_date_weekday = tm.tm_wday;
				context.clock_date_month = tm.tm_mon + 1;
				context.clock_date_day = tm.tm_mday;

				struct itimerspec time;
				time.it_interval.tv_sec = 0;
				time.it_interval.tv_nsec = period;
				time.it_value.tv_sec = now.tv_sec;
				time.it_value.tv_nsec = overhead_per * period + 10000; // 10us offset

				timerfd_settime(fds[2].fd, TFD_TIMER_ABSTIME, &time, 0);
			}
			if ((time_old / frame_frequency) != (time_new / frame_frequency))
			{
				uint32_t time_seconds = (context.clock_time / frame_frequency) % 60;
				uint32_t time_minutes = (context.clock_time / frame_frequency / 60) % 60;
				uint32_t time_hours = (context.clock_time / frame_frequency / 60) / 60;

				uint32_t metrics = 0;
				for (int i = 0; i < sizeof(metrics_total) / sizeof(*metrics_total); i++)
				{
					metrics += metrics_total[i];
				}
				
				printf("%.2u:%.2u:%.2u | %5.2f%% %6u"
					, time_hours
					, time_minutes
					, time_seconds
					, metrics / 10000.0
					, metrics
				);
				for (int i = 0; i < sizeof(metrics_total) / sizeof(*metrics_total); i++)
				{
					printf(" | %3u %6u", metrics_count[i], metrics_total[i]);

					metrics_total[i] = 0;
					metrics_count[i] = 0;
				}

				printf("\n");
			}
			if ((time_old / sample_frequency) != (time_new / sample_frequency))
			{
				handle_sample();

				if (button_get_activ(button_player_m))
				{
					context.player_current += 1000.0f / 2;
				}

				metrics_total[2] += measure_metric(&tm1);
				metrics_count[2] += 1;
			}

			update(
				wl_fixed_to_double(global.pointer_x),
				wl_fixed_to_double(global.pointer_y));

			if (global.pointer_pressed)
			{
				if (!button_get_hover(button_pressed))
				{
					button_flip_hover(button_pressed);
				}
				if (button_get_hover(button_player_l))
				{
					dbus_send("Previous");
				}
				if (button_get_hover(button_player_m))
				{
					button_flip_activ(button_player_m);
					dbus_send("PlayPause");
				}
				if (button_get_hover(button_player_r))
				{
					dbus_send("Next");
				}

				for (int i = 0; i < 10; i++)
				{
					if (button_get_hover(button_ws_0 + i))
					{
						context.workspace_dst = i;
						hyprland_move_to(i);
					}
				}

				const char* apps_cmd[] =
				{
					"/usr/bin/code",
					"/usr/bin/firefox",
					"/usr/bin/vesktop",
					"/usr/bin/steam",
					"/usr/bin/spotify-launcher",
					"/usr/bin/blender",
					"/usr/bin/krita",
					"/usr/bin/osu"
				};

				for (int i = 0; i < 8; i++)
				{
					uint32_t button = button_apps + i;
					if (!button_get_activ(button) && button_get_hover(button))
					{
						launch_application(apps_cmd[i]);
					}
				}

				global.pointer_pressed = 0;
			}
			else if (button_get_hover(button_pressed))
			{
				button_flip_hover(button_pressed);
			}
			
			metrics_total[1] += measure_metric(&tm1);
			metrics_count[1] += 1;

			if (canvas.state == canvas_state_configure)
			{
				canvas.state = 0;

				if (canvas.buffer)
				{
					wl_buffer_destroy(canvas.buffer);
				}

				uint32_t width = canvas.width;
				uint32_t height = canvas.height;

				const char* name = "/wl_shm-""hyprsonic";
				shm_unlink(name);

				const int size = 4 * width * height;
				const int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
				ftruncate(fd, size);

				void* pool = wl_shm_create_pool(global.shm, fd, size);

				canvas.buffer = wl_shm_pool_create_buffer(
					pool, 0, width, height, width * 4, WL_SHM_FORMAT_XRGB8888);

				wl_buffer_add_listener(
					canvas.buffer, &global.listener.buffer, &canvas);

				create_draw(width, height, fd);

				wl_shm_pool_destroy(pool);
				close(fd);
			}
			if (canvas.state == 0)
			{
				draw();

				canvas.callback = wl_surface_frame(canvas.surface);
				wl_callback_add_listener(
					canvas.callback, &global.listener.callback, &canvas);

				wl_surface_attach(canvas.surface, canvas.buffer, 0, 0);
				wl_surface_damage(canvas.surface, 0, 0, INT32_MAX, INT32_MAX);
				wl_surface_commit(canvas.surface);

				wl_display_flush(display);

				metrics_total[3] += measure_metric(&tm1);
				metrics_count[3] += 1;
			}
		}
		if (fds[0].revents & POLLIN) //hyprland
		{
			handle_hyprland(fds[0].fd);

			metrics_total[4] += measure_metric(&tm1);
			metrics_count[4] += 1;
		}
		if (fds[1].revents & POLLIN) // dbus
		{
			handle_dbus();

			metrics_total[5] += measure_metric(&tm1);
			metrics_count[5] += 1;
		}
	}

	return 0;
}
