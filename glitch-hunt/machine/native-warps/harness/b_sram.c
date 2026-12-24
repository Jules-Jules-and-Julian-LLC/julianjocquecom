/* Harness B (native, -m32 -malign-double, ASan+UBSan): the REAL z_sram_NES.c, z_common_data.c and z_inventory.c
 * driven by call sequences copied from their real callers.  Everything defined in THIS file is harness glue
 * (flash chip, clock, the few z_play.c helpers the save code calls) and is labelled as such.
 *
 * Player-level operations and the game code they stand for:
 *   opFileSelectInit   FileSelect_Init -> func_801457CC()                     (z_sram_NES.c:1386)
 *   opNewFile          name entry -> Sram_InitSave() + flash write             (z_file_nameset_NES.c:518)
 *   opLoad             FileSelect_LoadGame()                                   (z_file_choose_NES.c:2156-2198)
 *   opFirstCycleSave   Sram_SaveSpecialEnterClockTown()                        (z_demo.c:360)
 *   opSongOfTime       MSGMODE_NEW_CYCLE_0                                     (z_message.c:6011-6030)
 *   opOwlSave          ObjWarpstone "yes" + MSGMODE_OWL_SAVE_0/1               (z_obj_warpstone.c:147, z_message.c:6046-6058)
 *   opMoonCrash        CS_MISC_RESET_SAVE_FROM_MOON_CRASH                      (z_demo.c:370)
 *   opPowerCycle       console reset: SaveContext_Init() (z_common_data.c:11), flash kept
 */
#include "global.h"
#include "sys_flashrom.h"
#include "z64horse.h"
#include "overlays/gamestates/ovl_file_choose/z_file_select.h"

int printf(const char*, ...);
void* calloc(unsigned, unsigned);
void* memset(void*, int, unsigned);
void* memcpy(void*, const void*, unsigned);
int memcmp(const void*, const void*, unsigned);
char* getenv(const char*);
int atoi(const char*);

extern s32 gFlashSaveStartPages[], gFlashSaveNumPages[], gFlashSpecialSaveNumPages[], gFlashOwlSaveStartPages[], gFlashOwlSaveNumPages[];
extern u8 gAmmoItems[];
void Sram_SetFlashPagesOwlSave(SramContext* sramCtx, s32 curPage, s32 numPages);
void Sram_StartWriteToFlashOwlSave(SramContext* sramCtx);
void Sram_UpdateWriteToFlashOwlSave(SramContext* sramCtx);
void SaveContext_Init(void);

/* ------------------------------------------------------------------ glue: flash chip (1 Mbit, 128-byte pages) */
#define NW_PAGES 0x400
static u8 nwFlash[NW_PAGES * 128];
static long nwWriteBudget = -1; /* pages that may still be written before "power is lost"; -1 = unlimited */
static unsigned nwWrites, nwReads, nwBadPage;
static void nwWrite(void* addr, u32 page, u32 count) {
    u32 i;
    nwWrites++;
    for (i = 0; i < count; i++) {
        if (page + i >= NW_PAGES) { nwBadPage++; continue; }
        if (nwWriteBudget == 0) return;
        if (nwWriteBudget > 0) nwWriteBudget--;
        memcpy(&nwFlash[(page + i) * 128], (u8*)addr + i * 128, 128);
    }
}
s32 SysFlashrom_Read(void* addr, u32 page, u32 count) {
    nwReads++;
    if (page + count > NW_PAGES) { nwBadPage++; return -1; }
    memcpy(addr, &nwFlash[page * 128], count * 128);
    return 0;
}
void SysFlashrom_WriteSync(void* addr, u32 page, u32 count) { nwWrite(addr, page, count); }
void SysFlashrom_WriteAsync(void* addr, u32 page, u32 count) { nwWrite(addr, page, count); }
s32 SysFlashrom_IsBusy(void) { return 1; }      /* "task finished" */
s32 SysFlashrom_AwaitResult(void) { return 0; }
/* ------------------------------------------------------------------ glue: libultra / engine bits */
static OSTime nwClock;
OSTime osGetTime(void) { return nwClock += 0x10000000ULL; } /* big steps so the fixed 2 s "done" wait elapses */
void* Lib_MemCpy(void* d, void* s, size_t n) { return memcpy(d, s, n); }
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
static u32 nwSeed = 1;
static u32 nwRand(void) { nwSeed = nwSeed * 1664525u + 1013904223u; return nwSeed >> 8; }
s16 Rand_S16Offset(s16 base, s16 range) { return base + (s16)(nwRand() % (u32)range); }
/* the real arena belongs to the game state and dies with it: one buffer per state, contents left as they are */
static u8 nwArena[2][SAVE_BUFFER_SIZE] __attribute__((aligned(16)));
static void* nwFsTha;
void* THA_AllocTailAlign16(TwoHeadArena* tha, size_t size) { return nwArena[(void*)tha == nwFsTha ? 0 : 1]; }
/* z_play.c:1832 and :1870, restated (z_play.c itself needs the whole engine) */
s16 Play_GetOriginalSceneId(s16 sceneId) {
    if (sceneId == SCENE_INISIE_R) return SCENE_INISIE_N;
    if (sceneId == SCENE_20SICHITAI2) return SCENE_20SICHITAI;
    if (sceneId == SCENE_10YUKIYAMANOMURA2) return SCENE_10YUKIYAMANOMURA;
    if (sceneId == SCENE_11GORONNOSATO2) return SCENE_11GORONNOSATO;
    if (sceneId == SCENE_17SETUGEN2) return SCENE_17SETUGEN;
    if (sceneId == SCENE_F41) return SCENE_F40;
    return sceneId;
}
void Play_SaveCycleSceneFlags(PlayState* this) {
    CycleSceneFlags* c = &gSaveContext.cycleSceneFlags[Play_GetOriginalSceneId(this->sceneId)];
    c->chest = this->actorCtx.sceneFlags.chest;
    c->switch0 = this->actorCtx.sceneFlags.switches[0];
    c->switch1 = this->actorCtx.sceneFlags.switches[1];
    if (this->sceneId == SCENE_INISIE_R) c = &gSaveContext.cycleSceneFlags[this->sceneId];
    c->collectible = this->actorCtx.sceneFlags.collectible[0];
    c->clearedRoom = this->actorCtx.sceneFlags.clearedRoom;
}
/* z_parameter.c:3128, restated (z_parameter.c needs extracted assets) */
void Inventory_DeleteItem(s16 item, s16 slot) {
    s16 btn;
    gSaveContext.save.saveInfo.inventory.items[slot] = ITEM_NONE;
    for (btn = EQUIP_SLOT_C_LEFT; btn <= EQUIP_SLOT_C_RIGHT; btn++) {
        if (GET_CUR_FORM_BTN_ITEM(btn) == item) {
            SET_CUR_FORM_BTN_ITEM(btn, ITEM_NONE);
            SET_CUR_FORM_BTN_SLOT(btn, SLOT_NONE);
        }
    }
}
static unsigned nwStubHits;
void nw_stub_hit(const char* n) { nwStubHits++; }

