/* The gap between "NPC accepts a bottled item" and "NPC empties the bottle on the held button".
 * REAL, unmodified: all of z_player.c (Player_Update every frame), EnTrt_GetMushroom / EnTrt_PayForMushroom (Kotake),
 * EnFsn_MakeOffer / EnFsn_GiveItem (Curiosity Shop), Actor_OfferGetItem, func_80123810, Player_UpdateBottleHeld,
 * Inventory_UpdateBottleItem. GLUE: flat floor, a two-line actor update wrapper, and a tiny message box model
 * (closes one frame after the NPC closes it). Animation poses are blank; frame counts are the real ones. */
#include "global.h"
#include "overlays/actors/ovl_En_Trt/z_en_trt.h"
#include "overlays/actors/ovl_En_Fsn/z_en_fsn.h"
extern int host_printf(const char* fmt, ...);
extern void* host_calloc(unsigned n);
extern void host_free(void* p);
extern void host_stub_report(void);
void Player_Init(Actor*, PlayState*); void Player_Destroy(Actor*, PlayState*); void Player_Update(Actor*, PlayState*);
void Player_Action_Idle(Player*, PlayState*); void Player_Action_18(Player*, PlayState*); void Player_Action_ExchangeItem(Player*, PlayState*);
void EnTrt_GetMushroom(EnTrt* this, PlayState* play); void EnTrt_PayForMushroom(EnTrt* this, PlayState* play); void EnTrt_SetupItemGiven(EnTrt* this, PlayState* play);
void EnFsn_MakeOffer(EnFsn* this, PlayState* play); void EnFsn_GiveItem(EnFsn* this, PlayState* play);

static RegEditor sRegs; RegEditor* gRegEditor = &sRegs;
uintptr_t gSegments[NUM_SEGMENTS]; f32 gFramerateDivisorHalf = 1.5f; f32 gFramerateDivisorThird = 1.0f;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
static u8 sObjectSpace[64]; static Lights sLights; static u8 sEffect[4096];
s32 Object_GetSlot(ObjectContext* o, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* o, s32 slot) { return true; }
void* ZeldaArena_Malloc(size_t n) { return host_calloc(n); }
void* ZeldaArena_MallocR(size_t n) { return host_calloc(n); }
void ZeldaArena_Free(void* p) { host_free(p); }
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t mask) { return host_calloc(n + 16); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return host_calloc(n + 16); }
Camera* Play_GetCamera(PlayState* play, s16 id) { return &play->mainCamera; }
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
s16 CutsceneManager_IsNext(s16 id) { return true; }
s16 Play_GetOriginalSceneId(s16 id) { return id; }
Lights* LightContext_NewLights(LightContext* l, GraphicsContext* g) { return &sLights; }
void* Effect_GetByIndex(s32 i) { return sEffect; }
extern Vec3s sPlayerSkeletonBaseTransl;
s32 DmaMgr_RequestAsync(DmaRequest* req, void* vram, uintptr_t vrom, size_t size, UNK_TYPE4 u, OSMesgQueue* q, OSMesg m) { bzero(vram, size); *(Vec3s*)vram = sPlayerSkeletonBaseTransl; return 0; }
s16 Camera_GetInputDirYaw(Camera* camera) { return -0x8000; }
u8 Item_CheckObtainability(u8 item) { return ITEM_NONE; }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }

/* message box model: state 0 none, 1 open and waiting for A (EVENT), 2 choice, 3 closing */
static int sBox, sAdvance, sClosedBy;
u8 Message_GetState(MessageContext* m) { return sBox == 1 ? TEXT_STATE_EVENT : sBox == 2 ? TEXT_STATE_CHOICE : sBox == 3 ? TEXT_STATE_CLOSING : sBox == 4 ? TEXT_STATE_PAUSE_MENU : TEXT_STATE_NONE; }
bool Message_ShouldAdvance(PlayState* play) { return sAdvance; }
void Message_StartTextbox(PlayState* play, u16 id, Actor* a) { play->msgCtx.currentTextId = id; sBox = 1; }
void Message_ContinueTextbox(PlayState* play, u16 id) { play->msgCtx.currentTextId = id; sBox = 1; }

