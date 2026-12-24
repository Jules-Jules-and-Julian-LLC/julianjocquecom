/* Game-facing half of the harness: owns PlayState/Player, turns fuzz actions into calls of the
 * REAL game functions, and checks save-data invariants. Compiled with the game's headers. */
#include "global.h"
#include "z64horse.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
#include "harness.h"
#include "hits.h"

extern void* malloc(unsigned int);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int memcmp(const void*, const void*, unsigned int);
extern int snprintf(char*, unsigned int, const char*, ...);
extern char __data_start[], _end[];

extern const unsigned char gHarnessGiItems[], gHarnessCatchItems[];
extern const int gHarnessGiCount, gHarnessCatchCount;
void KaleidoScope_Update(PlayState* play);
void KaleidoScope_SetVertices(PlayState* play, GraphicsContext* gfxCtx);
void KaleidoScope_UpdateCursorSize(PlayState* play);
void SaveContext_Init(void);
void Sram_InitNewSave(void);
void Sram_InitDebugSave(void);
void Sram_SaveEndOfCycle(PlayState* play);
void KaleidoSetup_Update(PlayState* play);
void KaleidoSetup_Init(PlayState* play);

enum { OP_FRAME, OP_GIVE, OP_COMPLETE, OP_FORM, OP_MASK, OP_HEALTH, OP_MAGIC, OP_SOT, OP_ENV, OP_TRADE, OP_TIME, OP_MAX };
enum { PEND_NONE, PEND_CATCH, PEND_DRINK };
static u32 sBaseMask; static int sBaselining;
void G_PreStep(void); void G_CheckInvariants(unsigned char op);

/* raw copy that AddressSanitizer does not check: the snapshot spans global redzones on purpose */
__attribute__((no_sanitize_address, noinline)) static void raw_copy(u32* d, const u32* s, unsigned bytes) {
    unsigned i, n = bytes / 4;
    for (i = 0; i < n; i++) d[i] = s[i];
}

static PlayState* sPlay;
static Player* sPlayer;
static GraphicsContext sGfx;
static u8* sSnapshot;
static unsigned sSnapSize;
static u8* sObjSpace;
static Gfx* sPool;
#define POOL_BYTES 0x40000
static Vtx *sItemVtx, *sMaskVtx, *sCursorVtx, *sQuestVtx;
int gLoose;         /* 1 = allow pause / button presses between starting and finishing a bottle action */
static int sPending, sPendResult, sAfterOob;
static u8 sGiven[256];
int gOobThisCase;

static const u16 sButtons[] = { 0, BTN_START, BTN_A, BTN_B, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_CUP, BTN_Z, BTN_R, BTN_L, 0, 0, 0, 0 };
static const char* sInputNames[] = { "no input", "START", "A", "B", "C-left", "C-down", "C-right", "C-up", "Z", "R", "L",
                                     "stick left", "stick right", "stick up", "stick down" };
#define NUM_INPUTS 15

static void mark_inventory_given(void) {
    int s;
    for (s = 0; s < 48; s++) sGiven[gSaveContext.save.saveInfo.inventory.items[s]] = 1;
    sGiven[ITEM_NONE] = 1;
}

static void init_play(void) {
    Harness_FreeAll();
    memset(sPlay, 0, sizeof(PlayState));
    memset(sPlayer, 0, sizeof(Player));
    memset(&sGfx, 0, sizeof(sGfx));
    sPlay->state.gfxCtx = &sGfx;
    sPlay->actorCtx.actorLists[ACTORCAT_PLAYER].first = &sPlayer->actor;
    sPlayer->actor.category = ACTORCAT_PLAYER;
    sPlay->objectCtx.spaceStart = sObjSpace;
    sPlayer->transformation = GET_PLAYER_FORM;
    sPlayer->heldItemButton = 0;
    Interface_Init(sPlay);      /* real */
    KaleidoSetup_Init(sPlay);   /* real */
    sPending = PEND_NONE;
}

void G_Init(void) {
    sPlay = calloc(1, sizeof(PlayState));
    sPlayer = calloc(1, sizeof(Player));
    sObjSpace = calloc(1, 0x400000);
    sPool = calloc(1, POOL_BYTES);
    gRegEditor = calloc(1, sizeof(RegEditor));
    sItemVtx = calloc(QUAD_ITEM_MAX * 4, sizeof(Vtx));
    sMaskVtx = calloc(QUAD_MASK_MAX * 4, sizeof(Vtx));
    sCursorVtx = calloc(PAUSE_QUAD_CURSOR_MAX * 4, sizeof(Vtx));
    sQuestVtx = calloc(39 * 4, sizeof(Vtx));
    sSnapSize = (_end - __data_start) & ~3u;
    sSnapshot = malloc(sSnapSize);
    raw_copy((u32*)sSnapshot, (u32*)__data_start, sSnapSize);
}

