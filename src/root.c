#include "root.h"

#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

typedef enum {

	wayland_flag_surface_layer_configure = (1l << 0),
	wayland_flag_surface_buffer_release = (1l << 1),
	wayland_flag_surface_callback_done = (1l << 2),

	wayland_flag_surface_ready_frame =
		wayland_flag_surface_buffer_release |
		wayland_flag_surface_callback_done,

	wayland_flag_surface_ready_config =
		wayland_flag_surface_layer_configure |
		wayland_flag_surface_ready_frame,

	wayland_flag_pointer_focus = (1l << 0),
	wayland_flag_pointer_enter = (1l << 1),
	wayland_flag_pointer_leave = (1l << 2),
	wayland_flag_pointer_press = (1l << 3),
	wayland_flag_pointer_release = (1l << 4),

	wayland_flag_pointer_all = (1l << 7) - 1,

} wayland_flag_t;

struct tile_s
{
	long surface;
	long buffer;
};

typedef union {
	struct {
		struct { uint16_t w, h; } now;
		struct { uint16_t w, h; } new;
	};
	void* ptr;
} wayland_area_t;

#pragma region /* wayland callbacks */

static void pointer_enter(void *data, struct wl_pointer *pointer,
	uint32_t serial, struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y)
{
	root_t *root = data;
	tile_t *tile = 0;
	for (int i = 0; i < 2; i++)
	{
		struct wl_surface *surf = (void*)(root->pool[i].surface >> 7);
		if (surf == surface)
		{
			tile = &root->pool[i];
		}
	}
	if (tile == 0) return;

	tile->buffer |= wayland_flag_pointer_focus;
	tile->buffer |= wayland_flag_pointer_enter;
	root->pointer_x = x;
	root->pointer_y = y;
}
static void pointer_leave(void *data, struct wl_pointer *pointer,
	uint32_t serial, struct wl_surface *surface)
{
	root_t *root = data;
	tile_t *tile = 0;
	for (int i = 0; i < 2; i++)
	{
		struct wl_surface *surf = (void*)(root->pool[i].surface >> 7);
		if (surf == surface)
		{
			tile = &root->pool[i];
		}
	}
	if (tile == 0) return;

	tile->buffer &= ~wayland_flag_pointer_focus;
	tile->buffer |= wayland_flag_pointer_leave;
}
static void pointer_motion(void *data, struct wl_pointer *pointer,
	uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
	root_t *root = data;
	root->pointer_x = x;
	root->pointer_y = y;
}
static void pointer_button(void *data, struct wl_pointer *pointer,
	uint32_t serial, uint32_t time, uint32_t button, uint32_t state)
{
	root_t *root = data;

	const long flag = (state == WL_POINTER_BUTTON_STATE_RELEASED)
		? wayland_flag_pointer_release : wayland_flag_pointer_press;

	for (int i = 0; i < 2; i++)
	{
		if (root->pool[i].buffer & wayland_flag_pointer_focus)
		{
			root->pool[i].buffer |= flag;
		}
	}
}
static void pointer_axis(void *data, struct wl_pointer *pointer,
	uint32_t time, uint32_t axis, wl_fixed_t value)
{

}
static void pointer_frame(void *data, struct wl_pointer *pointer
	)
{

}
static void pointer_axis_source(void *data, struct wl_pointer *pointer,
	uint32_t axis_source)
{

}
static void pointer_axis_stop(void *data, struct wl_pointer *pointer,
	uint32_t time, uint32_t axis)
{

}
static void pointer_axis_discrete(void *data, struct wl_pointer *pointer,
	uint32_t axis, int32_t discrete)
{
	
}
static void pointer_axis_value120(void *data, struct wl_pointer *pointer,
	uint32_t axis, int32_t value120)
{

}
static void pointer_axis_relative_direction(void *data, struct wl_pointer *pointer,
	uint32_t axis, uint32_t direction)
{

}

static void retire_done(void* data, struct wl_callback *callback, uint32_t)
{
	wl_callback_destroy(callback);

	tile_t *tile = data;
	void* surface = (void*)(tile->surface >> 7);
	void* layer = wl_surface_get_user_data(surface);

	zwlr_layer_surface_v1_destroy(layer);
	wl_surface_destroy(surface);

	*tile = (tile_t){ };
}

static void callback_done(void* data, struct wl_callback *callback, uint32_t)
{
	wl_callback_destroy(callback);

	tile_t *tile = data;
	tile->surface |= wayland_flag_surface_callback_done;
}

