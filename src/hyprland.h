#pragma once
#include "panel.h"

typedef struct {
	uint32_t workspace_count[10];
	uint32_t application_count[8];

	uint32_t window_count;
	uint32_t window_limit;

	struct {
		uint64_t addr;
		uint8_t application;
		uint8_t workspace;
	} window_pool[0];

} hyprland_t;

int create_hyprland(hyprland_t **hyprland, panel_t *panel);
void handle_hyprland(hyprland_t *hyprland, panel_t *panel, int fd);

void hyprland_move_to(uint32_t index);
