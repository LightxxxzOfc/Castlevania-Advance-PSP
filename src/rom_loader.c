#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>

uint8_t* gba_rom_buffer = NULL;
size_t gba_rom_loaded_size = 0;
static SceUID rom_mem_id = -1;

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
    if (gba_rom_buffer != NULL) return 0;
    // Reserva 16 MB na User Partition (Partição 2) sem inflar o tamanho do EBOOT.PBP
    rom_mem_id = sceKernelAllocPartitionMemory(2, "GBA_ROM_BUF", PSP_SMEM_Low, MAX_GBA_ROM_SIZE, NULL);
    if (rom_mem_id < 0) return -1;
    gba_rom_buffer = (uint8_t*)sceKernelGetBlockHeadAddr(rom_mem_id);
    return 0;
}

void rom_loader_shutdown(void) {
    if (rom_mem_id >= 0) {
        sceKernelFreePartitionMemory(rom_mem_id);
        rom_mem_id = -1;
        gba_rom_buffer = NULL;
    }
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
    if (!gba_rom_buffer && rom_loader_init() < 0) {
        snprintf(status_msg, msg_len, "Erro: Memoria RAM insuficiente (16 MB).");
        return -4;
    }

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

    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);

    if (bytes_read != (int)size) {
        snprintf(status_msg, msg_len, "Erro de leitura (%d/%d).", bytes_read, (int)size);
        return -3;
    }

    gba_rom_loaded_size = (size_t)bytes_read;
    snprintf(status_msg, msg_len, "OK! %s (%d MB PT-BR)",
             exact_titles[game], (int)(gba_rom_loaded_size / (1024 * 1024)));
    return 0;
}