static Vec3s sVtx[8]; static CollisionPoly sPoly[8]; static SurfaceType sSurf[1]; static CollisionHeader sHeader;
static StandardLimb sLinkLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL }; static void* sLinkLimbs[32];
static PlayState* play; static Player* link_; static GraphicsContext sGfxCtx;
#define INV gSaveContext.save.saveInfo.inventory.items
#define EQ gSaveContext.save.saveInfo.equips

static void Npc_Update(Actor* thisx, PlayState* p) { if (thisx->id == ACTOR_EN_TRT) ((EnTrt*)thisx)->actionFunc((EnTrt*)thisx, p); else ((EnFsn*)thisx)->actionFunc((EnFsn*)thisx, p); }
static void NoDraw(Actor* a, PlayState* p) {}
static void NoInit(Actor* a, PlayState* p) {}
static ActorProfile sPlayerProf = { ACTOR_PLAYER, ACTORCAT_PLAYER, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, NoDraw };
static ActorProfile sTrtProf = { ACTOR_EN_TRT, ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(EnTrt), NoInit, NoInit, Npc_Update, NoDraw };
static ActorProfile sFsnProf = { ACTOR_EN_FSN, ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(EnFsn), NoInit, NoInit, Npc_Update, NoDraw };

static void setup(int form) {
    int i; Input* in;
    play = host_calloc(sizeof(PlayState)); bzero(&gSaveContext, sizeof(gSaveContext)); bzero(&sGfxCtx, sizeof(sGfxCtx));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = (uintptr_t)(i << 24) - K0BASE;
    play->state.gfxCtx = &sGfxCtx; Matrix_Init(&play->state); play->state.framerateDivisor = 3; Actor_SetMovementScale(3); R_UPDATE_RATE = 3;
    for (i = 0; i < ARRAY_COUNT(play->objectCtx.slots); i++) play->objectCtx.slots[i].segment = sObjectSpace;
    for (i = 0; i < ARRAY_COUNT(play->playerCsIds); i++) play->playerCsIds[i] = CS_ID_NONE;
    for (i = 0; i < NUM_CAMS; i++) play->cameraPtrs[i] = &play->mainCamera;
    play->roomCtx.prevRoom.num = -1; gSaveContext.save.playerForm = form;
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    for (i = 0; i < 48; i++) INV[i] = ITEM_NONE;
    for (i = 0; i < 16; i++) { ((u8*)EQ.buttonItems)[i] = ITEM_NONE; ((u8*)EQ.cButtonSlots)[i] = SLOT_NONE; }
    /* as in sSaveDefaultItemEquips (z_sram_NES.c:793-806): human B = Kokiri Sword with slot byte 0 (= SLOT_OCARINA); sword + Hero's Shield */
    EQ.buttonItems[0][0] = EQ.buttonItems[1][0] = EQ.buttonItems[2][0] = ITEM_SWORD_KOKIRI; EQ.buttonItems[3][0] = ITEM_FD; EQ.cButtonSlots[0][0] = SLOT_OCARINA; EQ.equipment = 0x11;
    for (i = 0; i < 4; i++) gSaveContext.buttonStatus[i] = BTN_ENABLED;
    for (i = 0; i < ARRAY_COUNT(sLinkLimbs); i++) sLinkLimbs[i] = &sLinkLimb;
    for (i = 0; i < PLAYER_FORM_MAX; i++) { gPlayerSkeletons[i]->sh.segment = sLinkLimbs; gPlayerSkeletons[i]->sh.limbCount = PLAYER_LIMB_MAX - 1; gPlayerSkeletons[i]->dListCount = 18; }
    gActorOverlayTable[ACTOR_PLAYER].profile = &sPlayerProf; gActorOverlayTable[ACTOR_EN_TRT].profile = &sTrtProf; gActorOverlayTable[ACTOR_EN_FSN].profile = &sFsnProf;
    sVtx[0].x = -1500; sVtx[0].z = -1500; sVtx[1].x = -1500; sVtx[1].z = 1500; sVtx[2].x = 1500; sVtx[2].z = 1500; sVtx[3].x = 1500; sVtx[3].z = -1500;
    for (i = 0; i < 2; i++) { sPoly[i].flags_vIA = 0; sPoly[i].flags_vIB = i + 1; sPoly[i].vIC = i + 2; sPoly[i].normal.y = 32767; }
    bzero(&sHeader, sizeof(sHeader)); sHeader.minBounds.x = sHeader.minBounds.z = -1500; sHeader.minBounds.y = -200; sHeader.maxBounds.x = sHeader.maxBounds.z = 1500; sHeader.maxBounds.y = 1200;
    sHeader.numVertices = 4; sHeader.vtxList = sVtx; sHeader.numPolygons = 2; sHeader.polyList = sPoly; sHeader.surfaceTypeList = sSurf;
    BgCheck_Allocate(&play->colCtx, play, &sHeader); CollisionCheck_InitContext(play, &play->colChkCtx);
    bzero(CONTROLLER1(&play->state), sizeof(Input)); Rand_Seed(1); sBox = 0;
    link_ = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 60, 0, -0x8000, 0, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D));
}
static void step(u16 press, u16 hold) {
    Input* in = CONTROLLER1(&play->state); int wasClosing = (sBox == 3);
    in->press.button = press; in->cur.button = press | hold;
    AnimTaskQueue_Reset(&play->animTaskQueue); play->gameplayFrames++;
    CollisionCheck_ClearContext(play, &play->colChkCtx);
    Actor_UpdateAll(play, &play->actorCtx); /* real: Link (category 2) before NPCs (category 4) */
    AnimTaskQueue_Update(play, &play->animTaskQueue);
    if (wasClosing) sBox = 0; /* Message_Update: MSGMODE_TEXT_CLOSING ends */
    if (play->msgCtx.msgMode == MSGMODE_TEXT_CLOSING) { play->msgCtx.msgMode = MSGMODE_NONE; sBox = 3; }
}
static const char* act(void) { return link_->actionFunc == Player_Action_Idle ? "Idle" : link_->actionFunc == Player_Action_18 ? "Shield" : link_->actionFunc == Player_Action_ExchangeItem ? "ShowItem" : "other"; }

