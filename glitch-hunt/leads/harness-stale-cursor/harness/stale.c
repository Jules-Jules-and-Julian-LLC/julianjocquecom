/* Stale-cursor scenarios. Every inventory / pause-menu function called here is the REAL decompiled one;
 * this file only supplies controller input, the save data and the pause-menu frame loop
 * (KaleidoScopeCall_Update is shimmed: the background prerender is instant). */
#include "global.h"
#include "z64horse.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
#include "harness.h"

extern void* malloc(unsigned int);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
extern char __data_start[], _end[];

void KaleidoScope_Update(PlayState* play);
void KaleidoScope_SetVertices(PlayState* play, GraphicsContext* gfxCtx);
void KaleidoScope_UpdateCursorSize(PlayState* play);
void SaveContext_Init(void);
void Sram_InitNewSave(void);
void Sram_InitDebugSave(void);
void Sram_SaveEndOfCycle(PlayState* play);
void KaleidoSetup_Update(PlayState* play);
void KaleidoSetup_Init(PlayState* play);

static volatile int gFail, gPass; /* volatile: the snapshot restore overwrites them behind the compiler's back */
static PlayState* sPlay;
static Player* sPlayer;
static GraphicsContext sGfx;
static u8 *sSnapshot, *sObjSpace;
static unsigned sSnapSize;
static Gfx* sPool;
#define POOL_BYTES 0x40000
static Vtx *sItemVtx, *sMaskVtx, *sCursorVtx, *sQuestVtx;
#define INV gSaveContext.save.saveInfo.inventory.items
#define PC (&sPlay->pauseCtx)
#define CL EQUIP_SLOT_C_LEFT
#define CD EQUIP_SLOT_C_DOWN
#define CR EQUIP_SLOT_C_RIGHT

static const char* nm(int it) {
    static char b[8][8]; static int k;
    switch (it) {
        case 0x00: return "Ocarina"; case 0x01: return "Bow"; case 0x02: return "FireArrow"; case 0x03: return "IceArrow";
        case 0x04: return "LightArrow"; case 0x12: return "EmptyBottle"; case 0x13: return "RedPotion"; case 0x15: return "BluePotion";
        case 0x16: return "Fairy"; case 0x18: return "Milk"; case 0x19: return "HalfMilk"; case 0x1A: return "Fish"; case 0x1B: return "Bug";
        case 0x1F: return "SpringWater"; case 0x20: return "HotSpringWater"; case 0x21: return "ZoraEgg"; case 0x22: return "GoldDust";
        case 0x23: return "Mushroom"; case 0x24: return "Seahorse"; case 0x25: return "Chateau"; case 0x28: return "MoonsTear";
        case 0x29: return "LandDeed"; case 0x2A: return "SwampDeed"; case 0x2B: return "MountainDeed"; case 0x2C: return "OceanDeed";
        case 0x2D: return "RoomKey"; case 0x2E: return "LetterToMama"; case 0x2F: return "LetterToKafei"; case 0x30: return "Pendant";
        case 0x0F: return "Hookshot"; case 0x06: return "Bomb"; case 0x0A: return "Beans"; case 0xFF: return "-";
    }
    k = (k + 1) & 7; snprintf(b[k], 8, "0x%02X", it); return b[k];
}

static void init_play(void) {
    Harness_FreeAll();
    memset(sPlay, 0, sizeof(PlayState)); memset(sPlayer, 0, sizeof(Player)); memset(&sGfx, 0, sizeof(sGfx));
    sPlay->state.gfxCtx = &sGfx;
    sPlay->actorCtx.actorLists[ACTORCAT_PLAYER].first = &sPlayer->actor;
    sPlayer->actor.category = ACTORCAT_PLAYER;
    sPlay->objectCtx.spaceStart = sObjSpace;
    sPlayer->transformation = GET_PLAYER_FORM;
    Interface_Init(sPlay);    /* real */
    KaleidoSetup_Init(sPlay); /* real: what a scene load does to the pause cursor */
}

static void raw_copy(u32* d, const u32* s, unsigned bytes) { unsigned i; for (i = 0; i < bytes / 4; i++) d[i] = s[i]; }

