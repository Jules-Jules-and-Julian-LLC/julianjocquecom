/* The payment gap at the Curiosity Shop and at Kotake's, with a real released fish or real released bugs.
 * REAL, unmodified: all of z_player.c, z_en_trt.c, z_en_fsn.c, z_en_fish.c, z_en_mushi2.c, z_actor.c (Actor_UpdateAll, Actor_OfferGetItem),
 * the cutscene manager, collision, the item page of the pause menu (cursor + equip code), Message_GetState / ShouldAdvance / CloseTextbox,
 * Inventory_UpdateBottleItem. Link is driven by stick and buttons only.
 * MADE UP: the room (flat floor and one counter), the camera scenes, the shopkeeper's place, the length of each text box, and where Link's
 * hand is when he pours (the pose is in the game file). The menu's opening and closing animation is skipped. */
#include "global.h"
#include "overlays/actors/ovl_En_Trt/z_en_trt.h"
#include "overlays/actors/ovl_En_Fsn/z_en_fsn.h"
#include "overlays/actors/ovl_En_Fish/z_en_fish.h"
#include "overlays/actors/ovl_En_Mushi2/z_en_mushi2.h"
extern int host_printf(const char* fmt, ...); extern void* host_calloc(unsigned n); extern void host_free(void* p); extern void host_stub_report(void);
extern int host_run(void (*fn)(void*, void*), void* arg, void* res, int size); extern double host_arg(int, char**, const char*, double);
void Player_Init(Actor*, PlayState*); void Player_Destroy(Actor*, PlayState*); void Player_Update(Actor*, PlayState*);
void Player_Action_Idle(Player*, PlayState*); void Player_Action_18(Player*, PlayState*); void Player_Action_ExchangeItem(Player*, PlayState*); void Player_Action_Talk(Player*, PlayState*); void Player_Action_CsAction(Player*, PlayState*); void Player_Action_65(Player*, PlayState*); void Player_Action_WaitForPutAway(Player*, PlayState*); void Player_Action_68(Player*, PlayState*); void Player_Action_70(Player*, PlayState*);
void EnTrt_Update(Actor*, PlayState*); void EnTrt_IdleSleeping(EnTrt*, PlayState*); void EnTrt_PayForMushroom(EnTrt*, PlayState*); void EnTrt_EyesClosed(EnTrt*); void EnTrt_GetMushroom(EnTrt*, PlayState*);
void EnFsn_Idle(EnFsn*, PlayState*); void EnFsn_GiveItem(EnFsn*, PlayState*);
void KaleidoSetup_Update(PlayState*); void KaleidoScope_UpdateItemCursor(PlayState*); void KaleidoScope_UpdateItemEquip(PlayState*);
extern ActorProfile En_Fish_Profile, En_Mushi2_Profile;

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
static CutsceneEntry sCs[6]; /* made-up camera scenes, filled in setup() */
s16 Play_GetOriginalSceneId(s16 id) { return id; }
Lights* LightContext_NewLights(LightContext* l, GraphicsContext* g) { return &sLights; }
void* Effect_GetByIndex(s32 i) { return sEffect; }
extern Vec3s sPlayerSkeletonBaseTransl;
s32 DmaMgr_RequestAsync(DmaRequest* req, void* vram, uintptr_t vrom, size_t size, UNK_TYPE4 u, OSMesgQueue* q, OSMesg m) { bzero(vram, size); *(Vec3s*)vram = sPlayerSkeletonBaseTransl; return 0; }
s16 Camera_GetInputDirYaw(Camera* camera) { return -0x8000; } /* stick up = towards -z */
u8 Item_CheckObtainability(u8 item) { return ITEM_NONE; }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }
static int sRupees;
u8 Item_Give(PlayState* play, u8 item) { sRupees += item == ITEM_RUPEE_HUGE ? 200 : item == ITEM_RUPEE_PURPLE ? 50 : item == ITEM_RUPEE_RED ? 20 : item == ITEM_RUPEE_10 ? 10 : item == ITEM_RUPEE_BLUE ? 5 : 0; return ITEM_NONE; }