/* kind 0: the game's own new-file save. kind 1: the game's own debug save (everything owned). */
void G_Reset(int kind) {
    raw_copy((u32*)__data_start, (u32*)sSnapshot, sSnapSize); /* restore every static/global of the game code */
    memset(gRegEditor, 0, sizeof(RegEditor));
    memset(&gH, 0, sizeof(gH));
    gH.osTime = 1000000;
    SaveContext_Init();                       /* real */
    if (kind) Sram_InitDebugSave(); else Sram_InitNewSave(); /* real */
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    memset(sGiven, 0, sizeof(sGiven));
    mark_inventory_given();
    init_play();
    sAfterOob = 0;
    gOobThisCase = 0;
    sBaseMask = 0; sBaselining = 1; G_PreStep(); G_CheckInvariants(OP_GIVE); sBaselining = 0;
}
void G_PreStep(void); void G_CheckInvariants(unsigned char op);

static void repoint(Vtx** field, Vtx* exact, unsigned bytes) {
    u8* p = (u8*)*field;
    if (p >= (u8*)sPool && p < (u8*)sPool + POOL_BYTES) { memcpy(exact, p, bytes); *field = exact; }
}

static void player_use(int btn) {
    ItemId item;
    if (sPending != PEND_NONE) {
        if (gLoose) sPlayer->heldItemButton = btn; /* LOOSE assumption, see README */
        return;
    }
    item = Player_GetItemOnButton(sPlay, sPlayer, btn); /* real (z_player_lib.c) */
    if (item >= ITEM_FD) return;
    sPlayer->heldItemButton = btn;
    if (item == ITEM_BOTTLE) { sPending = PEND_CATCH; return; }
    if (item > ITEM_BOTTLE && item <= ITEM_OBABA_DRINK) {
        sPending = PEND_DRINK;
        sPendResult = (item == ITEM_MILK_BOTTLE) ? ITEM_MILK_HALF : ITEM_BOTTLE; /* z_player.c:17786 */
        return;
    }
    switch (item) {
        case ITEM_BOW: case ITEM_BOMB: case ITEM_BOMBCHU: case ITEM_DEKU_STICK: case ITEM_DEKU_NUT:
        case ITEM_MAGIC_BEANS: case ITEM_POWDER_KEG:
            if (AMMO(item) > 0) Inventory_ChangeAmmo(item, -1);
            break;
        case ITEM_BOW_FIRE: case ITEM_BOW_ICE: case ITEM_BOW_LIGHT:
            if (AMMO(ITEM_BOW) > 0 && Magic_Consume(sPlay, 2, MAGIC_CONSUME_NOW)) Inventory_ChangeAmmo(ITEM_BOW, -1);
            break;
        case ITEM_LENS_OF_TRUTH:
            Magic_Consume(sPlay, 0, MAGIC_CONSUME_LENS);
            break;
        default:
            break;
    }
}

static void complete_pending(int a) {
    if (sPending == PEND_CATCH) {
        /* guard copied from z_player.c:17854 */
        if (Player_GetItemOnButton(sPlay, sPlayer, sPlayer->heldItemButton) == ITEM_BOTTLE) {
            u8 it = gHarnessCatchItems[a % gHarnessCatchCount];
            sGiven[it] = 1;
            if (it == ITEM_HOT_SPRING_WATER) sGiven[ITEM_SPRING_WATER] = 1;
            Player_UpdateBottleHeld(sPlay, sPlayer, it, 0); /* real */
        }
    } else if (sPending == PEND_DRINK) {
        sGiven[sPendResult] = 1;
        Player_UpdateBottleHeld(sPlay, sPlayer, sPendResult, 0); /* real; z_player.c:17786 has no guard */
    }
    sPending = PEND_NONE;
}

