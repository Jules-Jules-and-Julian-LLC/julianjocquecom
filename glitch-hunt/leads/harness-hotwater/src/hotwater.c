/* Proof driver for "hot spring water that never cools". Runs the REAL pause menu, HUD timer, inventory and save code
 * (compiled from the decomp as big-endian MIPS, so SaveContext offsets and byte order are the console's).
 * What is NOT real: the pad, the clock (gH.osTime), the flash chip (a RAM array), Link's animation (we call the
 * function the bottle animation calls), and the overlay loader (4 lines copied as a shim). */
#include "global.h"
#include "z64horse.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
#include "overlays/gamestates/ovl_file_choose/z_file_select.h"
#include "harness.h"
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int memcmp(const void*, const void*, unsigned int);
extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
void KaleidoScope_Update(PlayState* play);
void KaleidoScope_SetVertices(PlayState* play, GraphicsContext* gfxCtx);
void KaleidoScope_UpdateCursorSize(PlayState* play);
void SaveContext_Init(void);
void Sram_InitNewSave(void);
void Sram_SaveEndOfCycle(PlayState* play);
void KaleidoSetup_Update(PlayState* play);
void KaleidoSetup_Init(PlayState* play);

#define TICKS_PER_SEC 46875000ULL
static PlayState* sPlay;
static Player* sPlayer;
static GraphicsContext sGfx;
static u8* sObj;
static Gfx* sPool;
#define POOL_BYTES 0x40000
#define ITEMS gSaveContext.save.saveInfo.inventory.items

static void new_scene(void) { /* what Play_Init does for the parts under test */
    memset(sPlay, 0, sizeof(PlayState));
    memset(sPlayer, 0, sizeof(Player));
    memset(&sGfx, 0, sizeof(sGfx));
    sPlay->state.gfxCtx = &sGfx;
    sPlay->actorCtx.actorLists[ACTORCAT_PLAYER].first = &sPlayer->actor;
    sPlayer->actor.category = ACTORCAT_PLAYER;
    sPlay->objectCtx.spaceStart = sObj;
    sPlayer->transformation = GET_PLAYER_FORM;
    Interface_Init(sPlay);    /* real */
    KaleidoSetup_Init(sPlay); /* real */
}

static void frame(u16 press, s8 x, s8 y) {
    Input* in = CONTROLLER1(&sPlay->state);
    PauseContext* p = &sPlay->pauseCtx;
    int wasPaused = IS_PAUSED(p);
    memset(in, 0, sizeof(Input));
    in->cur.button = in->press.button = press;
    in->rel.stick_x = in->cur.stick_x = x;
    in->rel.stick_y = in->cur.stick_y = y;
    KaleidoSetup_Update(sPlay); /* real: START opens the menu */
    if (IS_PAUSED(p)) {
        /* shim of KaleidoScopeCall_Update (z_kaleido_scope_call.c); the background prerender takes one extra frame */
        if (p->state == PAUSE_STATE_OPENING_0) {
            R_PAUSE_BG_PRERENDER_STATE = PAUSE_BG_PRERENDER_READY;
            p->mainState = PAUSE_MAIN_STATE_IDLE;
            p->state = PAUSE_STATE_OPENING_1;
        } else if (p->state == PAUSE_STATE_OPENING_1) {
            p->state++;
        } else {
            KaleidoScope_Update(sPlay); /* real */
            if (p->state >= PAUSE_STATE_OPENING_3 && p->state <= PAUSE_STATE_UNPAUSE_SETUP) {
                sGfx.polyOpa.d = (Gfx*)((u8*)sPool + POOL_BYTES);
                KaleidoScope_SetVertices(sPlay, &sGfx); /* real */
                KaleidoScope_UpdateCursorSize(sPlay);   /* real */
            }
        }
    }
    Interface_Update(sPlay); /* real: buttons, HUD, bottle timers */
    gH.osTime += wasPaused ? TICKS_PER_SEC / 30 : TICKS_PER_SEC / 20;
}
static void idle(int n) { while (n-- > 0) frame(0, 0, 0); }
static void seconds(int s) { idle(s * 20); }

static void open_menu(void) { frame(BTN_START, 0, 0); idle(20); }
static void close_menu(void) { idle(2); frame(BTN_START, 0, 0); idle(12); if (IS_PAUSED(&sPlay->pauseCtx)) printf("!! menu did not close\n"); }