#define CHECK_NEWF(newf) ((newf)[0] != 'Z' || (newf)[1] != 'E' || (newf)[2] != 'L' || (newf)[3] != 'D' || (newf)[4] != 'A' || (newf)[5] != '3') /* same test as z_sram_NES.c:12 */
/* ------------------------------------------------------------------ harness state */
static PlayState* play;
static FileSelectState* fs;
static unsigned nFail, nCases;
#define CHECK(c, ...) do { if (!(c)) { if (nFail++ < 40) { printf("ORACLE-FAIL: " __VA_ARGS__); printf("\n"); } } } while (0)

static void opPowerCycle(void) { SaveContext_Init(); gSaveContext.flashSaveAvailable = 1; nwWriteBudget = -1; }
static void opFileSelectInit(void) {
    memset(fs, 0, sizeof(*fs));
    Sram_Alloc(&fs->state, &fs->sramCtx);
    func_801457CC(&fs->state, &fs->sramCtx);
}
static void opNewFile(int slot) {
    int i;
    fs->buttonIndex = slot;
    for (i = 0; i < 8; i++) fs->fileNames[slot][i] = 0x0A + i;
    Sram_InitSave(fs, &fs->sramCtx);
    Sram_SetFlashPagesDefault(&fs->sramCtx, gFlashSaveStartPages[fs->buttonIndex * 2], gFlashSpecialSaveNumPages[fs->buttonIndex * 2]);
    Sram_StartWriteToFlashDefault(&fs->sramCtx);
}
/* the real FileSelect_LoadGame, cut out of z_file_choose_NES.c at build time */
extern void Play_Init(GameState* thisx);
#include "load_game.inc"
static void opLoad(int slot) {
    fs->buttonIndex = slot;
    FileSelect_LoadGame(&fs->state);
    memset(play, 0, sizeof(*play));
    Sram_Alloc(&play->state, &play->sramCtx);
}
/* after an owl save (and from the game-over / pause save paths) the game goes to TitleSetup_Init WITHOUT SaveContext_Init:
 * z_opening.c:15-33 and :50-66, transcribed (six assignments), Sram_InitNewSave is the real one */
static void opBackToTitle(void) {
    gSaveContext.respawnFlag = 0;
    gSaveContext.respawn[RESPAWN_MODE_GORON].entrance = gSaveContext.respawn[RESPAWN_MODE_ZORA].entrance = 0xFF;
    gSaveContext.respawn[RESPAWN_MODE_DEKU].entrance = gSaveContext.respawn[RESPAWN_MODE_HUMAN].entrance = 0xFF;
    CLEAR_EVENTINF(EVENTINF_17);
    gSaveContext.gameMode = GAMEMODE_TITLE_SCREEN;
    Sram_InitNewSave();
    gSaveContext.save.entrance = ENTRANCE(CUTSCENE, 0);
    gSaveContext.nextCutsceneIndex = gSaveContext.save.cutsceneIndex = 0xFFFA;
    gSaveContext.sceneLayer = 0; gSaveContext.save.time = CLOCK_TIME(8, 0); gSaveContext.save.day = 1; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
}
static void opFirstCycleSave(void) { Sram_SaveSpecialEnterClockTown(play); }
static void opSongOfTime(void) { /* z_message.c:6011-6030 */
    s32 sp44 = gSaveContext.save.cutsceneIndex;
    u16 sp3E = CURRENT_TIME;
    s32 sp40 = gSaveContext.save.day;
    Sram_SaveEndOfCycle(play);
    gSaveContext.timerStates[TIMER_ID_MOON_CRASH] = TIMER_STATE_OFF;
    func_8014546C(&play->sramCtx);
    gSaveContext.save.day = sp40;
    gSaveContext.save.time = sp3E;
    gSaveContext.save.cutsceneIndex = sp44;
    if (gSaveContext.fileNum != 0xFF) {
        Sram_SetFlashPagesDefault(&play->sramCtx, gFlashSaveStartPages[gSaveContext.fileNum * 2], gFlashSpecialSaveNumPages[gSaveContext.fileNum * 2]);
        Sram_StartWriteToFlashDefault(&play->sramCtx);
    }
}
static void opOwlSave(int owlId) { /* z_obj_warpstone.c:147 then z_message.c:6046-6058 and the status loop */
    int i;
    gSaveContext.save.owlWarpId = owlId;
    gSaveContext.save.isOwlSave = true;
    Play_SaveCycleSceneFlags(play);
    func_8014546C(&play->sramCtx);
    if (gSaveContext.fileNum != 0xFF) {
        Sram_SetFlashPagesOwlSave(&play->sramCtx, gFlashOwlSaveStartPages[gSaveContext.fileNum * 2], gFlashOwlSaveNumPages[gSaveContext.fileNum * 2]);
        Sram_StartWriteToFlashOwlSave(&play->sramCtx);
        for (i = 0; i < 8 && play->sramCtx.status != 0; i++) Sram_UpdateWriteToFlashOwlSave(&play->sramCtx);
    }
}
static void opMoonCrash(void) { Sram_ResetSaveFromMoonCrash(&play->sramCtx); }