static void boot(void) {
    sPlay = calloc(1, sizeof(PlayState)); sPlayer = calloc(1, sizeof(Player));
    sObjSpace = calloc(1, 0x400000); sPool = calloc(1, POOL_BYTES);
    gRegEditor = calloc(1, sizeof(RegEditor));
    sItemVtx = calloc(QUAD_ITEM_MAX * 4, sizeof(Vtx)); sMaskVtx = calloc(QUAD_MASK_MAX * 4, sizeof(Vtx));
    sCursorVtx = calloc(PAUSE_QUAD_CURSOR_MAX * 4, sizeof(Vtx)); sQuestVtx = calloc(39 * 4, sizeof(Vtx));
    sSnapSize = (_end - __data_start) & ~3u;
    sSnapshot = malloc(sSnapSize); raw_copy((u32*)sSnapshot, (u32*)__data_start, sSnapSize);
}

/* new file, human Link, nothing owned except what the scenario adds */
static void reset(void) {
    void *a = sPlay, *b = sPlayer, *c = sObjSpace, *d = sPool, *e = gRegEditor, *f = sItemVtx, *g = sMaskVtx, *h = sCursorVtx, *i = sQuestVtx, *s = sSnapshot;
    unsigned n = sSnapSize; int keepPass = gPass, keepFail = gFail;
    raw_copy((u32*)__data_start, (u32*)sSnapshot, sSnapSize);
    sPlay = a; sPlayer = b; sObjSpace = c; sPool = d; gRegEditor = e; sItemVtx = f; sMaskVtx = g; sCursorVtx = h; sQuestVtx = i; sSnapshot = s; sSnapSize = n; gPass = keepPass; gFail = keepFail;
    memset(gRegEditor, 0, sizeof(RegEditor)); memset(&gH, 0, sizeof(gH)); gH.osTime = 1000000;
    SaveContext_Init(); Sram_InitNewSave(); /* real */
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    init_play();
}

static void repoint(Vtx** field, Vtx* exact, unsigned bytes) {
    u8* p = (u8*)*field;
    if (p >= (u8*)sPool && p < (u8*)sPool + POOL_BYTES) { memcpy(exact, p, bytes); *field = exact; }
}

static int sKaleidoCalls; /* number of KaleidoScope_Update calls since the menu was opened */

static void frame(int sx, int sy, u16 press) {
    Input* in = CONTROLLER1(&sPlay->state);
    memset(in, 0, sizeof(Input));
    in->cur.button = in->press.button = press;
    in->rel.stick_x = in->cur.stick_x = sx; in->rel.stick_y = in->cur.stick_y = sy;
    if (!IS_PAUSED(PC)) { sKaleidoCalls = 0; KaleidoSetup_Update(sPlay); } /* real: START opens the menu */
    if (IS_PAUSED(PC)) {
        if (PC->state == PAUSE_STATE_OPENING_0) {
            R_PAUSE_BG_PRERENDER_STATE = PAUSE_BG_PRERENDER_READY;
            PC->mainState = PAUSE_MAIN_STATE_IDLE; PC->savePromptState = PAUSE_SAVEPROMPT_STATE_APPEARING;
            PC->state = PAUSE_STATE_OPENING_1;
        } else if (PC->state == PAUSE_STATE_OPENING_1) {
            PC->state++;
        } else {
            sKaleidoCalls++;
            KaleidoScope_Update(sPlay); /* real */
            if ((PC->state >= PAUSE_STATE_OPENING_3 && PC->state <= PAUSE_STATE_SAVEPROMPT) || PC->state == PAUSE_STATE_UNPAUSE_SETUP) {
                sGfx.polyOpa.d = (Gfx*)((u8*)sPool + POOL_BYTES);
                KaleidoScope_SetVertices(sPlay, &sGfx); /* real vertex set-up half of KaleidoScope_Draw */
                repoint(&PC->itemVtx, sItemVtx, QUAD_ITEM_MAX * 4 * sizeof(Vtx));
                repoint(&PC->maskVtx, sMaskVtx, QUAD_MASK_MAX * 4 * sizeof(Vtx));
                repoint(&PC->cursorVtx, sCursorVtx, PAUSE_QUAD_CURSOR_MAX * 4 * sizeof(Vtx));
                repoint(&PC->questVtx, sQuestVtx, 39 * 4 * sizeof(Vtx));
                KaleidoScope_UpdateCursorSize(sPlay);
            }
        }
    }
    Interface_Update(sPlay); /* real */
    gH.osTime += 2343750;
}
static void idle(int n) { while (n-- > 0) frame(0, 0, 0); }
static int is_idle(void) { return PC->state == PAUSE_STATE_MAIN && PC->mainState == PAUSE_MAIN_STATE_IDLE; }

