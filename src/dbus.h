#pragma once
#include "panel.h"

int create_dbus(panel_t *panel);
void handle_dbus(panel_t *panel);

void dbus_send(panel_t *panel, const char* method);
