#include "trophies.h"
#include "hal_video.h"
#include <pspkernel.h>
#include <psprtc.h>
#include <stdio.h>
#include <string.h>

#define TROPHY_FILE  "saves/trophies.bin"
#define TROPHY_MAGIC 0x31505254u

#define AOS_MODE      0x00010
#define AOS_TOTAL     0x13264
#define AOS_LEVEL     0x13279
#define AOS_BULLET    0x1331C
#define AOS_GUARD     0x13354
#define AOS_ENCHANT   0x1336E
#define AOS_ABILITY   0x13392
#define AOS_DEFEATED  0x133A0
#define AOS_ENEMY_TAB 0xE9644
#define AOS_ENEMIES   113
#define AOS_TEXT_TAB  0x506B38
#define AOS_ENTITIES  0x004E4
#define AOS_ENT_FIRST 0x1B
#define AOS_ENT_COUNT (0x48 - AOS_ENT_FIRST + 1)
#define AOS_SOUL_AREA (0x13392 - AOS_BULLET)
#define AOS_PENDING   16
#define AOS_WAIT      300

#define COTM_CARDS    0x25674
#define COTM_MAXHP    0x25632
#define COTM_LEVEL    0x25664
#define COTM_RELICS   0x2572F

#define HOD_RELICS    0x1883F

typedef struct { const char* title; const char* desc; } Def;

static const Def defs_cotm[] = {
    { "Primeira Carta",       "Obtenha uma carta DSS" },
    { "Colecionador DSS",     "Obtenha 5 cartas DSS" },
    { "Mestre das Acoes",     "Todas as cartas de acao" },
    { "Mestre dos Atributos", "Todas as cartas de atributo" },
    { "Baralho Completo",     "Obtenha as 20 cartas DSS" },
    { "Passos Ligeiros",      "Obtenha as Dash Boots" },
    { "Salto Duplo",          "Obtenha o Double" },
    { "Investida",            "Obtenha o Tackle" },
    { "Asas de Roc",          "Obtenha a Roc Wing" },
    { "A Ultima Chave",       "Obtenha a Last Key" },
    { "Cao de Guarda",        "Derrote Cerberus" },
    { "Ceifando o Ceifador",  "Derrote a Morte" },
    { "Fim da Lua",           "Derrote Dracula" },
};

static const Def defs_hod[] = {
    { "Deslizando",           "Obtenha a Lizard Tail" },
    { "Pena de Silfide",      "Obtenha a Sylph Feather" },
    { "Asa de Grifo",         "Obtenha a Griffin's Wing" },
    { "Olhar da Alma",        "Obtenha o Soul Orb" },
    { "Diario da Fada",       "Obtenha o Fairy Journal" },
    { "Tomo dos Monstros",    "Obtenha o Monster Tome" },
    { "Primeira Reliquia",    "Uma parte de Dracula" },
    { "Tres Fragmentos",      "3 partes de Dracula" },
    { "Restos de Vlad",       "As 6 partes de Dracula" },
    { "Arquivista Belmont",   "Obtenha as 12 reliquias" },
};

static const Def defs_aos[] = {
    { "Primeira Alma",        "Absorva uma alma" },
    { "Ceifador de Almas",    "Colete 25 almas" },
    { "Devorador de Almas",   "Colete 50 almas" },
    { "Poder Latente",        "Obtenha uma alma de poder" },
    { "Caveira Rangente",     "Derrote Creaking Skull" },
    { "Cauda Venenosa",       "Derrote Manticore" },
    { "Armadura Partida",     "Derrote Great Armor" },
    { "Queda do Gigante",     "Derrote Big Golem" },
    { "Cacador de Cabecas",   "Derrote Headhunter" },
    { "Alem da Morte",        "Derrote a Morte" },
    { "Somos Muitos",         "Derrote Legion" },
    { "Guardiao Caido",       "Derrote Balore" },
    { "Sangue Belmont",       "Derrote Julius" },
    { "Falso Senhor",         "Derrote Graham" },
    { "Destino Quebrado",     "Veja o final verdadeiro" },
};

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const Def* const all_defs[TROPHY_GAMES] = { defs_cotm, defs_hod, defs_aos };
static const int all_counts[TROPHY_GAMES] = { N(defs_cotm), N(defs_hod), N(defs_aos) };

