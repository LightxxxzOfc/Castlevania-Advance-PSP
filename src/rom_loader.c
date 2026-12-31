#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>

uint8_t* gba_rom_buffer = NULL;
size_t gba_rom_loaded_size = 0;
char gba_rom_found_path[256] = "";

static const char* exact_titles[GAME_COUNT] = {
    "Castlevania: Circle of the Moon",
    "Castlevania: Harmony of Dissonance",
    "Castlevania: Aria of Sorrow"
};
static const char* rom_names[GAME_COUNT] = { "cotm.gba", "hod.gba", "aos.gba" };
static const char* save_rel_paths[GAME_COUNT] = { "saves/cotm.sav", "saves/hod.sav", "saves/aos.sav" };

int rom_loader_init(void) { sceIoMkdir("saves", 0777); return 0; }
void rom_loader_shutdown(void) {
    if (gba_rom_buffer) { void* p = gba_rom_buffer; gba_rom_buffer = NULL; free(p); }
    gba_rom_loaded_size = 0;
}

const char* rom_loader_get_title(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? exact_titles[game] : "Desconhecido";
}
const char* rom_loader_get_save_path(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? save_rel_paths[game] : "saves/default.sav";
}

int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len) {
    if (game < 0 || game >= GAME_COUNT) return -1;

    char cwd[160];
    if (!getcwd(cwd, sizeof(cwd))) cwd[0] = 0;

    const char* roots[4] = { cwd, "ms0:/PSP/GAME/CastlevaniaAdv", "ef0:/PSP/GAME/CastlevaniaAdv", "/sdcard/Download/CastlevaniaAdv" };
    SceUID fd = -1;
    for (int i = 0; i < 4; i++) {
        if (!roots[i][0]) continue;
        snprintf(gba_rom_found_path, sizeof(gba_rom_found_path), "%s/roms/%s", roots[i], rom_names[game]);
        fd = sceIoOpen(gba_rom_found_path, PSP_O_RDONLY, 0777);
        if (fd >= 0) break;
    }
    if (fd < 0) { snprintf(status_msg, msg_len, "Erro: roms/%s nao encontrado", rom_names[game]); return -1; }

    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);

    if (size < 0xC0 || size > MAX_GBA_ROM_SIZE) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Erro: tamanho invalido (%d bytes)", (int)size);
        return -2;
    }

    if (gba_rom_buffer) { void* p = gba_rom_buffer; gba_rom_buffer = NULL; free(p); }
    gba_rom_buffer = (uint8_t*)memalign(64, MAX_GBA_ROM_SIZE);
    if (!gba_rom_buffer) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Erro: sem RAM livre (%d KB)", (int)(size / 1024));
        return -4;
    }

    memset(gba_rom_buffer, 0, MAX_GBA_ROM_SIZE);
    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);

    if (bytes_read != (int)size || gba_rom_buffer[0xB2] != 0x96) {
        void* p = gba_rom_buffer; gba_rom_buffer = NULL; free(p);
        snprintf(status_msg, msg_len, "Erro: arquivo GBA invalido (%s)", rom_names[game]);
        return -3;
    }

    gba_rom_loaded_size = (size_t)bytes_read;
    snprintf(status_msg, msg_len, "Carregando %s...", rom_names[game]);
    return 0;
}
