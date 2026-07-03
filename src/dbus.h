#pragma once
#include "main.h"

int create_dbus(core_t *core);
void handle_dbus(core_t *core);

void dbus_send(core_t *core, const char* method);