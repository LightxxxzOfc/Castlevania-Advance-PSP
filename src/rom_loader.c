#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>

uint8_t __attribute__((aligned(64))) gba_rom_buffer[MAX_GBA_ROM_SIZE];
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

    // Garante que a pasta saves exista tanto em ms0:/ quanto em ef0:/ (PSP Go)
    sceIoMkdir("saves", 0777);

    SceUID fd = sceIoOpen(rom_rel_paths[game], PSP_O_RDONLY, 0777);
    if (fd < 0) {
        snprintf(status_msg, msg_len, "Erro: Arquivo '%s' nao encontrado!", rom_rel_paths[game]);
        return -1;
    }

    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);

    if (size <= 0 || size > MAX_GBA_ROM_SIZE) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Erro: Tamanho de ROM invalido (%d bytes).", (int)size);
        return -2;
    }

    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);

    if (bytes_read != (int)size) {
        snprintf(status_msg, msg_len, "Erro de leitura na ROM (%d/%d bytes).", bytes_read, (int)size);
        return -3;
    }

    gba_rom_loaded_size = (size_t)bytes_read;
    snprintf(status_msg, msg_len, "OK! %s carregado (%d MB PT-BR).",
             exact_titles[game], (int)(gba_rom_loaded_size / (1024 * 1024)));
    return 0;
}
