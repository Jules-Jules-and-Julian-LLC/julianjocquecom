/* Proof driver for "hot spring water that never cools". Runs the REAL pause menu, HUD timer, inventory and save code
 * (compiled from the decomp as big-endian MIPS, so SaveContext offsets and byte order are the console's).
 * What is NOT real: the pad, the clock (gH.osTime), the flash chip (a RAM array), Link's animation (we call the
 * function the bottle animation calls), and the overlay loader (4 lines copied as a shim). */
#include "global.h"
#include "z64horse.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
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
    return 0;
}
