#pragma once

typedef struct core_s core_t;
void task_create(core_t *core);
int task_request(core_t *core, const char* url);
