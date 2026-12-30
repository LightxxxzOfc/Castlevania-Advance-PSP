#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t* gba_rom_buffer = NULL;
size_t gba_rom_loaded_size = 0;

static const char* exact_titles[GAME_COUNT] = {
    "Castlevania: Circle of the Moon",
    "Castlevania: Harmony of Dissonance",
    "Castlevania: Aria of Sorrow"
};

static const char* rom_rel_paths[GAME_COUNT] = {
    "roms/cotm.gba",
    "roms/hod.gba",
    "roms/aos.gba"
};

static const char* save_rel_paths[GAME_COUNT] = {
    "saves/cotm.sav",
    "saves/hod.sav",
    "saves/aos.sav"
};

int rom_loader_init(void) {
    return 0;
}

void rom_loader_shutdown(void) {
    if (gba_rom_buffer) {
        free(gba_rom_buffer);
        gba_rom_buffer = NULL;
    }
    gba_rom_loaded_size = 0;
}

const char* rom_loader_get_title(GameIndex game) {
    if (game < 0 || game >= GAME_COUNT) return "Desconhecido";
    return exact_titles[game];
}

const char* rom_loader_get_save_path(GameIndex game) {
    if (game < 0 || game >= GAME_COUNT) return "saves/default.sav";
    return save_rel_paths[game];
}

int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len) {
    if (game < 0 || game >= GAME_COUNT) return -1;

    sceIoMkdir("saves", 0777);
    SceUID fd = sceIoOpen(rom_rel_paths[game], PSP_O_RDONLY, 0777);
    if (fd < 0) {
        snprintf(status_msg, msg_len, "Erro: '%s' nao encontrado!", rom_rel_paths[game]);
        return -1;
    }

    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);

    if (size <= 0 || size > MAX_GBA_ROM_SIZE) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Erro: Tamanho invalido (%d bytes).", (int)size);
        return -2;
    }

    if (gba_rom_buffer) {
        free(gba_rom_buffer);
        gba_rom_buffer = NULL;
    }

    gba_rom_buffer = (uint8_t*)malloc((size_t)size);
    if (!gba_rom_buffer) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Erro: Sem RAM livre (%d KB).", (int)(size / 1024));
        return -4;
    }

    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);

    if (bytes_read != (int)size) {
        free(gba_rom_buffer);
        gba_rom_buffer = NULL;
        snprintf(status_msg, msg_len, "Erro de leitura (%d/%d).", bytes_read, (int)size);
        return -3;
    }

    gba_rom_loaded_size = (size_t)bytes_read;
    snprintf(status_msg, msg_len, "Carregando %s...", exact_titles[game]);
    return 0;
}
