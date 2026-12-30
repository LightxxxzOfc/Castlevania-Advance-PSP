#ifndef GBA_RUNNER_H
#define GBA_RUNNER_H

#include "rom_loader.h"

void gba_runner_start(GameIndex game, int* widescreen_flag, volatile int* app_running);

#endif
