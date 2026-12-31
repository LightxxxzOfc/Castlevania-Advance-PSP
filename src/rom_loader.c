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

int rom_loader_init(void) {
    sceIoMkdir("saves", 0777);
    return 0;
}

void rom_loader_shutdown(void) {
    if (gba_rom_buffer) {
        void* p = gba_rom_buffer;
        gba_rom_buffer = NULL;
        free(p);
    }
    gba_rom_loaded_size = 0;
}

unsigned rom_loader_free_kb(void) {
    void* b[160]; int n = 0;
    while (n < 160 && (b[n] = malloc(256 * 1024)) != NULL) n++;
    unsigned kb = (unsigned)n * 256;
    while (n > 0) free(b[--n]);
    return kb;
}

const char* rom_loader_get_title(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? exact_titles[game] : "Desconhecido";
}

const char* rom_loader_get_save_path(GameIndex game) {
    return (game >= 0 && game < GAME_COUNT) ? save_rel_paths[game] : "saves/default.sav";
}

int rom_loader_load(GameIndex game, char* status_msg, size_t msg_len) {
    if (game < 0 || game >= GAME_COUNT) return -1;

    rom_loader_shutdown();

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

    size_t alloc_sz = ((size_t)size + 63u) & ~63u;
    gba_rom_buffer = (uint8_t*)memalign(64, alloc_sz);
    if (!gba_rom_buffer) {
        sceIoClose(fd);
        snprintf(status_msg, msg_len, "Sem RAM p/ ROM (%uKB): livre %uKB", (unsigned)(alloc_sz / 1024), rom_loader_free_kb());
        return -4;
    }
    memset(gba_rom_buffer, 0, alloc_sz);

    int bytes_read = 0;
    while (bytes_read < (int)size) {
        int chunk = (int)size - bytes_read;
        if (chunk > 256 * 1024) chunk = 256 * 1024;
        int r = sceIoRead(fd, gba_rom_buffer + bytes_read, chunk);
        if (r <= 0) break;
        bytes_read += r;
    }
    sceIoClose(fd);

    if (bytes_read != (int)size) {
        rom_loader_shutdown();
        snprintf(status_msg, msg_len, "Erro leitura %s: %d/%d KB", rom_names[game], bytes_read / 1024, (int)size / 1024);
        return -3;
    }

    static const uint8_t logo[4] = { 0x24, 0xFF, 0xAE, 0x51 };
    if (gba_rom_buffer[0xB2] != 0x96 || memcmp(gba_rom_buffer + 4, logo, 4) != 0) {
        rom_loader_shutdown();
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