static PlayState* play; static Player* link_; static GraphicsContext sGfxCtx; static Actor* npc; static int sWho;
#define INV gSaveContext.save.saveInfo.inventory.items
#define EQ gSaveContext.save.saveInfo.equips
#define MSG (&play->msgCtx)
/* ---- text boxes: length and end type are made up / read from the NPC code; the state logic is real ---- */
static int sBoxLen = 20, sLeft;
static void openBox(u16 id, Actor* a, int len) {
    MSG->currentTextId = id; MSG->msgLength = 1; MSG->nextTextId = 0xFFFF; MSG->choiceIndex = 0; MSG->msgMode = MSGMODE_TEXT_DISPLAYING; sLeft = len; if (a) MSG->talkActor = a;
    MSG->textboxEndType = id == 0xFF ? TEXTBOX_ENDTYPE_PAUSE_MENU : (id == 0x29EF || id == 0x29D0 || id == 0x83E || id == 0x88A) ? TEXTBOX_ENDTYPE_TWO_CHOICE : id < 0x100 ? TEXTBOX_ENDTYPE_DEFAULT : TEXTBOX_ENDTYPE_EVENT;
}
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) { openBox(id, a, sBoxLen); }
void Message_ContinueTextbox(PlayState* p, u16 id) { openBox(id, NULL, sBoxLen); }
static void msgUpdate(void) { /* same rules as Message_Update, z_message.c:5569-5640 and 5765 */
    if (MSG->msgMode == MSGMODE_TEXT_DISPLAYING) { if (--sLeft <= 0) MSG->msgMode = MSGMODE_TEXT_DONE; }
    else if (MSG->msgMode == MSGMODE_TEXT_DONE) { if (MSG->textboxEndType == TEXTBOX_ENDTYPE_DEFAULT && Message_ShouldAdvance(play)) Message_CloseTextbox(play); }
    else if (MSG->msgMode == MSGMODE_TEXT_CLOSING) { if (--MSG->stateTimer == 0) { MSG->msgMode = MSGMODE_NONE; MSG->msgLength = 0; MSG->currentTextId = 0; } }
}

extern AnimationHeader gameplay_keep_Anim_02F0EC, gameplay_keep_Anim_02E65C, gameplay_keep_Anim_05140C, gKotakeIdleAnim, gKotakeHalfAwakeAnim, gKotakeSleepingAnim, gKotakeWakeUpAnim, gKotakeHandsOnCounterAnim;
extern FlexSkeletonHeader gKotakeSkel; static s16 sNoFrames[64];
static void blankAnim(AnimationHeader* a, int frames) { a->common.frameCount = frames; a->frameData = sNoFrames; a->jointIndices = (void*)sNoFrames; a->staticIndexMax = 1; } /* poses and lengths are in the game file: blank, made-up lengths */
static Vec3s sVtx[16]; static CollisionPoly sPoly[8]; static SurfaceType sSurf[1]; static CollisionHeader sHeader;
static StandardLimb sLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL }; static void* sLimbs[32];
static void Npc_Update(Actor* thisx, PlayState* p) { if (sWho) ((EnFsn*)thisx)->actionFunc((EnFsn*)thisx, p); else { EnTrt* t = (EnTrt*)thisx; t->actionFunc(t, p); SkelAnime_Update(&t->skelAnime); } }
static void NoDraw(Actor* a, PlayState* p) {} static void NoInit(Actor* a, PlayState* p) {}
static ActorProfile sPlayerProf = { ACTOR_PLAYER, ACTORCAT_PLAYER, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, NoDraw };
static ActorProfile sTrtProf = { ACTOR_EN_TRT, ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(EnTrt), NoInit, NoInit, Npc_Update, NoDraw };
static ActorProfile sFsnProf = { ACTOR_EN_FSN, ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(EnFsn), NoInit, NoInit, Npc_Update, NoDraw };
static void quad(int k, int x0, int y0, int z0, int x1, int y1, int z1, int nx, int ny, int nz, int dist) { /* axis-aligned rectangle */
    Vec3s* v = &sVtx[k * 4]; int i;
    v[0].x = x0; v[0].y = y0; v[0].z = z0; v[2].x = x1; v[2].y = y1; v[2].z = z1;
    if (ny) { v[1].x = x0; v[1].y = y0; v[1].z = z1; v[3].x = x1; v[3].y = y0; v[3].z = z0; }
    else if (nz) { v[1].x = x1; v[1].y = y0; v[1].z = z0; v[3].x = x0; v[3].y = y1; v[3].z = z0; }
    else { v[1].x = x0; v[1].y = y0; v[1].z = z1; v[3].x = x0; v[3].y = y1; v[3].z = z0; }
    for (i = 0; i < 2; i++) { CollisionPoly* p = &sPoly[k * 2 + i]; p->flags_vIA = k * 4; p->flags_vIB = k * 4 + i + 1; p->vIC = k * 4 + i + 2; p->normal.x = nx * 32767; p->normal.y = ny * 32767; p->normal.z = nz * 32767; p->dist = dist; }
}
typedef struct { int who, thing, seed, boxLen, react, act, delay, verbose; float hand, handY, relX, relZ; int relDir, close, at, mash; u16 hold; } Cfg; /* who 0 Kotake 1 Curiosity Shop; thing 0 none 1 fish 2 bugs */
typedef struct { int ok, talk, held, free, paid, rupees, emptied, sold, first, thingAlive; float dist; u8 inv[48], bi[4], bs[4], swf; } Res;