/* ------------------------------------------------------------------ legal-state generator (only values the game itself can store) */
static const u8 bottleItems[] = { ITEM_BOTTLE, ITEM_POTION_RED, ITEM_POTION_GREEN, ITEM_POTION_BLUE, ITEM_FAIRY, ITEM_DEKU_PRINCESS,
    ITEM_MILK_BOTTLE, ITEM_MILK_HALF, ITEM_FISH, ITEM_BUG, ITEM_BLUE_FIRE, ITEM_POE, ITEM_BIG_POE, ITEM_SPRING_WATER, ITEM_HOT_SPRING_WATER,
    ITEM_ZORA_EGG, ITEM_GOLD_DUST, ITEM_MUSHROOM, ITEM_SEAHORSE, ITEM_CHATEAU, ITEM_HYLIAN_LOACH, ITEM_NONE };
static void playRandomly(void) {
    int i;
    SaveInfo* si = &gSaveContext.save.saveInfo;
    static const u8 slotItem[] = { ITEM_OCARINA_OF_TIME, ITEM_BOW, ITEM_ARROW_FIRE, ITEM_ARROW_ICE, ITEM_ARROW_LIGHT, ITEM_MOONS_TEAR, ITEM_BOMB,
        ITEM_BOMBCHU, ITEM_DEKU_STICK, ITEM_DEKU_NUT, ITEM_MAGIC_BEANS, ITEM_ROOM_KEY, ITEM_POWDER_KEG, ITEM_PICTOGRAPH_BOX, ITEM_LENS_OF_TRUTH,
        ITEM_HOOKSHOT, ITEM_SWORD_GREAT_FAIRY, ITEM_LETTER_TO_KAFEI };
    for (i = 0; i < 18; i++) si->inventory.items[i] = (nwRand() & 1) ? slotItem[i] : ITEM_NONE;
    if (nwRand() & 1) si->inventory.items[SLOT_TRADE_DEED] = ITEM_MOONS_TEAR + nwRand() % 5;
    if (nwRand() & 1) si->inventory.items[SLOT_TRADE_KEY_MAMA] = (nwRand() & 1) ? ITEM_ROOM_KEY : ITEM_LETTER_MAMA;
    if (nwRand() & 1) si->inventory.items[SLOT_TRADE_COUPLE] = (nwRand() & 1) ? ITEM_LETTER_TO_KAFEI : ITEM_PENDANT_OF_MEMORIES;
    for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) si->inventory.items[i] = bottleItems[nwRand() % sizeof(bottleItems)];
    for (i = 0; i < 24; i++) si->inventory.ammo[i] = (gAmmoItems[i] != ITEM_NONE && si->inventory.items[i] != ITEM_NONE) ? nwRand() % 51 : 0;
    for (i = 0; i < 24; i++) si->inventory.items[24 + i] = (nwRand() & 1) ? ITEM_MASK_DEKU + 0 : ITEM_NONE; /* presence only matters here */
    si->playerData.rupees = nwRand() % 501;
    si->playerData.health = 1 + nwRand() % 0x140;
    for (i = 0; i < 100; i++) si->weekEventReg[i] = nwRand();
    for (i = 0; i < 8; i++) gSaveContext.eventInf[i] = nwRand();
    for (i = 0; i < SCENE_MAX; i++) {
        gSaveContext.cycleSceneFlags[i].chest = nwRand() * 257; gSaveContext.cycleSceneFlags[i].switch0 = nwRand() * 257;
        gSaveContext.cycleSceneFlags[i].switch1 = nwRand() * 257; gSaveContext.cycleSceneFlags[i].collectible = nwRand() * 257;
        gSaveContext.cycleSceneFlags[i].clearedRoom = nwRand();
        si->permanentSceneFlags[i].unk_14 = nwRand(); si->permanentSceneFlags[i].rooms = nwRand();
    }
    for (i = 0; i < 8; i++) { si->inventory.dungeonItems[i] = nwRand() & 7; si->inventory.dungeonKeys[i] = nwRand() % 9; si->inventory.strayFairies[i] = nwRand() % 16; }
    si->skullTokenCount = nwRand() * 31;
    gSaveContext.save.day = nwRand() % 5;
    gSaveContext.save.time = nwRand();
    gSaveContext.save.cutsceneIndex = (nwRand() & 3) ? 0 : 0xFFF0 + (nwRand() & 0xF);
    gSaveContext.save.playerForm = nwRand() % 5;
    gSaveContext.save.equippedMask = nwRand() % 25;
    if (!(nwRand() & 3)) { SET_STOLEN_ITEM_1((nwRand() & 1) ? ITEM_BOTTLE : ITEM_SWORD_GREAT_FAIRY); }
    if (!(nwRand() & 7)) { SET_STOLEN_ITEM_2((nwRand() & 1) ? ITEM_BOTTLE : ITEM_SWORD_GILDED); }
    SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, nwRand() % 4);
    gSaveContext.rupeeAccumulator = (nwRand() & 3) ? 0 : (s16)(nwRand() % 400) - 100;
    gSaveContext.jinxTimer = (nwRand() & 3) ? 0 : nwRand() % 1200;
    gSaveContext.powderKegTimer = nwRand() % 200;
    play->sceneId = nwRand() % SCENE_MAX;
    play->actorCtx.sceneFlags.chest = nwRand() * 257; play->actorCtx.sceneFlags.switches[0] = nwRand() * 257;
    play->actorCtx.sceneFlags.switches[1] = nwRand() * 257; play->actorCtx.sceneFlags.collectible[0] = nwRand() * 257;
}

static u16 flashSum(int page, int n) { return Sram_CalcChecksum(&nwFlash[page * 128], n); }

