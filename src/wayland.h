#pragma once
#include "gen/wlr-layer-shell.h"

#define wayland_pool_capacity 2

typedef enum {

	wayland_input_focus = (1l << 0),
	wayland_input_enter = (1l << 1),
	wayland_input_leave = (1l << 2),
	wayland_input_press = (1l << 3),
	wayland_input_release = (1l << 4),

} wayland_input_t;

typedef struct {
	long surface;
	long buffer;
} wayland_tile_t;

typedef struct {
	struct wl_seat_listener listener_seat;
	struct wl_registry_listener listener_registry;
	struct wl_callback_listener listener_retire;
	struct zwlr_layer_surface_v1_listener listener_layer;

	struct wl_pointer *pointer;
	struct wl_seat *seat;
	struct wl_shm *shm;
	struct wl_compositor *compositor;
	struct zwlr_layer_shell_v1 *shell;

	struct wl_pointer_listener listener_pointer;
	struct wl_buffer_listener listener_buffer;
	struct wl_callback_listener listener_callback;

	struct wl_display *display;

	wayland_tile_t pool[wayland_pool_capacity];

	wl_fixed_t pointer_x;
	wl_fixed_t pointer_y;
} wayland_core_t;

void wayland_core_create(wayland_core_t *core);
void wayland_core_dispatch(wayland_core_t *core);

long wayland_tile_search(wayland_core_t *core, wayland_tile_t **tile);
void wayland_tile_create(wayland_core_t *core, wayland_tile_t *tile,
	int anchor, uint32_t w, uint32_t h);

long wayland_tile_events(wayland_core_t *core, wayland_tile_t *tile,
	double* x, double* y);
void wayland_tile_frame(wayland_core_t *core, wayland_tile_t *tile);
void wayland_tile_destroy(wayland_core_t *core, wayland_tile_t *tile);
void *wayland_tile_configure(wayland_core_t *core, wayland_tile_t *tile,
	uint32_t *width, uint32_t *height, int exclusive);

long wayland_tile_state(wayland_tile_t *tile);