static struct { uint32_t magic; TrophyStamp s[TROPHY_GAMES][TROPHY_MAX]; } store;

static int cur_game = -1;
static const uint8_t* ram = NULL;
static const uint8_t* aos_tab = NULL;
static uint8_t aos_red, aos_blue, aos_yellow;
static int stable = 0, primed = 0;
static uint8_t prev_cards[20];
static uint8_t prev_souls[AOS_SOUL_AREA];
static const uint8_t* aos_rom = NULL;
static size_t aos_rom_size = 0;
static uint8_t ent_id[AOS_ENT_COUNT];
static struct { uint8_t type, soul; uint16_t timer; } pend[AOS_PENDING];
static uint16_t dry[3][64];
static uint32_t rng_state;
static uint16_t boss_peak[4];
static uint16_t cotm_ent_hp[12];
static uint32_t cotm_ent_fn[12];

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

void trophies_load(void) {
    memset(&store, 0, sizeof(store));
    sceIoMkdir("saves", 0777);
    SceUID fd = sceIoOpen(TROPHY_FILE, PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        int n = sceIoRead(fd, &store, sizeof(store));
        sceIoClose(fd);
        if (n != (int)sizeof(store) || store.magic != TROPHY_MAGIC) memset(&store, 0, sizeof(store));
    }
    store.magic = TROPHY_MAGIC;
}

static void trophies_write(void) {
    SceUID fd = sceIoOpen(TROPHY_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, &store, sizeof(store)); sceIoClose(fd); }
}

int trophies_count(int g) { return (g >= 0 && g < TROPHY_GAMES) ? all_counts[g] : 0; }
const char* trophies_title(int g, int i) { return all_defs[g][i].title; }
const char* trophies_desc(int g, int i) { return all_defs[g][i].desc; }
const TrophyStamp* trophies_stamp(int g, int i) { return &store.s[g][i]; }

int trophies_unlocked_count(int g) {
    int c = 0;
    for (int i = 0; i < trophies_count(g); i++) c += store.s[g][i].unlocked ? 1 : 0;
    return c;
}

static void unlock(int i) {
    TrophyStamp* s = &store.s[cur_game][i];
    if (s->unlocked) return;
    struct { uint16_t f[6]; uint32_t us; } now;
    memset(&now, 0, sizeof(now));
    sceRtcGetCurrentClockLocalTime((void*)&now);
    s->year = now.f[0]; s->month = now.f[1]; s->day = now.f[2];
    s->hour = now.f[3]; s->minute = now.f[4]; s->second = now.f[5];
    s->unlocked = 1;
    trophies_write();
    hal_video_draw_achievement(all_defs[cur_game][i].title, all_defs[cur_game][i].desc);
}

static void aos_check_table(const uint8_t* rom, size_t size) {
    static const struct { int idx, hp; } chk[] = {
        { 0, 10 }, { 1, 18 }, { 8, 75 }, { 33, 240 }, { 54, 440 }, { 60, 650 },
        { 69, 1200 }, { 106, 700 }, { 107, 4444 }, { 112, 9999 }
    };
    aos_tab = NULL;
    if (!rom || size < AOS_ENEMY_TAB + AOS_ENEMIES * 36) return;
    const uint8_t* t = rom + AOS_ENEMY_TAB;
    for (int i = 0; i < N(chk); i++)
        if (rd16(t + chk[i].idx * 36 + 12) != chk[i].hp) return;
    aos_red = t[23]; aos_yellow = t[36 + 23]; aos_blue = t[8 * 36 + 23];
    if (aos_red == aos_yellow || aos_red == aos_blue || aos_blue == aos_yellow) return;
    aos_tab = t;
}

void trophies_session_start(int game, const uint8_t* wram, size_t wram_size,
                            const uint8_t* rom, size_t rom_size) {
    cur_game = game;
    ram = (wram && wram_size >= 0x40000) ? wram : NULL;
    stable = 0; primed = 0;
    memset(boss_peak, 0, sizeof(boss_peak)); memset(cotm_ent_fn, 0, sizeof(cotm_ent_fn));
    aos_rom = rom; aos_rom_size = rom_size;
    memset(ent_id, 0, sizeof(ent_id));
    memset(pend, 0, sizeof(pend));
    rng_state = sceKernelGetSystemTimeLow() | 1u;
    if (game == 2) aos_check_table(rom, rom_size);
}