/* ------------------------------------------------------------------ experiments */
static void expRoundTripFuzz(int n) {
    int it, i;
    static SaveContext before;
    unsigned sotChanged[sizeof(Save)]; unsigned owlTailDiff = 0, owlSaveDiff = 0;
    static unsigned char changedAny[sizeof(Save)];
    for (it = 0; it < n; it++) {
        int slot = nwRand() & 1, owl = nwRand() % 10, steps = 1 + nwRand() % 6;
        nCases++;
        memset(nwFlash, 0, sizeof(nwFlash));
        opPowerCycle(); opFileSelectInit(); opNewFile(slot); opFileSelectInit(); opLoad(slot);
        CHECK(gSaveContext.save.entrance == ENTRANCE(CUTSCENE, 0), "new file entrance %x", gSaveContext.save.entrance);
        opFirstCycleSave();
        while (steps--) {
            playRandomly();
            switch (nwRand() % 5) {
                case 0: case 1: { /* song of time, then reset and reload: what was saved must be what loads */
                    static Save saved; int cnt = gSaveContext.save.saveInfo.playerData.threeDayResetCount;
                    memcpy(&before, &gSaveContext, sizeof(before));
                    opSongOfTime();
                    CHECK(gSaveContext.save.saveInfo.playerData.threeDayResetCount == (cnt >= 999 ? 999 : cnt + 1), "reset count %d -> %d", cnt, gSaveContext.save.saveInfo.playerData.threeDayResetCount);
                    CHECK(gSaveContext.save.saveInfo.playerData.rupees == 0, "rupees survive song of time");
                    for (i = 0; i < 24; i++) if (gAmmoItems[i] != ITEM_NONE && i != SLOT_PICTOGRAPH_BOX)
                        CHECK(gSaveContext.save.saveInfo.inventory.ammo[i] == 0, "ammo slot %d = %d survives song of time (item %d)", i, gSaveContext.save.saveInfo.inventory.ammo[i], gSaveContext.save.saveInfo.inventory.items[i]);
                    for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) CHECK(gSaveContext.save.saveInfo.inventory.items[i] == ITEM_BOTTLE || gSaveContext.save.saveInfo.inventory.items[i] == ITEM_NONE, "bottle slot %d keeps item %d", i, gSaveContext.save.saveInfo.inventory.items[i]);
                    for (i = 0; i < 8; i++) CHECK(gSaveContext.save.saveInfo.inventory.dungeonKeys[i] == 0 && gSaveContext.save.saveInfo.inventory.strayFairies[i] == 0 && !(gSaveContext.save.saveInfo.inventory.dungeonItems[i] & 1), "dungeon %d items survive", i);
                    CHECK(gSaveContext.rupeeAccumulator == 0 && gSaveContext.jinxTimer == 0, "accumulator/jinx survive");
                    for (i = 0; i < (int)sizeof(Save); i++) if (((u8*)&before)[i] != ((u8*)&gSaveContext)[i]) changedAny[i] = 1;
                    memcpy(&saved, &nwFlash[gFlashSaveStartPages[slot * 2] * 128], sizeof(Save));
                    CHECK(memcmp(&nwFlash[gFlashSaveStartPages[slot * 2] * 128], &nwFlash[gFlashSaveStartPages[slot * 2 + 1] * 128], sizeof(Save)) == 0, "main != backup after song of time");
                    opPowerCycle(); opFileSelectInit();
                    CHECK(!fs->isOwlSave[slot + 2], "phantom owl save after song of time");
                    opLoad(slot);
                    saved.entrance = gSaveContext.save.entrance; saved.playerForm = gSaveContext.save.playerForm; saved.time = gSaveContext.save.time; saved.day = gSaveContext.save.day;
                    saved.saveInfo.playerData.magicLevel = 0; saved.saveInfo.playerData.tatlTimer = 0;
                    if (memcmp(&saved, &gSaveContext.save, sizeof(Save))) { for (i = 0; i < (int)sizeof(Save); i++) if (((u8*)&saved)[i] != ((u8*)&gSaveContext.save)[i]) break; CHECK(0, "song-of-time save differs after reload at Save+0x%x", i); }
                    break;
                }
                case 2: case 3: { /* owl save, reset, reload: compare with the moment of saving */
                    memcpy(&before, &gSaveContext, sizeof(before));
                    opOwlSave(owl);
                    opPowerCycle(); opFileSelectInit();
                    CHECK(fs->isOwlSave[slot + 2], "owl save not offered");
                    opLoad(slot);
                    before.save.isOwlSave = gSaveContext.save.isOwlSave; before.save.owlWarpId = owl;
                    before.save.entrance = gSaveContext.save.entrance; before.save.saveInfo.checksum = gSaveContext.save.saveInfo.checksum;
                    before.save.saveInfo.playerData.magicLevel = 0; before.save.saveInfo.playerData.tatlTimer = 0;
                    memcpy(before.save.saveInfo.permanentSceneFlags, gSaveContext.save.saveInfo.permanentSceneFlags, sizeof(before.save.saveInfo.permanentSceneFlags));
                    for (i = 0; i < (int)sizeof(Save); i++) if (((u8*)&before)[i] != ((u8*)&gSaveContext)[i]) { owlSaveDiff++; CHECK(0, "owl save+load differs from never-saved at Save+0x%x", i); break; }
                    for (i = sizeof(Save); i < (int)offsetof(SaveContext, fileNum); i++) if (((u8*)&before)[i] != ((u8*)&gSaveContext)[i]) { owlTailDiff++; break; }
                    /* the owl save must be gone after it was loaded */
                    opPowerCycle(); opFileSelectInit();
                    CHECK(!fs->isOwlSave[slot + 2], "owl save still offered after it was loaded");
                    opLoad(slot);
                    break;
                }
                case 4: /* moon crash: back to the last song-of-time save */
                    opMoonCrash();
                    CHECK(!CHECK_NEWF(gSaveContext.save.saveInfo.playerData.newf), "moon crash reload left no valid file in memory");
                    break;
            }
        }
    }
    { int c = 0; for (i = 0; i < (int)sizeof(Save); i++) c += changedAny[i]; printf("B1 fuzz: cases=%u songOfTime changed %d of %d Save bytes at least once; owl reload: Save diffs=%u, tail(0x100C..0x3CA0) diffs=%u\n", nCases, c, (int)sizeof(Save), owlSaveDiff, owlTailDiff); }
}

