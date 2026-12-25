/* Rewards that are handed over before the "already given" mark is written.
 * REAL, unchanged game code: every frame is the game's own Play_UpdateMain (z_play.c) followed by the cutscene-manager calls at the
 * end of Play_Main; Link (z_player.c), the text boxes (z_message.c), the script runner (z_msgevent.c), Item_Give and the heart refill
 * (z_parameter.c), the cycle reset (z_sram_NES.c), the whole Koume and Madame Aroma actors.
 * GLUE (made up): a flat floor, one-line texts, blank poses with real frame counts, camera entries, the notes of a song (we tell the
 * game "the song was recognised"), and the owl map screen (we tell it which owl was picked). */
#include "global.h"
#include "z64message.h"
#include "z64ocarina.h"
#include "z64shrink_window.h"
#include "overlays/actors/ovl_En_Dnh/z_en_dnh.h"
#include "overlays/actors/ovl_En_Al/z_en_al.h"
#include "overlays/actors/ovl_En_Tru_Mt/z_en_tru_mt.h"
#include "overlays/actors/ovl_En_Ginko_Man/z_en_ginko_man.h"
void func_80B76980(EnTruMt* this, PlayState* play); /* the real record check of the boat ride */
extern int host_printf(const char* fmt, ...); extern void* host_calloc(unsigned n); extern void host_free(void* p); extern void host_stub_report(void);
void Player_Action_Idle(Player*, PlayState*); void Player_Action_18(Player*, PlayState*); void Player_Action_63(Player*, PlayState*); void Player_Action_65(Player*, PlayState*);
void Player_Action_Talk(Player*, PlayState*); void Player_Action_CsAction(Player*, PlayState*); void Player_Action_WaitForPutAway(Player*, PlayState*); void Player_Action_ExchangeItem(Player*, PlayState*); void Player_Action_67(Player*, PlayState*); void Player_Action_86(Player*, PlayState*);
extern ActorProfile En_Ginko_Man_Profile, En_Dnh_Profile, En_Al_Profile, En_Test7_Profile;
void Player_Init(Actor*, PlayState*); void Player_Destroy(Actor*, PlayState*); void Player_Update(Actor*, PlayState*);
void Play_UpdateMain(PlayState*); void Message_Init(PlayState*);
extern CutsceneEntry* sSceneCutsceneList;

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
static OcarinaStaff sStaff; /* what the audio code would report about the notes played */
OcarinaStaff* AudioOcarina_GetPlayingStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetRecordingStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetPlaybackStaff(void) { return &sStaff; }
s32 Keyframe_UpdateFlex(KFSkelAnimeFlex* k) { static int n; return (++n % 40) == 0; } /* the wings of the owl warp: pretend the animation lasts 40 frames */
s32 Camera_ChangeStatus(Camera* c, s16 s) { c->status = s; return s; }
s16 Camera_GetCamDirYaw(Camera* c) { return -0x8000; }
s16 Camera_GetInputDirYaw(Camera* c) { return -0x8000; }

/* ---- room ---- */
static Vec3s sVtx[8]; static CollisionPoly sPoly[8]; static SurfaceType sSurf[1]; static CollisionHeader sHeader;
static StandardLimb sLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL }; static void* sLimbs[64];
static PlayState* play; static Player* link_; static GraphicsContext sGfxCtx; static Actor* npc; static int sFrame, sV;
#define INV gSaveContext.save.saveInfo.inventory.items
#define EQ gSaveContext.save.saveInfo.equips

#define PIECES ((int)(gSaveContext.save.saveInfo.inventory.questItems >> 28))
#define HEARTS (gSaveContext.save.saveInfo.playerData.healthCapacity / 16)
static CutsceneEntry sCs[4]; /* made-up camera entries: 0 = item-get camera, 1 = ocarina camera */
static void NoFn(Actor* a, PlayState* p) {}
/* STAND-IN for any passer-by that can be talked to: offers a normal talk every frame with the game's own function */
static int sPasserFrom = 0, sPasserTo = 1 << 30, sPasserClock, sPasserTalked;
static void Passer(Actor* a, PlayState* p) { if (Actor_TalkOfferAccepted(a, &p->state)) sPasserTalked++; else if (sPasserClock >= sPasserFrom && sPasserClock <= sPasserTo) Actor_OfferTalk(a, p, 100.0f); }
static ActorProfile sPlayerProf = { ACTOR_PLAYER, ACTORCAT_PLAYER, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_UPDATE_DURING_SOARING_AND_SOT_CS | ACTOR_FLAG_UPDATE_DURING_OCARINA | ACTOR_FLAG_CAN_PRESS_SWITCHES | ACTOR_FLAG_MINIMAP_ICON_ENABLED, GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, NoFn };
static ActorProfile sOtherProf = { ACTOR_EN_TRT, ACTORCAT_NPC, ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(Actor), NoFn, NoFn, Passer, NoFn };
static s16 sLinkZ = 45; /* how far Link stands from the counter */
static int sItemCam = 1; /* 1: the room has an item-get camera scene, 0: it has none */

