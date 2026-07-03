#pragma once
#include "gen/wlr-layer-shell.h"

typedef enum {

	wl_event_focus = (1l << 0),
	wl_event_enter = (1l << 1),
	wl_event_leave = (1l << 2),
	wl_event_press = (1l << 3),
	wl_event_release = (1l << 4),

} wl_event_t;

typedef struct {
	long surface;
	long buffer;
} tile_t;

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

	tile_t pool[2];

	wl_fixed_t pointer_x;
	wl_fixed_t pointer_y;
} root_t;

void root_create(root_t *root);
void root_dispatch(root_t *root);
void root_pointer(root_t *root, double* x, double* y);

long tile_search(root_t *root);
void tile_create(root_t *root, int t, int a, uint32_t w, uint32_t h);
void tile_events(root_t *root, int t, uint32_t *e);
long tile_state(root_t *root, int t);
void tile_frame(root_t *root, int t);
void tile_destroy(root_t *root, int t);
void *tile_configure(root_t *root, int t,
	uint32_t *width, uint32_t *height, int exclusive);

