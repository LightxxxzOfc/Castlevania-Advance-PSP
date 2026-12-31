#ifndef ROM_LOADER_H
#define ROM_LOADER_H

#include <stdint.h>
#include <stddef.h>

#define MAX_GBA_ROM_SIZE (16 * 1024 * 1024)

typedef enum {
    GAME_COTM = 0,
    GAME_HOD  = 1,
    GAME_AOS  = 2,
    GAME_COUNT = 3
} GameIndex;

extern uint8_t* gba_rom_buffer;
extern size_t   gba_rom_loaded_size;

int rom_loader_init(void);
void rom_loader_shutdown(void);
unsigned rom_loader_free_kb(void);
int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len);
const char* rom_loader_get_title(GameIndex game);
const char* rom_loader_get_save_path(GameIndex game);

#endif
