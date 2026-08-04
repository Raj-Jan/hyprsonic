#include "root.h"
#include "wayland/wlr-layer-shell.h"

#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#include <stdio.h>

#define HAS_POINTER 

typedef struct root_s {

    const struct wl_registry_listener           listener_registry;
    const struct wl_seat_listener               listener_seat;
    const struct zwlr_layer_surface_v1_listener listener_layer;

    struct wl_pointer *pointer;
    struct wl_shm *shm;
    struct wl_compositor* compositor;
    struct zwlr_layer_shell_v1 *shell;

    const struct wl_pointer_listener           listener_pointer;
    const struct wl_buffer_listener            listener_buffer;
    const struct wl_callback_listener          listener_callback;

    struct wl_display *display;
    struct wl_surface *surface;
    struct wl_buffer *buffer;

    uint16_t buffer_height;
    uint16_t buffer_width;
    uint16_t buffer_size;
    uint8_t flags;
    uint8_t event;

    wl_fixed_t pointer_x;
    wl_fixed_t pointer_y;

} root_t;

void core_launch(root_t *root);
void menu_launch(root_t *root);

#pragma region /* wayland callbacks */

static void pointer_enter(void *data, struct wl_pointer *pointer,
    uint32_t serial, struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y)
{
    root_t *root = data;
    root->pointer_x = x;
    root->pointer_y = y;
    root->event |= wl_event_enter;
}
static void pointer_leave(void *data, struct wl_pointer *pointer,
    uint32_t serial, struct wl_surface *surface)
{
    root_t *root = data;
    root->pointer_x = 0;
    root->pointer_y = 0;
    root->event |= wl_event_leave;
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
    root->event |= (state == WL_POINTER_BUTTON_STATE_RELEASED)
        ? wl_event_release : wl_event_press;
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

static void callback_done(void* data, struct wl_callback *callback, uint32_t)
{
    wl_callback_destroy(callback);

    root_t *root = data;
    root->flags |= wl_flag_callback_done;
}
static void buffer_release(void *data, struct wl_buffer *buffer)
{
    root_t *root = data;
    root->flags |= wl_flag_buffer_release;
}

static void layer_configure(void *data, struct zwlr_layer_surface_v1 *layer,
    uint32_t serial, uint32_t width, uint32_t height)
{
    zwlr_layer_surface_v1_ack_configure(layer, serial);

    root_t *root = data;
    root->flags |= wl_flag_layer_configure;

    if (root->buffer == 0)
    {
        root->flags |= wl_flag_ready_frame;
    }

    root->buffer_width = width;
    root->buffer_height = height;
}
static void layer_closed(void *data, struct zwlr_layer_surface_v1 *surface_v1)
{

}

static void seat_capabilities(void *data, struct wl_seat *seat,
    uint32_t capabilities)
{
    root_t *root = data;

    if (root->pointer)
    {
        if (capabilities & WL_SEAT_CAPABILITY_POINTER) return;

        wl_pointer_release(root->pointer);
        root->pointer = 0;
        return;
    }
    if (capabilities & WL_SEAT_CAPABILITY_POINTER)
    {
        root->pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(root->pointer, &root->listener_pointer, root);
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
    if (!strcmp(interface, wl_compositor_interface.name))
    {
        root->compositor = wl_registry_bind(
            registry, name, &wl_compositor_interface, 4);
        return;
    }
    if (!strcmp(interface, zwlr_layer_shell_v1_interface.name))
    {
        root->shell = wl_registry_bind(
            registry, name, &zwlr_layer_shell_v1_interface, 5);
        return;
    }
    if (!strcmp(interface, wl_seat_interface.name))
    {
        struct wl_seat *seat = wl_registry_bind(
            registry, name, &wl_seat_interface, 2);
        wl_seat_add_listener(seat, &root->listener_seat, root);
        return;
    }
}
static void registry_remove(void* data, struct wl_registry* registry,
    uint32_t name)
{
    return;
}

#pragma endregion

void root_dispatch(root_t *root)
{
    wl_display_read_events(root->display);
    wl_display_dispatch_pending(root->display);

    while (wl_display_prepare_read(root->display) != 0)
        wl_display_dispatch_pending(root->display);
}

void root_config(root_t *root, uint32_t w, uint32_t h, void **data)
{
    struct zwlr_layer_surface_v1 *layer = wl_surface_get_user_data(root->surface);

    zwlr_layer_surface_v1_set_exclusive_zone(layer, root->buffer_height);
    if (root->buffer)
    {
        size_t size = root->buffer_size * 4096;
        munmap(*data, size);
        wl_buffer_destroy(root->buffer);
    }

    const size_t size = (4 * w) * h;
    root->buffer_size = size / 4096;

    char name[] = "/wl_shm-hyprsonic";
    shm_unlink(name);

    const int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    ftruncate(fd, size);

    struct wl_shm_pool *pool = wl_shm_create_pool(root->shm, fd, size);
    root->buffer = wl_shm_pool_create_buffer(
        pool, 0, w, h, 4 * w, WL_SHM_FORMAT_ARGB8888);
    *data = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    wl_shm_pool_destroy(pool);
    wl_buffer_add_listener(root->buffer, &root->listener_buffer, root);
}
void root_events(root_t *root, uint8_t *e, double* x, double *y)
{
    uint8_t v = root->event;
    root->event = 0;

    *e = v;
    *x = wl_fixed_to_double(root->pointer_x);
    *y = wl_fixed_to_double(root->pointer_y);
}
int  root_states(root_t *root, uint32_t *w, uint32_t *h)
{
    int flags = root->flags & wl_flag_ready_config;

    *w = root->buffer_width;
    *h = root->buffer_height;

    if (flags == wl_flag_ready_frame) return 0;
    if (flags == wl_flag_ready_config) return 1;

    return -1;
}
void root_commit(root_t *root)
{
    root->flags = 0;

    struct wl_surface *surface = root->surface;
    struct wl_buffer *buffer = root->buffer;
    struct wl_callback *callback = wl_surface_frame(surface);
    wl_callback_add_listener(callback, &root->listener_callback, root);

    wl_surface_attach(surface, buffer, 0, 0);
    wl_surface_damage(surface, 0, 0, 2560, 40);
    wl_surface_commit(surface);

    wl_display_flush(root->display);
}

static void root_create(root_t *root)
{
    struct wl_display *display = wl_display_connect(0);
    struct wl_registry *registry = wl_display_get_registry(display);

    root->display = display;

    wl_registry_add_listener(registry, &root->listener_registry, root);
    wl_display_roundtrip(display);
}
static void root_launch(root_t *root)
{
    wl_display_flush(root->display);
    while (wl_display_prepare_read(root->display))
        wl_display_dispatch_pending(root->display);
}

static void core_create(root_t *root, uint32_t h)
{
    struct wl_surface *surface = wl_compositor_create_surface(root->compositor);
    struct zwlr_layer_surface_v1 *layer = zwlr_layer_shell_v1_get_layer_surface(
        root->shell, surface, 0, ZWLR_LAYER_SHELL_V1_LAYER_TOP, "hypsonic");
    
    root->surface = surface;
    root->buffer = 0;

    uint32_t anchor = 0
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP;

    zwlr_layer_surface_v1_set_anchor(layer, anchor);
    zwlr_layer_surface_v1_set_size(layer, 0, h);
    zwlr_layer_surface_v1_add_listener(layer, &root->listener_layer, root);

    wl_surface_set_user_data(surface, layer);
    wl_surface_commit(surface);
}
static void menu_create(root_t *root)
{
    struct wl_surface *surface = wl_compositor_create_surface(root->compositor);
    struct zwlr_layer_surface_v1 *layer = zwlr_layer_shell_v1_get_layer_surface(
        root->shell, surface, 0, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "hypsonic-menu");
    
    root->surface = surface;
    root->buffer = 0;

    uint32_t anchor = 0
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP
        | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;

    zwlr_layer_surface_v1_set_anchor(layer, anchor);
    zwlr_layer_surface_v1_set_size(layer, 0, 0);
    zwlr_layer_surface_v1_add_listener(layer, &root->listener_layer, root);

    wl_surface_set_user_data(surface, layer);
    wl_surface_commit(surface);
}

static void root_delete(root_t *root)
{
    if (root->buffer)
    {
        size_t size = root->buffer_size * 4096;
        void *data = wl_buffer_get_user_data(root->buffer);
        munmap(data, size);
        wl_buffer_destroy(root->buffer);
    }
    if (root->surface)
    {
        struct zwlr_layer_surface_v1 *layer =
            wl_surface_get_user_data(root->surface);

        zwlr_layer_surface_v1_destroy(layer);
        wl_surface_destroy(root->surface);
    }
}

int main(int argc, char *argv[], char *envp[])
{
    root_t root = {
        .listener_registry = {
            .global = registry_global,
            .global_remove = registry_remove,
        },
        .listener_seat = {
            .capabilities = seat_capabilities,
            .name = seat_name,
        },
        .listener_layer = {
            .configure = layer_configure,
            .closed = layer_closed,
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
        .listener_buffer = {
            .release = buffer_release
        },
        .listener_callback = {
            .done = callback_done
        },
    };

    root_create(&root);

    if (argc == 1)
    {
        core_create(&root, 40);
        root_launch(&root);
        core_launch(&root);
        root_delete(&root);
        return 0;
    }
    if (strcmp(argv[1], "--menu") == 0)
    {
        menu_create(&root);
        root_launch(&root);
        menu_launch(&root);
        root_delete(&root);
        return 0;
    }
    
    return 1;
}
