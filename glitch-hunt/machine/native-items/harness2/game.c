/* Game-facing half of the full-player harness. A case is a list of player-level actions: controller input, walking
 * into a room with one NPC, a catchable thing or a gift in reach, damage, time. Every frame runs the game's own
 * Play_UpdateMain (player, actors, collision, text boxes, pause menu, HUD) unchanged. */
#include "global.h"
#include "z64horse.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
#include "harness.h"
#include "hits.h"
#include "z64item.h"
#include "z_en_item00.h"
#include "oracle_ids.h"

extern void* malloc(unsigned int);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int memcmp(const void*, const void*, unsigned int);
extern int snprintf(char*, unsigned int, const char*, ...);
extern char __data_start[], _end[];

void Play_UpdateMain(PlayState* play);
void KaleidoScope_Update(PlayState* play);
void KaleidoScope_SetVertices(PlayState* play, GraphicsContext* gfxCtx);
void KaleidoScope_UpdateCursorSize(PlayState* play);
void KaleidoSetup_Init(PlayState* play);
void SaveContext_Init(void);
void Sram_InitNewSave(void);
void Sram_InitDebugSave(void);
void Sram_SaveEndOfCycle(PlayState* play);
void Message_DrawMain(PlayState* play, Gfx** gfxP);
void World_Init(void);
void Harness_SeedRand(u32 s);
void CutsceneManager_Init(PlayState* play, CutsceneEntry* list, s16 n);
extern MessageTableEntry* gHarnessTextTable; extern f32 gHarnessFloorY;
void Player_Init(Actor* thisx, PlayState* play);
void Player_Update(Actor* thisx, PlayState* play);
void Player_Destroy(Actor* thisx, PlayState* play);
void PlayerCall_Init(Actor* a, PlayState* p) { Player_Init(a, p); }       /* z_player_call.c only loads the overlay */
void PlayerCall_Update(Actor* a, PlayState* p) { Player_Update(a, p); }
void PlayerCall_Destroy(Actor* a, PlayState* p) { Player_Destroy(a, p); }
void PlayerCall_Draw(Actor* a, PlayState* p) {}

PlayState* sPlay;
static GraphicsContext sGfx;
static u8 *sSnapshot, *sObjSpace;
static unsigned sSnapSize;
static Gfx *sPool, *sMsgGfx;
#define POOL_BYTES 0x40000
#define MSG_GFX 0x80000
static Vtx *sItemVtx, *sMaskVtx, *sCursorVtx, *sQuestVtx;
int gOobThisCase, gSeeded;
static u8 sGiven[256];
static int sGives, sBottleGives, sScene, sVariant, sKind, sInNpc;
static u32 sBaseMask; static int sBaselining;
static unsigned long sFrames;
static ActorEntry sPlayerEntry = { ACTOR_PLAYER, { 0, 0, 0 }, { 0, 0, 0 }, 0x0BFF } /* PLAYER_START_MODE_B: standing, in control */;
static CutsceneEntry sCsList[24];
void G_CheckInvariants(unsigned char op);

/* ---- actor table: only what we compile exists ---- */
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
ActorId gMaxActorId;
void ActorOverlayTable_Init(void) { gMaxActorId = ACTOR_ID_MAX; }
extern ActorProfile En_Item00_Profile, En_Trt_Profile, En_Fsn_Profile, En_Kgy_Profile, En_Stone_heishi_Profile, En_Talk_Gibud_Profile,
    En_Akindonuts_Profile, En_Sellnuts_Profile, En_Js_Profile, En_Thiefbird_Profile, En_Tru_Profile, En_Ossan_Profile, En_Sob1_Profile, En_GirlA_Profile;
ActorProfile Player_Profile_H = { ACTOR_PLAYER, ACTORCAT_PLAYER, 0x86000035 & 0x7FFFFFFF, GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, PlayerCall_Draw };

/* Stand-in for bugs, fish, water, fairies...: real ones do exactly this offer every frame, and vanish once caught */
typedef struct { Actor actor; s16 gi; } Prop;
static void Prop_Init(Actor* a, PlayState* play) { ((Prop*)a)->gi = GI_MAX; }
static void Prop_Destroy(Actor* a, PlayState* play) {}
static void Prop_Update(Actor* a, PlayState* play) {
    if (Actor_HasParent(a, play)) { Actor_Kill(a); return; }
    Actor_OfferGetItem(a, play, ((Prop*)a)->gi, 200.0f, 200.0f);
}
static ActorProfile sPropProfiles[13];
static const struct { s16 id, params; u8 item; const char* name; } sCatch[] = {
    { ACTOR_EN_ELF, 2, ITEM_FAIRY, "fairy" }, { ACTOR_EN_FISH, 0, ITEM_FISH, "fish" }, { ACTOR_EN_INSECT, 0, ITEM_BUG, "bug" },
    { ACTOR_EN_TEST5, 0, ITEM_SPRING_WATER, "spring water" }, { ACTOR_BG_GORON_OYU, 0, ITEM_HOT_SPRING_WATER, "hot spring water" },
    { ACTOR_EN_ZORAEGG, 0, ITEM_ZORA_EGG, "Zora egg" }, { ACTOR_EN_DNP, 0, ITEM_DEKU_PRINCESS, "Deku princess" },
    { ACTOR_EN_OT, 0, ITEM_SEAHORSE, "seahorse" }, { ACTOR_OBJ_KINOKO, 0, ITEM_MUSHROOM, "mushroom" },
    { ACTOR_EN_POH, 0, ITEM_POE, "poe" }, { ACTOR_EN_BIGPO, 0, ITEM_BIG_POE, "big poe" },
};
static ActorProfile sGiftProfile = { ACTOR_EN_A_OBJ, ACTORCAT_PROP, 0x10, GAMEPLAY_KEEP, sizeof(Prop), Prop_Init, Prop_Destroy, Prop_Update, NULL };