/* move the cursor to a slot with real stick flicks, starting from wherever it is */
static void cursor_to(int slot) {
    PauseContext* p = &sPlay->pauseCtx;
    int g = 0;
    if (p->cursorSpecialPos == PAUSE_CURSOR_PAGE_RIGHT) { frame(0, -60, 0); idle(3); }
    if (p->cursorSpecialPos == PAUSE_CURSOR_PAGE_LEFT) { frame(0, 60, 0); idle(3); }
    while (p->cursorPoint[PAUSE_ITEM] != slot && g++ < 60) {
        int c = p->cursorPoint[PAUSE_ITEM];
        if (c / 6 > slot / 6) frame(0, 0, 60); else if (c / 6 < slot / 6) frame(0, 0, -60);
        else if (c % 6 > slot % 6) frame(0, -60, 0); else frame(0, 60, 0);
        idle(3);
    }
    if (p->cursorPoint[PAUSE_ITEM] != slot) printf("!! cursor did not reach slot %d (at %d)\n", slot, p->cursorPoint[PAUSE_ITEM]);
}
static void equip_normally(int slot, u16 cbtn) { open_menu(); cursor_to(slot); frame(cbtn, 0, 0); idle(14); close_menu(); }
static void park_cursor(int slot) { open_menu(); cursor_to(slot); close_menu(); }

/* the call the bottle animations make: Player_Action_67/68/70 -> Player_UpdateBottleHeld (real) */
static void bottle_becomes(int btn, int item) {
    sPlayer->heldItemButton = btn;
    Player_UpdateBottleHeld(sPlay, sPlayer, item, 0);
}

static void start_file(void) {
    int i;
    memset(gRegEditor, 0, sizeof(RegEditor));
    memset(&gH, 0, sizeof(gH));
    gH.osTime = 600 * TICKS_PER_SEC; /* the console has been on for ten minutes */
    SaveContext_Init();  /* real */
    Sram_InitNewSave();  /* real: also rolls the lottery, mask and Bombers' codes */
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.isFirstCycle = true;
    gSaveContext.save.day = 1;
    for (i = 0; i < 128; i++) gSaveContext.save.saveInfo.scarecrowSpawnSong[i] = 0x80 + (i & 0x3F); /* marker pattern */
    gSaveContext.save.saveInfo.scarecrowSpawnSongSet = true;
    new_scene();
    Item_Give(sPlay, ITEM_OCARINA_OF_TIME); /* real */
    Item_Give(sPlay, ITEM_BOTTLE);
    idle(5);
}

static void show(const char* t) {
    printf("  %-46s C-left=%02X slot=%-3d | items[0..5]=%02X %02X %02X %02X %02X %02X bottles=%02X %02X %02X %02X %02X %02X\n", t,
           BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT), C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT), ITEMS[0], ITEMS[1], ITEMS[2], ITEMS[3],
           ITEMS[4], ITEMS[5], ITEMS[18], ITEMS[19], ITEMS[20], ITEMS[21], ITEMS[22], ITEMS[23]);
}

/* ---- test 1: which exact frames equip the stale item ---- */
static SaveContext sSaveSnap;
static void scan(int stale, int slot, s8 y) {
    int s, c, hits = 0;
    printf("  frame scan: frame 0 = START; stick %s first tilted (and held) on frame S; C-left pressed on frame C\n", y > 0 ? "UP" : "DOWN");
    for (s = -12; s <= 24; s++) for (c = 1; c <= 24; c++) {
        int f;
        memcpy(&gSaveContext, &sSaveSnap, sizeof(SaveContext));
        new_scene(); idle(5);
        park_cursor(slot);
        bottle_becomes(EQUIP_SLOT_C_LEFT, stale);
        BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_NONE; C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_NONE;
        for (f = -12; f <= 24; f++) frame((f == 0 ? BTN_START : 0) | (f == c ? BTN_CLEFT : 0), 0, f >= s ? y : 0);
        idle(12);
        if (BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) == stale && C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) == slot) {
            printf("    works: S=%d C=%d\n", s, c); hits++;
        }
    }
    printf("  %d working combinations out of %d\n", hits, 37 * 24);
}

int gFirstIdle; /* number of frames from START to the first live menu frame, measured */
static void measure(void) {
    int f;
    frame(BTN_START, 0, 0);
    for (f = 1; f < 40; f++) { frame(0, 0, 0); if (sPlay->pauseCtx.state == PAUSE_STATE_MAIN) break; }
    gFirstIdle = f;
    close_menu();
}
/* the trick itself */
static void stale_equip(u16 cbtn, s8 y) {
    int f;
    frame(BTN_START, 0, 0);
    for (f = 1; f < gFirstIdle; f++) frame(0, 0, 0);
    frame(cbtn, 0, y);
    idle(14);
    close_menu();
}

