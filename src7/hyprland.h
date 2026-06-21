#pragma once
#include <stdint.h>

int create_hyprland();
void handle_hyprland(int fd);

void hyprland_move_to(uint32_t index);