/* ---- rooms ---- */
#define WE(x) (x)
/* Link's and the NPC's places are where the actor's own code expects them (shops test Link's exact position) */
typedef struct { s16 actor, scene, params, nParams; s16 lx, ly, lz; s32 lyaw; s16 nx, nz; s32 nyaw; u16 flags[6]; const char* name; } HRoom;
static const HRoom sRooms[] = {
    { -1, SCENE_00KEIKOKU, 0, 1, 0, 0, 0, 0, 0, 0, 0, { 0 }, "field, nobody there" },
    { ACTOR_EN_TRT, SCENE_WITCH_SHOP, 0, 1, -38, 0, 5, 0x8000, -38, -60, 0, { WEEKEVENTREG_TALKED_KOUME_INJURED, WEEKEVENTREG_RECEIVED_KOTAKE_BOTTLE, WEEKEVENTREG_RECEIVED_RED_POTION_FOR_KOUME, WEEKEVENTREG_SAVED_KOUME, WEEKEVENTREG_GAVE_KOTAKE_MUSHROOM, 0 }, "Kotake's potion shop" },
    { ACTOR_EN_FSN, SCENE_AYASHIISHOP, 0, 1, 0, 10, -28, 0x8000, 0, -80, 0, { WEEKEVENTREG_RECOVERED_STOLEN_BOMB_BAG, 0 }, "Curiosity Shop" },
    { ACTOR_EN_KGY, SCENE_KAJIYA, 0, 1, 0, 0, 0, 0, 0, 60, 0x8000, { WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE, 0 }, "Smithy" },
    { ACTOR_EN_STONE_HEISHI, SCENE_00KEIKOKU, 0, 1, 0, 0, 0, 0, 0, 50, 0x8000, { WEEKEVENTREG_41_40, 0 }, "stone soldier" },
    { ACTOR_EN_TALK_GIBUD, SCENE_REDEAD, 0, 10, 0, 0, 0, 0, 0, 60, 0x8000, { 0 }, "Gibdo in the well" },
    { ACTOR_EN_THIEFBIRD, SCENE_00KEIKOKU, 0, 1, 0, 0, 0, 0, 0, 120, 0x8000, { 0 }, "Takkuri" },
    { ACTOR_EN_TRU, SCENE_20SICHITAI, 0, 1, 0, 0, 0, 0, 0, 60, 0x8000, { WEEKEVENTREG_TALKED_KOUME_INJURED, 0 }, "Koume in the woods" },
    { ACTOR_EN_AKINDONUTS, SCENE_CLOCKTOWER, 0, 4, 0, 0, 0, 0, 0, 60, 0x8000, { 0 }, "business scrub (deed swaps)" },
    { ACTOR_EN_SELLNUTS, SCENE_CLOCKTOWER, 0, 1, 0, 0, 0, 0, 0, 60, 0x8000, { 0 }, "business scrub (Clock Town, Moon's Tear)" },
    { ACTOR_EN_JS, SCENE_SOUGEN, 1, 8, 0, 0, 0, 0, 0, 60, 0x8000, { 0 }, "moon child" },
    { ACTOR_EN_SOB1, SCENE_BOMYA, 2, 1, 170, 0, 110, 0x8000, 170, 50, 0, { 0 }, "Bomb Shop" },
    { ACTOR_EN_SOB1, SCENE_GORONSHOP, 1, 1, -107, 0, -10, 0x8000, -107, -70, 0, { WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE, 0 }, "Goron shop" },
    { ACTOR_EN_SOB1, SCENE_33ZORACITY, 0, 1, 1200, 0, 370, 0x8000, 1200, 310, 0, { 0 }, "Zora shop" },
    { ACTOR_EN_OSSAN, SCENE_8ITEMSHOP, 1, 1, 0, 0, -75, 0x8000, 0, -130, 0, { 0 }, "Trading Post" },
    { -1, SCENE_BOWLING, 0, 1, 0, 0, 0, 0, 0, 0, 0, { 0 }, "Honey & Darling's shop, nobody there" },
    { -1, SCENE_SYATEKI_MIZU, 0, 1, 0, 0, 0, 0, 0, 0, 0, { 0 }, "Town Shooting Gallery, nobody there" },
    { -1, SCENE_F01, 0, 1, 0, 0, 0, 0, 0, 0, 0, { 0 }, "Romani Ranch, nobody there" },
};
#define NUM_ROOMS ARRAY_COUNT(sRooms)
static Path sPaths[32]; static Vec3s sPathPts[4] = { { 0, 0, 60 }, { 0, 0, 80 }, { 0, 0, 100 }, { 0, 0, 120 } };

__attribute__((no_sanitize_address, noinline)) static void raw_copy(u32* d, const u32* s, unsigned bytes) {
    unsigned i, n = bytes / 4;
    for (i = 0; i < n; i++) d[i] = s[i];
}
static void mark_inventory_given(void) {
    int s;
    for (s = 0; s < 48; s++) sGiven[gSaveContext.save.saveInfo.inventory.items[s]] = 1;
    sGiven[ITEM_NONE] = 1; sGiven[ITEM_BOTTLE] = 1;
}

static Actor* room_actor(void) {
    const HRoom* r = &sRooms[sScene]; Actor* a; int c;
    if (r->actor < 0) return NULL;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = sPlay->actorCtx.actorLists[c].first; a != NULL; a = a->next) if (a->id == r->actor) return a;
    return NULL;
}

/* A scene load: the same init calls, in the same order, as Play_Init makes for these systems */
static void enter_room(int room, int variant) {
    const HRoom* r; int i;
    sScene = room % NUM_ROOMS; sVariant = variant; r = &sRooms[sScene];
    Harness_FreeAll();
    memset(sPlay, 0, sizeof(PlayState));
    memset(&sGfx, 0, sizeof(sGfx));
    sPlay->state.gfxCtx = &sGfx; sPlay->state.framerateDivisor = 3; sPlay->state.running = 1;
    sPlay->sceneId = r->scene;
    sPlay->objectCtx.spaceStart = sObjSpace;
    sPlay->objectCtx.mainKeepSlot = Object_GetSlot(&sPlay->objectCtx, GAMEPLAY_KEEP);
    sPlay->objectCtx.subKeepSlot = sPlay->objectCtx.mainKeepSlot;
    sPlay->sceneSegment = sObjSpace;
    gSegments[4] = gSegments[5] = OS_K0_TO_PHYSICAL(sPlay->objectCtx.slots[sPlay->objectCtx.mainKeepSlot].segment); /* Object_InitContext */
    gActorOverlayTable[ACTOR_PLAYER].profile->objectId = gPlayerFormObjectIds[GET_PLAYER_FORM]; /* Scene_CommandSpawnList */
    Object_SpawnPersistent(&sPlay->objectCtx, gPlayerFormObjectIds[GET_PLAYER_FORM]);
    sPlay->cameraPtrs[0] = &sPlay->mainCamera; sPlay->mainCamera.play = sPlay; sPlay->activeCamId = 0;
    for (i = 0; i < 32; i++) { sPaths[i].count = 4; sPaths[i].additionalPathIndex = 255; sPaths[i].customValue = -1; sPaths[i].points = sPathPts; }
    sPlay->setupPathList = sPaths;
    CollisionCheck_InitContext(sPlay, &sPlay->colChkCtx);
    CutsceneManager_Init(sPlay, sCsList, ARRAY_COUNT(sCsList));
    KaleidoSetup_Init(sPlay);
    Message_Init(sPlay);
    sPlay->msgCtx.messageTableNES = gHarnessTextTable;
    Interface_Init(sPlay);
    sPlayerEntry.pos.x = r->lx; sPlayerEntry.pos.y = r->ly; sPlayerEntry.pos.z = r->lz; gHarnessFloorY = r->ly;
    sPlayerEntry.rot.y = (((r->lyaw * 360) / 0x10000) << 7) | 0x7F;
    sPlay->linkActorEntry = &sPlayerEntry;
    for (i = 0; i < 6; i++) if (r->flags[i] != 0 && (variant >> i) & 1) SET_WEEKEVENTREG(r->flags[i]);
    if (r->actor == ACTOR_EN_TALK_GIBUD) gSaveContext.save.equippedMask = (INV_CONTENT(ITEM_MASK_GIBDO) == ITEM_MASK_GIBDO && GET_PLAYER_FORM == PLAYER_FORM_HUMAN) ? PLAYER_MASK_GIBDO : gSaveContext.save.equippedMask;
    Actor_InitContext(sPlay, &sPlay->actorCtx, sPlay->linkActorEntry);
    if (r->actor >= 0) {
        Actor* a = Actor_Spawn(&sPlay->actorCtx, sPlay, r->actor, r->nx, r->actor == ACTOR_EN_THIEFBIRD ? 60.0f : r->ly, r->nz, 0, r->nyaw, 0, r->params + (variant >> 2) % r->nParams);
        if (a != NULL) a->csId = 2;
        if (r->actor == ACTOR_EN_STONE_HEISHI) sPlay->actorCtx.lensMaskSize = LENS_MASK_ACTIVE_SIZE;
    }
}

