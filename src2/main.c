#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <time.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/statvfs.h>
#include <sys/timerfd.h>

typedef enum {
	wayland_surf_buffer_release = 1,
	wayland_surf_callback_done = 2,
	wayland_surf_pending_configure = 4,
	wayland_surf_pending_delete = 8,

	wayland_surf_ready_render = 
		wayland_surf_callback_done | wayland_surf_buffer_release,
	wayland_surf_ready_configure = 
		wayland_surf_ready_render | wayland_surf_pending_configure,
} wayland_surf_flags;

typedef enum {
	wayland_pointer_enter = 1,
	wayland_pointer_leave = 2,
	wayland_pointer_press = 4,
	wayland_pointer_release = 8,
} wayland_pointer_flags;

static void pointer_enter(void* data, struct wl_pointer* pointer,
	uint32_t serial, struct wl_surface* surface, wl_fixed_t x, wl_fixed_t y)
{
	wayland_surf_t *surf = wl_surface_get_user_data(surface);
	if (surf->surface_states & wayland_surf_pending_delete) return;

	surf->pointer_x = x >> 8;
	surf->pointer_y = y >> 8;
	surf->pointer_events |= wayland_pointer_enter;
	wl_pointer_set_user_data(pointer, surf);
}
static void pointer_leave(void* data, struct wl_pointer* pointer,
	uint32_t serial, struct wl_surface* surface)
{
	wl_pointer_set_user_data(pointer, 0);

	wayland_surf_t *surf = wl_surface_get_user_data(surface);
	if (surf->surface_states & wayland_surf_pending_delete) return;

	surf->pointer_x = 0;
	surf->pointer_y = 0;
	surf->pointer_events |= wayland_pointer_leave;
}
static void pointer_motion(void *data, struct wl_pointer* pointer,
	uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
	wayland_surf_t *surf = wl_pointer_get_user_data(pointer);
	surf->pointer_x = x;
	surf->pointer_y = y;
}
static void pointer_button(void* data, struct wl_pointer* pointer,
	uint32_t serial, uint32_t time, uint32_t button, uint32_t states)
{
	wayland_surf_t *surf = wl_pointer_get_user_data(pointer);
	surf->pointer_events |= (states == WL_POINTER_BUTTON_STATE_PRESSED)
		? wayland_pointer_press : wayland_pointer_release;
}
static void pointer_axis(void* data, struct wl_pointer* pointer,
	uint32_t time, uint32_t axis, wl_fixed_t value)
{

}
static void pointer_frame(void* data, struct wl_pointer* pointer
	)
{

}
static void pointer_axis_source(void* data, struct wl_pointer* pointer,
	uint32_t axis_source)
{

}
static void pointer_axis_stop(void* data,struct wl_pointer* pointer,
	uint32_t time, uint32_t axis)
{
   
}
static void pointer_axis_discrete(void* data, struct wl_pointer* pointer,
	uint32_t axis, int32_t discrete)
{
   
}
static void pointer_axis_value120(void* data, struct wl_pointer* pointer,
	uint32_t axis, int32_t value120)
{
   
}
static void pointer_axis_relative_direction(void* data, struct wl_pointer* pointer,
	uint32_t axis, uint32_t direction)
{

}

static void seat_capabilities(
   void* data, struct wl_seat* seat, uint32_t capabilities)
{
	wayland_main_t* app = data;
	if (capabilities & WL_SEAT_CAPABILITY_POINTER)
	{
		if (!app->pointer)
		{
			app->pointer = wl_seat_get_pointer(seat);
			wl_pointer_add_listener(app->pointer, &app->listener_pointer, data);
		}
	}
	else if (app->pointer)
	{
		wl_pointer_destroy(app->pointer);
		app->pointer = 0;
	}
}
static void seat_name(
   void* data, struct wl_seat* wl_seat, const char* name)
{
   
}

