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
static CutsceneEntry sCs[2] = { { 700, -1, 0, CS_SCRIPT_ID_NONE, -1, 0, 255, 0, 0, 0 }, { 700, -1, 0, CS_SCRIPT_ID_NONE, -1, 0, 255, 0, 0, 0 } }; /* made-up camera cutscenes, no scripts */
s16 Play_GetOriginalSceneId(s16 id) { return id; }
Lights* LightContext_NewLights(LightContext* l, GraphicsContext* g) { return &sLights; }
void* Effect_GetByIndex(s32 i) { return sEffect; }
extern Vec3s sPlayerSkeletonBaseTransl;
s32 DmaMgr_RequestAsync(DmaRequest* req, void* vram, uintptr_t vrom, size_t size, UNK_TYPE4 u, OSMesgQueue* q, OSMesg m) { bzero(vram, size); *(Vec3s*)vram = sPlayerSkeletonBaseTransl; return 0; }
s16 Camera_GetInputDirYaw(Camera* camera) { return -0x8000; }
u8 Item_CheckObtainability(u8 item) { return ITEM_NONE; }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }

/* message box model: 0 none, 1 waits for A (EVENT), 2 choice, 3 closing (4-frame timer set by the NPC), 4 pause-menu prompt (0xFF) */
static int sBox, sAdvance;
u8 Message_GetState(MessageContext* m) { return m->msgMode == MSGMODE_TEXT_CLOSING ? TEXT_STATE_CLOSING : sBox == 1 ? TEXT_STATE_EVENT : sBox == 2 ? TEXT_STATE_CHOICE : sBox == 4 ? TEXT_STATE_PAUSE_MENU : TEXT_STATE_NONE; }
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
void KaleidoSetup_Update(PlayState* play); void Player_SetupTalk(PlayState* play, Player* this); void Player_Action_Talk(Player*, PlayState*); void Player_Action_CsAction(Player*, PlayState*); void Player_Action_65(Player*, PlayState*); void Player_Action_WaitForPutAway(Player*, PlayState*);
static int sPausedOn, sReequip, sReItem, sReSlot; /* START was accepted; what the player puts on the held button in the menu */
/* one game frame, in the order of Play_UpdateMain / Play_Main */
static void step(u16 press, u16 hold) {
    Input* in = CONTROLLER1(&play->state); MessageContext* m = &play->msgCtx;
    in->press.button = press; in->cur.button = press | hold;
    if (sBox != 3) { m->msgMode = sBox ? MSGMODE_TEXT_DONE : MSGMODE_NONE; m->textboxEndType = sBox == 4 ? TEXTBOX_ENDTYPE_PAUSE_MENU : TEXTBOX_ENDTYPE_EVENT; if (sBox == 4) m->currentTextId = 0xFF; }
    /* gate copied from z_play.c:969-975 */
    if ((m->msgMode == MSGMODE_NONE) || ((m->currentTextId == 0xFF) && (m->msgMode == MSGMODE_TEXT_DONE) && (m->textboxEndType == TEXTBOX_ENDTYPE_PAUSE_MENU)) || ((m->currentTextId >= 0x100) && (m->currentTextId <= 0x200)))
        KaleidoSetup_Update(play); /* real, before the actors */
    if (play->pauseCtx.state != PAUSE_STATE_OFF) {
        sPausedOn = 1; /* GLUE: the menu itself. Its real equip code is what ../harness runs; here only the result is written */
        if (sReequip) { EQ.buttonItems[0][sReequip] = sReItem; EQ.cButtonSlots[0][sReequip] = sReSlot; }
        play->pauseCtx.state = PAUSE_STATE_OFF;
    } else { /* actors do not run on a paused frame (z_play.c:1003) */
        AnimTaskQueue_Reset(&play->animTaskQueue); play->gameplayFrames++;
        CollisionCheck_ClearContext(play, &play->colChkCtx);
        Actor_UpdateAll(play, &play->actorCtx); /* real: Link (category 2) before NPCs (category 4) */
        AnimTaskQueue_Update(play, &play->animTaskQueue);
    }
    if (m->msgMode == MSGMODE_TEXT_CLOSING) { sBox = 3; if (--m->stateTimer == 0) { sBox = 0; m->msgMode = MSGMODE_NONE; } } /* z_message.c:5765 */
    CutsceneManager_Update(); CutsceneManager_ClearWaiting(); /* real, end of Play_Main (z_play.c:1513) */
}
static const char* act(void) { void* f = link_->actionFunc; return f == Player_Action_Idle ? "Idle" : f == Player_Action_18 ? "Shield" : f == Player_Action_ExchangeItem ? "ShowItem" : f == Player_Action_Talk ? "Talk" : f == Player_Action_CsAction ? "CsAction" : f == Player_Action_65 ? "GetItem" : f == Player_Action_WaitForPutAway ? "PutAway" : "other"; }