void G_Init(void) {
    int i;
    sPlay = calloc(1, sizeof(PlayState));
    sObjSpace = calloc(1, 0x400000);
    sPool = calloc(1, POOL_BYTES); sMsgGfx = calloc(1, MSG_GFX);
    gRegEditor = calloc(1, sizeof(RegEditor));
    sItemVtx = calloc(QUAD_ITEM_MAX * 4, sizeof(Vtx)); sMaskVtx = calloc(QUAD_MASK_MAX * 4, sizeof(Vtx));
    sCursorVtx = calloc(PAUSE_QUAD_CURSOR_MAX * 4, sizeof(Vtx)); sQuestVtx = calloc(39 * 4, sizeof(Vtx));
    World_Init();
    for (i = 0; i < ARRAY_COUNT(sCsList); i++) { /* invented manual cutscenes: they last until the actor stops them */
        sCsList[i].priority = 10; sCsList[i].length = -1; sCsList[i].csCamId = -1; sCsList[i].scriptIndex = -1;
        sCsList[i].additionalCsId = i + 1 < ARRAY_COUNT(sCsList) ? i + 1 : -1; sCsList[i].customValue = 255; sCsList[i].hudVisibility = -1;
    }
    for (i = 0; i < ARRAY_COUNT(sCatch); i++) {
        ActorProfile p = { 0, ACTORCAT_MISC, 0x10, GAMEPLAY_KEEP, sizeof(Prop), Prop_Init, Prop_Destroy, Prop_Update, NULL };
        p.id = sCatch[i].id; sPropProfiles[i] = p; gActorOverlayTable[p.id].profile = &sPropProfiles[i];
    }
    gActorOverlayTable[ACTOR_PLAYER].profile = &Player_Profile_H; gActorOverlayTable[ACTOR_EN_A_OBJ].profile = &sGiftProfile;
    gActorOverlayTable[ACTOR_EN_ITEM00].profile = &En_Item00_Profile; gActorOverlayTable[ACTOR_EN_TRT].profile = &En_Trt_Profile;
    gActorOverlayTable[ACTOR_EN_FSN].profile = &En_Fsn_Profile; gActorOverlayTable[ACTOR_EN_KGY].profile = &En_Kgy_Profile;
    gActorOverlayTable[ACTOR_EN_STONE_HEISHI].profile = &En_Stone_heishi_Profile; gActorOverlayTable[ACTOR_EN_TALK_GIBUD].profile = &En_Talk_Gibud_Profile;
    gActorOverlayTable[ACTOR_EN_AKINDONUTS].profile = &En_Akindonuts_Profile; gActorOverlayTable[ACTOR_EN_SELLNUTS].profile = &En_Sellnuts_Profile;
    gActorOverlayTable[ACTOR_EN_JS].profile = &En_Js_Profile; gActorOverlayTable[ACTOR_EN_THIEFBIRD].profile = &En_Thiefbird_Profile;
    gActorOverlayTable[ACTOR_EN_TRU].profile = &En_Tru_Profile; gActorOverlayTable[ACTOR_EN_OSSAN].profile = &En_Ossan_Profile;
    gActorOverlayTable[ACTOR_EN_GIRLA].profile = &En_GirlA_Profile; gActorOverlayTable[ACTOR_EN_SOB1].profile = &En_Sob1_Profile;
    sSnapSize = (_end - __data_start) & ~3u;
    sSnapshot = malloc(sSnapSize);
    raw_copy((u32*)sSnapshot, (u32*)__data_start, sSnapSize);
}

/* ---- starting saves, built with the game's own Item_Give in an order the game allows ---- */
void __real_Item_Give(PlayState* play, u8 item);
static void give(u8 item) { __real_Item_Give(sPlay, item); }
static void c_button(int btn, u8 item, u8 slot) { BUTTON_ITEM_EQUIP(0, btn) = item; C_SLOT_EQUIP(0, btn) = slot; }
static void build_save(int kind) {
    static const u8 early[] = { ITEM_OCARINA_OF_TIME, ITEM_BOMB_BAG_20, ITEM_MASK_DEKU, ITEM_DEKU_NUT, ITEM_DEKU_STICK, ITEM_LONGSHOT /* = bottle with red potion */, ITEM_LONGSHOT };
    static const u8 late[] = { ITEM_OCARINA_OF_TIME, ITEM_BOW, ITEM_ARROW_FIRE, ITEM_ARROW_ICE, ITEM_ARROW_LIGHT, ITEM_BOMB_BAG_20, ITEM_BOMBCHUS_10, ITEM_DEKU_NUT, ITEM_DEKU_STICK,
        ITEM_MAGIC_BEANS, ITEM_POWDER_KEG, ITEM_PICTOGRAPH_BOX, ITEM_LENS_OF_TRUTH, ITEM_HOOKSHOT, ITEM_SWORD_GREAT_FAIRY, ITEM_LONGSHOT, ITEM_LONGSHOT, ITEM_LONGSHOT, ITEM_LONGSHOT };
    int i;
    if (kind == 0) return;
    if (kind == 3) return; /* debug save */
    gSaveContext.save.saveInfo.playerData.isMagicAcquired = true; gSaveContext.save.saveInfo.playerData.magicLevel = 0;
    gSaveContext.save.saveInfo.playerData.magic = MAGIC_NORMAL_METER; gSaveContext.save.saveInfo.playerData.rupees = 50;
    gSaveContext.save.saveInfo.playerData.healthCapacity = 0x60; gSaveContext.save.saveInfo.playerData.health = 0x60;
    if (kind == 1) for (i = 0; i < ARRAY_COUNT(early); i++) give(early[i]);
    else {
        for (i = 0; i < ARRAY_COUNT(late); i++) give(late[i]);
        for (i = ITEM_MASK_DEKU; i <= ITEM_MASK_GIANT; i++) if (i != ITEM_MASK_FIERCE_DEITY) give(i);
        gSaveContext.save.saveInfo.playerData.owlActivationFlags = 0x3FF;
    }
    /* two of the bottles were drunk */
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_BOTTLE;
    if (kind == 2) gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_4] = ITEM_BOTTLE;
    c_button(EQUIP_SLOT_C_LEFT, gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1], SLOT_BOTTLE_1);
    c_button(EQUIP_SLOT_C_DOWN, gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_2], SLOT_BOTTLE_2);
    if (kind == 1) c_button(EQUIP_SLOT_C_RIGHT, ITEM_MASK_DEKU, SLOT_MASK_DEKU); else c_button(EQUIP_SLOT_C_RIGHT, ITEM_BOW, SLOT_BOW);
}