static void frame(int in) {
    Input* input = CONTROLLER1(&sPlay->state);
    PauseContext* pauseCtx = &sPlay->pauseCtx;
    memset(input, 0, sizeof(Input));
    input->cur.button = input->press.button = sButtons[in];
    if (in == 11) input->rel.stick_x = input->cur.stick_x = -60;
    if (in == 12) input->rel.stick_x = input->cur.stick_x = 60;
    if (in == 13) input->rel.stick_y = input->cur.stick_y = 60;
    if (in == 14) input->rel.stick_y = input->cur.stick_y = -60;

    if (!IS_PAUSED(pauseCtx)) {
        if (sPending == PEND_NONE || gLoose) KaleidoSetup_Update(sPlay); /* real: START opens the menu */
        if (!IS_PAUSED(pauseCtx) && in >= 3 && in <= 6) player_use(in - 3);
    }
    if (IS_PAUSED(pauseCtx)) {
        /* shim of KaleidoScopeCall_Update (z_kaleido_scope_call.c): background prerender is instant */
        if (pauseCtx->state == PAUSE_STATE_OPENING_0) {
            R_PAUSE_BG_PRERENDER_STATE = PAUSE_BG_PRERENDER_READY;
            pauseCtx->mainState = PAUSE_MAIN_STATE_IDLE;
            pauseCtx->savePromptState = PAUSE_SAVEPROMPT_STATE_APPEARING;
            pauseCtx->state = PAUSE_STATE_OPENING_1;
        } else if (pauseCtx->state == PAUSE_STATE_OPENING_1) {
            pauseCtx->state++;
        } else {
            KaleidoScope_Update(sPlay); /* real */
            if ((pauseCtx->state >= PAUSE_STATE_OPENING_3 && pauseCtx->state <= PAUSE_STATE_SAVEPROMPT) ||
                (pauseCtx->state >= PAUSE_STATE_GAMEOVER_3 && pauseCtx->state <= PAUSE_STATE_UNPAUSE_SETUP)) {
                /* the vertex set-up half of KaleidoScope_Draw (real functions, no display lists) */
                sGfx.polyOpa.d = (Gfx*)((u8*)sPool + POOL_BYTES);
                KaleidoScope_SetVertices(sPlay, &sGfx);
                repoint(&pauseCtx->itemVtx, sItemVtx, QUAD_ITEM_MAX * 4 * sizeof(Vtx));
                repoint(&pauseCtx->maskVtx, sMaskVtx, QUAD_MASK_MAX * 4 * sizeof(Vtx));
                repoint(&pauseCtx->cursorVtx, sCursorVtx, PAUSE_QUAD_CURSOR_MAX * 4 * sizeof(Vtx));
                repoint(&pauseCtx->questVtx, sQuestVtx, 39 * 4 * sizeof(Vtx));
                KaleidoScope_UpdateCursorSize(sPlay);
            }
        }
    }
    Interface_Update(sPlay); /* real; z_play.c:1026 calls it every frame, paused or not */
    gH.osTime += 2343750;    /* one 20 fps frame in N64 counter ticks */
}

static int owns(u8 item) { return item < 0x80 && INV_CONTENT(item) == item; }

int G_IsPaused(void) { return IS_PAUSED(&sPlay->pauseCtx); }