static void buffer_release(void *data, struct wl_buffer *buffer)
{
	tile_t *tile = data;
	tile->surface |= wayland_flag_surface_buffer_release;
}

static void layer_configure(void *data, struct zwlr_layer_surface_v1 *layer,
	uint32_t serial, uint32_t width, uint32_t height)
{
	zwlr_layer_surface_v1_ack_configure(layer, serial);

	tile_t *tile = data;
	tile->surface |= wayland_flag_surface_layer_configure;

	struct wl_buffer *buffer = (void*)(tile->buffer >> 7);
	if (buffer == 0)
	{
		tile->surface |= wayland_flag_surface_ready_frame;
	}

	wayland_area_t area;
	area.new.w = width;
	area.new.h = height;
	zwlr_layer_surface_v1_set_user_data(layer, area.ptr);
}
static void layer_closed(void *data, struct zwlr_layer_surface_v1 *surface_v1)
{

}

static void seat_capabilities(void *data, struct wl_seat *seat,
	uint32_t capabilities)
{
	root_t *root = data;
	if (capabilities & WL_SEAT_CAPABILITY_POINTER)
	{
		if (!root->pointer)
		{
			root->pointer = wl_seat_get_pointer(seat);
			wl_pointer_add_listener(root->pointer, &root->listener_pointer, root);
		}
	}
	else if (root->pointer)
	{
		wl_pointer_destroy(root->pointer);
		root->pointer = 0;
	}
}
static void seat_name(void *data, struct wl_seat *seat,
	const char *name)
{

}

static void registry_global(void* data, struct wl_registry* registry,
	uint32_t name, const char* interface, uint32_t version)
{
	root_t *root = data;
	if (!strcmp(interface, wl_shm_interface.name))
	{
		root->shm = wl_registry_bind(
			registry, name, &wl_shm_interface, 1);
		return;
	}
	if (!strcmp(interface, wl_seat_interface.name))
	{
		root->seat = wl_registry_bind(
			registry, name, &wl_seat_interface, 2);
		wl_seat_add_listener(root->seat, &root->listener_seat, root);
	}
	else if (!strcmp(interface, wl_compositor_interface.name))
	{
		root->compositor = wl_registry_bind(
			registry, name, &wl_compositor_interface, 4);
		return;
	}
	else if (!strcmp(interface, zwlr_layer_shell_v1_interface.name))
	{
		root->shell = wl_registry_bind(
			registry, name, &zwlr_layer_shell_v1_interface, 5);
		return;
	}
}
static void registry_remove(void* data, struct wl_registry* registry,
	uint32_t name)
{

}

#pragma endregion