void G_Reset(int kind) {
    raw_copy((u32*)__data_start, (u32*)sSnapshot, sSnapSize);
    memset(gRegEditor, 0, sizeof(RegEditor));
    memset(&gH, 0, sizeof(gH));
    gH.osTime = 1000000;
    Harness_SeedRand(1);
    kind &= 3; sKind = kind;
    SaveContext_Init();
    if (kind == 3) Sram_InitDebugSave(); else Sram_InitNewSave();
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.cutsceneIndex = 0; gSaveContext.nextCutsceneIndex = 0xFFEF; gSaveContext.save.entrance = ENTRANCE(TERMINA_FIELD, 0);
    gSaveContext.save.day = 1; gSaveContext.save.time = CLOCK_TIME(12, 0); gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.hudVisibility = HUD_VISIBILITY_ALL; gSaveContext.nextHudVisibility = HUD_VISIBILITY_ALL;
    sGives = sBottleGives = 0;
    enter_room(0, 0);
    build_save(kind);
    memset(sGiven, 0, sizeof(sGiven));
    mark_inventory_given();
    enter_room(0, 0);
    gOobThisCase = 0;
    sBaseMask = 0; sBaselining = 1; G_CheckInvariants(0); sBaselining = 0;
}

/* ---- hooks: where items legitimately come from ---- */
static int is_bottle(u8 it) { return it >= ITEM_BOTTLE && it <= ITEM_OBABA_DRINK; }
void __wrap_Item_Give(PlayState* play, u8 item) { sGives++; sGiven[item] = 1; __real_Item_Give(play, item); mark_inventory_given(); }
void __real_Inventory_UpdateBottleItem(PlayState* play, u8 item, u8 btn);
void __wrap_Inventory_UpdateBottleItem(PlayState* play, u8 item, u8 btn) {
    u8 slot = GET_CUR_FORM_BTN_SLOT(btn), held = GET_CUR_FORM_BTN_ITEM(btn);
    u8 old = slot < 48 ? gSaveContext.save.saveInfo.inventory.items[slot] : 0xFF;
    if (slot < SLOT_BOTTLE_1 || slot > SLOT_BOTTLE_6)
        Hit_Record(HIT_INVARIANT, "oracle", O_BOTTLE_WRITE_SLOT, slot, (slot << 16) | (old << 8) | item, "bottle contents written to an inventory slot that is not a bottle slot (slot<<16|item there<<8|written item)");
    else if (!is_bottle(old))
        Hit_Record(HIT_INVARIANT, "oracle", O_BOTTLE_WRITE_EMPTY, slot, (slot << 16) | (old << 8) | item, "bottle contents written to a bottle slot that held no bottle: a new bottle appears (slot<<16|item there<<8|written item)");
    if (!is_bottle(held))
        Hit_Record(HIT_INVARIANT, "oracle", O_BOTTLE_WRITE_HELD, held, (btn << 16) | (held << 8) | item, "bottle contents written over a C button that does not hold a bottle (btn<<16|item on button<<8|written item)");
    if (is_bottle(item)) sGiven[item] = 1;
    if (item == ITEM_HOT_SPRING_WATER) sGiven[ITEM_SPRING_WATER] = 1;
    __real_Inventory_UpdateBottleItem(play, item, btn);
}
void __real_Inventory_DeleteItem(s16 item, s16 slot);
void __wrap_Inventory_DeleteItem(s16 item, s16 slot) {
    if (slot < 0 || slot >= 48) Hit_Record(HIT_INVARIANT, "oracle", O_DELETE_SLOT, 0, (slot << 8) | (u8)item, "item deleted from a slot outside the inventory");
    __real_Inventory_DeleteItem(item, slot);
}

/* ---- one frame ---- */
static void repoint(Vtx** field, Vtx* exact, unsigned bytes) {
    u8* p = (u8*)*field;
    if (p >= (u8*)sPool && p < (u8*)sPool + POOL_BYTES) { memcpy(exact, p, bytes); *field = exact; }
}
/* same transitions as z_kaleido_scope_call.c, with the background picture ready at once */
void KaleidoScopeCall_Update(PlayState* play) {
    PauseContext* pauseCtx = &play->pauseCtx;
    if (pauseCtx->state == PAUSE_STATE_OPENING_0 || pauseCtx->state == PAUSE_STATE_OWL_WARP_0) {
        R_PAUSE_BG_PRERENDER_STATE = PAUSE_BG_PRERENDER_READY;
        pauseCtx->mainState = PAUSE_MAIN_STATE_IDLE; pauseCtx->savePromptState = PAUSE_SAVEPROMPT_STATE_APPEARING;
        pauseCtx->state = (pauseCtx->state & 0xFFFF) + 1;
    } else if (pauseCtx->state == PAUSE_STATE_OPENING_1 || pauseCtx->state == PAUSE_STATE_OWL_WARP_1) {
        pauseCtx->state++;
    } else {
        KaleidoScope_Update(play);
        if ((pauseCtx->state >= PAUSE_STATE_OPENING_3 && pauseCtx->state <= PAUSE_STATE_SAVEPROMPT) ||
            (pauseCtx->state >= PAUSE_STATE_GAMEOVER_3 && pauseCtx->state <= PAUSE_STATE_UNPAUSE_SETUP)) {
            sGfx.polyOpa.d = (Gfx*)((u8*)sPool + POOL_BYTES);
            KaleidoScope_SetVertices(play, &sGfx);
            repoint(&pauseCtx->itemVtx, sItemVtx, QUAD_ITEM_MAX * 4 * sizeof(Vtx));
            repoint(&pauseCtx->maskVtx, sMaskVtx, QUAD_MASK_MAX * 4 * sizeof(Vtx));
            repoint(&pauseCtx->cursorVtx, sCursorVtx, PAUSE_QUAD_CURSOR_MAX * 4 * sizeof(Vtx));
            repoint(&pauseCtx->questVtx, sQuestVtx, 39 * 4 * sizeof(Vtx));
            KaleidoScope_UpdateCursorSize(play);
        }
    }
}
static int busy(void) { return sPlay->transitionTrigger != TRANS_TRIGGER_OFF || sPlay->gameOverCtx.state != GAMEOVER_INACTIVE || gSaveContext.save.saveInfo.playerData.health <= 0; }
static void frame(u16 btn, int sx, int sy) {
    Input* in = CONTROLLER1(&sPlay->state);
    if (busy()) { /* the player left the room or died: come back somewhere quiet */
        gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity;
        enter_room(0, 0); in = CONTROLLER1(&sPlay->state);
    }
    in->prev = in->cur;
    in->cur.button = btn; in->cur.stick_x = in->rel.stick_x = sx; in->cur.stick_y = in->rel.stick_y = sy;
    in->press.button = btn & ~in->prev.button; in->rel.button = in->prev.button & ~btn;
    in->press.stick_x += (s8)(in->cur.stick_x - in->prev.stick_x); in->press.stick_y += (s8)(in->cur.stick_y - in->prev.stick_y);
    sPlay->state.frames++; sFrames++;
    { Actor* a; int c; /* what the draw pass would do for actors on screen */
      for (c = 0; c < ACTORCAT_MAX; c++) for (a = sPlay->actorCtx.actorLists[c].first; a != NULL; a = a->next) a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; }
    Play_UpdateMain(sPlay);
    if (sPlay->msgCtx.msgMode != MSGMODE_NONE && sPlay->msgCtx.msgLength != 0) {
        Gfx* g = sMsgGfx;
        sGfx.overlay.p = sMsgGfx + MSG_GFX / sizeof(Gfx) / 2; sGfx.overlay.d = sMsgGfx + MSG_GFX / sizeof(Gfx);
        sGfx.polyOpa.p = sPool; sGfx.polyOpa.d = (Gfx*)((u8*)sPool + POOL_BYTES);
        Message_DrawMain(sPlay, &g); /* advances the text, letter by letter */
    }
    CutsceneManager_Update(); CutsceneManager_ClearWaiting(); /* end of Play_Main */
    gH.osTime += 2343750; /* one 20 fps frame in N64 counter ticks */
}