/* returns 1 if the action did something, 0 if it was not applicable in the current state */
int G_Step(unsigned char op, unsigned char a, unsigned char b) {
    int paused = IS_PAUSED(&sPlay->pauseCtx);
    int i;
    switch (op % OP_MAX) {
        case OP_FRAME:
            frame(a % NUM_INPUTS);
            for (i = 0; i < (b & 15); i++) frame(0);
            return 1;
        case OP_GIVE:
            if (paused || sPending) return 0;
            a = gHarnessGiItems[a % gHarnessGiCount];
            sGiven[a] = 1;
            if (a == ITEM_HOT_SPRING_WATER) sGiven[ITEM_SPRING_WATER] = 1; /* cools down after the bottle timer */
            Item_Give(sPlay, a); /* real */
            mark_inventory_given(); /* whatever Item_Give put in the inventory counts as given */
            return 1;
        case OP_COMPLETE:
            if (paused || sPending == PEND_NONE) return 0;
            complete_pending(a);
            return 1;
        case OP_FORM: {
            static const u8 maskFor[] = { ITEM_MASK_FIERCE_DEITY, ITEM_MASK_GORON, ITEM_MASK_ZORA, ITEM_MASK_DEKU, ITEM_NONE };
            a %= 5;
            if (paused || sPending || a == GET_PLAYER_FORM) return 0;
            if (a != PLAYER_FORM_HUMAN && !owns(maskFor[a])) return 0;
            gSaveContext.save.playerForm = a; /* z_player.c:7656 */
            sPlayer->transformation = a;
            if (a == PLAYER_FORM_HUMAN) { /* z_player.c:11138-11148 */
                if (gSaveContext.save.equippedMask == PLAYER_MASK_GIANT) gSaveContext.save.equippedMask = PLAYER_MASK_NONE;
                sPlayer->currentMask = gSaveContext.save.equippedMask;
            } else {
                sPlayer->currentMask = a + PLAYER_MASK_FIERCE_DEITY;
                gSaveContext.save.equippedMask = PLAYER_MASK_NONE;
            }
            Inventory_UpdateDeitySwordEquip(sPlay); /* real */
            return 1;
        }
        case OP_MASK: {
            u8 item = ITEM_MASK_TRUTH + a % (ITEM_MASK_GIANT - ITEM_MASK_TRUTH + 1);
            if (paused || sPending || GET_PLAYER_FORM != PLAYER_FORM_HUMAN || !owns(item)) return 0;
            i = PLAYER_MASK_TRUTH + (item - ITEM_MASK_TRUTH);
            sPlayer->currentMask = (sPlayer->currentMask == i) ? PLAYER_MASK_NONE : i;
            gSaveContext.save.equippedMask = sPlayer->currentMask;
            return 1;
        }
        case OP_HEALTH:
            if (paused) return 0;
            Health_ChangeBy(sPlay, (s8)a); /* real */
            return 1;
        case OP_MAGIC: {
            static const s16 types[] = { MAGIC_CONSUME_NOW, MAGIC_CONSUME_LENS, MAGIC_CONSUME_WAIT_PREVIEW,
                                         MAGIC_CONSUME_GORON_ZORA, MAGIC_CONSUME_GIANTS_MASK, MAGIC_CONSUME_DEITY_BEAM };
            if (paused) return 0;
            if (a & 0x80) Magic_Add(sPlay, a & 0x7F); else Magic_Consume(sPlay, a % 13, types[b % 6]); /* real */
            return 1;
        }
        case OP_SOT:
            if (paused || sPending) return 0;
            Sram_SaveEndOfCycle(sPlay); /* real */
            gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
            gSaveContext.save.equippedMask = PLAYER_MASK_NONE;
            mark_inventory_given();
            init_play(); /* the scene reloads after the song */
            return 1;
        case OP_ENV:
            if (paused) return 0;
            switch (a % 3) {
                case 0: sPlayer->stateFlags1 ^= PLAYER_STATE1_800000; gHorseIsMounted = !gHorseIsMounted; break;
                case 1: gH.envHazard = b % 5; break;
                case 2: sPlayer->actor.speed = (b & 1) ? 4.0f : 0.0f; break;
            }
            return 1;
        case OP_TRADE: {
            u8 item = ITEM_MOONS_TEAR + a % (ITEM_PENDANT_OF_MEMORIES - ITEM_MOONS_TEAR + 1);
            if (paused || sPending || !owns(item)) return 0;
            Inventory_DeleteItem(item, SLOT(item)); /* real; the call shape NPC actors use */
            return 1;
        }
        case OP_TIME:
            if (paused) return 0;
            gH.osTime += (unsigned long long)(a % 90) * 46875000ULL;
            return 1;
    }
    return 0;
}