/* ---- test 2: exactly which bytes change ---- */
typedef struct { const char* n; int off, size, count; } Fld;
#define SI(f) (offsetof(SaveContext, save.saveInfo.f))
static const Fld sFlds[] = {
    { "scarecrowSpawnSong", SI(scarecrowSpawnSong), 1, 128 }, { "bombersCaughtNum", SI(bombersCaughtNum), 1, 1 },
    { "bombersCaughtOrder", SI(bombersCaughtOrder), 1, 5 }, { "lotteryCodes", SI(lotteryCodes), 1, 9 },
    { "spiderHouseMaskOrder", SI(spiderHouseMaskOrder), 1, 6 }, { "bomberCode", SI(bomberCode), 1, 5 },
    { "horseData.sceneId", SI(horseData.sceneId), 2, 1 }, { "horseData.pos", SI(horseData.pos), 2, 3 },
    { "horseData.yaw", SI(horseData.yaw), 2, 1 }, { "checksum", SI(checksum), 2, 1 },
    { "eventInf", offsetof(SaveContext, eventInf), 1, 8 }, { "unk_1014", offsetof(SaveContext, unk_1014), 1, 1 },
    { "bButtonStatus", offsetof(SaveContext, bButtonStatus), 1, 1 }, { "jinxTimer", offsetof(SaveContext, jinxTimer), 2, 1 },
    { "rupeeAccumulator", offsetof(SaveContext, rupeeAccumulator), 2, 1 },
    { "bottleTimerStates", offsetof(SaveContext, bottleTimerStates), 1, 6 },
    { "bottleTimerStartOsTimes", offsetof(SaveContext, bottleTimerStartOsTimes), 8, 6 },
    { "bottleTimerTimeLimits", offsetof(SaveContext, bottleTimerTimeLimits), 8, 6 },
    { "bottleTimerCurTimes", offsetof(SaveContext, bottleTimerCurTimes), 8, 6 },
    { "bottleTimerPausedOsTimes", offsetof(SaveContext, bottleTimerPausedOsTimes), 8, 6 },
    { "inventory.items", SI(inventory.items), 1, 48 }, { "equips.buttonItems", SI(equips.buttonItems), 1, 16 },
    { "equips.cButtonSlots", SI(equips.cButtonSlots), 1, 16 },
};
static void diff_save(const u8* a, const u8* b, int n) {
    int i, k, j;
    for (k = 0; k < (int)(sizeof(sFlds) / sizeof(sFlds[0])); k++) for (j = 0; j < sFlds[k].count; j++) {
        int o = sFlds[k].off + j * sFlds[k].size;
        if (memcmp(a + o, b + o, sFlds[k].size)) {
            printf("    0x%04X %s[%d]: ", o, sFlds[k].n, j);
            for (i = 0; i < sFlds[k].size; i++) printf("%02X", a[o + i]);
            printf(" -> ");
            for (i = 0; i < sFlds[k].size; i++) printf("%02X", b[o + i]);
            printf("\n");
        }
    }
    for (i = 0; i < n; i++) if (a[i] != b[i]) { /* anything not covered by the table above? */
        int cov = 0;
        for (k = 0; k < (int)(sizeof(sFlds) / sizeof(sFlds[0])); k++) if (i >= sFlds[k].off && i < sFlds[k].off + sFlds[k].size * sFlds[k].count) cov = 1;
        if (!cov) printf("    0x%04X (unlisted byte): %02X -> %02X\n", i, a[i], b[i]);
    }
}

static int hot_left(void) { return BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) == ITEM_HOT_SPRING_WATER; }

/* put (empty bottle, slot) on C-left with the stale cursor, from a legal state */
static void thermos(int slot) {
    start_file();
    ITEMS[0] = (slot == 0) ? ITEM_NONE : ITEMS[0]; /* slot 0 case: file without the Ocarina, as in the October 2026 trick */
    Item_Give(sPlay, ITEM_POTION_RED);             /* real: goes into bottle 1 */
    equip_normally(SLOT_BOTTLE_1, BTN_CLEFT);
    measure();
    park_cursor(slot);
    bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_BOTTLE); /* drink it */
    idle(10);
    stale_equip(BTN_CLEFT, 60);
}