static int text_waiting(void) { int m = sPlay->msgCtx.msgMode; return sPlay->msgCtx.msgLength != 0 && (m == MSGMODE_TEXT_DONE || m == MSGMODE_TEXT_AWAIT_NEXT || m == MSGMODE_TEXT_AWAIT_INPUT); }
static int in_control(void) { return !IS_PAUSED(&sPlay->pauseCtx) && sPlay->msgCtx.msgMode == MSGMODE_NONE && !Player_InCsMode(sPlay) && !(GET_PLAYER(sPlay)->stateFlags1 & PLAYER_STATE1_20000000); }
static int menu_live(void) { return sPlay->pauseCtx.state == PAUSE_STATE_MAIN && sPlay->pauseCtx.mainState == PAUSE_MAIN_STATE_IDLE; }

static const u16 sButtons[16] = { 0, BTN_A, BTN_B, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_START, BTN_Z, BTN_R, BTN_CUP, BTN_L, 0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_A };
static const char* sBtnNames[16] = { "", "A", "B", "C-left", "C-down", "C-right", "START", "Z", "R", "C-up", "L", "", "C-left", "C-down", "C-right", "A" };
static const s8 sStick[16][2] = { { 0, 0 }, { -60, 0 }, { 60, 0 }, { 0, 60 }, { 0, -60 }, { -60, 60 }, { 60, 60 }, { -60, -60 }, { 60, -60 }, { 0, 0 }, { 0, 0 }, { -60, 0 }, { 60, 0 }, { 0, 60 }, { 0, -60 }, { 0, 0 } };
static const char* sStickNames[16] = { "", "stick left", "stick right", "stick up", "stick down", "stick left+up", "stick right+up", "stick left+down", "stick right+down", "", "", "stick left", "stick right", "stick up", "stick down", "" };
static const u8 sIdle[8] = { 0, 0, 0, 1, 2, 5, 12, 30 };
static const u8 sWaits[16] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 30, 45, 60, 90, 120 };

/* gifts: things the game hands out more than once, or one-time things not owned yet */
static const struct { s16 gi; u8 item, once; const char* name; } sGifts[] = {
    { GI_RUPEE_GREEN, ITEM_RUPEE_GREEN, 0, "green rupee" }, { GI_RECOVERY_HEART, ITEM_RECOVERY_HEART, 0, "recovery heart" }, { GI_BOMBS_5, ITEM_BOMBS_5, 0, "5 bombs" },
    { GI_ARROWS_10, ITEM_ARROWS_10, 0, "10 arrows" }, { GI_DEKU_NUTS_10, ITEM_DEKU_NUTS_10, 0, "10 Deku nuts" }, { GI_DEKU_STICKS_1, ITEM_DEKU_STICK, 0, "Deku stick" },
    { GI_BOMBCHUS_5, ITEM_BOMBCHUS_5, 0, "5 bombchus" }, { GI_MAGIC_JAR_BIG, ITEM_MAGIC_JAR_BIG, 0, "magic jar" },
    { GI_POTION_RED, ITEM_POTION_RED, 2, "red potion (needs an empty bottle)" }, { GI_POTION_GREEN, ITEM_POTION_GREEN, 2, "green potion (needs an empty bottle)" }, { GI_POTION_BLUE, ITEM_POTION_BLUE, 2, "blue potion (needs an empty bottle)" }, { GI_MILK, ITEM_MILK, 2, "milk (needs an empty bottle)" },
    { GI_MOONS_TEAR, ITEM_MOONS_TEAR, 1, "Moon's Tear" }, { GI_DEED_LAND, ITEM_DEED_LAND, 1, "Land deed" }, { GI_DEED_SWAMP, ITEM_DEED_SWAMP, 1, "Swamp deed" }, { GI_DEED_MOUNTAIN, ITEM_DEED_MOUNTAIN, 1, "Mountain deed" }, { GI_DEED_OCEAN, ITEM_DEED_OCEAN, 1, "Ocean deed" },
    { GI_ROOM_KEY, ITEM_ROOM_KEY, 1, "Room key" }, { GI_LETTER_TO_MAMA, ITEM_LETTER_MAMA, 1, "Letter to Mama" }, { GI_LETTER_TO_KAFEI, ITEM_LETTER_TO_KAFEI, 1, "Letter to Kafei" }, { GI_PENDANT_OF_MEMORIES, ITEM_PENDANT_OF_MEMORIES, 1, "Pendant of Memories" },
    { GI_QUIVER_30, ITEM_BOW, 1, "Hero's Bow" }, { GI_HOOKSHOT, ITEM_HOOKSHOT, 1, "Hookshot" }, { GI_ARROW_FIRE, ITEM_ARROW_FIRE, 1, "Fire Arrow" }, { GI_LENS_OF_TRUTH, ITEM_LENS_OF_TRUTH, 1, "Lens of Truth" }, { GI_MASK_GORON, ITEM_MASK_GORON, 1, "Goron Mask" }, { GI_MASK_ZORA, ITEM_MASK_ZORA, 1, "Zora Mask" },
    { GI_MASK_BUNNY, ITEM_MASK_BUNNY, 1, "Bunny Hood" }, { GI_MASK_STONE, ITEM_MASK_STONE, 1, "Stone Mask" }, { GI_MASK_FIERCE_DEITY, ITEM_MASK_FIERCE_DEITY, 1, "Fierce Deity's Mask" },
};