int G_Describe(char* buf, int n, unsigned char op, unsigned char a, unsigned char b) {
    switch (op % OP_MAX) {
        case OP_FRAME: return snprintf(buf, n, "frame: %s, then %d idle frame(s)", sInputNames[a % NUM_INPUTS], b & 15);
        case OP_GIVE: return snprintf(buf, n, "receive item 0x%02X (GetItem table entry %d)", gHarnessGiItems[a % gHarnessGiCount], a % gHarnessGiCount);
        case OP_COMPLETE: return snprintf(buf, n, "bottle action finishes (catch choice %d = item 0x%02X)", a % gHarnessCatchCount, gHarnessCatchItems[a % gHarnessCatchCount]);
        case OP_FORM: return snprintf(buf, n, "transform to form %d (0=Fierce Deity 1=Goron 2=Zora 3=Deku 4=Human)", a % 5);
        case OP_MASK: return snprintf(buf, n, "toggle mask item 0x%02X", ITEM_MASK_TRUTH + a % (ITEM_MASK_GIANT - ITEM_MASK_TRUTH + 1));
        case OP_HEALTH: return snprintf(buf, n, "health change %d", (s8)a);
        case OP_MAGIC: return (a & 0x80) ? snprintf(buf, n, "magic add %d", a & 0x7F) : snprintf(buf, n, "magic consume %d type-index %d", a % 13, b % 6);
        case OP_SOT: return snprintf(buf, n, "Song of Time reset (Sram_SaveEndOfCycle)");
        case OP_ENV: return snprintf(buf, n, "environment: %s %d", (a % 3) == 0 ? "toggle horse" : (a % 3) == 1 ? "hazard" : "moving", b % 5);
        case OP_TRADE: return snprintf(buf, n, "NPC takes trade item 0x%02X", ITEM_MOONS_TEAR + a % (ITEM_PENDANT_OF_MEMORIES - ITEM_MOONS_TEAR + 1));
        case OP_TIME: return snprintf(buf, n, "%d seconds pass", a % 90);
    }
    return 0;
}

/* ---------------- invariants ---------------- */
typedef struct Shadow {
    u32 questItems, upgrades;
    u16 equipment;
    u8 dungeonItems[10], bottleCount;
    u8 weekEventReg[100];
} Shadow;
static Shadow sShadow;

static void take_shadow(Shadow* s) {
    int i;
    s->questItems = gSaveContext.save.saveInfo.inventory.questItems;
    s->upgrades = gSaveContext.save.saveInfo.inventory.upgrades;
    s->equipment = gSaveContext.save.saveInfo.equips.equipment;
    memcpy(s->dungeonItems, gSaveContext.save.saveInfo.inventory.dungeonItems, 10);
    memcpy(s->weekEventReg, gSaveContext.save.saveInfo.weekEventReg, 100);
    s->bottleCount = 0;
    for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) s->bottleCount += gSaveContext.save.saveInfo.inventory.items[i] != ITEM_NONE;
}
void G_PreStep(void) { take_shadow(&sShadow); }

/* invariants the starting save itself breaks (the debug save does) are not counted */
#define VIOL(id, val, name) do { if (sBaselining) sBaseMask |= 1u << (id); else if (!(sBaseMask & (1u << (id)))) \
    Hit_Record(HIT_INVARIANT, gOobThisCase ? "invariant(after-OOB)" : "invariant", id, 0, (long)(val), name); } while (0)