static int in_play(void) {
    if (cur_game == 2) return ram[AOS_MODE] == 4;
    if (cur_game == 0) {
        int hp = rd16(ram + COTM_MAXHP), lv = ram[COTM_LEVEL];
        return hp > 0 && hp <= 9999 && lv >= 1 && lv <= 99;
    }
    return (rd16(ram + HOD_RELICS) & 0xF000) == 0;
}


static const char* const cotm_card_names[20] = {
    "Carta Salamander", "Carta Serpent", "Carta Mandragora", "Carta Golem", "Carta Cockatrice",
    "Carta Manticore",  "Carta Griffin", "Carta Thunderbird","Carta Unicorn","Carta Black Dog",
    "Carta Mercury",    "Carta Venus",   "Carta Jupiter",    "Carta Mars",   "Carta Diana",
    "Carta Apollo",     "Carta Neptune", "Carta Saturn",     "Carta Uranus", "Carta Pluto"
};


static int cotm_enemy_card_by_hp(uint16_t max_hp) {
    switch (max_hp) {
        case 40:  return 11;
        case 35:  return 1;
        case 20:  return 10;
        case 45:  return 2;
        case 85:  return 12;
        case 70:  return 0;
        case 120: return 13;
        case 160: return 3;
        case 190: return 14;
        case 210: return 4;
        case 260: return 5;
        case 310: return 15;
        case 340: return 6;
        case 380: return 16;
        case 420: return 7;
        case 480: return 17;
        case 520: return 8;
        case 620: return 18;
        case 750: return 9;
        case 900: return 19;
        default:  return -1;
    }
}

static void cotm_scan_card_drops(void) {
    const uint8_t* c = ram + COTM_CARDS;
    for (int i = 0; i < 12; i++) {
        const uint8_t* e = ram + 0x001EC + i * 0x58;
        uint32_t fn = (uint32_t)rd16(e) | ((uint32_t)rd16(e + 2) << 16);
        uint16_t hp = rd16(e + 0x1C);
        uint16_t mhp = rd16(e + 0x1E);
        if (fn && hp > 0 && hp < 0x8000 && mhp > 0 && mhp < 0x8000) {
            cotm_ent_fn[i] = fn;
            cotm_ent_hp[i] = mhp;
        } else if (cotm_ent_fn[i] && (hp == 0 || hp >= 0x8000)) {
            int cid = cotm_enemy_card_by_hp(cotm_ent_hp[i]);
            if (cid >= 0 && cid < 20 && !c[cid]) {
                hal_video_draw_gadget(cid >= 10 ? 1 : 3, 1, cotm_card_names[cid]);
            }
            cotm_ent_fn[i] = 0;
            cotm_ent_hp[i] = 0;
        } else {
            cotm_ent_fn[i] = 0;
            cotm_ent_hp[i] = 0;
        }
    }
}

static void cotm_bosses(void) {
    static const uint32_t slot[4] = { 0x001EC, 0x00294, 0x002EC, 0x00344 };
    for (int i = 0; i < 4; i++) {
        uint16_t hp = rd16(ram + slot[i] + 0x1C);
        if (hp > 0 && hp < 0x8000) {
            if (hp > boss_peak[i]) boss_peak[i] = hp;
        } else {
            if (boss_peak[i] == 600)  unlock(10);
            if (boss_peak[i] == 880)  unlock(11);
            if (boss_peak[i] == 3000) unlock(12);
            boss_peak[i] = 0;
        }
    }
}

static void cotm_frame(void) {
    const uint8_t* c = ram + COTM_CARDS;
    int attr = 0, act = 0, news = 0, last = -1;
    for (int i = 0; i < 20; i++) {
        if (c[i]) { if (i < 10) attr++; else act++; }
        if (primed && c[i] && !prev_cards[i]) { news++; last = i; }
    }
    if (news == 1) {
        if (last >= 10) hal_video_draw_gadget(1, 1, "Carta de Acao");
        else            hal_video_draw_gadget(3, 1, "Carta de Atributo");
    }
    memcpy(prev_cards, c, 20);

    if (attr + act >= 1)  unlock(0);
    if (attr + act >= 5)  unlock(1);
    if (act == 10)        unlock(2);
    if (attr == 10)       unlock(3);
    if (attr + act == 20) unlock(4);

    static const int relic[5] = { 0, 1, 2, 6, 7 };
    for (int i = 0; i < 5; i++) if (ram[COTM_RELICS + relic[i]]) unlock(5 + i);
    cotm_scan_card_drops();
    cotm_bosses();
}