int G_OpMax(void) { return OP2_MAX; }
int G_Step(unsigned char op, unsigned char a, unsigned char b) {
    int i, n, paused = IS_PAUSED(&sPlay->pauseCtx);
    Player* player = GET_PLAYER(sPlay);
    switch (op % OP2_MAX) {
        case OP2_INPUT: { /* button and stick pressed in the same frame, held b&7+1 frames, then released */
            int s = a >> 4, h = 1 + (b & 7 ? (b & 7) * (b & 1 ? 1 : 4) : 0);
            for (i = 0; i < h; i++) frame(sButtons[a & 15], sStick[s][0], sStick[s][1]);
            for (i = 0; i < sIdle[(b >> 3) & 7]; i++) frame(0, 0, 0);
            return 1; }
        case OP2_WAIT:
            switch (a & 3) {
                case 0: for (i = 0; i < sWaits[b & 15]; i++) frame(0, 0, 0); return 1;
                case 1: for (i = 0; i < 400 && !in_control() && !text_waiting() && !(paused && i > 60); i++) frame(0, 0, 0); break;
                case 2: if (!paused) return 0; for (i = 0; i < 90 && IS_PAUSED(&sPlay->pauseCtx) && !menu_live(); i++) frame(0, 0, 0); break;
                case 3: for (i = 0; i < 120 && !text_waiting(); i++) frame(0, 0, 0); break;
            }
            for (i = 0; i < (b & 3); i++) frame(0, 0, 0);
            return 1;
        case OP2_MENU: /* START, then wait until the menu takes input, or is closed again */
            frame(BTN_START, 0, 0);
            if (!paused && !IS_PAUSED(&sPlay->pauseCtx)) return 0;
            for (i = 0; i < 90 && IS_PAUSED(&sPlay->pauseCtx) && !menu_live(); i++) frame(0, 0, 0);
            for (i = 0; i < (b & 1); i++) frame(0, 0, 0);
            return 1;
        case OP2_TALK: /* mash A until a prompt that A does not answer, or control returns */
            if (paused) return 0;
            for (i = 0; i < 40 + (b & 63) * 2; i++) {
                int w = text_waiting();
                if (w && sPlay->msgCtx.textboxEndType == TEXTBOX_ENDTYPE_PAUSE_MENU) break;
                if (w && (a & 1) && sPlay->msgCtx.textboxEndType >= 0x10 && sPlay->msgCtx.textboxEndType <= 0x11) break;
                if (i > 20 && in_control() && (a & 2)) break;
                frame((i & 1) ? BTN_A : 0, 0, 0);
            }
            return 1;
        case OP2_ROOM: if (paused || busy()) return 0;
            if (!in_control()) return 0;
            enter_room(a, b); return 1;
        case OP2_PROP: { const f32 z = 20.0f; Actor* p;
            if (paused) return 0;
            a %= ARRAY_COUNT(sCatch);
            p = Actor_Spawn(&sPlay->actorCtx, sPlay, sCatch[a].id, player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z + z, 0, 0, 0, sCatch[a].params);
            return p != NULL; }
        case OP2_GIFT: { Actor* p; int k = a % ARRAY_COUNT(sGifts);
            if (paused || !in_control()) return 0;
            if (sGifts[k].once == 1 && (INV_CONTENT(sGifts[k].item) == sGifts[k].item || (sGifts[k].item <= ITEM_PENDANT_OF_MEMORIES && sGifts[k].item >= ITEM_MOONS_TEAR && INV_CONTENT(sGifts[k].item) != ITEM_NONE))) return 0;
            if (sGifts[k].once == 2 && !Inventory_HasEmptyBottle()) return 0;
            if (sGifts[k].item == ITEM_ARROWS_10 && CUR_UPG_VALUE(UPG_QUIVER) == 0) return 0;
            if ((sGifts[k].item == ITEM_BOMBS_5 || sGifts[k].item == ITEM_BOMBCHUS_5) && CUR_UPG_VALUE(UPG_BOMB_BAG) == 0) return 0;
            p = Actor_Spawn(&sPlay->actorCtx, sPlay, ACTOR_EN_A_OBJ, player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z + 20.0f, 0, 0, 0, 0);
            if (p == NULL) return 0;
            ((Prop*)p)->gi = sGifts[k].gi;
            return 1; }
        case OP2_DROP: { static const u8 drops[] = { ITEM00_RUPEE_GREEN, ITEM00_RECOVERY_HEART, ITEM00_BOMBS_A, ITEM00_ARROWS_10, ITEM00_MAGIC_JAR_SMALL, ITEM00_DEKU_NUTS_1, ITEM00_DEKU_STICK };
            Vec3f pos = player->actor.world.pos;
            if (paused) return 0;
            a %= ARRAY_COUNT(drops);
            if (a == 2 && CUR_UPG_VALUE(UPG_BOMB_BAG) == 0) return 0;
            if (a == 3 && CUR_UPG_VALUE(UPG_QUIVER) == 0) return 0;
            Item_DropCollectible(sPlay, &pos, drops[a]); return 1; }
        case OP2_HIT: /* an enemy hit with knockback, or damage alone */
            if (paused || gSaveContext.save.saveInfo.playerData.health <= 0x20) return 0;
            if (a & 1) func_800B8D98(sPlay, &player->actor, 4.0f, 0, 4.0f); else sPlay->damagePlayer(sPlay, -8);
            return 1;
        case OP2_TIME: if (paused) return 0; gH.osTime += (unsigned long long)(a % 90) * 46875000ULL; return 1;
        case OP2_SOT: if (paused || !in_control() || sKind == 0) return 0;
            Sram_SaveEndOfCycle(sPlay); gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.save.equippedMask = PLAYER_MASK_NONE;
            mark_inventory_given(); enter_room(0, 0); return 1;
        case OP2_SOAR: /* the end of the Song of Soaring, z_message.c:5778-5782 */
            if (paused || !in_control()) return 0;
            if (a & 7) gSaveContext.save.saveInfo.playerData.owlActivationFlags = (a & 0x80) ? 0x3FF : 1 << (a % 10);
            if (gSaveContext.save.saveInfo.playerData.owlActivationFlags == 0) return 0;
            sPlay->pauseCtx.unk_2C8 = sPlay->pauseCtx.pageIndex; sPlay->pauseCtx.unk_2CA = sPlay->pauseCtx.cursorPoint[PAUSE_WORLD_MAP];
            sPlay->pauseCtx.pageIndex = PAUSE_ITEM; sPlay->pauseCtx.state = PAUSE_STATE_OWL_WARP_0;
            func_800F4A10(sPlay);
            for (i = 0; i < 90 && IS_PAUSED(&sPlay->pauseCtx) && sPlay->pauseCtx.state != PAUSE_STATE_OWL_WARP_SELECT; i++) frame(0, 0, 0);
            return 1;
        case OP2_MINIGAME:
            if (paused || !in_control()) return 0;
            if (gSaveContext.minigameStatus != MINIGAME_STATUS_ACTIVE) { Interface_InitMinigame(sPlay); if (a & 1) sPlay->bButtonAmmoPlusOne = (a & 2) ? 99 : 10; }
            else { gSaveContext.minigameStatus = MINIGAME_STATUS_END; sPlay->bButtonAmmoPlusOne = (a & 1) ? -10 : -1; }
            return 1;
    }
    return 0;
}