/* ---- a RAM array in place of the flash chip, so the real owl save / load code can run ---- */
static u8 sFlash[0x400 * 0x80];
s32 SysFlashrom_Read(void* a, u32 page, u32 n) { memcpy(a, sFlash + page * 0x80, n * 0x80); return 0; }
void SysFlashrom_WriteAsync(void* a, u32 page, u32 n) { memcpy(sFlash + page * 0x80, a, n * 0x80); }
void SysFlashrom_WriteSync(void* a, u32 page, u32 n) { SysFlashrom_WriteAsync(a, page, n); }
s32 SysFlashrom_IsBusy(void) { return 1; }
s32 SysFlashrom_AwaitResult(void) { return 0; }
extern s32 gFlashOwlSaveStartPages[], gFlashOwlSaveNumPages[];
void func_8014546C(SramContext* sramCtx);
void Sram_SetFlashPagesOwlSave(SramContext* sramCtx, s32 curPage, s32 numPages);
void Sram_StartWriteToFlashOwlSave(SramContext* sramCtx);
void Sram_UpdateWriteToFlashOwlSave(SramContext* sramCtx);
void Sram_OpenSave(FileSelectState* fileSelect, SramContext* sramCtx);

static void owl_save_power_off_and_load(void) {
    static SramContext sram;
    static const char newf[] = "ZELDA3";
    FileSelectState* fs = calloc(1, sizeof(FileSelectState));
    int i;
    if (sram.saveBuf == NULL) sram.saveBuf = calloc(1, 0x8000);
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.fileNum = 0;
    for (i = 0; i < 6; i++) gSaveContext.save.saveInfo.playerData.newf[i] = newf[i];
    gSaveContext.save.isOwlSave = true;
    /* the four calls the owl statue text makes (z_message.c, "save") */
    func_8014546C(&sram);
    Sram_SetFlashPagesOwlSave(&sram, gFlashOwlSaveStartPages[0], gFlashOwlSaveNumPages[0]);
    Sram_StartWriteToFlashOwlSave(&sram);
    for (i = 0; i < 200 && sram.status != 0; i++) { Sram_UpdateWriteToFlashOwlSave(&sram); gH.osTime += TICKS_PER_SEC / 20; }
    /* power off: everything in RAM is gone, the clock restarts */
    memset(&gSaveContext, 0xAA, sizeof(gSaveContext));
    gH.osTime = 20 * TICKS_PER_SEC;
    SaveContext_Init();
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.fileNum = 0;
    fs->isOwlSave[2] = true;
    Sram_OpenSave(fs, &sram);
    new_scene();
}

#define CBTN_ITEM(b) BUTTON_ITEM_EQUIP(0, b)
#define CBTN_SLOT(b) C_SLOT_EQUIP(0, b)

/* old Equip Swap: hover an item, change page and come back, push the stick diagonally off the page arrow */
static int switch_page(u16 btn, int target, u16 press, s8 x, s8 y, int when) {
    int f;
    frame(btn, 0, 0);
    for (f = 1; f < 40; f++) {
        frame(f == when ? press : 0, f == when ? x : 0, f == when ? y : 0);
        if (when == 0 && sPlay->pauseCtx.mainState == PAUSE_MAIN_STATE_IDLE && sPlay->pauseCtx.pageIndex == target) return f;
        if (when != 0 && f == when) return f;
    }
    return -1;
}

static void field_summary(const u8* a, const u8* b, int slot) {
    int k, j;
    for (k = 0; k < (int)(sizeof(sFlds) / sizeof(sFlds[0])); k++) {
        int first = -1, last = -1;
        if (!strcmp(sFlds[k].n, "inventory.items") || !strcmp(sFlds[k].n, "equips.buttonItems")) continue;
        for (j = 0; j < sFlds[k].count; j++) if (memcmp(a + sFlds[k].off + j * sFlds[k].size, b + sFlds[k].off + j * sFlds[k].size, sFlds[k].size)) { if (first < 0) first = j; last = j; }
        if (first >= 0) { if (sFlds[k].count == 1) printf(" %s", sFlds[k].n); else printf(" %s[%d..%d]", sFlds[k].n, first, last); }
    }
}

