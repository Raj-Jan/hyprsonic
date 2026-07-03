#pragma once
#include "main.h"
#include "panel.h"

void create_thread(core_t *core);
void handle_thread(core_t *core, panel_t *panel, char* url);
