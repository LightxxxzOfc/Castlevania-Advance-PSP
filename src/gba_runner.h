#ifndef GBA_RUNNER_H
#define GBA_RUNNER_H

#include <stddef.h>
#include "rom_loader.h"

int gba_runner_start(GameIndex game, int* widescreen_flag, volatile int* app_running, char* msg, size_t msg_len);

#endif