int G_Describe(char* buf, int n, unsigned char op, unsigned char a, unsigned char b) {
    switch (op % OP2_MAX) {
        case OP2_INPUT: return snprintf(buf, n, "press %s%s%s for %d frame(s)%s", sStickNames[a >> 4], (sStickNames[a >> 4][0] && sBtnNames[a & 15][0]) ? " + " : "", sBtnNames[a & 15][0] ? sBtnNames[a & 15] : (sStickNames[a >> 4][0] ? "" : "nothing"), 1 + (b & 7 ? (b & 7) * (b & 1 ? 1 : 4) : 0), sIdle[(b >> 3) & 7] ? ", then wait" : "");
        case OP2_WAIT: return (a & 3) == 0 ? snprintf(buf, n, "wait %d frames", sWaits[b & 15]) : snprintf(buf, n, "wait until %s, plus %d frames", (a & 3) == 1 ? "Link can move or a text needs an answer" : (a & 3) == 2 ? "the menu takes input" : "a text needs an answer", b & 3);
        case OP2_MENU: return snprintf(buf, n, "START, wait until the menu is %s", (b & 1) ? "open/closed + 1 frame" : "open/closed");
        case OP2_TALK: return snprintf(buf, n, "talk: mash A up to %d frames%s", 40 + (b & 63) * 2, (a & 1) ? ", stop at a choice" : "");
        case OP2_ROOM: return snprintf(buf, n, "enter room: %s (variant 0x%02X)", sRooms[a % NUM_ROOMS].name, b);
        case OP2_PROP: return snprintf(buf, n, "a %s is in front of Link", sCatch[a % ARRAY_COUNT(sCatch)].name);
        case OP2_GIFT: return snprintf(buf, n, "someone offers: %s", sGifts[a % ARRAY_COUNT(sGifts)].name);
        case OP2_DROP: return snprintf(buf, n, "pick-up drops at Link's feet (type %d)", a % 7);
        case OP2_HIT: return snprintf(buf, n, (a & 1) ? "Link is hit and knocked back" : "Link loses half a heart");
        case OP2_TIME: return snprintf(buf, n, "%d seconds pass", a % 90);
        case OP2_SOT: return snprintf(buf, n, "Song of Time reset");
        case OP2_SOAR: return snprintf(buf, n, "Song of Soaring map (owl statues 0x%03X)", (a & 7) ? ((a & 0x80) ? 0x3FF : 1 << (a % 10)) : 0);
        case OP2_MINIGAME: return snprintf(buf, n, "minigame starts/ends (B ammo setting %d)", a & 3);
    }
    return 0;
}