typedef struct { int dupe, slot, started, wrote, held; } Res;
/* who: 0 = Kotake repeat mushroom, 1 = Curiosity Shop. offset = frames after the A press that ends the talk (1 = the next frame). */
static Res run(int who, u16 btn, int offset, u16 hold, int slotX, int itemX, int verbose) {
    Actor* npc; int f, i, before[48]; Res r = { 0, -1, 0, -1, 0 }; u8 sold = who ? ITEM_GOLD_DUST : ITEM_MUSHROOM;
    setup(PLAYER_FORM_HUMAN); CutsceneManager_Init(play, sCs, 2);
    INV[SLOT_BOTTLE_1] = sold; EQ.buttonItems[0][1] = sold; EQ.cButtonSlots[0][1] = SLOT_BOTTLE_1;
    if (itemX != ITEM_NONE) { INV[slotX] = itemX; EQ.buttonItems[0][2] = itemX; EQ.cButtonSlots[0][2] = slotX; }
    npc = Actor_Spawn(&play->actorCtx, play, who ? ACTOR_EN_FSN : ACTOR_EN_TRT, 0, 0, 0, 0, 0, 0, 0);
    if (who) ((EnFsn*)npc)->actionFunc = (void*)NoInit; else ((EnTrt*)npc)->actionFunc = (void*)NoInit;
    for (f = 0; f < 4; f++) step(0, 0);
    /* a conversation in progress, with the shop's camera cutscene running (real Player_SetupTalk and CutsceneManager) */
    link_->talkActor = npc; link_->actor.flags |= ACTOR_FLAG_TALK; Player_SetupTalk(play, link_); sBox = 1;
    CutsceneManager_Queue(0); step(0, 0); CutsceneManager_StartWithPlayerCsAndSetFlag(0, npc); step(0, 0);
    if (verbose) host_printf("  talking: action=%s csAction=%d csId=%d\n", act(), link_->csAction, CutsceneManager_GetCurrentCsId());
    sBox = 4; step(0, 0); CONTROLLER1(&play->state)->press.button = BTN_CLEFT;
    i = func_80123810(play); /* real: sets heldItemButton and starts Player_Action_ExchangeItem */
    if (verbose) host_printf("  shown item action=%d heldItemButton=%d action=%s\n", i, link_->heldItemButton, act());
    link_->actor.textId = 0; sAdvance = 0;
    if (who) { ((EnFsn*)npc)->price = 200; ((EnFsn*)npc)->csId = 0; ((EnFsn*)npc)->cutsceneState = 2; play->msgCtx.choiceIndex = 0; sBox = 2; ((EnFsn*)npc)->actionFunc = EnFsn_MakeOffer; }
    else { ((EnTrt*)npc)->textId = 0x889; ((EnTrt*)npc)->csId = 0; ((EnTrt*)npc)->getMushroomCsId = 1; ((EnTrt*)npc)->cutsceneState = 3; sBox = 1; ((EnTrt*)npc)->actionFunc = EnTrt_GetMushroom; }
    for (f = 0; f < 80; f++) step(0, 0);
    if (verbose) host_printf("  before the last A: action=%s csAction=%d csId=%d npc cutsceneState=%d\n", act(), link_->csAction, CutsceneManager_GetCurrentCsId(), who ? ((EnFsn*)npc)->cutsceneState : ((EnTrt*)npc)->cutsceneState);
    for (i = 0; i < 48; i++) before[i] = INV[i];
    sPausedOn = 0; sAdvance = 1; step(BTN_A, 0); sAdvance = 0; /* the player confirms the last box: the NPC closes it */
    for (f = 1; f < 60 && r.wrote < 0; f++) {
        int locked = (link_->stateFlags1 & PLAYER_STATE1_20000000) != 0, cs0 = link_->csAction, box0 = sBox;
        step(f == offset ? btn : 0, hold);
        if (verbose) host_printf("  +%-2d before: locked=%d csAction=%d box=%d | press=%04X hold=%04X | after: action=%-8s heldItemButton=%d getItemId=%d npc.parent=%s\n", f, locked, cs0, box0, f == offset ? btn : 0, hold, act(), link_->heldItemButton, link_->getItemId, npc->parent ? "Link" : "-");
        for (i = 0; i < 48; i++) if (INV[i] != before[i]) { r.wrote = f; if (i != SLOT_BOTTLE_1) { r.dupe = 1; r.slot = i; } }
    }
    r.started = sPausedOn; r.held = link_->heldItemButton;
    return r;
}
static void sweep(int who, u16 btn, u16 hold, const char* name) {
    int o; Res r;
    host_printf("  %-58s", name);
    for (o = 1; o <= 10; o++) { r = run(who, btn, o, hold, SLOT_BOMB, ITEM_BOMB, 0); host_printf(" %s", r.dupe ? "DUPE" : r.started ? "open" : r.wrote < 0 ? "none" : "."); }
    host_printf("\n");
}
int main(int argc, char** argv) {
    int w, v = argc > 1; Res r;
    for (w = 0; w < 2; w++) {
        host_printf("== %s\n", w ? "Curiosity Shop: EnFsn_MakeOffer -> EnFsn_GiveItem (sells gold dust on C-left)" : "Kotake, repeat mushroom: EnTrt_GetMushroom (0x889) -> EnTrt_PayForMushroom (mushroom on C-left)");
        r = run(w, 0, 0, 0, SLOT_BOMB, ITEM_BOMB, 1);
        host_printf("  no input: bottle emptied %d frames after the last A press; duplicate=%d\n  sweep, one press on frame +1 .. +10 after the last A press (DUPE = sold bottle kept its contents and slot 6 became an empty bottle)\n", r.wrote, r.dupe);
        sReequip = 0; sweep(w, BTN_CDOWN, 0, "press C-down (bombs)"); sweep(w, BTN_CDOWN, BTN_R, "hold R, press C-down (bombs)");
        sReequip = 1; sReItem = ITEM_BOMB; sReSlot = SLOT_BOMB; sweep(w, BTN_START, 0, "press START, put bombs on C-left, close the menu"); sweep(w, BTN_START, BTN_R, "hold R, press START, put bombs on C-left, close the menu"); sReequip = 0;
        sweep(w, BTN_B, 0, "press B"); sweep(w, BTN_B, BTN_R, "hold R, press B");
    }
    if (v) host_stub_report();
    return 0;
}