static void tests4to8(void) {
    int slot, i, n;
    SaveContext before;

    printf("\n== 4. copy variant: scoop first in a NORMAL bottle, then stale-equip the hot water itself ==\n");
    for (slot = 0; slot <= 23; slot = (slot == 5) ? 19 : slot + 1) {
        int copyItem, copySlot, cool = -1, other = 0;
        start_file();
        Item_Give(sPlay, ITEM_POTION_RED); bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_BOTTLE); /* bottle 1 */
        ITEMS[SLOT_BOTTLE_1] = ITEM_BOTTLE;
        if (slot == 0) ITEMS[0] = ITEM_NONE;
        equip_normally(SLOT_BOTTLE_1, BTN_CLEFT);
        measure();
        park_cursor(slot);
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); /* scoop with the normal bottle */
        idle(10);
        memcpy(&before, &gSaveContext, sizeof(SaveContext));
        stale_equip(BTN_CDOWN, slot < 6 ? 60 : -60);
        copyItem = CBTN_ITEM(EQUIP_SLOT_C_DOWN); copySlot = CBTN_SLOT(EQUIP_SLOT_C_DOWN);
        for (i = 0; i < (int)offsetof(SaveContext, bottleTimerStates); i++) if (((u8*)&before)[i] != ((u8*)&gSaveContext)[i]) {
            int o1 = (u8*)&CBTN_ITEM(EQUIP_SLOT_C_DOWN) - (u8*)&gSaveContext, o2 = (u8*)&CBTN_SLOT(EQUIP_SLOT_C_DOWN) - (u8*)&gSaveContext;
            if (i != o1 && i != o2 && !(i >= SI(playerData.health) - 0x30 && 0)) other++;
        }
        for (i = 0; i < 600; i++) { seconds(1); if (cool < 0 && ITEMS[SLOT_BOTTLE_1] != ITEM_HOT_SPRING_WATER) cool = i + 1; }
        printf("  slot %2d: C-down=%02X slot=%d, other save bytes changed: %d; original bottle cooled after %d s; C-down after 10 min: %02X;",
               slot, copyItem, copySlot, other, cool, CBTN_ITEM(EQUIP_SLOT_C_DOWN));
        n = ITEMS[slot];
        bottle_becomes(EQUIP_SLOT_C_DOWN, ITEM_BOTTLE); /* pour it */
        printf(" after pouring items[%d]: %02X -> %02X\n", slot, n, ITEMS[slot]);
    }

    printf("\n== 4b. the copy across a scene change, the Song of Time and an owl save + reload ==\n");
    for (n = 0; n < 2; n++) for (slot = 0; slot <= 5; slot += 5) {
        start_file();
        equip_normally(SLOT_BOTTLE_1, BTN_CLEFT); measure(); park_cursor(slot);
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); idle(10);
        if (slot == 0) ITEMS[0] = ITEM_OCARINA_OF_TIME;
        stale_equip(BTN_CDOWN, 60);
        if (n == 1) seconds(70); /* let the original cool before the song */
        printf("  slot %d, original %s: C-down=%02X", slot, ITEMS[SLOT_BOTTLE_1] == ITEM_HOT_SPRING_WATER ? "still hot" : "cooled", CBTN_ITEM(EQUIP_SLOT_C_DOWN));
        new_scene(); if (n == 1) seconds(70); printf("; scene change %02X", CBTN_ITEM(EQUIP_SLOT_C_DOWN));
        owl_save_power_off_and_load(); if (n == 1) seconds(70); printf("; owl save and load %02X", CBTN_ITEM(EQUIP_SLOT_C_DOWN));
        Sram_SaveEndOfCycle(sPlay); new_scene(); seconds(70); printf("; Song of Time %02X; items[%d]=%02X\n", CBTN_ITEM(EQUIP_SLOT_C_DOWN), slot, ITEMS[slot]);
    }

    printf("\n== 5. the long-known Equip Swap (page switch, then diagonal off the arrow) with hot water ==\n");
    start_file();
    Item_Give(sPlay, ITEM_DEED_LAND); /* real: something in the trade slot so the cursor can land there */
    equip_normally(SLOT_BOTTLE_1, BTN_CLEFT);
    bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); idle(5);
    open_menu(); cursor_to(SLOT_BOTTLE_1);
    i = switch_page(BTN_R, PAUSE_MAP, 0, 0, 0, 0); idle(4);
    n = switch_page(BTN_Z, PAUSE_ITEM, 0, 0, 0, 0); idle(4);
    printf("  page switch takes %d frames, back %d frames (30 fps); arrow=%d\n", i, n, sPlay->pauseCtx.cursorSpecialPos);
    cursor_to(SLOT_BOTTLE_1); switch_page(BTN_R, PAUSE_MAP, 0, 0, 0, 0); idle(4);
    switch_page(BTN_Z, PAUSE_ITEM, BTN_CDOWN, -60, 60, n); idle(14);
    printf("  stick up-left + C-down on frame %d: C-down=%02X slot=%d (land deed %02X was in slot 5)\n", n, CBTN_ITEM(EQUIP_SLOT_C_DOWN), CBTN_SLOT(EQUIP_SLOT_C_DOWN), ITEMS[5]);
    close_menu(); seconds(600);
    printf("  after 10 minutes: C-down=%02X, original bottle=%02X\n", CBTN_ITEM(EQUIP_SLOT_C_DOWN), ITEMS[SLOT_BOTTLE_1]);

    { /* which frames work for the page-switch version? */
        int st, c, hits = 0;
        SaveContext snap;
        unsigned long long t0;
        start_file(); Item_Give(sPlay, ITEM_DEED_LAND);
        equip_normally(SLOT_BOTTLE_1, BTN_CLEFT); bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); idle(5);
        memcpy(&snap, &gSaveContext, sizeof(SaveContext));
        t0 = gH.osTime; /* restored for every try, otherwise the 60 s run out during the scan */
        for (st = 1; st <= 16; st++) for (c = 1; c <= 16; c++) {
            int f;
            memcpy(&gSaveContext, &snap, sizeof(SaveContext)); gH.osTime = t0; new_scene(); idle(5);
            open_menu(); cursor_to(SLOT_BOTTLE_1); switch_page(BTN_R, PAUSE_MAP, 0, 0, 0, 0); idle(4);
            frame(BTN_Z, 0, 0);
            for (f = 1; f <= 18; f++) frame(f == c ? BTN_CDOWN : 0, f >= st ? -60 : 0, f >= st ? 60 : 0);
            idle(14);
            if (CBTN_ITEM(EQUIP_SLOT_C_DOWN) == ITEM_HOT_SPRING_WATER && CBTN_SLOT(EQUIP_SLOT_C_DOWN) == 5) { hits++; printf("  page-switch version works: stick first tilted on frame %d after Z, C on frame %d\n", st, c); }
        }
        printf("  %d working combinations out of 256\n", hits);
    }

    printf("\n== 6. every slot: which fields a scoop changes, and what happens to hot water in a normal bottle ==\n");
    printf("  (slots 6-17 and 24-47 are bound directly, standing in for the known bottle duplications)\n");
    for (slot = 0; slot < 48; slot++) {
        int locked;
        if (slot >= 18 && slot <= 23) continue;
        start_file();
        ITEMS[slot] = ITEM_BOTTLE; ITEMS[SLOT_BOTTLE_1] = ITEM_BOTTLE;
        CBTN_ITEM(EQUIP_SLOT_C_LEFT) = ITEM_BOTTLE; CBTN_SLOT(EQUIP_SLOT_C_LEFT) = slot;
        CBTN_ITEM(EQUIP_SLOT_C_DOWN) = ITEM_BOTTLE; CBTN_SLOT(EQUIP_SLOT_C_DOWN) = SLOT_BOTTLE_1;
        bottle_becomes(EQUIP_SLOT_C_DOWN, ITEM_HOT_SPRING_WATER); idle(5);
        for (i = 0; i < 8; i++) gSaveContext.eventInf[i] = 0;
        memcpy(&before, &gSaveContext, sizeof(SaveContext));
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
        printf("  slot %2d:", slot); field_summary((u8*)&before, (u8*)&gSaveContext, slot);
        idle(5); locked = gSaveContext.buttonStatus[EQUIP_SLOT_C_LEFT];
        if (locked == BTN_DISABLED) printf(" | C BUTTONS LOCKED");
        if (gSaveContext.jinxTimer) printf(" | jinx %d frames", gSaveContext.jinxTimer);
        seconds(115);
        printf(" | normal bottle %s", ITEMS[SLOT_BOTTLE_1] == ITEM_HOT_SPRING_WATER ? "STILL HOT after 2 min" : "cooled");
        seconds(480);
        printf(" | this one %s after 10 min\n", CBTN_ITEM(EQUIP_SLOT_C_LEFT) == ITEM_HOT_SPRING_WATER ? "hot" : "COOLED");
    }

    printf("\n== 7. Song of Time (real Sram_SaveEndOfCycle) and other contents ==\n");
    {
        static const u8 what[] = { ITEM_FAIRY, ITEM_POTION_BLUE, ITEM_MILK_BOTTLE, ITEM_BIG_POE, ITEM_GOLD_DUST, ITEM_CHATEAU, ITEM_HOT_SPRING_WATER, ITEM_BOTTLE };
        for (i = 0; i < 8; i++) {
            printf("  item %02X placed in slots 0-5 and in bottle 1; after the song slots hold:", what[i]);
            start_file();
            for (slot = 0; slot <= 5; slot++) ITEMS[slot] = what[i];
            ITEMS[SLOT_BOTTLE_1] = what[i];
            Sram_SaveEndOfCycle(sPlay);
            for (slot = 0; slot <= 5; slot++) printf(" %02X", ITEMS[slot]);
            printf(" bottle 1: %02X\n", ITEMS[SLOT_BOTTLE_1]);
        }
        for (n = 0; n < 2; n++) {
            thermos(0); if (n) ITEMS[SLOT_BOTTLE_1] = ITEM_HOT_SPRING_WATER;
            bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
            Sram_SaveEndOfCycle(sPlay);
            printf("  slot 0 hot water on C-left, normal bottle %s: after the song C-left=%02X slot=%d, items[0]=%02X\n",
                   n ? "ALSO hot" : "empty", CBTN_ITEM(EQUIP_SLOT_C_LEFT), CBTN_SLOT(EQUIP_SLOT_C_LEFT), ITEMS[0]);
        }
    }

    printf("\n== 8. owl save, power off, load (real save code, RAM instead of the flash chip) ==\n");
    for (slot = 0; slot <= 5; slot++) {
        thermos(slot);
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
        seconds(30);
        owl_save_power_off_and_load();
        printf("  slot %d: loaded C-left=%02X slot=%d items[%d]=%02X;", slot, CBTN_ITEM(EQUIP_SLOT_C_LEFT), CBTN_SLOT(EQUIP_SLOT_C_LEFT), slot, ITEMS[slot]);
        seconds(600);
        printf(" 10 minutes later C-left=%02X | lottery %d%d%d %d%d%d %d%d%d, Bombers' code %d%d%d%d%d\n", CBTN_ITEM(EQUIP_SLOT_C_LEFT),
               gSaveContext.save.saveInfo.lotteryCodes[0][0], gSaveContext.save.saveInfo.lotteryCodes[0][1], gSaveContext.save.saveInfo.lotteryCodes[0][2],
               gSaveContext.save.saveInfo.lotteryCodes[1][0], gSaveContext.save.saveInfo.lotteryCodes[1][1], gSaveContext.save.saveInfo.lotteryCodes[1][2],
               gSaveContext.save.saveInfo.lotteryCodes[2][0], gSaveContext.save.saveInfo.lotteryCodes[2][1], gSaveContext.save.saveInfo.lotteryCodes[2][2],
               gSaveContext.save.saveInfo.bomberCode[0], gSaveContext.save.saveInfo.bomberCode[1], gSaveContext.save.saveInfo.bomberCode[2],
               gSaveContext.save.saveInfo.bomberCode[3], gSaveContext.save.saveInfo.bomberCode[4]);
    }
    printf("\n== 9. fill all six normal bottles, 5 s apart, then the bottle in slot 5 last ==\n");
    for (n = 0; n < 2; n++) { /* n = 1: control without the slot-5 scoop */
        int hot = 0;
        start_file();
        ITEMS[5] = ITEM_BOTTLE;
        for (slot = SLOT_BOTTLE_1; slot <= SLOT_BOTTLE_6; slot++) {
            ITEMS[slot] = ITEM_BOTTLE; CBTN_ITEM(EQUIP_SLOT_C_LEFT) = ITEM_BOTTLE; CBTN_SLOT(EQUIP_SLOT_C_LEFT) = slot;
            bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); seconds(5);
        }
        CBTN_ITEM(EQUIP_SLOT_C_LEFT) = ITEM_BOTTLE; CBTN_SLOT(EQUIP_SLOT_C_LEFT) = 5;
        if (n == 0) bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
        seconds(600); new_scene(); seconds(70); owl_save_power_off_and_load(); seconds(70);
        for (slot = SLOT_BOTTLE_1; slot <= SLOT_BOTTLE_6; slot++) hot += ITEMS[slot] == ITEM_HOT_SPRING_WATER;
        printf("  %s: %d of 6 normal bottles still hot after 10 min, a scene change and an owl save + reload; slot 5 = %02X\n",
               n ? "without the slot-5 scoop" : "with the slot-5 scoop", hot, ITEMS[5]);
    }

    start_file(); equip_normally(SLOT_BOTTLE_1, BTN_CLEFT); bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER); seconds(30);
    owl_save_power_off_and_load();
    for (i = 0; i < 200 && hot_left(); i++) seconds(1);
    printf("  control, normal bottle saved 30 s after the scoop: cooled %d s after loading\n", i);
}