static void setup(const Cfg* c) {
    int i; sWho = c->who; sBoxLen = c->boxLen;
    play = host_calloc(sizeof(PlayState));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = (uintptr_t)(i << 24) - K0BASE;
    play->state.gfxCtx = &sGfxCtx; Matrix_Init(&play->state); play->state.framerateDivisor = 3; Actor_SetMovementScale(3); R_UPDATE_RATE = 3;
    for (i = 0; i < ARRAY_COUNT(play->objectCtx.slots); i++) play->objectCtx.slots[i].segment = sObjectSpace;
    for (i = 0; i < ARRAY_COUNT(play->playerCsIds); i++) play->playerCsIds[i] = CS_ID_NONE;
    for (i = 0; i < NUM_CAMS; i++) play->cameraPtrs[i] = &play->mainCamera;
    play->roomCtx.prevRoom.num = -1; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; play->sceneId = sWho ? SCENE_AYASHIISHOP : SCENE_WITCH_SHOP;
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30; gSaveContext.save.day = 1;
    for (i = 0; i < 48; i++) INV[i] = ITEM_NONE;
    for (i = 0; i < 16; i++) { ((u8*)EQ.buttonItems)[i] = ITEM_NONE; ((u8*)EQ.cButtonSlots)[i] = SLOT_NONE; }
    EQ.buttonItems[0][0] = ITEM_SWORD_KOKIRI; EQ.cButtonSlots[0][0] = SLOT_OCARINA; EQ.equipment = 0x11;
    for (i = 0; i < 4; i++) gSaveContext.buttonStatus[i] = BTN_ENABLED;
    gSaveContext.buttonStatus[0] = BTN_DISABLED; /* both shops are RESTRICTIONS_INDOORS: the sword is greyed out (scene_table.h:29,35; z_parameter.c:70) */
    for (i = 0; i < ARRAY_COUNT(sLimbs); i++) sLimbs[i] = &sLimb;
    for (i = 0; i < PLAYER_FORM_MAX; i++) { gPlayerSkeletons[i]->sh.segment = sLimbs; gPlayerSkeletons[i]->sh.limbCount = PLAYER_LIMB_MAX - 1; gPlayerSkeletons[i]->dListCount = 18; }
    gActorOverlayTable[ACTOR_PLAYER].profile = &sPlayerProf; gActorOverlayTable[ACTOR_EN_TRT].profile = &sTrtProf; gActorOverlayTable[ACTOR_EN_FSN].profile = &sFsnProf;
    gActorOverlayTable[ACTOR_EN_FISH].profile = &En_Fish_Profile; gActorOverlayTable[ACTOR_EN_MUSHI2].profile = &En_Mushi2_Profile;
    quad(0, -1500, 10, -1500, 1500, 10, 1500, 0, 1, 0, -10); /* the talk spot needs a floor above height 0 */
    if (sWho) { quad(1, -200, 10, -48, 200, 50, -48, 0, 0, 1, 48); quad(2, -200, 50, -90, 200, 50, -48, 0, 1, 0, -50); } /* counter placed so that Link leaning on it stands at z = -34, where the shop puts him */
    else { quad(1, -63, 10, -200, -63, 50, 200, 1, 0, 0, 63); quad(2, -105, 50, -200, -63, 50, 200, 0, 1, 0, -50); } /* counter placed so that Link leaning on it is just inside Kotake's talk spot (x = -50 to -25) */
    sHeader.minBounds.x = sHeader.minBounds.z = -1500; sHeader.minBounds.y = -200; sHeader.maxBounds.x = sHeader.maxBounds.z = 1500; sHeader.maxBounds.y = 1200;
    sHeader.numVertices = 12; sHeader.vtxList = sVtx; sHeader.numPolygons = 6; sHeader.polyList = sPoly; sHeader.surfaceTypeList = sSurf;
    BgCheck_Allocate(&play->colCtx, play, &sHeader); CollisionCheck_InitContext(play, &play->colChkCtx);
    play->pauseCtx.itemVtx = host_calloc(100 * sizeof(Vtx));
    for (i = 0; i < 6; i++) { sCs[i].priority = 700; sCs[i].length = -1; sCs[i].csCamId = 0; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE; sCs[i].additionalCsId = -1; sCs[i].customValue = 255; }
    blankAnim(&gameplay_keep_Anim_02F0EC, 20); blankAnim(&gameplay_keep_Anim_02E65C, 20); blankAnim(&gameplay_keep_Anim_05140C, 8); blankAnim(&gKotakeIdleAnim, 40); blankAnim(&gKotakeHalfAwakeAnim, 60); blankAnim(&gKotakeSleepingAnim, 40); blankAnim(&gKotakeWakeUpAnim, 40); blankAnim(&gKotakeHandsOnCounterAnim, 40);
    CutsceneManager_Init(play, sCs, 6); play->state.frames = play->gameplayFrames = c->seed * 7;
    link_ = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, c->relX, 10, c->relZ, 0, c->relDir, 0, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D));
    npc = Actor_Spawn(&play->actorCtx, play, sWho ? ACTOR_EN_FSN : ACTOR_EN_TRT, sWho ? 1 : -100, 10, sWho ? -90 : 5, 0, 0, 0, 0);
    if (sWho) { EnFsn* t = (EnFsn*)npc; t->actionFunc = EnFsn_Idle; t->animIndex = 1; t->lookToShopkeeperCsId = 0; t->lookToShelfCsId = 1; t->lookToShopkeeperFromShelfCsId = 2; t->lookToShopkeeperBuyingCsId = 3; }
    else { EnTrt* t = (EnTrt*)npc; t->actionFunc = EnTrt_IdleSleeping; t->blinkFunc = EnTrt_EyesClosed; t->lookForwardCutscene = 0; t->lookToShelfCsId = 1; t->lookToShopkeeperCsId = 2; t->getMushroomCsId = 3; t->timer = 40; t->flags = 3; /* already spoken to; first mushroom sold on an earlier visit */
        SET_WEEKEVENTREG(WEEKEVENTREG_GAVE_KOTAKE_MUSHROOM); SET_WEEKEVENTREG(WEEKEVENTREG_SAVED_KOUME); SkelAnime_InitFlex(play, &t->skelAnime, &gKotakeSkel, &gKotakeSleepingAnim, NULL, NULL, 0); }
    npc->room = -1; Rand_Seed(c->seed * 7919 + 1);
}
static float sHand, sHandY; static int sMenuReq, sMenuDone; static u16 sMenuBtn; static int sMenuSlot; static float sSx, sSy; static u16 sHold;
static void useMenu(void) { /* real cursor and equip code on the item page */
    PauseContext* pc = &play->pauseCtx; Input* in = CONTROLLER1(&play->state); int g;
    pc->state = PAUSE_STATE_MAIN; pc->mainState = PAUSE_MAIN_STATE_IDLE; pc->pageIndex = PAUSE_ITEM; pc->cursorSpecialPos = 0; pc->stickAdjX = pc->stickAdjY = 0;
    pc->cursorPoint[0] = sMenuSlot; pc->cursorXIndex[0] = sMenuSlot % 6; pc->cursorYIndex[0] = sMenuSlot / 6; pc->cursorItem[0] = INV[sMenuSlot]; pc->cursorSlot[0] = sMenuSlot;
    in->press.button = sMenuBtn; KaleidoScope_UpdateItemCursor(play); in->press.button = 0;
    for (g = 0; g < 40 && pc->mainState == PAUSE_MAIN_STATE_EQUIP_ITEM; g++) KaleidoScope_UpdateItemEquip(play);
    pc->state = PAUSE_STATE_OFF; sMenuDone++;
}
/* one game frame, in the order of Play_UpdateMain / Play_Main */
static void step(u16 press) {
    static u16 prev; Input* in = CONTROLLER1(&play->state); in->press.button = press; in->cur.button = press | sHold; in->rel.stick_x = in->cur.stick_x = sSx; in->rel.stick_y = in->cur.stick_y = sSy;
    play->state.frames++;
    if ((MSG->msgMode == MSGMODE_NONE) || ((MSG->currentTextId == 0xFF) && (MSG->msgMode == MSGMODE_TEXT_DONE) && (MSG->textboxEndType == TEXTBOX_ENDTYPE_PAUSE_MENU)) || ((MSG->currentTextId >= 0x100) && (MSG->currentTextId <= 0x200))) KaleidoSetup_Update(play);
    if (play->pauseCtx.state != PAUSE_STATE_OFF) { useMenu(); }
    else {
        AnimTaskQueue_Reset(&play->animTaskQueue); play->gameplayFrames++;
        CollisionCheck_OC(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
        link_->leftHandWorld.pos.x = link_->actor.world.pos.x + Math_SinS(link_->actor.shape.rot.y) * sHand; link_->leftHandWorld.pos.z = link_->actor.world.pos.z + Math_CosS(link_->actor.shape.rot.y) * sHand; link_->leftHandWorld.pos.y = link_->actor.world.pos.y + sHandY;
        Actor_UpdateAll(play, &play->actorCtx); AnimTaskQueue_Update(play, &play->animTaskQueue);
        msgUpdate();
    }
    CutsceneManager_Update(); CutsceneManager_ClearWaiting();
}
static const char* act(void) { void* f = link_->actionFunc; return f == Player_Action_Idle ? "Idle" : f == Player_Action_18 ? "Shield" : f == Player_Action_ExchangeItem ? "ShowItem" : f == Player_Action_Talk ? "Talk" : f == Player_Action_CsAction ? "CsAction" : f == Player_Action_65 ? "GetItem" : f == Player_Action_WaitForPutAway ? "PutAway" : f == Player_Action_68 ? "Swing" : f == Player_Action_70 ? "Pour" : "other"; }
static Actor* thing(int* n) { Actor *a, *best = NULL; *n = 0; for (a = play->actorCtx.actorLists[ACTORCAT_ITEMACTION].first; a; a = a->next) if (a->id == ACTOR_EN_FISH || a->id == ACTOR_EN_MUSHI2) { ++*n; if (!best || a->xzDistToPlayer < best->xzDistToPlayer) best = a; } return best; }
static int waiting(void) { return sWho ? ((EnFsn*)npc)->actionFunc == EnFsn_GiveItem : ((EnTrt*)npc)->actionFunc == EnTrt_PayForMushroom; }
static int isFree(void) { return !(link_->stateFlags1 & (PLAYER_STATE1_20000000 | PLAYER_STATE1_TALKING)) && link_->csAction == 0 && (link_->actionFunc == Player_Action_Idle || link_->actionFunc == Player_Action_18 || !Player_InCsMode(play)); }
static int buttonIsUp(void) { return MSG->msgMode == MSGMODE_TEXT_DONE; }
static const char* nm(int it) { return it == 0x12 ? "EmptyBottle" : it == 0x1A ? "Fish" : it == 0x1B ? "Bugs" : it == 0x22 ? "GoldDust" : it == 0x23 ? "Mushroom" : it == 0xFF ? "-" : it == 0x0A ? "Beans" : it == 0x3A ? "Mask" : it == 0x25 ? "Chateau" : "?"; }
static void show(const char* t) { host_printf("    %-34s C-left=%s/%d C-down=%s/%d C-right=%s/%d | bottles: %s %s %s | beans slot: %s | rupees +%d\n", t, nm(EQ.buttonItems[0][1]), (s8)EQ.cButtonSlots[0][1], nm(EQ.buttonItems[0][2]), (s8)EQ.cButtonSlots[0][2], nm(EQ.buttonItems[0][3]), (s8)EQ.cButtonSlots[0][3], nm(INV[18]), nm(INV[19]), nm(INV[20]), nm(INV[SLOT_MAGIC_BEANS]), sRupees); }

/* autopilot for the talk: press A (or C-left at the "which item" prompt) `react` frames after a box is ready */
static int talkOn(const Cfg* c, int limit, int stopWhenWaiting) {
    int f, ready = 0;
    for (f = 0; f < limit; f++) {
        u16 b = 0;
        if (stopWhenWaiting && waiting()) return f;
        if (buttonIsUp()) { if (++ready > c->react) { b = MSG->currentTextId == 0xFF ? BTN_CLEFT : BTN_A; ready = 0; } } else ready = 0;
        step(b);
    }
    return -1;
}
enum { A_NOTHING, A_SWING, A_MOVE_EMPTY, A_PUT_BEANS, A_WALK, A_LEAVE_SWING, A_MOVE_THEN_SWING, A_PRESS_B };
static void run(void* cp, void* rp) {
    const Cfg* c = cp; Res* r = rp; int f, i, n, t0, g; Actor* t; u8 soldItem = c->who ? ITEM_GOLD_DUST : ITEM_MUSHROOM;
    bzero(r, sizeof(*r)); setup(c); sHand = c->hand; sHandY = c->handY;
    INV[18] = soldItem; EQ.buttonItems[0][1] = soldItem; EQ.cButtonSlots[0][1] = 18;                                     /* C-left: the bottle to sell */
    INV[SLOT_MAGIC_BEANS] = ITEM_MAGIC_BEANS; if (c->at && c->act == A_SWING) { INV[20] = ITEM_BOTTLE; EQ.buttonItems[0][2] = ITEM_BOTTLE; EQ.cButtonSlots[0][2] = 20; }                                                                            /* an item we would not miss, not on a button */
    if (c->thing) { INV[19] = c->thing == 1 ? ITEM_FISH : ITEM_BUG; EQ.buttonItems[0][3] = INV[19]; EQ.cButtonSlots[0][3] = 19; } /* C-right: the bottle with the animal */
    for (f = 0; f < 60 && (f < 5 || link_->actionFunc != Player_Action_Idle); f++) step(0);
    for (f = 0; f < 5; f++) step(0);
    if (c->thing) {
        step(BTN_CRIGHT); /* pour it out: the real bottle action */
        for (f = 1; f < 200; f++) { step(0); if (c->verbose > 1 && f < 30) host_printf("   . %d %s y=%.0f bg=%X st1=%X item=%d hud=%d\n", f, act(), link_->actor.world.pos.y, link_->actor.bgCheckFlags, link_->stateFlags1, link_->itemAction, link_->heldItemButton); t = thing(&n); if (t && !r->first) { r->first = f; if (c->verbose) host_printf("  C-right pressed: %d frames later %d animal(s) out, %.0f units from Link\n", f, n, t->xzDistToPlayer); } if (r->first && link_->actionFunc == Player_Action_Idle) break; }
        if (!r->first) { if (c->verbose) host_printf("  nothing was poured (action %s)\n", act()); return; }
        if (c->verbose) host_printf("  Link can move again %d frames after the C press\n", f);
    }
    if (c->close) { /* walk up to the animal with the stick until it is about 18 units away, staying inside the talk spot */
        for (f = 0; f < 40; f++) { float dx, dz, d; t = thing(&n); if (!t) break; dx = t->world.pos.x - link_->actor.world.pos.x; dz = t->world.pos.z - link_->actor.world.pos.z; d = sqrtf(dx * dx + dz * dz); if (d < 20) break; sSx = dx / d * 40; sSy = -dz / d * 40; step(0); }
        sSx = sSy = 0; step(0); step(0); }
    g = 0; if (c->who) sSy = 25; else sSx = -25; while (g++ < 5) step(0); sSx = sSy = 0; step(0); /* turn to the shopkeeper with a light tilt */
    t0 = play->gameplayFrames; step(BTN_A);
    for (f = 0; f < 6; f++) step(0);
    if (!(link_->stateFlags1 & PLAYER_STATE1_TALKING)) { if (c->verbose) host_printf("  the talk did not start (pos %.0f %.0f, action %s)\n", link_->actor.world.pos.x, link_->actor.world.pos.z, act()); return; }
    f = talkOn(c, 1500, 1); if (f < 0) { if (c->verbose) host_printf("  never got to the payment: text %X mode %d action %s\n", MSG->currentTextId, MSG->msgMode, act()); return; }
    r->ok = 1; r->talk = play->gameplayFrames - t0; t = thing(&n); r->dist = t ? t->xzDistToPlayer : -1;
    if (c->verbose) { host_printf("  last A press came %d frames (%.1f s) after the talk began; nearest animal %.0f units away\n", r->talk, r->talk / 20.0f, r->dist); show("at the last A press"); }
    for (f = 1; f < 700; f++) {
        u16 b = 0; int fr = isFree() && MSG->msgMode == MSGMODE_NONE, k = r->free - c->delay;
        if (fr && k == 0) { if (c->act == A_SWING) b = BTN_CRIGHT; if (c->act == A_PRESS_B) b = BTN_B; if (c->act == A_MOVE_EMPTY || c->act == A_MOVE_THEN_SWING) { b = BTN_START; sMenuSlot = 18; sMenuBtn = BTN_CDOWN; } if (c->act == A_PUT_BEANS) { b = BTN_START; sMenuSlot = SLOT_MAGIC_BEANS; sMenuBtn = BTN_CLEFT; } }
        if (c->mash ? f % c->mash == c->at % c->mash : (c->at && f == c->at)) { if (c->act == A_SWING) b = BTN_CDOWN; if (c->act == A_MOVE_EMPTY) { b = BTN_START; sMenuSlot = 18; sMenuBtn = BTN_CDOWN; } if (c->act == A_PUT_BEANS) { b = BTN_START; sMenuSlot = SLOT_MAGIC_BEANS; sMenuBtn = BTN_CLEFT; } } if (!c->mash && c->at && f != c->at) b = 0;
        sHold = c->hold;
        if (fr && k == 20 && c->act == A_MOVE_THEN_SWING) b = BTN_CRIGHT;
        sSx = sSy = 0; if (c->act == A_WALK && fr && k >= 0) { if (c->who) sSx = 60; else sSy = 60; }
        if (fr) r->free++;
        i = sMenuDone; step(b);
        if (c->verbose && (f <= 8 || !waiting() || b)) host_printf("  +%-3d %s press=%04X action=%-8s held button=%d offer=%d box=%d csAction=%d\n", f, fr ? "FREE  " : "locked", b, act(), link_->heldItemButton, link_->getItemId, MSG->msgMode, link_->csAction);
        if (c->verbose && sMenuDone > i) show("after closing the menu");
        if (MSG->msgMode == MSGMODE_TEXT_DONE && waiting()) { if (c->verbose) { host_printf("  +%d a box is up (text %X): press A\n", f, MSG->currentTextId); } step(BTN_A); f++; }
        if (!waiting()) break;
    }
    r->paid = f < 700; r->held = f; t = thing(&n); r->thingAlive = n;
    if (r->paid) { sSx = sSy = 0; for (i = 0; i < 90; i++) step(MSG->msgMode == MSGMODE_TEXT_DONE && MSG->currentTextId < 0x100 ? BTN_A : 0); }
    r->rupees = sRupees; r->sold = INV[18] == soldItem; bcopy(INV, r->inv, 48); bcopy(EQ.buttonItems[0], r->bi, 4); bcopy(EQ.cButtonSlots[0], r->bs, 4); r->swf = INV[0xFF];
    if (c->verbose) { host_printf("  payment %s %d frames (%.1f s) after the last A press; Link was free for %d frames (%.1f s)\n", r->paid ? "started" : "NEVER started within", f, f / 20.0f, r->free, r->free / 20.0f); show("after the payment"); }
    if (c->verbose > 1) host_stub_report();
}
/* what the leftover button does: the c035-0 sale, then a fish on the floor */
static int endTalk(void) { int f; for (f = 0; f < 600; f++) { u16 b = 0; if (MSG->msgMode == MSGMODE_TEXT_DONE) { if (MSG->textboxEndType == TEXTBOX_ENDTYPE_TWO_CHOICE) MSG->choiceIndex = 1; b = (f & 1) ? BTN_A : 0; } step(b); if (sWho ? ((EnFsn*)npc)->actionFunc == EnFsn_Idle : 0) break; } for (f = 0; f < 30; f++) step(0); return link_->actionFunc == Player_Action_Idle; }
static void settle(int n) { int i; for (i = 0; i < n; i++) step(MSG->msgMode == MSGMODE_TEXT_DONE && MSG->currentTextId < 0x100 ? BTN_A : 0); }
static void leftover(void* cp, void* rp) {
    Cfg* c = cp; int i, n, before; Actor* t;
    run(c, rp); sHold = 0; host_printf("  talk ended: %d\n", endTalk()); show("after leaving the talk");
    host_printf("  made up: a fish is put on the floor 20 units from Link. Then C-left, the leftover button, is pressed\n");
    Actor_Spawn(&play->actorCtx, play, ACTOR_EN_FISH, link_->actor.world.pos.x + 20, 12, link_->actor.world.pos.z, 0, 0, 0, FISH_PARAMS(ENFISH_0)); step(0); step(0); step(0);
    step(BTN_CLEFT); settle(200); thing(&n); show("after C-left next to the fish"); host_printf("    fish left on the floor: %d; byte the game wrote outside the item list: %02X\n", n, INV[0xFF]);
    step(BTN_CLEFT); settle(200); thing(&n); show("after C-left again (pours it out)"); host_printf("    fish on the floor: %d\n", n);
    step(BTN_CLEFT); settle(200); show("after C-left again (catches it)");
    before = sRupees; for (i = 0; i < 60; i++) { float dx = -5 - link_->actor.world.pos.x, dz = -30 - link_->actor.world.pos.z, d = sqrtf(dx * dx + dz * dz); if (d < 4) break; sSx = dx / d * 30; sSy = -dz / d * 30; step(0); } sSx = sSy = 0; step(0); step(0); sSy = 25; for (i = 0; i < 4; i++) step(0); sSy = 0; step(0); step(0); host_printf("  Link walks back to the counter (%.0f, %.0f) and talks again: ", link_->actor.world.pos.x, link_->actor.world.pos.z); step(BTN_A); settle(6); host_printf("%s\n", act()); i = talkOn(c, 1500, 1); host_printf("  talk again, show C-left: payment reached %d\n", i >= 0); settle(120); show("after selling from the leftover button"); host_printf("    rupees for it: %d\n", sRupees - before);
}
static void sweepAt(const char* name, int who, int act, u16 hold) {
    int o; Cfg c; Res r; host_printf("  %-52s", name);
    for (o = 1; o <= 12; o++) { extern Cfg base0(int); c = base0(who); c.at = o; c.act = act; c.hold = hold; c.delay = 9999; bzero(&r, sizeof(r)); host_run(run, &c, &r, sizeof(r)); host_printf(" %s", r.sold && r.rupees ? "KEPT" : "."); }
    host_printf("\n");
}
static void mashAt(const char* name, int who, int period, u16 hold) { /* every possible starting frame of the mashing */
    int o, n = 0; Cfg c; Res r; extern Cfg base0(int);
    for (o = 1; o <= period; o++) { c = base0(who); c.at = o; c.mash = period; c.act = A_SWING; c.hold = hold; c.delay = 9999; bzero(&r, sizeof(r)); host_run(run, &c, &r, sizeof(r)); n += r.sold && r.rupees; }
    host_printf("  %-52s one press every %d frames (%d a second): works for %d of %d starting points\n", name, period, 20 / period, n, period);
}
#define SEEDS 200
static int cmpi(int a, int b) { return a - b; }
static void many(const char* name, Cfg c, int seeds) {
    int s, i, j, ok = 0, over1 = 0, over20 = 0, keep = 0, nov = 0, other = 0; static int fr[2000]; Res r; long rup = 0; float ds = 0;
    for (s = 0; s < seeds; s++) { c.seed = s + 1; bzero(&r, sizeof(r)); if (host_run(run, &c, &r, sizeof(r)) || !r.ok || !r.paid) { nov++; if (nov == 1) host_printf("  (seed %d failed: talk ok %d, paid %d)\n", c.seed, r.ok, r.paid); continue; }
        fr[ok++] = r.free; over1 += r.free > 1; over20 += r.free >= 20; keep += r.sold; rup += r.rupees; ds += r.dist; other += r.inv[SLOT_MAGIC_BEANS] == ITEM_BOTTLE; }
    for (i = 1; i < ok; i++) for (j = i; j > 0 && fr[j] < fr[j - 1]; j--) { int t = fr[j]; fr[j] = fr[j - 1]; fr[j - 1] = t; }
    if (!ok) { host_printf("  %-52s no usable run (%d failed)\n", name, nov); return; }
    host_printf("  %-52s free frames min %3d / middle %3d / max %3d | over 1 frame: %3d%% | 1 s or more: %3d%% | bottle kept %3d%% | beans became a bottle %3d%% | rupees %ld | failed %d\n",
        name, fr[0], fr[ok / 2], fr[ok - 1], over1 * 100 / ok, over20 * 100 / ok, keep * 100 / ok, other * 100 / ok, rup / ok, nov);
}
static Cfg base(int who, int thing) { Cfg c; bzero(&c, sizeof(c)); c.who = who; c.thing = thing; c.boxLen = 25; c.react = 5; c.hand = 20; c.handY = 25; c.seed = 1;
    if (who) { c.relX = -20; c.relZ = -33; c.relDir = 0x4000; } else { c.relX = -48; c.relZ = 5; c.relDir = 0x4000; c.close = 1; } return c; } /* back to the counter */
Cfg base0(int who) { return base(who, 0); }
extern int host_fmt(char* b, const char* f, int x, int y);
#define snprintf_(b, t) host_fmt(b, t, 0, 0)
#define snprintf2_(b, i, t) host_fmt(b, "box %d frames, whole talk %d frames", i, t)
#define snprintf3_(b, i) host_fmt(b, "drops %d units in front", i, 0)
#include "scenes.inc.c"