/* B2: fields outside `Save` that a NON-owl load does not reset: do they come from the other file's owl save? */
static void expCrossFileLeak(void) {
    int r;
    memset(nwFlash, 0, sizeof(nwFlash));
    opPowerCycle(); opFileSelectInit(); opNewFile(0); opNewFile(1);
    opPowerCycle(); opFileSelectInit(); opLoad(0); opFirstCycleSave(); playRandomly(); gSaveContext.rupeeAccumulator = 0; gSaveContext.jinxTimer = 0; opSongOfTime();
    for (r = 0; r < 3; r++) {
        opPowerCycle(); opFileSelectInit(); opLoad(1); if (r == 0) opFirstCycleSave();
        playRandomly();
        /* File 2: something still pending when the owl save is confirmed */
        gSaveContext.rupeeAccumulator = 150 + r; gSaveContext.jinxTimer = 1000 + r; gSaveContext.unk_1014 = 1;
        gSaveContext.bottleTimerStates[2] = BOTTLE_TIMER_STATE_COUNTING; gSaveContext.pictoPhotoI5[5] = 0xAB;
        opOwlSave(4);
        /* console reset, file select, load FILE 1 (ordinary song-of-time save) */
        opPowerCycle(); opFileSelectInit();
        { int before = gSaveContext.rupeeAccumulator; opLoad(0);
          printf("B2 round %d: file 2 owl-saved with rupeeAccumulator=%d jinxTimer=%d; after reset + load FILE 1 (non-owl): rupeeAccumulator=%d jinxTimer=%d unk_1014=%d bottleTimerStates[2]=%d pictoPhotoI5[5]=%02X eventInf0=%02X (at file select: %d)\n",
               r, 150 + r, 1000 + r, gSaveContext.rupeeAccumulator, gSaveContext.jinxTimer, gSaveContext.unk_1014, gSaveContext.bottleTimerStates[2], gSaveContext.pictoPhotoI5[5], gSaveContext.eventInf[0], before); }
        /* and it repeats: file 2's owl save is only erased when FILE 2 is loaded */
        opPowerCycle(); opFileSelectInit(); opLoad(0);
        printf("B2 round %d: second reset + load FILE 1: rupeeAccumulator=%d (file 2 owl save still offered: %d)\n", r, gSaveContext.rupeeAccumulator, fs->isOwlSave[3]);
    }
    /* control: with file 2's owl save consumed, nothing leaks */
    opPowerCycle(); opFileSelectInit(); opLoad(1); opPowerCycle(); opFileSelectInit(); opLoad(0);
    printf("B2 control (file 2 owl save consumed): load FILE 1: rupeeAccumulator=%d jinxTimer=%d\n", gSaveContext.rupeeAccumulator, gSaveContext.jinxTimer);
    /* same question for file 1's own owl save vs file 2 loading */
    opPowerCycle(); opFileSelectInit(); opLoad(0); gSaveContext.rupeeAccumulator = 77; opOwlSave(4);
    opPowerCycle(); opFileSelectInit(); opLoad(1);
    printf("B2 reverse (file 1 owl-saved with 77 pending, load FILE 2 non-owl): rupeeAccumulator=%d\n", gSaveContext.rupeeAccumulator);
}

/* B3: power lost at every flash-page boundary of each save operation; what does the next boot offer? */
static void expPowerCut(void) {
    int op, budget, total;
    static u8 base[sizeof(nwFlash)];
    for (op = 0; op < 3; op++) {
        int resurrect = 0, lostBoth = 0, oldKept = 0, newKept = 0;
        memset(nwFlash, 0, sizeof(nwFlash));
        opPowerCycle(); opFileSelectInit(); opNewFile(0); opPowerCycle(); opFileSelectInit(); opLoad(0); opFirstCycleSave();
        playRandomly(); gSaveContext.save.saveInfo.playerData.rupees = 111; opSongOfTime(); /* rupees are zeroed by the reset; marker below */
        gSaveContext.save.saveInfo.playerData.healthCapacity = 0x40;
        if (op == 2) { opOwlSave(4); opPowerCycle(); opFileSelectInit(); }
        memcpy(base, nwFlash, sizeof(base));
        total = (op == 0) ? 0x80 : (op == 1) ? 0x100 : 0x100;
        for (budget = 0; budget <= total; budget += 1) {
            memcpy(nwFlash, base, sizeof(base));
            if (op == 2) { opPowerCycle(); opFileSelectInit(); nwWriteBudget = budget; opLoad(0); }   /* loading an owl save erases it: 2 x 0x80 pages */
            else {
                opPowerCycle(); opFileSelectInit(); opLoad(0); gSaveContext.save.saveInfo.playerData.healthCapacity = 0x50;
                nwWriteBudget = budget;
                if (op == 0) opSongOfTime(); else opOwlSave(4);
            }
            opPowerCycle(); opFileSelectInit();
            if (op == 2) { if (fs->isOwlSave[2]) resurrect++; else newKept++; }
            else if (op == 1) { if (fs->isOwlSave[2]) newKept++; else oldKept++; }
            else { if (CHECK_NEWF(fs->newf[0])) lostBoth++; else if (fs->healthCapacity[0] == 0x50) newKept++; else oldKept++; }
        }
        printf("B3 power cut during %s, cut after k pages for k=0..%d: new state kept=%d old state kept=%d owl save comes back=%d file lost=%d\n",
               op == 0 ? "song-of-time save" : op == 1 ? "owl save" : "LOADING an owl save (erase)", total, newKept, oldKept, resurrect, lostBoth);
    }
}

