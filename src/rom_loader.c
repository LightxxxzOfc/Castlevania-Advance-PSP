#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>

uint8_t* gba_rom_buffer = NULL;
size_t gba_rom_loaded_size = 0;

static const char* exact_titles[GAME_COUNT] = {
    "Castlevania: Circle of the Moon",
    "Castlevania: Harmony of Dissonance",
    "Castlevania: Aria of Sorrow"
};
static const char* rom_names[GAME_COUNT] = { "cotm.gba", "hod.gba", "aos.gba" };
static const char* save_rel_paths[GAME_COUNT] = { "saves/cotm.sav", "saves/hod.sav", "saves/aos.sav" };

int rom_loader_init(void) { return 0; }
void rom_loader_shutdown(void) {
    if (gba_rom_buffer) { free(gba_rom_buffer); gba_rom_buffer = NULL; }
    gba_rom_loaded_size = 0;
}
const char* rom_loader_get_title(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? exact_titles[game] : "Desconhecido";
}
const char* rom_loader_get_save_path(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? save_rel_paths[game] : "saves/default.sav";
}

static SceUID open_rom_file(GameIndex game) {
    const char* prefixes[3] = { "roms/", "ms0:/PSP/GAME/CastlevaniaAdv/roms/", "ef0:/PSP/GAME/CastlevaniaAdv/roms/" };
    char path[128];
    for (int i = 0; i < 3; i++) {
        strcpy(path, prefixes[i]); strcat(path, rom_names[game]);
        SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (fd >= 0) return fd;
    }
    return -1;
}

int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len) {
    if (game < 0 || game >= GAME_COUNT) return -1;
    sceIoMkdir("saves", 0777);
    SceUID fd = open_rom_file(game);
    if (fd < 0) { snprintf(status_msg, msg_len, "Erro: 'roms/%s' nao encontrado!", rom_names[game]); return -1; }
    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    if (size <= 0 || size > MAX_GBA_ROM_SIZE) {
        sceIoClose(fd); snprintf(status_msg, msg_len, "Erro: Tamanho invalido (%d).", (int)size); return -2;
    }
    if (gba_rom_buffer) { free(gba_rom_buffer); gba_rom_buffer = NULL; }
    gba_rom_buffer = (uint8_t*)memalign(64, (size_t)size);
    if (!gba_rom_buffer) {
        sceIoClose(fd); snprintf(status_msg, msg_len, "Erro: Sem RAM (%d KB).", (int)(size / 1024)); return -4;
    }
    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);
    if (bytes_read != (int)size) {
        free(gba_rom_buffer); gba_rom_buffer = NULL;
        snprintf(status_msg, msg_len, "Erro de leitura (%d/%d).", bytes_read, (int)size); return -3;
    }
    gba_rom_loaded_size = (size_t)bytes_read;
    snprintf(status_msg, msg_len, "Iniciando %s...", exact_titles[game]);
    return 0;
}