void root_create(root_t *root)
{
	*root = (root_t){
		.listener_seat = {
			.capabilities = seat_capabilities,
			.name = seat_name,
		},
		.listener_registry = {
			.global = registry_global,
			.global_remove = registry_remove,
		},
		.listener_retire = { retire_done },
		.listener_layer = {
			.configure = layer_configure,
			.closed = layer_closed
		},
		.listener_pointer = {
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
		.listener_buffer = { buffer_release },
		.listener_callback = { callback_done },
	};

	struct wl_display *display = wl_display_connect(0);
	struct wl_registry *registry = wl_display_get_registry(display);

	root->display = display;
	
	wl_registry_add_listener(registry, &root->listener_registry, root);
	wl_display_roundtrip(display);

	while (wl_display_prepare_read(display))
	{
		wl_display_dispatch_pending(display);
	}
}
void root_dispatch(root_t *root)
{
	wl_display_read_events(root->display);
	wl_display_dispatch_pending(root->display);

	while (wl_display_prepare_read(root->display) != 0)
		wl_display_dispatch_pending(root->display);
}
void root_pointer(root_t *root, double* x, double* y)
{
	*x = wl_fixed_to_double(root->pointer_x);
	*y = wl_fixed_to_double(root->pointer_y);
}

long tile_search(root_t *root)
{
	for (int i = 0; i < 2; i++)
	{
		if (root->pool[i].surface == 0)
		{
			return i;
		}
	}
	return -1;
}
void tile_create(root_t *root, int t,
	int anchor, uint32_t w, uint32_t h)
{
	tile_t *tile = &root->pool[t];

	void *surface = wl_compositor_create_surface(root->compositor);
	void *layer = zwlr_layer_shell_v1_get_layer_surface(
		root->shell, surface, 0, ZWLR_LAYER_SHELL_V1_LAYER_TOP, "hypsonic");
	
	tile->surface = (long)surface << 7;
	tile->buffer = 0;

	zwlr_layer_surface_v1_set_anchor(layer, anchor ? 
		ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT :
		ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
		ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
	zwlr_layer_surface_v1_set_size(layer, 0, h);
	zwlr_layer_surface_v1_add_listener(layer, &root->listener_layer, tile);

	wl_surface_set_user_data(surface, layer);
	wl_surface_commit(surface);

	wl_display_flush(root->display);
}

void tile_events(root_t *root, int t, uint32_t *e)
{
	tile_t *tile = &root->pool[t];
	long v = tile->buffer & wayland_flag_pointer_all;

	tile->buffer &= ~(v & ~wayland_flag_pointer_focus);
	*e = v;
}
void tile_frame(root_t *root, int t)
{
	tile_t *tile = &root->pool[t];
	struct wl_surface *surface = (void*)(tile->surface >> 7);
	tile->surface = ((long)surface << 7);

	struct wl_buffer *buffer = (void*)(tile->buffer >> 7);
	struct wl_callback *callback = wl_surface_frame(surface);
	wl_callback_add_listener(callback, &root->listener_callback, tile);

	wl_surface_attach(surface, buffer, 0, 0);
	wl_surface_damage(surface, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_commit(surface);

	wl_display_flush(root->display);
}
void tile_destroy(root_t *root, int t)
{
	tile_t *tile = &root->pool[t];
	struct wl_surface *surface = (void*)(tile->surface >> 7);
	struct wl_buffer *buffer = (void*)(tile->buffer >> 7);

	if (buffer)
	{
		struct zwlr_layer_surface_v1 *layer = wl_surface_get_user_data(surface);

		wayland_area_t area;
		area.ptr = zwlr_layer_surface_v1_get_user_data(layer);

		size_t size = (4 * area.now.w) * area.now.h;
		area.now.w = 0;
		area.now.h = 0;
		zwlr_layer_surface_v1_set_user_data(layer, area.ptr);

		void *data = wl_buffer_get_user_data(buffer);
		munmap(data, size);
		wl_buffer_destroy(buffer);

		char name[] = "/wl_shm-hyprsonic-X";
		name[sizeof(name) - 2] = '0' + (tile - root->pool);
		shm_unlink(name);

		tile->buffer = (tile->buffer & 0x7F);

		wl_surface_attach(surface, 0, 0, 0);
		wl_surface_commit(surface);
	}

	struct wl_callback *callback = wl_display_sync(root->display);
	wl_callback_add_listener(callback, &root->listener_retire, tile);
}
void *tile_configure(root_t *root, int t,
	uint32_t *width, uint32_t *height, int exclusive)
{
	tile_t *tile = &root->pool[t];

	struct wl_surface *surface = (void*)(tile->surface >> 7);
	struct wl_buffer *buffer = (void*)(tile->buffer >> 7);

	struct zwlr_layer_surface_v1 *layer = wl_surface_get_user_data(surface);

	wayland_area_t area;
	area.ptr = zwlr_layer_surface_v1_get_user_data(layer);

	if (exclusive)
	{
		zwlr_layer_surface_v1_set_exclusive_zone(layer, area.new.h);
	}
	if (buffer)
	{
		size_t size = (4 * area.now.w) * area.now.h;
		void *data = wl_buffer_get_user_data(buffer);
		munmap(data, size);
		wl_buffer_destroy(buffer);
	}

	const uint32_t w = area.new.w;
	const uint32_t h = area.new.h;

	area.now.w = w;
	area.now.h = h;

	*width = w;
	*height = h;

	char name[] = "/wl_shm-hyprsonic-X";
	name[sizeof(name) - 2] = '0' + t;
	shm_unlink(name);

	const size_t size = (4 * w) * h;
	const int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
	ftruncate(fd, size);

	struct wl_shm_pool *pool = wl_shm_create_pool(root->shm, fd, size);
	buffer = wl_shm_pool_create_buffer(
		pool, 0, w, h, 4 * w, WL_SHM_FORMAT_XRGB8888);
	void *data = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);

	wl_shm_pool_destroy(pool);
	wl_buffer_set_user_data(buffer, data);
	wl_buffer_add_listener(buffer, &root->listener_buffer, tile);

	tile->buffer = ((long)buffer << 7) | (tile->buffer & 0x7B);
	return data;
}

long tile_state(root_t *root, int t)
{
	int flag = root->pool[t].surface & wayland_flag_surface_ready_config;

	if (flag == wayland_flag_surface_ready_frame) return 0;
	if (flag == wayland_flag_surface_ready_config) return 1;

	return -1;
}
