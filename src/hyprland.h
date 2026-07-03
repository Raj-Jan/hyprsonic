#pragma once
#include "main.h"

int create_hyprland(core_t *core);
void handle_hyprland(core_t *core, int fd);

void hyprland_move_to(core_t *core, uint32_t index);