/* ---------------- oracles, checked after every action ---------------- */
#define VIOL(id, sub, val, name) do { if (sBaselining) sBaseMask |= 1u << (id); else if (!(sBaseMask & (1u << (id)))) Hit_Record(HIT_INVARIANT, "oracle", id, sub, (long)(val), name); } while (0)
void G_PreStep(void) {}
void G_CheckInvariants(unsigned char op) {
    static int sBottles = -1, sGivesSeen;
    static u32 sQuest, sUpg; static u16 sEquip;
    int s, btn, n = 0;
    u8* items = gSaveContext.save.saveInfo.inventory.items;
    for (s = 0; s < 48; s++) {
        u8 it = items[s];
        if (it == ITEM_NONE) continue;
        if (s >= SLOT_BOTTLE_1 && s <= SLOT_BOTTLE_6) { n++; if (!is_bottle(it)) VIOL(O_NONBOTTLE_IN_BOTTLE_SLOT, s, (s << 8) | it, "non-bottle item in a bottle slot (slot<<8|item)"); }
        else if (it >= ITEM_SWORD_KOKIRI || gItemSlots[it] != s) VIOL(O_WRONG_SLOT, s, (s << 8) | it, "item in a slot it cannot occupy (slot<<8|item)");
        if (!sGiven[it]) VIOL(O_NEVER_GIVEN, it, (s << 8) | it, "inventory holds an item that was never given (slot<<8|item)");
    }
    if (AMMO(ITEM_DEKU_STICK) > CUR_CAPACITY(UPG_DEKU_STICKS) && INV_CONTENT(ITEM_DEKU_STICK) == ITEM_DEKU_STICK) VIOL(O_AMMO, 0, AMMO(ITEM_DEKU_STICK), "Deku stick count above capacity");
    if (AMMO(ITEM_DEKU_NUT) > CUR_CAPACITY(UPG_DEKU_NUTS) && INV_CONTENT(ITEM_DEKU_NUT) == ITEM_DEKU_NUT) VIOL(O_AMMO, 1, AMMO(ITEM_DEKU_NUT), "Deku nut count above capacity");
    if (AMMO(ITEM_BOMB) > CUR_CAPACITY(UPG_BOMB_BAG)) VIOL(O_AMMO, 2, AMMO(ITEM_BOMB), "bomb count above capacity");
    if (AMMO(ITEM_BOMBCHU) > CUR_CAPACITY(UPG_BOMB_BAG)) VIOL(O_AMMO, 3, AMMO(ITEM_BOMBCHU), "bombchu count above capacity");
    if (AMMO(ITEM_BOW) > CUR_CAPACITY(UPG_QUIVER)) VIOL(O_AMMO, 4, AMMO(ITEM_BOW), "arrow count above capacity");
    for (s = 0; s < 24; s++) if (gSaveContext.save.saveInfo.inventory.ammo[s] < 0) VIOL(O_NEGATIVE_AMMO, s, (s << 8) | (u8)gSaveContext.save.saveInfo.inventory.ammo[s], "negative ammo (slot<<8|ammo)");
    for (btn = EQUIP_SLOT_C_LEFT; btn <= EQUIP_SLOT_C_RIGHT; btn++) {
        u8 it = BUTTON_ITEM_EQUIP(0, btn), sl = C_SLOT_EQUIP(0, btn);
        if (it == ITEM_NONE) continue;
        if (sl >= 48) { VIOL(O_C_SLOT_RANGE, 0, (btn << 16) | (sl << 8) | it, "C button holds an item but its slot is out of range (btn<<16|slot<<8|item)"); continue; }
        if (items[sl] != it && !(it >= ITEM_BOW_FIRE && it <= ITEM_BOW_LIGHT && items[SLOT_BOW] == ITEM_BOW)) {
            if (items[sl] == ITEM_NONE) VIOL(O_C_NOT_IN_SLOT, 0, (btn << 24) | (sl << 16) | (items[sl] << 8) | it, "C button item points at an EMPTY inventory slot (btn<<24|slot<<16|slot item<<8|item)");
            else VIOL(O_C_NOT_IN_SLOT, 1 + (sl >= 24) + 2 * (it >= ITEM_MASK_DEKU && it <= ITEM_MASK_GIANT), (btn << 24) | (sl << 16) | (items[sl] << 8) | it, "C button item points at a slot holding ANOTHER item (btn<<24|slot<<16|slot item<<8|item)");
        }
    }
    if (n > sBottles && sBottles >= 0 && sGives == sGivesSeen && !sBaselining) VIOL(O_BOTTLE_COUNT, 0, (sBottles << 8) | n, "a bottle appeared without being given (before<<8|after)");
    if (!sBaselining && sGives == sGivesSeen && sRooms[sScene].actor < 0 && op % OP2_MAX != OP2_SOT && op % OP2_MAX != OP2_ROOM) {
        if (gSaveContext.save.saveInfo.inventory.questItems != sQuest) VIOL(O_QUEST, 0, gSaveContext.save.saveInfo.inventory.questItems ^ sQuest, "quest items changed without a give (xor)");
        if (gSaveContext.save.saveInfo.inventory.upgrades != sUpg) VIOL(O_QUEST, 1, gSaveContext.save.saveInfo.inventory.upgrades ^ sUpg, "upgrades changed without a give (xor)");
        if (gSaveContext.save.saveInfo.equips.equipment != sEquip) VIOL(O_QUEST, 2, gSaveContext.save.saveInfo.equips.equipment ^ sEquip, "sword/shield changed without a give (xor)");
    }
    sBottles = n; sGivesSeen = sGives; sQuest = gSaveContext.save.saveInfo.inventory.questItems; sUpg = gSaveContext.save.saveInfo.inventory.upgrades; sEquip = gSaveContext.save.saveInfo.equips.equipment;
    if (gSaveContext.save.saveInfo.playerData.health > gSaveContext.save.saveInfo.playerData.healthCapacity) VIOL(O_HEALTH, 0, gSaveContext.save.saveInfo.playerData.health, "health above capacity");
    if (gSaveContext.save.saveInfo.playerData.rupees > CUR_CAPACITY(UPG_WALLET) || gSaveContext.save.saveInfo.playerData.rupees < 0) VIOL(O_RUPEES, 0, gSaveContext.save.saveInfo.playerData.rupees, "rupees out of range");
    if (gSaveContext.save.saveInfo.playerData.magic > gSaveContext.magicCapacity && gSaveContext.magicCapacity != 0 && gSaveContext.magicState != MAGIC_STATE_STEP_CAPACITY) VIOL(O_MAGIC, 0, (gSaveContext.magicCapacity << 8) | (u8)gSaveContext.save.saveInfo.playerData.magic, "magic above capacity (capacity<<8|magic)");
    if (gSaveContext.save.saveInfo.playerData.magic < 0) VIOL(O_MAGIC, 1, gSaveContext.save.saveInfo.playerData.magic, "negative magic");
    { /* what the B button may hold: this form's weapon, a minigame weapon, or nothing */
        u8 b = BUTTON_ITEM_EQUIP(CUR_FORM, EQUIP_SLOT_B); int form = GET_PLAYER_FORM, ok = b >= ITEM_FD;
        if (form == PLAYER_FORM_HUMAN) ok |= b >= ITEM_SWORD_KOKIRI && b <= ITEM_SWORD_GILDED;
        if (form == PLAYER_FORM_FIERCE_DEITY) ok |= b == ITEM_SWORD_DEITY;
        if (form == PLAYER_FORM_DEKU) ok |= b == ITEM_DEKU_NUT;
        ok |= (b == ITEM_BOW || b == ITEM_BOMB || b == ITEM_BOMBCHU) && (gSaveContext.minigameStatus == MINIGAME_STATUS_ACTIVE || sPlay->bButtonAmmoPlusOne != 0);
        if (!ok) VIOL(O_B_ITEM, form * 256 + b, (form << 8) | b, "B button holds an item that is not this form's weapon (form<<8|item; 0=FD 1=Goron 2=Zora 3=Deku 4=human)");
    }
}

int G_DumpState(char* buf, int n) {
    Player* p = GET_PLAYER(sPlay); int o = 0, s;
    o += snprintf(buf + o, n - o, "form=%d mask=%d room=%d pause=%d/%d text=%X mode=%d held=%d B=%02X C=[%02X %02X %02X] Cslots=[%d %d %d] rupees=%d items=", GET_PLAYER_FORM, p ? p->currentMask : -1, sScene,
                  sPlay->pauseCtx.state, sPlay->pauseCtx.mainState, sPlay->msgCtx.currentTextId, sPlay->msgCtx.msgMode, p ? p->heldItemButton : -1,
                  BUTTON_ITEM_EQUIP(CUR_FORM, 0), BUTTON_ITEM_EQUIP(0, 1), BUTTON_ITEM_EQUIP(0, 2), BUTTON_ITEM_EQUIP(0, 3), C_SLOT_EQUIP(0, 1), C_SLOT_EQUIP(0, 2), C_SLOT_EQUIP(0, 3), gSaveContext.save.saveInfo.playerData.rupees);
    for (s = 0; s < 48 && o < n - 4; s++) o += snprintf(buf + o, n - o, "%02X ", gSaveContext.save.saveInfo.inventory.items[s]);
    return o;
}
/* debugging aid for replays: who is in the room, and what Link is doing */
int G_DumpActors(char* buf, int n) {
    Player* p = GET_PLAYER(sPlay); Actor* a; int c, o = 0;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = sPlay->actorCtx.actorLists[c].first; a != NULL && o < n - 200; a = a->next)
        if (a != &p->actor) o += snprintf(buf + o, n - o, "   actor 0x%X params %d at (%d,%d,%d) flags %X dist %d slot %d text %X %s\n", a->id, a->params, (int)a->world.pos.x, (int)a->world.pos.y, (int)a->world.pos.z, a->flags, (int)a->xzDistToPlayer, a->objectSlot, a->textId, a->update == NULL ? "DEAD" : a->init ? "not initialised" : "");
    o += snprintf(buf + o, n - o, "   Link at (%d,%d,%d) yaw %d action fn %p s1 %X s2 %X talkActor %p dist %d A-button %d end %X\n", (int)p->actor.world.pos.x, (int)p->actor.world.pos.y, (int)p->actor.world.pos.z, p->actor.shape.rot.y, p->actionFunc, p->stateFlags1, p->stateFlags2, p->talkActor, (int)p->talkActorDistance, sPlay->interfaceCtx.aButtonDoActionDelayed, sPlay->msgCtx.textboxEndType);
    return o;
}
const char* G_KindName(int k) { static const char* names[] = { "new file (Sram_InitNewSave)", "second cycle: few items, two bottles", "late game: almost everything, four bottles, no Fierce Deity", "debug save (Sram_InitDebugSave)" }; return names[k & 3]; }
unsigned long G_Frames(void) { return sFrames; }