/* open the menu; returns with the NEXT frame() being the first one on which the cursor code runs */
#define FIRST_IDLE_CALL 9
static void open_menu(void) {
    int g = 0;
    frame(0, 0, BTN_START);
    while (sKaleidoCalls < FIRST_IDLE_CALL - 1 && g++ < 60) frame(0, 0, 0);
}
static void open_and_settle(void) { open_menu(); idle(4); }
static void close_menu(void) { int g = 0; frame(0, 0, BTN_START); while (IS_PAUSED(PC) && g++ < 60) frame(0, 0, 0); }
static void wait_idle(void) { int g = 0; while (!is_idle() && g++ < 80) frame(0, 0, 0); }

/* walk the cursor to a slot with ordinary pushes (fresh push, then release long enough) */
static void step_stick(int sx, int sy) { frame(sx, sy, 0); idle(2); }
static void goto_slot(int page, int slot) {
    int g = 0, x = slot % 6, y = slot / 6;
    while (PC->pageIndex != page && g++ < 6) { frame(0, 0, BTN_Z); wait_idle(); idle(1); }
    while (PC->cursorSpecialPos != 0 && g++ < 12) step_stick(PC->cursorSpecialPos == PAUSE_CURSOR_PAGE_LEFT ? 60 : -60, 0);
    while (PC->cursorXIndex[page] != x && g++ < 40) step_stick(PC->cursorXIndex[page] < x ? 60 : -60, 0);
    while (PC->cursorYIndex[page] != y && g++ < 60) step_stick(0, PC->cursorYIndex[page] < y ? -60 : 60);
}
static u16 cbtn(int b) { return b == CL ? BTN_CLEFT : b == CD ? BTN_CDOWN : BTN_CRIGHT; }
static void equip_here(int btn) { frame(0, 0, cbtn(btn)); wait_idle(); idle(1); }
static void finish_equip(void) { wait_idle(); }
static int C(int b) { return BUTTON_ITEM_EQUIP(0, b); }
static int S(int b) { return C_SLOT_EQUIP(0, b); }
/* what a finished bottle action does; the game reaches this from Player_Action_67/68/70 or an NPC */
static void bottle_write(int btn, int item) { sPlayer->heldItemButton = btn; Player_UpdateBottleHeld(sPlay, sPlayer, item, 0); }
static void show(const char* t) {
    printf("  %-46s C-left=%s/slot%d C-down=%s/slot%d C-right=%s/slot%d | row0:", t, nm(C(CL)), S(CL) == 255 ? -1 : S(CL), nm(C(CD)),
           S(CD) == 255 ? -1 : S(CD), nm(C(CR)), S(CR) == 255 ? -1 : S(CR));
    { int i; for (i = 0; i < 6; i++) printf(" %s", nm(INV[i])); printf(" | bottles:"); for (i = 18; i < 24; i++) printf(" %s", nm(INV[i])); }
    printf("\n");
}
static void check(int ok, const char* what) { printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what); if (ok) gPass++; else gFail++; }

/* standard start: one bottle with <content> in slot 18, equipped to C-left, cursor then parked on <slot> */
static void setup_bottle_and_park(int content, int page, int slot) {
    INV[SLOT_BOTTLE_1] = content;
    open_and_settle(); goto_slot(PAUSE_ITEM, SLOT_BOTTLE_1); equip_here(CL);
    goto_slot(page, slot % 24); idle(2); close_menu();
}

#include "scenarios.inc.c"

int main(int argc, char** argv) {
    boot();
    run_all();
    printf("\n%d passed, %d failed\n", gPass, gFail);
    return gFail != 0;
}
