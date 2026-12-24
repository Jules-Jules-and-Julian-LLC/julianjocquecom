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
static void opLoad(int slot) { /* z_file_choose_NES.c:2156-2198 */
    int i;
    fs->buttonIndex = slot;
    gSaveContext.fileNum = fs->buttonIndex;
    Sram_OpenSave(fs, &fs->sramCtx);
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.respawnFlag = 0;
    gSaveContext.respawn[RESPAWN_MODE_DOWN].entrance = ENTR_LOAD_OPENING;
    gSaveContext.showTitleCard = true;
    gSaveContext.dogParams = 0;
    for (i = 0; i < TIMER_ID_MAX; i++) gSaveContext.timerStates[i] = TIMER_STATE_OFF;
    gSaveContext.nayrusLoveTimer = 0;
    gSaveContext.healthAccumulator = 0;
    gSaveContext.magicFlag = 0;
    gSaveContext.nextDayTime = NEXT_TIME_NONE;
    gSaveContext.save.saveInfo.playerData.tatlTimer = 0;
    memset(play, 0, sizeof(*play));
    Sram_Alloc(&play->state, &play->sramCtx);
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
    printf("SUMMARY cases=%u oracle_failures=%u flash_writes=%u flash_reads=%u out_of_range_pages=%u stub_calls=%u\n", nCases, nFail, nwWrites, nwReads, nwBadPage, nwStubHits);
    return 0;
}
