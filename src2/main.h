#pragma once
#include "panel.h"
#include "gen/wlr-layer-shell.h"

typedef struct {
	struct wl_seat_listener listener_seat;
	struct wl_registry_listener listener_registry;
	struct zwlr_layer_surface_v1_listener listener_surface;

	struct wl_pointer *pointer;
	struct wl_seat *seat;
	struct wl_shm *shm;
	struct wl_compositor *compositor;
	struct zwlr_layer_shell_v1 *layer_shell;

	struct wl_pointer_listener listener_pointer;
	struct wl_callback_listener listener_callback;
	struct wl_buffer_listener listener_buffer;

} wayland_main_t;

typedef struct {
	struct wl_buffer *buffer;
	struct wl_surface *surface;

	uint64_t surface_width : 14;
	uint64_t surface_height : 14;
	uint64_t pointer_x : 14;
	uint64_t pointer_y : 14;
	uint64_t pointer_events : 4;
	uint64_t surface_states : 4;
} wayland_surf_t;