static void hod_frame(void) {
    uint16_t r = rd16(ram + HOD_RELICS);
    for (int i = 0; i < 6; i++) if (r & (1 << i)) unlock(i);
    int vlad = 0;
    for (int i = 6; i < 12; i++) vlad += (r >> i) & 1;
    if (vlad >= 1) unlock(6);
    if (vlad >= 3) unlock(7);
    if (vlad == 6) unlock(8);
    if ((r & 0x0FFF) == 0x0FFF) unlock(9);
}

static const uint32_t soul_off[3] = { 0x1331C, 0x13354, 0x1336E };
static const uint8_t  soul_len[3] = { 28, 13, 18 };
static const uint8_t  soul_max[3] = { 55, 24, 35 };
static const uint16_t soul_text[3] = { 0xE3, 0x11B, 0x133 };

static int soul_count(const uint8_t* area, int type, int id) {
    int i = id - 1, sh = (i & 1) * 4;
    int o = soul_off[type] - AOS_BULLET + (i >> 1);
    return ((area[o] >> sh) & 15) + ((area[o + soul_len[type]] >> sh) & 15);
}

static int soul_name(int type, int id, char* out, int max) {
    static const char latin[] =
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
    uint32_t at = AOS_TEXT_TAB + 4u * (uint32_t)(soul_text[type] + id - 1);
    if (!aos_rom || at + 4 > aos_rom_size) return 0;
    uint32_t p = (uint32_t)aos_rom[at] | ((uint32_t)aos_rom[at + 1] << 8) |
                 ((uint32_t)aos_rom[at + 2] << 16) | ((uint32_t)aos_rom[at + 3] << 24);
    if (p < 0x08000000u || p - 0x08000000u + 2 >= aos_rom_size) return 0;
    size_t o = p - 0x08000000u + 2;
    int n = 0;
    while (o < aos_rom_size && n < max - 1 && aos_rom[o] != 0x0A) {
        uint8_t c = aos_rom[o++];
        if (c >= 0x20 && c < 0x7F) out[n++] = (char)c;
        else if (c >= 0xC0)        out[n++] = latin[c - 0xC0];
    }
    out[n] = 0;
    return n;
}

static void aos_gadget(int type, int id, int cnt, int got) {
    char name[16], text[24];
    if (cnt <= 0 && !got) {
        hal_video_draw_gadget(type, 0, "???");
        return;
    }
    int q = (cnt > 0) ? cnt : 1;
    if (soul_name(type, id, name, got ? 14 : 16))
        snprintf(text, sizeof(text), "%s %dx%s", name, q, got ? " +" : "");
    else
        snprintf(text, sizeof(text), "Alma %dx%s", q, got ? " +" : "");
    hal_video_draw_gadget(type, 1, text);
}

static int pity_soul(int type, int id) {
    static const uint8_t list[7][2] = {
        { 2, 0x01 },
        { 2, 0x02 },
        { 0, 0x2C },
        { 1, 0x02 },
        { 1, 0x14 },
        { 1, 0x12 },
        { 1, 0x13 },
    };
    for (int i = 0; i < 7; i++)
        if (list[i][0] == type && list[i][1] == id) return 1;
    return 0;
}

static void aos_grant(int type, int id) {
    uint8_t* w = (uint8_t*)ram;
    int i = id - 1, sh = (i & 1) * 4;
    uint8_t* b = w + soul_off[type] + (i >> 1);
    if (((*b >> sh) & 15) >= 9) return;
    *b = (uint8_t)(*b + (1 << sh));
    uint16_t total = (uint16_t)(rd16(w + AOS_TOTAL) + 1);
    w[AOS_TOTAL] = (uint8_t)total;
    w[AOS_TOTAL + 1] = (uint8_t)(total >> 8);
}

static void aos_dry_kill(int type, int id) {
    if (soul_count(ram + AOS_BULLET, type, id) >= 9) return;
    if (dry[type][id] < 0xFFFF) dry[type][id]++;
    int chance = (dry[type][id] / 20) * 3;
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    if (chance > 0 && (int)(rng_state % 100u) < chance) {
        dry[type][id] = 0;
        aos_grant(type, id);
        aos_gadget(type, id, soul_count(ram + AOS_BULLET, type, id), 1);
    }
}

