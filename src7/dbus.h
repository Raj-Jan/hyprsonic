#pragma once
#include <stdint.h>

int create_dbus();
void handle_dbus();

void dbus_send(const char* method);
