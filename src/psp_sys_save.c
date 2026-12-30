#include "psp_sys_save.h"
#include <pspkernel.h>
#include <psputility.h>
#include <pspgu.h>
#include <pspdisplay.h>
#include <string.h>
#include <stdint.h>

typedef struct {
    uint32_t magic;
    int32_t  widescreen;
    uint32_t reserved[6];
} ConfigSaveData;

static PspUtilitySavedataListSaveNewData new_data_info;
static char key_seed[16] = "CASTLEADVPSP2027";

static void run_savedata_dialog(int mode, ConfigSaveData* cfg) {
    SceUtilitySavedataParam param;
    memset(&param, 0, sizeof(param));
    param.base.size = sizeof(param);
    param.base.language = PSP_SYSTEMPARAM_LANGUAGE_PORTUGUESE;
    param.base.buttonSwap = PSP_UTILITY_ACCEPT_CROSS;
    param.base.graphicsThread = 0x11;
    param.base.accessThread = 0x13;
    param.base.fontThread = 0x12;
    param.base.soundThread = 0x10;

    param.mode = mode;
    param.overwrite = 1;
    strcpy(param.gameName, "CASTLEADV");
    strcpy(param.saveName, "CFG0");
    strcpy(param.fileName, "CONFIG.BIN");

    param.dataBuf = cfg;
    param.dataBufSize = sizeof(ConfigSaveData);
    param.dataSize = sizeof(ConfigSaveData);

    if (mode == PSP_UTILITY_SAVEDATA_LISTSAVE || mode == PSP_UTILITY_SAVEDATA_AUTOSAVE) {
        memset(&new_data_info, 0, sizeof(new_data_info));
        strcpy(param.sfoParam.title, "Castlevania Advance Collection");
        strcpy(param.sfoParam.savedataTitle, "Configuracao Global de Tela");
        strcpy(param.sfoParam.detail, "Preferencia de proporcao (4:3 / 16:9) para os 3 jogos.");
        param.sfoParam.parentalLevel = 1;
        new_data_info.title = "Configuracao Global (4:3 / 16:9)";
        param.newData = &new_data_info;
        param.focus = PSP_UTILITY_SAVEDATA_FOCUS_LATEST;
    }

    memcpy(param.key, key_seed, sizeof(key_seed));

    if (sceUtilitySavedataInitStart(&param) < 0) return;

    while (1) {
        int st = sceUtilitySavedataGetStatus();
        if (st == PSP_UTILITY_DIALOG_VISIBLE) {
            sceUtilitySavedataUpdate(1);
        } else if (st == PSP_UTILITY_DIALOG_QUIT) {
            sceUtilitySavedataShutdownStart();
        } else if (st == PSP_UTILITY_DIALOG_NONE) {
            break;
        }
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }
}

int psp_sys_save_load_widescreen(void) {
    ConfigSaveData cfg;
    memset(&cfg, 0, sizeof(cfg));
    run_savedata_dialog(PSP_UTILITY_SAVEDATA_AUTOLOAD, &cfg);
    if (cfg.magic == 0x43415631) {
        return cfg.widescreen ? 1 : 0;
    }
    return 0;
}

void psp_sys_save_write_widescreen(int widescreen) {
    ConfigSaveData cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic = 0x43415631;
    cfg.widescreen = widescreen ? 1 : 0;
    run_savedata_dialog(PSP_UTILITY_SAVEDATA_LISTSAVE, &cfg);
}