static void aos_on_kill(int enemy) {
    const uint8_t* e = aos_tab + enemy * 36;
    int type = e[23], id = e[24];
    if (type > 2 || id < 1 || id > soul_max[type]) return;
    aos_gadget(type, id, soul_count(ram + AOS_BULLET, type, id), 0);
    if (!pity_soul(type, id)) return;
    for (int i = 0; i < AOS_PENDING; i++)
        if (!pend[i].timer) {
            pend[i].type = (uint8_t)type; pend[i].soul = (uint8_t)id;
            pend[i].timer = AOS_WAIT;
            break;
        }
}

static void aos_scan_kills(void) {
    for (int i = 0; i < AOS_ENT_COUNT; i++) {
        const uint8_t* p = ram + AOS_ENTITIES + (AOS_ENT_FIRST + i) * 0x84;
        uint32_t func = (uint32_t)rd16(p) | ((uint32_t)rd16(p + 2) << 16);
        int id = p[0x36];
        int hp = (int16_t)rd16(p + 0x34);
        if (ent_id[i]) {
            if (func && id == ent_id[i] - 1) {
                if (hp <= 0) { ent_id[i] = 0; aos_on_kill(id); }
                continue;
            }
            ent_id[i] = 0;
        }
        if (!func || id >= AOS_ENEMIES || hp <= 0) continue;
        const uint8_t* e = aos_tab + id * 36;
        uint32_t upd = (uint32_t)rd16(e + 4) | ((uint32_t)rd16(e + 6) << 16);
        if (func == upd) ent_id[i] = (uint8_t)(id + 1);
    }
}

static void aos_frame(void) {
    const uint8_t* souls = ram + AOS_BULLET;
    const uint8_t* def = ram + AOS_DEFEATED;

    if (primed) {
        int ch = 0, ct = 0, ci = 0;
        for (int t = 0; t < 3; t++)
            for (int id = 1; id <= soul_max[t]; id++)
                if (soul_count(souls, t, id) > soul_count(prev_souls, t, id)) { ch++; ct = t; ci = id; }
        if (ch == 1) {
            dry[ct][ci] = 0;
            for (int i = 0; i < AOS_PENDING; i++)
                if (pend[i].soul == ci && pend[i].type == ct) pend[i].timer = 0;
            aos_gadget(ct, ci, soul_count(souls, ct, ci), 1);
        }
        if (aos_tab) aos_scan_kills();
        for (int i = 0; i < AOS_PENDING; i++)
            if (pend[i].timer && --pend[i].timer == 0) aos_dry_kill(pend[i].type, pend[i].soul);
    } else {
        memset(ent_id, 0, sizeof(ent_id));
        memset(pend, 0, sizeof(pend));
    }
    memcpy(prev_souls, souls, sizeof(prev_souls));

    int total = rd16(ram + AOS_TOTAL);
    int any = 0;
    for (int i = 0; i < AOS_SOUL_AREA; i++) any |= souls[i];
    if (any)         unlock(0);
    if (total >= 25) unlock(1);
    if (total >= 50) unlock(2);
    if (ram[AOS_ABILITY] | ram[AOS_ABILITY + 1] | ram[AOS_ABILITY + 2]) unlock(3);

    if (aos_tab) {
        static const int boss[10] = { 33, 54, 60, 69, 106, 107, 108, 109, 110, 111 };
        for (int i = 0; i < 10; i++)
            if (def[boss[i] >> 3] & (1 << (boss[i] & 7))) unlock(4 + i);
    }
}

void trophies_frame(void) {
    if (!ram || cur_game < 0) return;

    if (cur_game == 2 && aos_tab && ram[AOS_MODE] == 6 &&
        (ram[AOS_DEFEATED + (111 >> 3)] & (1 << (111 & 7)))) unlock(14);

    if (!in_play()) { stable = 0; primed = 0; memset(boss_peak, 0, sizeof(boss_peak)); return; }
    if (stable < 90) { stable++; return; }

    if (cur_game == 0) cotm_frame();
    else if (cur_game == 1) hod_frame();
    else aos_frame();
    primed = 1;
}