/* B4: the checksum is a 16-bit byte sum: damage that keeps the sum is accepted at file select */
static void expChecksum(int n) {
    int i, accepted = 0, tried = 0;
    static u8 base[sizeof(nwFlash)];
    memset(nwFlash, 0, sizeof(nwFlash));
    opPowerCycle(); opFileSelectInit(); opNewFile(0); opPowerCycle(); opFileSelectInit(); opLoad(0); opFirstCycleSave(); playRandomly(); opSongOfTime();
    memcpy(base, nwFlash, sizeof(base));
    for (i = 0; i < n; i++) {
        int a = nwRand() % sizeof(Save), b = nwRand() % sizeof(Save), k;
        memcpy(nwFlash, base, sizeof(base));
        if (a == b || nwFlash[a] == 0xFF || nwFlash[b] == 0 || (a >= 0x2C && a < 0x32) || (b >= 0x2C && b < 0x32)) continue;
        tried++;
        for (k = 0; k < 2; k++) { nwFlash[k * 0x2000 + a]++; nwFlash[k * 0x2000 + b]--; } /* same damage in main and backup */
        opPowerCycle(); opFileSelectInit();
        if (!CHECK_NEWF(fs->newf[0])) { opLoad(0); if (((u8*)&gSaveContext.save)[a] == (u8)(base[a] + 1) || a < 0x24) accepted++; }
    }
    printf("B4 checksum: %d sum-preserving two-byte damages tried (same in main+backup), %d accepted as a valid file\n", tried, accepted);
    /* single-copy damage: is it repaired from the other copy? */
    { int repaired = 0; tried = 0;
      for (i = 0; i < n / 4; i++) { int a = 0x24 + nwRand() % (sizeof(Save) - 0x24); memcpy(nwFlash, base, sizeof(base)); nwFlash[a] ^= 0x10; tried++; opPowerCycle(); opFileSelectInit(); if (memcmp(nwFlash, base, sizeof(Save)) == 0 && memcmp(nwFlash + 0x2000, base + 0x2000, sizeof(Save)) == 0) repaired++; /* only the Save bytes: the rest of each slot is whatever was in the save buffer */ }
      printf("B4 checksum: %d single-bit damages to the main copy only, %d repaired from the backup at file select\n", tried, repaired); }
}

/* B5: day / time arithmetic used by the save code */
static void expDay(void) {
    int d, bad = 0;
    for (d = -2; d < 12; d++) {
        gSaveContext.save.day = d; gSaveContext.save.eventDayCount = d;
        Sram_IncrementDay();
        if (d <= 9) printf("B5 Sram_IncrementDay: day %d -> %d (CURRENT_DAY %d)\n", d, gSaveContext.save.day, (int)CURRENT_DAY);
    }
    (void)bad;
}

/* B6: which named fields survive (a) the Song of Time, (b) Song of Time + console reset + load, (c) owl save + console reset + load.
 * Start state: playRandomly() plus random bytes in every listed field outside `Save` (so "kept" means really carried, not "was 0"). */
#define SF(f) { #f, offsetof(SaveContext, f), sizeof(((SaveContext*)0)->f) }
static const struct { const char* n; int off, size; } sFields[] = {
    SF(save.entrance), SF(save.equippedMask), SF(save.isFirstCycle), SF(save.cutsceneIndex), SF(save.time), SF(save.owlWarpId), SF(save.timeSpeedOffset), SF(save.day), SF(save.eventDayCount),
    SF(save.playerForm), SF(save.snowheadCleared), SF(save.hasTatl), SF(save.isOwlSave), SF(save.saveInfo.playerData.threeDayResetCount), SF(save.saveInfo.playerData.playerName),
    SF(save.saveInfo.playerData.healthCapacity), SF(save.saveInfo.playerData.health), SF(save.saveInfo.playerData.magicLevel), SF(save.saveInfo.playerData.magic), SF(save.saveInfo.playerData.rupees),
    SF(save.saveInfo.playerData.swordHealth), SF(save.saveInfo.playerData.tatlTimer), SF(save.saveInfo.playerData.isMagicAcquired), SF(save.saveInfo.playerData.isDoubleMagicAcquired),
    SF(save.saveInfo.playerData.doubleDefense), SF(save.saveInfo.playerData.owlWarpId), SF(save.saveInfo.playerData.owlActivationFlags), SF(save.saveInfo.playerData.savedSceneId),
    SF(save.saveInfo.equips), SF(save.saveInfo.inventory.items), SF(save.saveInfo.inventory.ammo), SF(save.saveInfo.inventory.upgrades), SF(save.saveInfo.inventory.questItems),
    SF(save.saveInfo.inventory.dungeonItems), SF(save.saveInfo.inventory.dungeonKeys), SF(save.saveInfo.inventory.defenseHearts), SF(save.saveInfo.inventory.strayFairies), SF(save.saveInfo.inventory.dekuPlaygroundPlayerName),
    SF(save.saveInfo.permanentSceneFlags), SF(save.saveInfo.dekuPlaygroundHighScores), SF(save.saveInfo.pictoFlags0), SF(save.saveInfo.pictoFlags1), SF(save.saveInfo.unk_E5C), SF(save.saveInfo.unk_E60),
    SF(save.saveInfo.alienInfo), SF(save.saveInfo.scenesVisible), SF(save.saveInfo.skullTokenCount), SF(save.saveInfo.unk_EA0), SF(save.saveInfo.unk_EA4), SF(save.saveInfo.unk_EA8), SF(save.saveInfo.stolenItems),
    SF(save.saveInfo.unk_EB4), SF(save.saveInfo.highScores), SF(save.saveInfo.weekEventReg), SF(save.saveInfo.regionsVisited), SF(save.saveInfo.worldMapCloudVisibility), SF(save.saveInfo.unk_F40),
    SF(save.saveInfo.scarecrowSpawnSongSet), SF(save.saveInfo.scarecrowSpawnSong), SF(save.saveInfo.bombersCaughtNum), SF(save.saveInfo.bombersCaughtOrder), SF(save.saveInfo.lotteryCodes),
    SF(save.saveInfo.spiderHouseMaskOrder), SF(save.saveInfo.bomberCode), SF(save.saveInfo.horseData),
    SF(eventInf), SF(unk_1014), SF(bButtonStatus), SF(jinxTimer), SF(rupeeAccumulator), SF(bottleTimerStates), SF(bottleTimerStartOsTimes), SF(bottleTimerTimeLimits), SF(bottleTimerCurTimes), SF(bottleTimerPausedOsTimes), SF(pictoPhotoI5),
    SF(powderKegTimer), SF(unk_3CA6), SF(unk_3CA7), SF(sceneLayer), SF(respawnFlag), SF(respawn), SF(entranceSpeed), SF(retainWeatherMode), SF(dogParams), SF(envHazardTextTriggerFlags), SF(postmanTimerStopOsTime),
    SF(timerStates), SF(timerCurTimes), SF(timerTimeLimits), SF(timerStartOsTimes), SF(timerPausedOsTimes), SF(unk_3F14), SF(buttonStatus), SF(magicState), SF(isMagicRequested), SF(magicCapacity), SF(magicFillTarget), SF(magicToConsume), SF(magicToAdd),
    SF(mapIndex), SF(minigameStatus), SF(minigameScore), SF(minigameHiddenScore), SF(forcedSeqId), SF(cutsceneTransitionControl), SF(nextCutsceneIndex), SF(cutsceneTrigger), SF(chamberCutsceneNum), SF(nextDayTime), SF(skyboxTime), SF(dogIsLost),
    SF(worldMapArea), SF(sunsSongState), SF(healthAccumulator), SF(unk_3F5C), SF(screenScaleFlag), SF(cycleSceneFlags), SF(dungeonSceneSharedIndex), SF(masksGivenOnMoon) };
