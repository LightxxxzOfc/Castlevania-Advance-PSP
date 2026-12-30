#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>

uint8_t* gba_rom_buffer = NULL;
size_t gba_rom_loaded_size = 0;
char gba_rom_found_path[160] = "";

static const char* exact_titles[GAME_COUNT] = {
    "Castlevania: Circle of the Moon",
    "Castlevania: Harmony of Dissonance",
    "Castlevania: Aria of Sorrow"
};
static const char* rom_names[GAME_COUNT] = { "cotm.gba", "hod.gba", "aos.gba" };
static const char* save_rel_paths[GAME_COUNT] = { "saves/cotm.sav", "saves/hod.sav", "saves/aos.sav" };

int rom_loader_init(void) { return 0; }
void rom_loader_shutdown(void) { gba_rom_loaded_size = 0; }
const char* rom_loader_get_title(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? exact_titles[game] : "Desconhecido";
}
const char* rom_loader_get_save_path(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? save_rel_paths[game] : "saves/default.sav";
}

int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len) {
    if (game < 0 || game >= GAME_COUNT) return -1;
    sceIoMkdir("saves", 0777);
    const char* prefixes[4] = { "roms/", "ms0:/PSP/GAME/CastlevaniaAdv/roms/", "ef0:/PSP/GAME/CastlevaniaAdv/roms/", "/sdcard/Download/CastlevaniaAdv/roms/" };
    SceUID fd = -1;
    for (int i = 0; i < 4; i++) {
        strcpy(gba_rom_found_path, prefixes[i]);
        strcat(gba_rom_found_path, rom_names[game]);
        fd = sceIoOpen(gba_rom_found_path, PSP_O_RDONLY, 0777);
        if (fd >= 0) break;
    }
    if (fd < 0) { snprintf(status_msg, msg_len, "Erro: 'roms/%s' nao encontrado!", rom_names[game]); return -1; }
    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoClose(fd);
    if (size <= 0 || size > MAX_GBA_ROM_SIZE) { snprintf(status_msg, msg_len, "Erro: Tamanho invalido (%d).", (int)size); return -2; }
    gba_rom_loaded_size = (size_t)size;
    snprintf(status_msg, msg_len, "Iniciando %s...", exact_titles[game]);
    return 0;
}
