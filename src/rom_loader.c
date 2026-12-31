#include "rom_loader.h"
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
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

static SceUID rom_uid = -1;

int rom_loader_init(void) {
    sceIoMkdir("saves", 0777);
    return 0;
}

void rom_loader_shutdown(void) {
    gba_rom_buffer = NULL;
    gba_rom_loaded_size = 0;
    if (rom_uid >= 0) {
        sceKernelFreePartitionMemory(rom_uid);
        rom_uid = -1;
    }
}

unsigned rom_loader_free_kb(void) {
    return (unsigned)(sceKernelTotalFreeMemSize() / 1024);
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

    if (rom_uid < 0) {
        rom_uid = sceKernelAllocPartitionMemory(PSP_MEMORY_PARTITION_USER, "gba_rom", PSP_SMEM_High, MAX_GBA_ROM_SIZE, NULL);
    }
    gba_rom_buffer = (rom_uid >= 0) ? (uint8_t*)sceKernelGetBlockHeadAddr(rom_uid) : NULL;
    if (!gba_rom_buffer) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Sem RAM p/ ROM: livre %uKB", rom_loader_free_kb());
        return -4;
    }

    memset(gba_rom_buffer, 0, MAX_GBA_ROM_SIZE);
    int bytes_read = sceIoRead(fd, gba_rom_buffer, (SceSize)size);
    sceIoClose(fd);

    if (bytes_read != (int)size || gba_rom_buffer[0xB2] != 0x96) {
        gba_rom_buffer = NULL;
        snprintf(status_msg, msg_len, "Erro: arquivo GBA invalido (%s)", rom_names[game]);
        return -3;
    }

    gba_rom_loaded_size = (size_t)bytes_read;
    if (game == GAME_COTM && gba_rom_loaded_size >= 0x100000) {
        for (size_t off = 0xC0000; off + 28 <= gba_rom_loaded_size && off < 0x120000; off += 4) {
            uint16_t item1 = (uint16_t)(gba_rom_buffer[off + 20] | (gba_rom_buffer[off + 21] << 8));
            uint16_t rate1 = (uint16_t)(gba_rom_buffer[off + 22] | (gba_rom_buffer[off + 23] << 8));
            uint16_t item2 = (uint16_t)(gba_rom_buffer[off + 24] | (gba_rom_buffer[off + 25] << 8));
            uint16_t rate2 = (uint16_t)(gba_rom_buffer[off + 26] | (gba_rom_buffer[off + 27] << 8));
            if (item1 >= 0x37 && item1 <= 0x4A && (rate1 == 1 || rate1 == 2)) {
                gba_rom_buffer[off + 22] = 250; gba_rom_buffer[off + 23] = 0;
            }
            if (item2 >= 0x37 && item2 <= 0x4A && (rate2 == 1 || rate2 == 2)) {
                gba_rom_buffer[off + 26] = 250; gba_rom_buffer[off + 27] = 0;
            }
        }
    }

    snprintf(status_msg, msg_len, "Carregando %s...", rom_names[game]);
    return 0;
}