static void expFields(int n) {
    static SaveContext before; static unsigned kept[3][ARRAY_COUNT(sFields)], zero[3][ARRAY_COUNT(sFields)], runs[3]; int it, m, k, i;
    for (it = 0; it < n; it++) for (m = 0; m < 3; m++) {
        memset(nwFlash, 0, sizeof(nwFlash));
        opPowerCycle(); opFileSelectInit(); opNewFile(0); opFileSelectInit(); opLoad(0); opFirstCycleSave(); playRandomly();
        for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) if (sFields[k].off >= (int)sizeof(Save) && sFields[k].off != offsetof(SaveContext, cycleSceneFlags))
            for (i = 0; i < sFields[k].size; i++) ((u8*)&gSaveContext)[sFields[k].off + i] = 1 + nwRand() % 255;
        memcpy(&before, &gSaveContext, sizeof(before));
        if (m < 2) opSongOfTime(); else opOwlSave(4);
        if (m > 0) { opPowerCycle(); opFileSelectInit(); opLoad(0); }
        runs[m]++;
        for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) {
            u8* a = (u8*)&before + sFields[k].off; u8* b = (u8*)&gSaveContext + sFields[k].off; int z = 1;
            for (i = 0; i < sFields[k].size; i++) if (b[i]) z = 0;
            if (!memcmp(a, b, sFields[k].size)) kept[m][k]++; else if (z) zero[m][k]++;
        }
    }
    for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) {
        printf("FIELD,%s,%X,%d", sFields[k].n, sFields[k].off, sFields[k].size);
        for (m = 0; m < 3; m++) printf(",%s", kept[m][k] == runs[m] ? "kept" : kept[m][k] + zero[m][k] == runs[m] && kept[m][k] < runs[m] ? "cleared" : kept[m][k] > runs[m] / 2 ? "sometimes changed" : "changed");
        printf("\n");
    }
    printf("B6 fields: %d named fields, %u + %u + %u histories\n", (int)ARRAY_COUNT(sFields), runs[0], runs[1], runs[2]);
}

/* B7: days outside 1..3 through every save path, and the counters at their ends */
static void expDayPaths(void) {
    static const int days[] = { 0, 1, 2, 3, 4, 5, 9 }; int d, i;
    for (d = 0; d < (int)ARRAY_COUNT(days); d++) {
        int owl, crash, sot;
        memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opFileSelectInit(); opLoad(0); opFirstCycleSave(); playRandomly(); opSongOfTime();
        gSaveContext.save.day = days[d]; gSaveContext.save.time = CLOCK_TIME(9, 0); opOwlSave(4); opPowerCycle(); opFileSelectInit(); opLoad(0); owl = gSaveContext.save.day;
        gSaveContext.save.day = days[d]; opMoonCrash(); crash = gSaveContext.save.day;
        gSaveContext.save.day = days[d]; opSongOfTime(); opPowerCycle(); opFileSelectInit(); opLoad(0); sot = gSaveContext.save.day;
        for (i = days[d], gSaveContext.save.day = i, gSaveContext.save.eventDayCount = i; i < 100; i++) Sram_IncrementDay();
        printf("B7 day %d: after owl save+reset+load %d, after moon-crash reset %d, after song of time+reset+load %d, after 100 more dawns %d (CURRENT_DAY %d)\n", days[d], owl, crash, sot, gSaveContext.save.day, (int)CURRENT_DAY);
    }
    /* reset counter: 1000 songs of time in a row through the real code */
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opFileSelectInit(); opLoad(0); opFirstCycleSave();
    for (i = 0; i < 1005; i++) opSongOfTime();
    printf("B7 threeDayResetCount after 1005 songs of time: %d\n", gSaveContext.save.saveInfo.playerData.threeDayResetCount);
    gSaveContext.save.saveInfo.playerData.threeDayResetCount = 0xFFFF; opSongOfTime();
    printf("B7 threeDayResetCount damaged to 65535, one more song of time: %d\n", gSaveContext.save.saveInfo.playerData.threeDayResetCount);
    /* day-indexed records: where index 3 (day 4) and -1 (day 0) land */
    printf("B7 dekuPlaygroundHighScores[-1] is Save+0x%X, [3] is Save+0x%X (pictoFlags0 at Save+0x%X); dekuPlaygroundPlayerName[-1] = Save+0x%X (strayFairies at Save+0x%X), [3] = Save+0x%X (permanentSceneFlags at Save+0x%X); lotteryCodes[-1] = Save+0x%X (bombersCaughtOrder at Save+0x%X), [3] = Save+0x%X (spiderHouseMaskOrder at Save+0x%X)\n",
        (int)offsetof(Save, saveInfo.dekuPlaygroundHighScores) - 4, (int)offsetof(Save, saveInfo.dekuPlaygroundHighScores) + 12, (int)offsetof(Save, saveInfo.pictoFlags0),
        (int)offsetof(Save, saveInfo.inventory.dekuPlaygroundPlayerName) - 8, (int)offsetof(Save, saveInfo.inventory.strayFairies), (int)offsetof(Save, saveInfo.inventory.dekuPlaygroundPlayerName) + 24, (int)offsetof(Save, saveInfo.permanentSceneFlags),
        (int)offsetof(Save, saveInfo.lotteryCodes) - 3, (int)offsetof(Save, saveInfo.bombersCaughtOrder), (int)offsetof(Save, saveInfo.lotteryCodes) + 9, (int)offsetof(Save, saveInfo.spiderHouseMaskOrder));
}

