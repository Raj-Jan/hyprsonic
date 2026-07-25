#pragma once
#include <stdint.h>

typedef enum {

    wl_event_enter = (1l << 0),
    wl_event_leave = (1l << 1),
    wl_event_press = (1l << 2),
    wl_event_release = (1l << 3),

} wl_event_t;

typedef enum {

    wl_flag_layer_configure = (1l << 0),
    wl_flag_buffer_release = (1l << 1),
    wl_flag_callback_done = (1l << 2),

    wl_flag_ready_frame =
        wl_flag_buffer_release |
        wl_flag_callback_done,

    wl_flag_ready_config =
        wl_flag_layer_configure |
        wl_flag_ready_frame,

} wl_flag_t;

typedef struct root_s root_t;

void root_dispatch(root_t *root);

void root_config(root_t *root, uint32_t w, uint32_t h, void **data);
void root_events(root_t *root, uint8_t *e, double* x, double *y);
int  root_states(root_t *root, uint32_t *w, uint32_t *h);
void root_commit(root_t *root);