/* who: 0 = Kotake repeat mushroom, 1 = Curiosity Shop. pressAt = frames after Link regains control (1 = first free frame).
 * holdR: hold R that many frames from the first free frame, pressing the button on frame pressAt. */
static void run(int who, u16 btn, int pressAt, int holdR, int slotX, int itemX, int verbose, const char* name) {
    Actor* npc; int f, freeF = 0, wrote = -1, before[48], i; u8 sold = who ? ITEM_GOLD_DUST : ITEM_MUSHROOM;
    setup(PLAYER_FORM_HUMAN);
    INV[SLOT_BOTTLE_1] = sold; EQ.buttonItems[0][1] = sold; EQ.cButtonSlots[0][1] = SLOT_BOTTLE_1;
    if (itemX != ITEM_NONE) { INV[slotX] = itemX; EQ.buttonItems[0][2] = itemX; EQ.cButtonSlots[0][2] = slotX; }
    npc = Actor_Spawn(&play->actorCtx, play, who ? ACTOR_EN_FSN : ACTOR_EN_TRT, 0, 0, 0, 0, 0, 0, 0);
    if (who) ((EnFsn*)npc)->actionFunc = EnFsn_MakeOffer; else ((EnTrt*)npc)->actionFunc = EnTrt_GetMushroom;
    /* Link shows the bottle on C-left through the real show-item code */
    for (f = 0; f < 4; f++) { void* a = who ? (void*)((EnFsn*)npc)->actionFunc : (void*)((EnTrt*)npc)->actionFunc; if (who) ((EnFsn*)npc)->actionFunc = (void*)NoInit; else ((EnTrt*)npc)->actionFunc = (void*)NoInit; step(0, 0); if (who) ((EnFsn*)npc)->actionFunc = a; else ((EnTrt*)npc)->actionFunc = a; }
    link_->talkActor = npc; link_->actor.flags |= ACTOR_FLAG_TALK; CONTROLLER1(&play->state)->press.button = BTN_CLEFT; sBox = 4;
    gSaveContext.save.unk_06 = 0;
    { int ia = func_80123810(play); /* real: sets heldItemButton and starts Player_Action_ExchangeItem */
      if (verbose) host_printf("  shown item action=%d heldItemButton=%d action=%s\n", ia, link_->heldItemButton, act()); }
    if (who) { ((EnFsn*)npc)->price = 200; ((EnFsn*)npc)->cutsceneState = 0; play->msgCtx.choiceIndex = 0; sBox = 2; link_->actor.textId = 0; }
    else { ((EnTrt*)npc)->textId = 0x889; ((EnTrt*)npc)->cutsceneState = 2; link_->actor.textId = 0; sBox = 1; }
    sAdvance = 0; for (f = 0; f < 80; f++) step(0, 0); /* let the show animation finish */
    sAdvance = 1; step(0, 0); sAdvance = 0; /* player presses A on the last box: NPC closes it */
    for (i = 0; i < 48; i++) before[i] = INV[i];
    for (f = 0; f < 200 && wrote < 0; f++) {
        u16 press = 0, hold = 0;
        if (freeF || !(link_->stateFlags1 & PLAYER_STATE1_20000000)) {
            if (link_->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) {} else { freeF++; if (freeF == pressAt) press = btn; if (freeF <= holdR) hold = BTN_R; }
        }
        step(press, hold);
        if (verbose) host_printf("  f%-3d free=%-2d press=%04X hold=%04X -> action=%-8s heldItemButton=%d getItemId=%d parent=%s box=%d\n", f, freeF, press, hold, act(), link_->heldItemButton, link_->getItemId, npc->parent ? "Link" : "-", sBox);
        for (i = 0; i < 48; i++) if (INV[i] != before[i]) wrote = f;
        if (EQ.buttonItems[0][0] != ITEM_SWORD_KOKIRI) wrote = f;
    }
    host_printf("%-64s -> free frames before get-item: %d; slot 18 = 0x%02X, slot %d = 0x%02X, B = 0x%02X, C-left = 0x%02X, C-down = 0x%02X, heldItemButton=%d%s\n", name, freeF, INV[18], slotX, INV[slotX],
                EQ.buttonItems[0][0], EQ.buttonItems[0][1], EQ.buttonItems[0][2], link_->heldItemButton, wrote < 0 ? " (NO WRITE)" : "");
}
int main(int argc, char** argv) {
    int v = argc > 1, i; static char nmb[128];
    host_printf("== Kotake, second mushroom of the cycle (EnTrt_GetMushroom 0x889 -> EnTrt_PayForMushroom)\n");
    run(0, 0, 1, 0, SLOT_BOMB, ITEM_BOMB, v, "no input");
    for (i = 1; i <= 3; i++) run(0, BTN_CDOWN, i, 0, SLOT_BOMB, ITEM_BOMB, v, i == 1 ? "press C-down (bombs) on free frame 1" : i == 2 ? "press C-down (bombs) on free frame 2" : "press C-down (bombs) on free frame 3");
    run(0, BTN_CDOWN, 15, 30, SLOT_BOMB, ITEM_BOMB, v, "hold R 30 frames, press C-down (bombs) on frame 15");
    run(0, BTN_CDOWN, 15, 30, SLOT_OCARINA, ITEM_OCARINA_OF_TIME, 0, "hold R 30 frames, press C-down (Ocarina) on frame 15");
    run(0, BTN_CDOWN, 1, 0, SLOT_MASK_ALL_NIGHT, ITEM_MASK_ALL_NIGHT, 0, "press C-down (All-Night Mask) on free frame 1");
    run(0, BTN_CDOWN, 15, 30, SLOT_MASK_ALL_NIGHT, ITEM_MASK_ALL_NIGHT, 0, "hold R, press C-down (All-Night Mask) on frame 15");
    run(0, BTN_B, 1, 0, SLOT_OCARINA, ITEM_NONE, v, "press B on free frame 1 (B is masked for 10 frames)");
    run(0, BTN_B, 15, 30, SLOT_OCARINA, ITEM_NONE, v, "hold R 30 frames, press B (sword) on frame 15");
    host_printf("== Curiosity Shop (EnFsn_MakeOffer -> EnFsn_GiveItem)\n");
    run(1, 0, 1, 0, SLOT_BOMB, ITEM_BOMB, v, "no input");
    run(1, BTN_CDOWN, 1, 0, SLOT_BOMB, ITEM_BOMB, v, "press C-down (bombs) on free frame 1");
    run(1, BTN_CDOWN, 15, 30, SLOT_BOMB, ITEM_BOMB, 0, "hold R 30 frames, press C-down (bombs) on frame 15");
    run(1, BTN_B, 15, 30, SLOT_OCARINA, ITEM_NONE, 0, "hold R 30 frames, press B (sword) on frame 15");
    if (v) host_stub_report();
    return 0;
}