/* B8: owl save, then back to the title WITHOUT a console reset, then load a file: which fields differ from the same story with a reset? */
static void expSoftReturn(int n) {
    static SaveContext a; static unsigned diff[3][ARRAY_COUNT(sFields)]; int it, m, k; static const char* nm[3] = { "same file (its owl save)", "other file, slot 1 -> slot 2", "other file, slot 2 -> slot 1" };
    for (it = 0; it < n; it++) for (m = 0; m < 3; m++) {
        int owner = m == 2 ? 1 : 0, target = m == 0 ? 0 : 1 - owner; u32 keep; static u8 flashKeep[sizeof(nwFlash)]; int k2, i;
        memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle();
        for (i = 0; i < 2; i++) { opFileSelectInit(); opNewFile(i); }
        opFileSelectInit(); opLoad(target); opFirstCycleSave(); playRandomly(); opSongOfTime();
        opPowerCycle(); opFileSelectInit(); opLoad(owner); opFirstCycleSave(); playRandomly();
        for (k2 = 0; k2 < (int)ARRAY_COUNT(sFields); k2++) if (sFields[k2].off >= (int)sizeof(Save) && sFields[k2].off != offsetof(SaveContext, cycleSceneFlags))
            for (i = 0; i < sFields[k2].size; i++) ((u8*)&gSaveContext)[sFields[k2].off + i] = 1 + nwRand() % 255;
        opOwlSave(4); memcpy(flashKeep, nwFlash, sizeof(nwFlash)); (void)keep;
        opBackToTitle(); opFileSelectInit(); opLoad(target); memcpy(&a, &gSaveContext, sizeof(a));       /* soft */
        memcpy(nwFlash, flashKeep, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opLoad(target);   /* reset */
        for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) if (memcmp((u8*)&a + sFields[k].off, (u8*)&gSaveContext + sFields[k].off, sFields[k].size)) diff[m][k]++;
    }
    for (m = 0; m < 3; m++) { printf("B8 %s, %d stories: differs from a console reset in", nm[m], n); for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) if (diff[m][k]) printf(" %s(%u)", sFields[k].n, diff[m][k]); printf("\n"); }
}
/* B9: every week-event bit alone, and all scene-flag bits, through the real song of time */
static void expEveryFlag(void) {
    int i, b, r, kept = 0, moved = 0, scenes = 0;
    for (i = 0; i < 100; i++) for (b = 0; b < 8; b++) {
        memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opFileSelectInit(); opLoad(0); opFirstCycleSave();
        memset(gSaveContext.save.saveInfo.weekEventReg, 0, 100); gSaveContext.save.saveInfo.weekEventReg[i] = 1 << b;
        opSongOfTime(); r = 0;
        { int q; for (q = 0; q < 100; q++) if (gSaveContext.save.saveInfo.weekEventReg[q] & ~(q == i ? 1 << b : 0)) { r = 1; printf("WEEK,%d,%02X,sets,%d,%02X\n", i, 1 << b, q, gSaveContext.save.saveInfo.weekEventReg[q]); } }
        if (gSaveContext.save.saveInfo.weekEventReg[i] & (1 << b)) { kept++; printf("WEEK,%d,%02X,kept\n", i, 1 << b); }
        moved += r;
    }
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opFileSelectInit(); opLoad(0); opFirstCycleSave();
    memset(gSaveContext.cycleSceneFlags, 0xFF, sizeof(gSaveContext.cycleSceneFlags)); opSongOfTime();
    for (i = 0; i < (int)ARRAY_COUNT(gSaveContext.cycleSceneFlags); i++) {
        CycleSceneFlags* f = &gSaveContext.cycleSceneFlags[i];
        if (f->chest | f->switch0 | f->switch1 | f->collectible | f->clearedRoom) { scenes++; printf("SCENE,%02X,%08X,%08X,%08X,%08X,%08X\n", i, (unsigned)f->chest, (unsigned)f->switch0, (unsigned)f->switch1, (unsigned)f->clearedRoom, (unsigned)f->collectible); }
    }
    printf("B9 every flag: 800 week-event bits set one at a time, %d survive the song of time, %d cause another bit to change; %d of %d scenes keep some scene flags\n", kept, moved, scenes, (int)ARRAY_COUNT(gSaveContext.cycleSceneFlags));
}

int main(void) {
    int n = getenv("NW_N") ? atoi(getenv("NW_N")) : 20000;
    play = calloc(1, sizeof(PlayState)); fs = calloc(1, sizeof(FileSelectState)); nwFsTha = &fs->state.tha;
    if (sizeof(Save) != 0x100C || offsetof(SaveContext, fileNum) != 0x3CA0 || offsetof(SaveContext, respawn) != 0x3CB4 || sizeof(void*) != 4) {
        printf("FAIL: layout does not match the console (Save=%x fileNum@%x)\n", (int)sizeof(Save), (int)offsetof(SaveContext, fileNum)); return 1; }
    printf("layout ok: sizeof(Save)=0x%X offsetof(fileNum)=0x%X sizeof(SaveContext)=0x%X\n", (int)sizeof(Save), (int)offsetof(SaveContext, fileNum), (int)sizeof(SaveContext));
    expRoundTripFuzz(n);
    expCrossFileLeak();
    expPowerCut();
    expChecksum(4000);
    expDay();
    expFields(getenv("NW_F") ? atoi(getenv("NW_F")) : 1000);
    expDayPaths();
    expSoftReturn(200);
    expEveryFlag();
    printf("SUMMARY cases=%u oracle_failures=%u flash_writes=%u flash_reads=%u out_of_range_pages=%u stub_calls=%u\n", nCases, nFail, nwWrites, nwReads, nwBadPage, nwStubHits);
    return 0;
}