static void new_file(void) {
    int i; bzero(&gSaveContext, sizeof(gSaveContext));
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.options.language = LANGUAGE_ENG;
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30; gSaveContext.save.saveInfo.playerData.rupees = 40;
    gSaveContext.save.saveInfo.playerData.owlActivationFlags = 0xFFFF; gSaveContext.save.saveInfo.playerData.threeDayResetCount = 5;
    for (i = 0; i < 48; i++) INV[i] = ITEM_NONE;
    for (i = 0; i < 16; i++) { ((u8*)EQ.buttonItems)[i] = ITEM_NONE; ((u8*)EQ.cButtonSlots)[i] = SLOT_NONE; }
    EQ.buttonItems[0][0] = EQ.buttonItems[1][0] = EQ.buttonItems[2][0] = ITEM_SWORD_KOKIRI; EQ.buttonItems[3][0] = ITEM_FD; EQ.equipment = 0x11;
    INV[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME; EQ.buttonItems[0][2] = ITEM_OCARINA_OF_TIME; EQ.cButtonSlots[0][2] = SLOT_OCARINA; /* ocarina on C-down */
    for (i = QUEST_SONG_TIME; i <= QUEST_SONG_STORMS; i++) SET_QUEST_ITEM(i);
    HS_SET_BOAT_ARCHERY_HIGH_SCORE(19); gSaveContext.fileNum = 0xFF; /* GLUE: no cartridge save to write to */ gSaveContext.save.day = 3; gSaveContext.save.time = CLOCK_TIME(20, 0); gSaveContext.save.isNight = 1;
    for (i = 0; i < 4; i++) gSaveContext.buttonStatus[i] = BTN_ENABLED;
}
/* GLUE: blank poses for the two NPCs (the models come from the ROM). 20 frames each; only their length and size are filled in. */
extern AnimationHeader gKoumeKioskHeadMovingAnim, object_al_Anim_000C54, object_al_Anim_00A764, object_al_Anim_00ACA0, object_al_Anim_00BCA4, object_al_Anim_00CA28, object_al_Anim_00DBE0;
extern AnimationHeader object_boj_Anim_0008C0, object_boj_Anim_000AC4, object_boj_Anim_0043F0, object_boj_Anim_004A7C, object_boj_Anim_004F40; extern FlexSkeletonHeader object_boj_Skel_00C240;
static s16 sBlankFrames[256]; static JointIndex sBlankJoints[64];
static void npc_models(void) {
    AnimationHeader* a[] = { &object_boj_Anim_0008C0, &object_boj_Anim_000AC4, &object_boj_Anim_0043F0, &object_boj_Anim_004A7C, &object_boj_Anim_004F40, &gKoumeKioskHeadMovingAnim, &object_al_Anim_000C54, &object_al_Anim_00A764, &object_al_Anim_00ACA0, &object_al_Anim_00BCA4, &object_al_Anim_00CA28, &object_al_Anim_00DBE0 }; int i;
    for (i = 0; i < ARRAY_COUNT(a); i++) { a[i]->common.frameCount = 20; a[i]->frameData = sBlankFrames; a[i]->jointIndices = sBlankJoints; a[i]->staticIndexMax = 255; }
    object_boj_Skel_00C240.sh.segment = sLimbs; object_boj_Skel_00C240.sh.limbCount = 15;
    gKoumeKioskSkel.segment = sLimbs; gKoumeKioskSkel.limbCount = KOUME_KIOSK_LIMB_MAX - 1; gMadameAromaSkel.sh.segment = sLimbs; gMadameAromaSkel.sh.limbCount = MADAME_AROMA_LIMB_MAX - 1;
}
/* load a room: everything except gSaveContext starts afresh */
static void enter(s16 scene, u16 entrance, s16 npcId, ActorProfile* prof, s16 npcYaw) {
    int i; static PlayState* old;
    play = host_calloc(sizeof(PlayState)); play->sceneId = scene; gSaveContext.save.entrance = entrance;
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = (uintptr_t)(i << 24) - K0BASE;
    bzero(&sGfxCtx, sizeof(sGfxCtx)); play->state.gfxCtx = &sGfxCtx; Matrix_Init(&play->state); play->state.framerateDivisor = 3; Actor_SetMovementScale(3); R_UPDATE_RATE = 3;
    for (i = 0; i < ARRAY_COUNT(play->objectCtx.slots); i++) play->objectCtx.slots[i].segment = sObjectSpace;
    for (i = 0; i < ARRAY_COUNT(play->playerCsIds); i++) play->playerCsIds[i] = CS_ID_NONE;
    play->cameraPtrs[0] = &play->mainCamera; for (i = 1; i < NUM_CAMS; i++) play->cameraPtrs[i] = NULL;
    play->activeCamId = CAM_ID_MAIN; play->mainCamera.status = CAM_STATUS_ACTIVE; play->mainCamera.play = play;
    for (i = 0; i < 4; i++) { CutsceneEntry e = { 700, -1, 0, CS_SCRIPT_ID_NONE, -1, 0, 255, 0, 0, 0 }; sCs[i] = e; }
    if (sItemCam) { sCs[0].csCamId = CS_CAM_ID_GLOBAL_ITEM_GET; sCs[0].additionalCsId = 1; sCs[1].csCamId = CS_CAM_ID_GLOBAL_ITEM_OCARINA; }
    if (sItemCam) sCs[1].additionalCsId = 2; sCs[2].csCamId = CS_CAM_ID_GLOBAL_SONG_WARP; /* Link's own code looks these up */
    play->roomCtx.prevRoom.num = -1; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.nextCutsceneIndex = 0xFFEF; sStaff.state = 0xFE; sStaff.pos = 0;
    for (i = 0; i < ARRAY_COUNT(sLimbs); i++) sLimbs[i] = &sLimb;
    for (i = 0; i < PLAYER_FORM_MAX; i++) { gPlayerSkeletons[i]->sh.segment = sLimbs; gPlayerSkeletons[i]->sh.limbCount = PLAYER_LIMB_MAX - 1; gPlayerSkeletons[i]->dListCount = 18; }
    npc_models();
    gActorOverlayTable[ACTOR_PLAYER].profile = &sPlayerProf; gActorOverlayTable[ACTOR_EN_DNH].profile = &En_Dnh_Profile; gActorOverlayTable[ACTOR_EN_AL].profile = &En_Al_Profile; gActorOverlayTable[ACTOR_EN_GINKO_MAN].profile = &En_Ginko_Man_Profile;
    gActorOverlayTable[ACTOR_EN_TEST7].profile = &En_Test7_Profile; gActorOverlayTable[ACTOR_EN_TRT].profile = &sOtherProf;
    sVtx[0].x = -1500; sVtx[0].z = -1500; sVtx[1].x = -1500; sVtx[1].z = 1500; sVtx[2].x = 1500; sVtx[2].z = 1500; sVtx[3].x = 1500; sVtx[3].z = -1500;
    for (i = 0; i < 2; i++) { sPoly[i].flags_vIA = 0; sPoly[i].flags_vIB = i + 1; sPoly[i].vIC = i + 2; sPoly[i].normal.y = 32767; }
    bzero(&sHeader, sizeof(sHeader)); sHeader.minBounds.x = sHeader.minBounds.z = -1500; sHeader.minBounds.y = -200; sHeader.maxBounds.x = sHeader.maxBounds.z = 1500; sHeader.maxBounds.y = 1200;
    sHeader.numVertices = 4; sHeader.vtxList = sVtx; sHeader.numPolygons = 2; sHeader.polyList = sPoly; sHeader.surfaceTypeList = sSurf;
    BgCheck_Allocate(&play->colCtx, play, &sHeader); CollisionCheck_InitContext(play, &play->colChkCtx);
    Message_Init(play); Interface_Init(play); Interface_SetSceneRestrictions(play); play->msgCtx.ocarinaMode = OCARINA_MODE_NONE;
    CutsceneManager_Init(play, sCs, 4); Rand_Seed(1); gSaveContext.hudVisibility = HUD_VISIBILITY_ALL;
    link_ = (Player*)Actor_SpawnAsChildAndCutscene(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, sLinkZ, 0, -0x8000, 0, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D), sItemCam ? 0 : 2, HALFDAYBIT_ALL, NULL);
    npc = Actor_Spawn(&play->actorCtx, play, npcId, 0, 0, 0, 0, npcYaw, 0, 0); sFrame = 0;
}
/* one game frame = Play_Main: update, draw (with the pad blanked), cutscene manager */
static void frame(u16 press, u16 hold, s8 stickY) {
    Input* in = CONTROLLER1(&play->state); Input keep; static int pool; u8* g;
    { Actor* a; int c; for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; } /* GLUE: everybody is on screen (the game works this out while drawing) */
    in->press.button = press; in->cur.button = press | hold; in->rel.stick_y = in->cur.stick_y = stickY;
    Play_UpdateMain(play);
    keep = *in; bzero(in, sizeof(*in)); pool = (pool + 1) & 1;
    g = sGfxPool[pool]; sGfxCtx.polyOpa.p = (void*)g; sGfxCtx.polyOpa.d = (void*)(g + 0x18000); sGfxCtx.polyXlu.p = (void*)(g + 0x18000); sGfxCtx.polyXlu.d = (void*)(g + 0x28000); sGfxCtx.overlay.p = (void*)(g + 0x28000); sGfxCtx.overlay.d = (void*)(g + 0x40000);
    Message_Draw(play); *in = keep;
    CutsceneManager_Update(); CutsceneManager_ClearWaiting(); sFrame++;
}
static const char* act(void) { void* f = link_->actionFunc; return f == Player_Action_Idle ? "idle" : f == Player_Action_18 ? "shield" : f == Player_Action_63 ? "ocarina" : f == Player_Action_65 ? "holding up the item" : f == Player_Action_Talk ? "talking" : f == Player_Action_WaitForPutAway ? "turning to talk" : f == Player_Action_CsAction ? "scene" : f == Player_Action_ExchangeItem ? "showing item" : f == Player_Action_67 ? "drinking" : f == Player_Action_86 ? "mask change" : "other"; }
static const char* box(void) { u8 s = Message_GetState(&play->msgCtx); return s == TEXT_STATE_NONE ? "-" : s == TEXT_STATE_DONE ? "waits for A" : s == TEXT_STATE_CLOSING ? "closing (last)" : play->msgCtx.msgMode == MSGMODE_TEXT_CLOSING ? "closing" : s == TEXT_STATE_EVENT ? "waits for A (npc)" : s == TEXT_STATE_CHOICE ? "question" : s == TEXT_STATE_PAUSE_MENU ? "show an item" : "text"; }
#define IS_ITEM_TEXT(id) ((id) > 0 && (id) < 0xFE)
/* plays the conversation: A at every box, the first answer at questions, C-left at "show an item"; stops when the item text waits for A */
static int until_item_text(int maxf, u16 stopAt) {
    int f, wait = 0;
    for (f = 0; f < maxf; f++) {
        u8 s = Message_GetState(&play->msgCtx); u16 id = play->msgCtx.currentTextId; u16 press = 0;
        if (play->transitionTrigger != TRANS_TRIGGER_OFF) return -1;
        if (s == TEXT_STATE_DONE || s == TEXT_STATE_EVENT || s == TEXT_STATE_CHOICE) { if (++wait > 4) { if (IS_ITEM_TEXT(id) && link_->getItemId > GI_NONE) return id; if (stopAt && id == stopAt) return id; press = BTN_A; wait = 0; } }
        else if (s == TEXT_STATE_PAUSE_MENU) { if (++wait > 4) { press = BTN_CLEFT; wait = 0; } }
        else if (s == TEXT_STATE_NONE && link_->actionFunc == Player_Action_Idle && f > 6 && (f % 8) == 0) press = BTN_A;
        frame(press, 0, 0);
    }
    return 0;
}
typedef struct { u16 btn; int k; u16 hold; int stick; } Trick;
typedef enum { OUT_TALK, OUT_OCARINA, OUT_PAUSE, OUT_OTHER } Out;
/* closes the item text with A (frame 0), then does the trick press on frame +k. Returns what won the free frame. */
static Out close_and(Trick t, int show) {
    int k; u16 before = play->msgCtx.currentTextId;
    frame(BTN_A, 0, 0);
    if (show) host_printf("    +0   A closes the item text. Link: %-20s box: %s\n", act(), box());
    for (k = 1; k < 200; k++) {
        const char* a0 = act(); const char* b0 = box(); const char* cam0 = play->activeCamId == CAM_ID_MAIN ? "normal" : "item scene"; int offer; u16 p = (k == t.k) ? t.btn : 0;
        offer = link_->talkActor == npc; /* the npc's talk request of the previous frame, still waiting */
        frame(p, t.hold, t.stick);
        if (show) host_printf("    +%-3d start: Link %-20s box %-15s forced talk waiting=%d camera=%s | press %s%s | end: Link %s\n", k, a0, b0, offer, cam0, p == 0 ? "-" : p == BTN_CDOWN ? "C-DOWN (ocarina)" : "button", t.hold & BTN_R ? " (R held)" : "", act());
        if (play->pauseCtx.state != PAUSE_STATE_OFF) return OUT_PAUSE;
        if (link_->actionFunc == Player_Action_63) return OUT_OCARINA;
        if ((link_->actionFunc == Player_Action_Talk || link_->actionFunc == Player_Action_WaitForPutAway) && link_->talkActor == npc) return OUT_TALK;
    }
    return OUT_OTHER;
}
/* ocarina is out: play a song (glue: the notes), answer the boxes with A, pick an owl (glue). Runs until the room is left or 600 frames. */
static int play_song(int song, int show) {
    int f, wait = 0, owl = 0;
    for (f = 0; f < 900; f++) {
        MessageContext* m = &play->msgCtx; u8 s = Message_GetState(m); u16 press = 0;
        if (m->msgMode == MSGMODE_OCARINA_PLAYING && ++wait > 10) { sStaff.state = song; wait = 0; }        /* GLUE: the notes were played right */
        if (m->msgMode == MSGMODE_DISPLAY_SONG_PLAYED && ++wait > 30) { sStaff.state = 0; wait = 0; }     /* GLUE: the game's own replay of the song is over */
        if (m->msgMode == MSGMODE_TEXT_CLOSING && m->ocarinaSongEffectActive && ++wait > 10) { m->ocarinaSongEffectActive = false; wait = 0; } /* GLUE: the light effect of the song (its own actor) has ended */
        if (s == TEXT_STATE_DONE || s == TEXT_STATE_CHOICE || s == TEXT_STATE_EVENT) { if (++wait > 6) { press = BTN_A; wait = 0; sStaff.state = 0xFE; } }
        if (play->pauseCtx.state >= PAUSE_STATE_OWL_WARP_0) { owl = 1; m->ocarinaMode = OCARINA_MODE_WARP_TO_SOUTHERN_SWAMP; play->pauseCtx.state = PAUSE_STATE_OFF; } /* GLUE: the owl map */
        frame(press, 0, 0);
        { static int o1, o2, o3; if (show > 1 && (o1 != m->msgMode || o2 != m->ocarinaMode || o3 != m->currentTextId)) { o1 = m->msgMode; o2 = m->ocarinaMode; o3 = m->currentTextId; host_printf("      f%d msgMode=%X ocarinaMode=%X text=%X staff=%X pause=%d link=%s timer=%d\n", f, o1, o2, o3, sStaff.state, play->pauseCtx.state, act(), m->stateTimer); } }
        if (play->transitionTrigger != TRANS_TRIGGER_OFF || m->msgMode >= MSGMODE_NEW_CYCLE_0 && m->msgMode <= MSGMODE_NEW_CYCLE_2) break;
        if (link_->actionFunc == Player_Action_Talk && link_->talkActor == npc) { if (show) host_printf("    the forced talk caught Link after %d frames\n", f); return 0; }
    }
    if (show) host_printf("    song accepted: %s; after %d frames %s\n", song == OCARINA_SONG_SOARING ? "Soaring" : "Time", f, play->transitionTrigger != TRANS_TRIGGER_OFF ? "the room is being left" : play->msgCtx.msgMode >= MSGMODE_NEW_CYCLE_0 ? "the new cycle is being written" : "nothing more happened");
    return f < 900 ? 1 + owl : 0;
}
#define F2640 (CHECK_WEEKEVENTREG(WEEKEVENTREG_26_40) != 0)
#define F5708 (CHECK_WEEKEVENTREG(WEEKEVENTREG_57_08) != 0)
#include "scenarios.inc.c"
