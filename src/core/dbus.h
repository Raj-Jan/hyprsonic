#pragma once

typedef struct core_s core_t;
int  dbus_create(core_t *core);
void dbus_handle(core_t *core);

void dbus_send(core_t *core, const char* method);
void dbus_poweroff(core_t *core);
