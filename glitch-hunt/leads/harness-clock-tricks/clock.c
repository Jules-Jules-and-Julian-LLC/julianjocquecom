/* Three clock tricks of Majora's Mask, run with the game's own code in a MADE-UP room.
 * REAL, unchanged: Play_UpdateMain (z_play.c), Environment_Update with the three-day clock (z_kankyo.c), the day watcher (z_en_test4.c),
 * the scarecrow (z_en_kakasi.c), the "Dawn of" screen (z_daytelop.c), Song of Double Time (z_en_test6.c), text boxes (z_message.c),
 * bottles and timers (z_parameter.c), saving-side day code (z_sram_NES.c), Link (z_player.c).
 * GLUE (made up): a flat floor, texts that say "Hi", blank poses, camera entries, the way each text ENDS (tried in every version),
 * song notes, a console clock that advances exactly 1/20 second per frame, and the part of Play_Init that loads a room. */
#include "global.h"
#include "z64message.h"
#include "z64ocarina.h"
#include "z64shrink_window.h"
#include "overlays/actors/ovl_En_Test4/z_en_test4.h"
#include "overlays/actors/ovl_En_Kakasi/z_en_kakasi.h"
#include "overlays/gamestates/ovl_daytelop/z_daytelop.h"
#include "assets/objects/object_ka/object_ka.h"
extern int host_printf(const char* fmt, ...); extern void* host_calloc(unsigned n); extern void host_free(void* p); extern void host_stub_report(void);
void Player_Action_Idle(Player*, PlayState*); void Player_Action_18(Player*, PlayState*); void Player_Action_63(Player*, PlayState*); void Player_Action_65(Player*, PlayState*);
void Player_Action_Talk(Player*, PlayState*); void Player_Action_CsAction(Player*, PlayState*); void Player_Action_WaitForPutAway(Player*, PlayState*); void Player_Action_ExchangeItem(Player*, PlayState*); void Player_Action_67(Player*, PlayState*); void Player_Action_86(Player*, PlayState*);
extern ActorProfile En_Test4_Profile, En_Kakasi_Profile, En_Test6_Profile;
void Player_Init(Actor*, PlayState*); void Player_Destroy(Actor*, PlayState*); void Player_Update(Actor*, PlayState*);
void Play_UpdateMain(PlayState*); void Message_Init(PlayState*); void Play_Init(GameState*); void DayTelop_Init(GameState*); void DayTelop_Update(DayTelopState*, GameState*);
void Interface_DrawTimers(PlayState*);
extern CutsceneEntry* sSceneCutsceneList; extern s32 t4IsLoaded;

/* ---- glue: memory, objects, hardware ---- */
static RegEditor sRegs; RegEditor* gRegEditor = &sRegs;
uintptr_t gSegments[NUM_SEGMENTS]; f32 gFramerateDivisorHalf = 1.5f; f32 gFramerateDivisorThird = 1.0f;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
static u8 sObjectSpace[4096]; static Lights sLights; static u8 sEffect[4096]; static u8 sGfxPool[4][0x40000];
s32 Object_GetSlot(ObjectContext* o, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* o, s32 slot) { return true; }
void* ZeldaArena_Malloc(size_t n) { return host_calloc(n); }
void* ZeldaArena_MallocR(size_t n) { return host_calloc(n); }
void ZeldaArena_Free(void* p) { host_free(p); }
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t mask) { return host_calloc(n + 16); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return host_calloc(n + 16); }
Lights* LightContext_NewLights(LightContext* l, GraphicsContext* g) { return &sLights; }
void* Effect_GetByIndex(s32 i) { return sEffect; }
extern Vec3s sPlayerSkeletonBaseTransl; extern u8 _message_data_staticSegmentRomStart[];
s32 DmaMgr_RequestAsync(DmaRequest* req, void* vram, uintptr_t vrom, size_t size, UNK_TYPE4 u, OSMesgQueue* q, OSMesg m) { bzero(vram, size); *(Vec3s*)vram = sPlayerSkeletonBaseTransl; return 0; }
s32 DmaMgr_RequestSync(void* vram, uintptr_t vrom, size_t size) {
    uintptr_t base = (uintptr_t)_message_data_staticSegmentRomStart; if (vrom >= base && vrom < base + 0x10000) memcpy(vram, (void*)vrom, size); return 0; }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }
static OcarinaStaff sStaff;
OcarinaStaff* AudioOcarina_GetPlayingStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetRecordingStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetPlaybackStaff(void) { return &sStaff; }
s32 Camera_ChangeStatus(Camera* c, s16 s) { c->status = s; return s; }
s16 Camera_GetCamDirYaw(Camera* c) { return -0x8000; }
s16 Camera_GetInputDirYaw(Camera* c) { return -0x8000; }
static u32 sFrames; /* never reset: the console's own clock */
OSTime osGetTime(void) { return OS_USEC_TO_CYCLES((u64)sFrames * 50000ULL); }

/* ---- room ---- */
static Vec3s sVtx[8]; static CollisionPoly sPoly[8]; static SurfaceType sSurf[1]; static CollisionHeader sHeader; static EnvLightSettings sEnvLights[64];
static StandardLimb sLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL }; static void* sLimbs[64];
static PlayState* play; static Player* link_; static GraphicsContext sGfxCtx; static EnTest4* watcher; static EnKakasi* crow;
#define INV gSaveContext.save.saveInfo.inventory.items
#define EQ gSaveContext.save.saveInfo.equips
static CutsceneEntry sCs[8];
#define CS_DAWN 3
#define CS_CROW 5
static void NoFn(Actor* a, PlayState* p) {}
static ActorProfile sPlayerProf = { ACTOR_PLAYER, ACTORCAT_PLAYER, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_UPDATE_DURING_SOARING_AND_SOT_CS | ACTOR_FLAG_UPDATE_DURING_OCARINA | ACTOR_FLAG_CAN_PRESS_SWITCHES | ACTOR_FLAG_MINIMAP_ICON_ENABLED, GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, NoFn };
static const char* act(void) { void* f = link_->actionFunc; return f == Player_Action_Idle ? "idle" : f == Player_Action_18 ? "shield" : f == Player_Action_63 ? "ocarina" : f == Player_Action_65 ? "holding up the item" : f == Player_Action_Talk ? "talking" : f == Player_Action_WaitForPutAway ? "turning to talk" : f == Player_Action_CsAction ? "scene" : f == Player_Action_ExchangeItem ? "showing item" : f == Player_Action_67 ? "drinking" : f == Player_Action_86 ? "mask change" : "other"; }
static const char* box(void) { u8 s = Message_GetState(&play->msgCtx); return s == TEXT_STATE_NONE ? "-" : s == TEXT_STATE_DONE ? "waits for A" : s == TEXT_STATE_CLOSING ? "closing (last)" : play->msgCtx.msgMode == MSGMODE_TEXT_CLOSING ? "closing" : s == TEXT_STATE_EVENT ? "waits for A (npc)" : s == TEXT_STATE_CHOICE ? "question" : s == TEXT_STATE_PAUSE_MENU ? "show an item" : "text"; }
static s16 sBlankFrames[256]; static JointIndex sBlankJoints[64];
static void crow_model(void) {
    AnimationHeader* a[] = { &object_ka_Anim_007444, &object_ka_Anim_00686C, &object_ka_Anim_0081A4, &object_ka_Anim_007B90, &object_ka_Anim_0071EC, &object_ka_Anim_000214 }; int i;
    for (i = 0; i < ARRAY_COUNT(a); i++) { a[i]->common.frameCount = 20; a[i]->frameData = sBlankFrames; a[i]->jointIndices = sBlankJoints; a[i]->staticIndexMax = 255; }
    object_ka_Skel_0065B0.sh.segment = sLimbs; object_ka_Skel_0065B0.sh.limbCount = OBJECT_KA_LIMB_MAX - 1;
}
static void new_file(int day, u16 time) {
    int i; bzero(&gSaveContext, sizeof(gSaveContext));
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.options.language = LANGUAGE_ENG;
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30; gSaveContext.save.saveInfo.playerData.threeDayResetCount = 5;
    for (i = 0; i < 48; i++) INV[i] = ITEM_NONE;
    for (i = 0; i < 16; i++) { ((u8*)EQ.buttonItems)[i] = ITEM_NONE; ((u8*)EQ.cButtonSlots)[i] = SLOT_NONE; }
    EQ.buttonItems[0][0] = EQ.buttonItems[1][0] = EQ.buttonItems[2][0] = ITEM_SWORD_KOKIRI; EQ.buttonItems[3][0] = ITEM_FD; EQ.equipment = 0x11;
    INV[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME; EQ.buttonItems[0][2] = ITEM_OCARINA_OF_TIME; EQ.cButtonSlots[0][2] = SLOT_OCARINA; /* ocarina on C-down */
    INV[SLOT_BOTTLE_1] = ITEM_BOTTLE; EQ.buttonItems[0][1] = ITEM_BOTTLE; EQ.cButtonSlots[0][1] = SLOT_BOTTLE_1; /* bottle on C-left */
    INV[SLOT_DEKU_STICK] = ITEM_DEKU_STICK; AMMO(ITEM_DEKU_STICK) = 10; EQ.buttonItems[0][3] = ITEM_DEKU_STICK; EQ.cButtonSlots[0][3] = SLOT_DEKU_STICK; /* Deku Stick on C-right */
    for (i = QUEST_SONG_TIME; i <= QUEST_SONG_STORMS; i++) SET_QUEST_ITEM(i);
    gSaveContext.fileNum = 0xFF; gSaveContext.save.day = gSaveContext.save.eventDayCount = day; gSaveContext.save.time = time; gSaveContext.save.isNight = time >= CLOCK_TIME(18, 0) || time < CLOCK_TIME(6, 0);
    gSaveContext.nextDayTime = NEXT_TIME_NONE; for (i = 0; i < 4; i++) gSaveContext.buttonStatus[i] = BTN_ENABLED;
}
/* load a scene: everything except gSaveContext starts afresh. dawnCs: does this scene have the dawn camera scene? withCrow: scarecrow in it? */
static int sDawnCs, sWithCrow;
static void enter(void) {
    int i;
    play = host_calloc(sizeof(PlayState)); play->sceneId = SCENE_TENMON_DAI; gSaveContext.save.entrance = ENTRANCE(ASTRAL_OBSERVATORY, 0);
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = (uintptr_t)(i << 24) - K0BASE;
    bzero(&sGfxCtx, sizeof(sGfxCtx)); play->state.gfxCtx = &sGfxCtx; Matrix_Init(&play->state); play->state.framerateDivisor = 3; Actor_SetMovementScale(3); R_UPDATE_RATE = 3; XREG(70) = 0x28; XREG(73) = 0x1E; /* title_setup.c:24-25 */
    for (i = 0; i < ARRAY_COUNT(play->objectCtx.slots); i++) play->objectCtx.slots[i].segment = sObjectSpace;
    for (i = 0; i < ARRAY_COUNT(play->playerCsIds); i++) play->playerCsIds[i] = CS_ID_NONE;
    play->cameraPtrs[0] = &play->mainCamera; for (i = 1; i < NUM_CAMS; i++) play->cameraPtrs[i] = NULL;
    play->activeCamId = CAM_ID_MAIN; play->mainCamera.status = CAM_STATUS_ACTIVE; play->mainCamera.play = play;
    for (i = 0; i < 8; i++) { CutsceneEntry e = { 700, -1, 0, CS_SCRIPT_ID_NONE, -1, 0, 255, 0, 0, 0 }; sCs[i] = e; }
    sCs[0].csCamId = CS_CAM_ID_GLOBAL_ITEM_GET; sCs[0].additionalCsId = 1; sCs[1].csCamId = CS_CAM_ID_GLOBAL_ITEM_OCARINA; sCs[1].additionalCsId = 2; sCs[2].csCamId = CS_CAM_ID_GLOBAL_SONG_WARP;
    sCs[CS_DAWN].additionalCsId = CS_DAWN + 1;
    play->roomCtx.prevRoom.num = -1; gSaveContext.nextCutsceneIndex = 0xFFEF; gSaveContext.cutsceneTrigger = 0; sStaff.state = 0xFE; sStaff.pos = 0;
    play->envCtx.lightSettingsList = sEnvLights; play->envCtx.lightMode = LIGHT_MODE_SETTINGS; play->envCtx.sceneTimeSpeed = 3; R_TIME_SPEED = 3; /* GLUE: scene data, normal speed */
    for (i = 0; i < ARRAY_COUNT(sLimbs); i++) sLimbs[i] = &sLimb;
    for (i = 0; i < PLAYER_FORM_MAX; i++) { gPlayerSkeletons[i]->sh.segment = sLimbs; gPlayerSkeletons[i]->sh.limbCount = PLAYER_LIMB_MAX - 1; gPlayerSkeletons[i]->dListCount = 18; }
    crow_model();
    gActorOverlayTable[ACTOR_PLAYER].profile = &sPlayerProf; gActorOverlayTable[ACTOR_EN_TEST4].profile = &En_Test4_Profile; gActorOverlayTable[ACTOR_EN_KAKASI].profile = &En_Kakasi_Profile; gActorOverlayTable[ACTOR_EN_TEST6].profile = &En_Test6_Profile;
    sVtx[0].x = -1500; sVtx[0].z = -1500; sVtx[1].x = -1500; sVtx[1].z = 1500; sVtx[2].x = 1500; sVtx[2].z = 1500; sVtx[3].x = 1500; sVtx[3].z = -1500;
    for (i = 0; i < 2; i++) { sPoly[i].flags_vIA = 0; sPoly[i].flags_vIB = i + 1; sPoly[i].vIC = i + 2; sPoly[i].normal.y = 32767; }
    bzero(&sHeader, sizeof(sHeader)); sHeader.minBounds.x = sHeader.minBounds.z = -1500; sHeader.minBounds.y = -200; sHeader.maxBounds.x = sHeader.maxBounds.z = 1500; sHeader.maxBounds.y = 1200;
    sHeader.numVertices = 4; sHeader.vtxList = sVtx; sHeader.numPolygons = 2; sHeader.polyList = sPoly; sHeader.surfaceTypeList = sSurf;
    BgCheck_Allocate(&play->colCtx, play, &sHeader); CollisionCheck_InitContext(play, &play->colChkCtx);
    Message_Init(play); Interface_Init(play); Interface_SetSceneRestrictions(play); play->msgCtx.ocarinaMode = OCARINA_MODE_NONE;
    CutsceneManager_Init(play, sCs, 8); Rand_Seed(1); gSaveContext.hudVisibility = HUD_VISIBILITY_ALL;
    t4IsLoaded = false; /* the overlay is read afresh with the scene */
    link_ = (Player*)Actor_SpawnAsChildAndCutscene(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 45, 0, -0x8000, 0, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D), 0, HALFDAYBIT_ALL, NULL);
    watcher = (EnTest4*)Actor_SpawnAsChildAndCutscene(&play->actorCtx, play, ACTOR_EN_TEST4, 0, 0, 0, 0, 0, 0, 0, sDawnCs ? CS_DAWN : CS_ID_NONE, HALFDAYBIT_ALL, NULL);
    crow = !sWithCrow ? NULL : (EnKakasi*)Actor_SpawnAsChildAndCutscene(&play->actorCtx, play, ACTOR_EN_KAKASI, 0, 0, 0, 0, 0, 0, 1, CS_CROW, HALFDAYBIT_ALL, NULL);
    gSaveContext.respawnFlag = 0; /* Play_Main clears it after the fade-in */
}
static int sPauseAsked;
/* one game frame = Play_Main: update, draw (with the pad blanked), cutscene manager */
static void frame(u16 press, u16 hold, s8 stickX, s8 stickY) {
    Input* in = CONTROLLER1(&play->state); Input keep; static int pool; u8* g;
    { Actor* a; int c; for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; }
    in->press.button = press; in->cur.button = press | hold; in->rel.stick_y = in->cur.stick_y = stickY; in->rel.stick_x = in->cur.stick_x = stickX;
    sFrames++; play->state.frames++; Play_UpdateMain(play); sPauseAsked = play->pauseCtx.state != PAUSE_STATE_OFF;
    keep = *in; bzero(in, sizeof(*in)); pool = (pool + 1) & 1;
    g = sGfxPool[pool]; sGfxCtx.polyOpa.p = (void*)g; sGfxCtx.polyOpa.d = (void*)(g + 0x18000); sGfxCtx.polyXlu.p = (void*)(g + 0x18000); sGfxCtx.polyXlu.d = (void*)(g + 0x28000); sGfxCtx.overlay.p = (void*)(g + 0x28000); sGfxCtx.overlay.d = (void*)(g + 0x40000);
    Message_Draw(play); Interface_DrawTimers(play); *in = keep;
    CutsceneManager_Update(); CutsceneManager_ClearWaiting();
}
#include "scenarios.inc.c"