static void registry_global(void* data, struct wl_registry* registry,
   uint32_t name, const char* interface, uint32_t version)
{
	wayland_main_t* app = data;
	if (strcmp(interface, wl_seat_interface.name) == 0)
	{
		app->seat = wl_registry_bind(
			registry, name, &wl_seat_interface, 1);
		wl_seat_add_listener(app->seat, &app->listener_seat, data);
	}
	else if (!strcmp(interface, wl_shm_interface.name))
	{
		app->shm = wl_registry_bind(
			registry, name, &wl_shm_interface, 1);
		return;
	}
	if (!strcmp(interface, wl_compositor_interface.name))
	{
		app->compositor = wl_registry_bind(
			registry, name, &wl_compositor_interface, 4);
		return;
	}
	if (!strcmp(interface, zwlr_layer_shell_v1_interface.name))
	{
		app->layer_shell = wl_registry_bind(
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

	wayland_surf_t *surf = data;
	surf->surface_width = width;
	surf->surface_height = height;
	surf->surface_states |= wayland_surf_pending_configure;

	if (!surf->buffer)
	{
		surf->surface_states = wayland_surf_ready_configure;
	}
}
static void layer_surface_closed(
	void* data, struct zwlr_layer_surface_v1* layer_surface)
{

}

static void callback_done(void* data, struct wl_callback* callback, uint32_t time)
{
	wl_callback_destroy(callback);

	wayland_surf_t *surf = data;
	surf->surface_states |= wayland_surf_callback_done;
}
static void buffer_release(void *data, struct wl_buffer *buffer)
{
	wayland_surf_t *surf = data;
	surf->surface_states |= wayland_surf_buffer_release;
}

#define frames_per_second 60
#define frames_per_minute (frames_per_second * 60)
#define frames_per_hour (frames_per_second * 60 * 60)
#define frames_per_sample (frames_per_second / 2)

static uint32_t measure_metric(struct timespec *tm1)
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

static void* wayland_create(wayland_main_t *wayland)
{
	wayland->listener_seat.capabilities = seat_capabilities;
	wayland->listener_seat.name = seat_name;
	
	wayland->listener_registry.global = registry_global;
	wayland->listener_registry.global_remove = registry_remove;
	
	wayland->listener_surface.configure = layer_surface_config;
	wayland->listener_surface.closed = layer_surface_closed;

	wayland->listener_pointer.enter = pointer_enter;
	wayland->listener_pointer.leave = pointer_leave;
	wayland->listener_pointer.motion = pointer_motion;
	wayland->listener_pointer.button = pointer_button;
	wayland->listener_pointer.axis = pointer_axis;
	wayland->listener_pointer.frame = pointer_frame;
	wayland->listener_pointer.axis_source = pointer_axis_source;
	wayland->listener_pointer.axis_stop = pointer_axis_stop;
	wayland->listener_pointer.axis_discrete = pointer_axis_discrete;
	wayland->listener_pointer.axis_value120 = pointer_axis_value120;
	wayland->listener_pointer.axis_relative_direction = pointer_axis_relative_direction;
	
	wayland->listener_callback.done = callback_done;
	wayland->listener_buffer.release = buffer_release;
	
	struct wl_display *display = wl_display_connect(0);
	struct wl_registry *registry = wl_display_get_registry(display);
	wl_registry_add_listener(registry, &wayland->listener_registry, wayland);
	wl_display_roundtrip(display);

	return display;
}
static void* wayland_create_panel(wayland_main_t *wayland, wayland_surf_t *surf)
{
	struct wl_surface *surface = wl_compositor_create_surface(wayland->compositor);
	struct zwlr_layer_surface_v1 *surface_v1 =
		zwlr_layer_shell_v1_get_layer_surface(wayland->layer_shell,
			surface, 0, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "hyprsonic-panel");

	zwlr_layer_surface_v1_set_exclusive_zone(surface_v1, 40);
	zwlr_layer_surface_v1_set_size(surface_v1, 0, 40);
	zwlr_layer_surface_v1_set_anchor(surface_v1,
		ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
	);
	zwlr_layer_surface_v1_add_listener(surface_v1, &wayland->listener_surface, surf);

	wl_surface_set_user_data(surface, surf);
	wl_surface_commit(surface);

	surf->surface = surface;

	return surface_v1;
}

static int wayland_render_panel(
	wayland_main_t *wayland, wayland_surf_t* surf, panel_t* panel)
{
	if (surf->surface_states & wayland_surf_pending_delete)
	{
		if (surf->surface_states & wayland_surf_buffer_release)
		{
			wl_buffer_destroy(surf->buffer);
			wl_surface_destroy(surf->surface);
			*surf = (wayland_surf_t){ };
		}
		return 0;
	}
	if (surf->surface_states == wayland_surf_ready_configure)
	{
		surf->surface_states = wayland_surf_ready_render;

		const uint32_t width = surf->surface_width;
		const uint32_t height = surf->surface_height;

		if (surf->buffer)
		{
			panel_delete(panel);
			wl_buffer_destroy(surf->buffer);
			surf->buffer = 0;
		}

		const char* name = "/wl_shm-hyprsonic-panel";
		shm_unlink(name);

		const int size = 4 * width * height;
		const int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
		ftruncate(fd, size);

		void* pool = wl_shm_create_pool(wayland->shm, fd, size);

		surf->buffer = wl_shm_pool_create_buffer(
			pool, 0, width, height, width * 4, WL_SHM_FORMAT_XRGB8888);

		wl_buffer_add_listener(surf->buffer, &wayland->listener_buffer, surf);
		wl_shm_pool_destroy(pool);

		panel_create(panel, width, height, fd);

		close(fd);
	}
	if (surf->surface_states == wayland_surf_ready_render)
	{
		if (panel_render(panel, surf->surface_width, surf->surface_height))
		{
			surf->surface_states = 0;

			struct wl_callback *callback = wl_surface_frame(surf->surface);
			wl_callback_add_listener(callback, &wayland->listener_callback, surf);

			wl_surface_attach(surf->surface, surf->buffer, 0, 0);
			wl_surface_damage(surf->surface, 0, 0, INT32_MAX, INT32_MAX);
			wl_surface_commit(surf->surface);
			return 1;
		}
	}
	return 0;
}

static void meters_sample(panel_t *panel)
{
	char buffer[4096];

	{
		int file = open("/sys/class/hwmon/hwmon1/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->value_target[4] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon2/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->value_target[3] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon1/device/gpu_busy_percent", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->usage_target[4] = strtof(buffer, 0);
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

		panel->usage_target[3]
			= ((new_used - panel->cpu_used) * 100.0f)
			/ (new_total - panel->cpu_total);

		panel->cpu_used = new_used;
		panel->cpu_total = new_total;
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

		panel->usage_target[2] = (100.0f * used) / total;
		panel->value_target[2] = used;
	}
	{
		struct statvfs stat = {};
		statvfs("/", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		panel->usage_target[1] = (100.0f * (total_space - free_space)) / total_space;
		panel->value_target[1] = free_space / 1024;
	}
	{
		struct statvfs stat = {};
		statvfs("/home", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		panel->usage_target[0] = (100.0f * (total_space - free_space)) / total_space;
		panel->value_target[0] = free_space / 1024;
	}
}

int main()
{
	wayland_main_t wayland = {};

	wayland_surf_t panel_surf = {};
	panel_t panel_data = {};

	uint32_t metric_total[3] = {};
	uint32_t metric_count[3] = {};

	struct wl_display *display = wayland_create(&wayland);
	
	wayland_create_panel(&wayland, &panel_surf);

	while (wl_display_prepare_read(display) != 0)
		wl_display_dispatch_pending(display);

	wl_display_flush(display);

	const int fd = timerfd_create(CLOCK_REALTIME, 0);

	{
		struct itimerspec time;
		time.it_interval.tv_sec = 0;
		time.it_interval.tv_nsec = 0;
		time.it_value.tv_sec = 0;
		time.it_value.tv_nsec = 1;

		timerfd_settime(fd, 0, &time, 0);
	}

	uint64_t time_old = (frames_per_second * 60 * 60) - 1;
	uint64_t time_new;
	while (read(fd, &time_new, sizeof(time_new)))
	{
		struct timespec tm1;
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &tm1);
		
		time_new += time_old;

		if ((time_new / frames_per_sample) != (time_old / frames_per_sample))
		{
			meters_sample(&panel_data);
				
			metric_total[2] += measure_metric(&tm1);
			metric_count[2] += 1;
		}
		if ((time_new / frames_per_hour) != (time_old / frames_per_hour))
		{
			const int period = 1000000000 / frames_per_second;

			struct timespec now;
			clock_gettime(CLOCK_REALTIME, &now);

			int overhead_per = (now.tv_nsec / period) + 1;
			if (overhead_per >= frames_per_second)
			{
				overhead_per -= frames_per_second;
				now.tv_sec += 1;
			}

			struct tm tm;
			localtime_r(&now.tv_sec, &tm);
			time_new = overhead_per
				+ (frames_per_second * tm.tm_sec)
				+ (frames_per_minute * tm.tm_min)
				+ (frames_per_hour * tm.tm_hour);

			panel_set_date(&panel_data, tm.tm_wday, tm.tm_mon, tm.tm_mday);

			struct itimerspec time;
			time.it_interval.tv_sec = 0;
			time.it_interval.tv_nsec = period;
			time.it_value.tv_sec = now.tv_sec;
			time.it_value.tv_nsec = overhead_per * period + 10000; // 10us offset

			timerfd_settime(fd, TFD_TIMER_ABSTIME, &time, 0);
		}
		if ((time_new / frames_per_minute) != (time_old / frames_per_minute))
		{
			uint8_t minute = (time_new / frames_per_minute) % 60;
			uint8_t hour = (time_new / frames_per_minute) / 60;
			panel_set_time(&panel_data, minute, hour);
		}
		if ((time_new / frames_per_second) != (time_old / frames_per_second))
		{
			uint8_t second = (time_new / frames_per_second) % 60;
			uint8_t minute = (time_new / frames_per_minute) % 60;
			uint8_t hour = (time_new / frames_per_minute) / 60;

			uint32_t metric = 0;
			for (int i = 0; i < 3; i++)
			{
				metric += metric_total[i];
			}

			printf("%.2u:%.2u:%.2u | %5.2f%% %6uus | %2u %6uus | %2u %6uus | %2u %6uus\n"
				, hour, minute, second
				, metric / 10000.01, metric
				, metric_count[0], metric_total[0]
				, metric_count[1], metric_total[1]
				, metric_count[2], metric_total[2]
			);

			for (int i = 0; i < 3; i++)
			{
				metric_total[i] = 0;
				metric_count[i] = 0;
			}
		}

		time_old = time_new;

		wl_display_read_events(display);
		wl_display_dispatch_pending(display);

		while (wl_display_prepare_read(display) != 0)
			wl_display_dispatch_pending(display);
		
		metric_total[0] += measure_metric(&tm1);
		metric_count[0] += 1;

		static int i = 0;
		if (i++ >= 10)
		{
			wayland_close(&wayland, &panel_surf);
		}
		else if (wayland_render_panel(&wayland, &panel_surf, &panel_data))
		{
			wl_display_flush(display);

			metric_total[1] += measure_metric(&tm1);
			metric_count[1] += 1;
		}
	}

	return 0;
}