void G_CheckInvariants(unsigned char op) {
    Shadow now;
    int s, btn;
    u8* items = gSaveContext.save.saveInfo.inventory.items;
    op %= OP_MAX;
    take_shadow(&now);
    for (s = 0; s < 48; s++) {
        u8 it = items[s];
        if (it == ITEM_NONE) continue;
        if (s >= SLOT_BOTTLE_1 && s <= SLOT_BOTTLE_6) {
            if (it < ITEM_BOTTLE || it > ITEM_OBABA_DRINK) VIOL(1, (s << 8) | it, "non-bottle item in a bottle slot (slot<<8|item)");
        } else if (it >= ITEM_SWORD_KOKIRI || gItemSlots[it] != s) {
            VIOL(2, (s << 8) | it, "item in a slot it cannot occupy (slot<<8|item)");
        }
        if (!sGiven[it]) VIOL(3, (s << 8) | it, "inventory holds an item that was never given (slot<<8|item)");
    }
    if (AMMO(ITEM_DEKU_STICK) > CUR_CAPACITY(UPG_DEKU_STICKS) && INV_CONTENT(ITEM_DEKU_STICK) == ITEM_DEKU_STICK) VIOL(4, AMMO(ITEM_DEKU_STICK), "deku stick ammo above capacity");
    if (AMMO(ITEM_DEKU_NUT) > CUR_CAPACITY(UPG_DEKU_NUTS) && INV_CONTENT(ITEM_DEKU_NUT) == ITEM_DEKU_NUT) VIOL(5, AMMO(ITEM_DEKU_NUT), "deku nut ammo above capacity");
    if (AMMO(ITEM_BOMB) > CUR_CAPACITY(UPG_BOMB_BAG)) VIOL(6, AMMO(ITEM_BOMB), "bomb ammo above capacity");
    if (AMMO(ITEM_BOMBCHU) > CUR_CAPACITY(UPG_BOMB_BAG)) VIOL(7, AMMO(ITEM_BOMBCHU), "bombchu ammo above capacity");
    if (AMMO(ITEM_BOW) > CUR_CAPACITY(UPG_QUIVER)) VIOL(8, AMMO(ITEM_BOW), "arrow ammo above capacity");
    for (s = 0; s < 24; s++) if (gSaveContext.save.saveInfo.inventory.ammo[s] < 0) VIOL(9, (s << 8) | (u8)gSaveContext.save.saveInfo.inventory.ammo[s], "negative ammo (slot<<8|ammo)");
    for (btn = EQUIP_SLOT_C_LEFT; btn <= EQUIP_SLOT_C_RIGHT; btn++) {
        u8 it = BUTTON_ITEM_EQUIP(0, btn), sl = C_SLOT_EQUIP(0, btn);
        if (it == ITEM_NONE) continue;
        if (sl >= 48) { VIOL(10, (btn << 16) | (sl << 8) | it, "C button holds an item but its slot is out of range (btn<<16|slot<<8|item)"); continue; }
        if (items[sl] != it && !(it >= ITEM_BOW_FIRE && it <= ITEM_BOW_LIGHT && items[SLOT_BOW] == ITEM_BOW))
            VIOL(11, (btn << 16) | (items[sl] << 8) | it, "C button holds an item that is not in its inventory slot (btn<<16|slotItem<<8|item)");
    }
    if (op != OP_GIVE && op != OP_SOT) {
        if (now.questItems != sShadow.questItems) VIOL(12, now.questItems ^ sShadow.questItems, "quest items changed without a give (xor mask)");
        if (now.upgrades != sShadow.upgrades) VIOL(13, now.upgrades ^ sShadow.upgrades, "upgrades changed without a give (xor mask)");
        if (now.equipment != sShadow.equipment) VIOL(14, now.equipment ^ sShadow.equipment, "sword/shield equipment changed without a give (xor mask)");
        if (memcmp(now.dungeonItems, sShadow.dungeonItems, 10)) VIOL(15, 0, "dungeon items changed without a give");
        if (now.bottleCount != sShadow.bottleCount) VIOL(16, (sShadow.bottleCount << 8) | now.bottleCount, "number of bottles changed without a give (before<<8|after)");
        if (memcmp(now.weekEventReg, sShadow.weekEventReg, 100)) VIOL(17, 0, "weekEventReg changed by an inventory action");
    }
    if (gSaveContext.save.saveInfo.playerData.health > gSaveContext.save.saveInfo.playerData.healthCapacity) VIOL(18, gSaveContext.save.saveInfo.playerData.health, "health above capacity");
    if (gSaveContext.save.saveInfo.playerData.rupees > CUR_CAPACITY(UPG_WALLET)) VIOL(19, gSaveContext.save.saveInfo.playerData.rupees, "rupees above wallet capacity");
    if (gSaveContext.save.saveInfo.playerData.magic > gSaveContext.magicCapacity + 0x30 && gSaveContext.magicCapacity != 0) VIOL(20, gSaveContext.save.saveInfo.playerData.magic, "magic far above capacity");
    {
        u8 b = BUTTON_ITEM_EQUIP(CUR_FORM, EQUIP_SLOT_B);
        if (!(b == ITEM_NONE || (b >= ITEM_SWORD_KOKIRI && b <= ITEM_SWORD_DEITY) || b == ITEM_SWORD_GREAT_FAIRY || b == ITEM_BOW ||
              b == ITEM_DEKU_NUT || b >= ITEM_FD))
            VIOL(21, (CUR_FORM << 8) | b, "B button holds an unusual item (form<<8|item)");
    }
}

int G_DumpState(char* buf, int n) {
    int o = 0, s;
    o += snprintf(buf + o, n - o, "form=%d B=%02X C=[%02X %02X %02X] Cslots=[%02X %02X %02X] items=", GET_PLAYER_FORM,
                  BUTTON_ITEM_EQUIP(CUR_FORM, 0), BUTTON_ITEM_EQUIP(0, 1), BUTTON_ITEM_EQUIP(0, 2), BUTTON_ITEM_EQUIP(0, 3),
                  C_SLOT_EQUIP(0, 1), C_SLOT_EQUIP(0, 2), C_SLOT_EQUIP(0, 3));
    for (s = 0; s < 48 && o < n - 4; s++) o += snprintf(buf + o, n - o, "%02X ", gSaveContext.save.saveInfo.inventory.items[s]);
    return o;
}