int main(int argc, char** argv) {
    int slot, i, m;
    sPlay = calloc(1, sizeof(PlayState)); sPlayer = calloc(1, sizeof(Player));
    sObj = calloc(1, 0x400000); sPool = calloc(1, POOL_BYTES); gRegEditor = calloc(1, sizeof(RegEditor));
    printf("SaveContext offsets in this build: horseData 0x%X, checksum 0x%X, eventInf 0x%X, bottleTimerStates 0x%X, StartOsTimes 0x%X,"
           " TimeLimits 0x%X, CurTimes 0x%X, PausedOsTimes 0x%X (decomp comments: 0x1000 0x100A 0x100C 0x101A 0x1020 0x1050 0x1080 0x10B0)\n",
           SI(horseData), SI(checksum), offsetof(SaveContext, eventInf), offsetof(SaveContext, bottleTimerStates),
           offsetof(SaveContext, bottleTimerStartOsTimes), offsetof(SaveContext, bottleTimerTimeLimits),
           offsetof(SaveContext, bottleTimerCurTimes), offsetof(SaveContext, bottleTimerPausedOsTimes));

    printf("\n== 1. stale cursor equip from a legal state (Ocarina, one bottle of red potion) ==\n");
    start_file();
    Item_Give(sPlay, ITEM_POTION_RED);
    equip_normally(SLOT_BOTTLE_1, BTN_CLEFT);
    show("potion equipped normally");
    memcpy(&sSaveSnap, &gSaveContext, sizeof(SaveContext));
    measure();
    printf("  menu is live on frame %d after START (30 fps frames)\n", gFirstIdle);
    if (argc > 1 && !strcmp(argv[1], "scan")) { scan(ITEM_BOTTLE, 5, 60); scan(ITEM_BOTTLE, 19, -60); }
    memcpy(&gSaveContext, &sSaveSnap, sizeof(SaveContext)); new_scene(); idle(5);
    park_cursor(5); show("cursor parked on the top-right slot");
    bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_BOTTLE); idle(10); show("potion drunk");
    stale_equip(BTN_CLEFT, 60); show("START, then stick up + C-left on the live frame");

    printf("\n== 2. bytes changed by scooping hot spring water with the bottle in top-row slot N ==\n");
    for (slot = 0; slot <= 5; slot++) {
        SaveContext before;
        thermos(slot);
        printf(" slot %d (timer id %d):\n", slot, slot - SLOT_BOTTLE_1);
        if (BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) != ITEM_BOTTLE || C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) != slot) printf("  !! equip failed\n");
        memcpy(&before, &gSaveContext, sizeof(SaveContext));
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
        diff_save((u8*)&before, (u8*)&gSaveContext, offsetof(SaveContext, fileNum));
    }

    printf("\n== 3. does it cool? ==\n");
    start_file();
    equip_normally(SLOT_BOTTLE_1, BTN_CLEFT);
    bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
    for (i = 0; i < 200 && hot_left(); i++) seconds(1);
    printf("  control, normal bottle: turned to item %02X after %d s of play\n", BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT), i);
    for (slot = 0; slot <= 5; slot++) {
        thermos(slot);
        bottle_becomes(EQUIP_SLOT_C_LEFT, ITEM_HOT_SPRING_WATER);
        for (m = 0; m < 60 && hot_left(); m++) seconds(60);
        printf("  slot %d: %s after %d minutes;", slot, hot_left() ? "still hot" : "NOT hot", m);
        for (i = 0; i < 10; i++) { open_menu(); idle(60); close_menu(); }
        printf(" after 10 pauses %s;", hot_left() ? "hot" : "NOT hot");
        new_scene(); seconds(70);
        printf(" after a scene change + 70 s %s;", hot_left() ? "hot" : "NOT hot");
        Sram_SaveEndOfCycle(sPlay); new_scene(); seconds(70);
        printf(" after Song of Time + 70 s %s (slot holds %02X)\n", hot_left() ? "hot" : "NOT hot", ITEMS[slot]);
    }
    tests4to8();
    return 0;
}
