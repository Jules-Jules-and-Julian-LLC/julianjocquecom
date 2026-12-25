/* tatl-time-stop driver: Tatl's "stop and listen" zones in a MADE-UP field. Harness code, not game code.
 * Real code that runs: see README.md. Link is moved by stick and buttons only, except where a line says "placed" or "hit by the harness". */
#include "global.h"
#include "sim.h"
#include "z64skin.h"
#include "z64horse.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "overlays/actors/ovl_En_Door/z_en_door.h"
#include "overlays/actors/ovl_Arms_Hook/z_arms_hook.h"
extern void ArmsHook_Wait(ArmsHook*, PlayState*);
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int atoi(const char*);
extern double sin(double); extern double cos(double); extern double sqrt(double);
extern ActorProfile Elf_Msg_Profile, Elf_Msg3_Profile, Elf_Msg4_Profile, Elf_Msg5_Profile, En_Elf_Profile, En_Horse_Profile, En_Door_Profile, Arms_Hook_Profile;
extern ActorOverlay gActorOverlayTable[]; extern int gTextShown, gAButton; extern void Glue_MsgTick(PlayState*);
extern void Environment_UpdateTime(PlayState*, EnvironmentContext*, PauseContext*, MessageContext*, GameOverContext*);
extern void KaleidoSetup_Update(PlayState*); extern void Play_AssignPlayerCsIdsFromScene(PlayState*, s32); extern const char* Sim_FnName(void*);
extern void Player_Action_Idle(Player*, PlayState*); extern void Player_Action_Talk(Player*, PlayState*); extern void Player_Action_36(Player*, PlayState*);
extern void Player_Action_63(Player*, PlayState*); extern void Player_Action_86(Player*, PlayState*); extern void Player_Action_67(Player*, PlayState*);
extern void Player_Action_65(Player*, PlayState*); extern void Player_Action_24(Player*, PlayState*); extern void Player_Action_13(Player*, PlayState*);
extern void Player_Action_52(Player*, PlayState*); extern void Player_Action_25(Player*, PlayState*); extern void Player_Action_62(Player*, PlayState*);
extern void Player_Action_WaitForPutAway(Player*, PlayState*); extern void Player_Action_1(Player*, PlayState*);
#define RAD(d) ((d) * 3.14159265358979 / 180.0)
#define BANG(d) ((s16)(s32)((d) * 65536.0 / 360.0))
#define TALK CS_ID_GLOBAL_TALK

/* ---- made-up scene cutscene list: the ten ids Link looks up by camera type, plus one ordinary actor cutscene (index 10) ---- */
static const s16 kCam[11] = { CS_CAM_ID_GLOBAL_ITEM_OCARINA, CS_CAM_ID_GLOBAL_ITEM_GET, CS_CAM_ID_GLOBAL_ITEM_BOTTLE, CS_CAM_ID_GLOBAL_ITEM_SHOW, CS_CAM_ID_GLOBAL_WARP_PAD_MOON,
    CS_CAM_ID_GLOBAL_MASK_TRANSFORMATION, CS_CAM_ID_GLOBAL_DEATH, CS_CAM_ID_GLOBAL_REVIVE, CS_CAM_ID_GLOBAL_SONG_WARP, CS_CAM_ID_GLOBAL_WARP_PAD_ENTRANCE, CS_CAM_ID_NONE };
static CutsceneEntry sCs[11]; static int sNoDeathCs;
static Mesh sMesh; static u16 sExits[4]; static TransitionActorEntry sTrans[1];
static int sShowIds = 1, sHearts = 0x140;
static int sF, sForm = PLAYER_FORM_HUMAN; static Actor* sNpc; static int sNpcOn; static EnHorse* H; static int sFrozenSince;
static double sHookWall = 0;
static double sLedge = 0;   /* height of the high ground at z < 0; 0 = level field */

static void quad(double ax, double ay, double az, double bx, double by, double bz, double cx, double cy, double cz, double dx, double dy, double dz, int t) {
    double a[3] = { ax, ay, az }, b[3] = { bx, by, bz }, c[3] = { cx, cy, cz }, d[3] = { dx, dy, dz }; Mesh_Quad(&sMesh, a, b, c, d, t);
}
static void floorq(double x0, double x1, double z0, double z1, double y, int t) { quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0, t); }

static void NpcUpdate(Actor* a, PlayState* play) {   /* made-up villager: offers a talk with the game's own Actor_OfferTalk, every frame */
    a->textId = 0x1000; if (Actor_TalkOfferAccepted(a, &play->state)) return; Actor_OfferTalk(a, play, 100.0f);
}
/* ---- synthetic horse skeleton (as in ../harness-c022-2) ---- */
#include "assets/objects/object_horse_link_child/object_horse_link_child.h"
static SkinLimb sL[50]; static void* sSeg[50]; SkeletonHeader gEponaSkel = { sSeg, 50 };
static SkinLimbModif sNoModif[1]; static SkinAnimatedLimbData sSkinLimb5 = { 128, 0, sNoModif, NULL };
AnimationHeader gEponaIdleAnim, gEponaWhinnyAnim, object_horse_link_child_Anim_005F64, object_horse_link_child_Anim_004DE8, gEponaWalkAnim, gEponaTrotAnim, gEponaGallopAnim,
    object_horse_link_child_Anim_0035B0, object_horse_link_child_Anim_003D38;
static s16 sZeroFrames[4]; static JointIndex sZeroJoints[60];
static void FillHorse(void) {   /* no picture data: every pose is zero, only the lengths (made up, as in ../harness-epona) matter */
    static AnimationHeader* const A[9] = { &gEponaIdleAnim, &gEponaWhinnyAnim, &object_horse_link_child_Anim_005F64, &object_horse_link_child_Anim_004DE8, &gEponaWalkAnim, &gEponaTrotAnim,
        &gEponaGallopAnim, &object_horse_link_child_Anim_0035B0, &object_horse_link_child_Anim_003D38 }; static const int len[9] = { 40, 40, 45, 40, 24, 16, 12, 34, 44 }; int i;
    for (i = 0; i < 9; i++) { A[i]->common.frameCount = len[i]; A[i]->frameData = sZeroFrames; A[i]->jointIndices = sZeroJoints; A[i]->staticIndexMax = 1; }
    for (i = 0; i < 50; i++) { sL[i].child = (i == 0) ? 1 : LIMB_DONE; sL[i].sibling = (i == 0 || i == 49) ? LIMB_DONE : i + 1; sL[i].segmentType = (i == 5) ? SKIN_LIMB_TYPE_ANIMATED : 0;
        sL[i].segment = (i == 5) ? (void*)&sSkinLimb5 : NULL; sSeg[i] = &sL[i]; }
}
static void Step(double sx, double sy, int btn) {   /* one 1/20 s: Play_Main order (z_play.c:937-1060, 1486-1515) */
    Pad p; int i; PlayState* play = &gPlay; p.x = (int)sx; p.y = (int)sy; p.btn = btn;
    if (sNpc != NULL && sNpcOn && sNpc->update == NULL) sNpc = NULL;
    if (play->pauseCtx.state == PAUSE_STATE_OFF) Sim_Step(p);
    if (gSaveContext.healthAccumulator > 0) { gSaveContext.healthAccumulator -= 4; if (Health_ChangeBy(play, 4), gSaveContext.save.saveInfo.playerData.health >= gSaveContext.save.saveInfo.playerData.healthCapacity) gSaveContext.healthAccumulator = 0; }   /* z_parameter.c:6900: refill */
    Glue_MsgTick(play); KaleidoSetup_Update(play);
    Environment_UpdateTime(play, &play->envCtx, &play->pauseCtx, &play->msgCtx, &play->gameOverCtx);
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) gP->bodyPartsPos[i] = gP->actor.world.pos;
    gP->bodyPartsPos[PLAYER_BODYPART_HEAD].y += 38; gP->actor.focus.pos = gP->bodyPartsPos[PLAYER_BODYPART_HEAD];
    gP->leftHandWorld.pos = gP->actor.world.pos; gP->leftHandWorld.pos.y += 30; gP->rightHandWorld.pos = gP->actor.world.pos; gP->rightHandWorld.pos.y += 40;
    if (gP->heldActor != NULL && gP->heldActor->id == ACTOR_ARMS_HOOK && ((ArmsHook*)gP->heldActor)->actionFunc == ArmsHook_Wait) { Actor* h = gP->heldActor; h->world.pos = gP->actor.world.pos; h->world.pos.y += 40; h->world.rot.x = 0; h->world.rot.y = 0; }
    if (gP->heldActor != NULL && gP->heldActor->id == ACTOR_ARMS_HOOK) ((ArmsHook*)gP->heldActor)->unk1E0 = gP->heldActor->world.pos;  /* hook held in the hand, aimed level along +z */
    if (H != NULL) { H->stateFlags |= ENHORSE_DRAW; H->riderPos.x = H->riderPos.z = 0; H->riderPos.y = 70; }
    CutsceneManager_Update(); CutsceneManager_ClearWaiting(); sF++;
}
static void Wait(int n) { while (n-- > 0) Step(0, 0, 0); }
/* camera looks along +z, so stick up = +z, stick left = +x */
static void World(double linkZ, double linkX, int yawDeg) {
    int i; PlayState* play = &gPlay;
    Mesh_Clear(&sMesh);
    if (sLedge > 0) { floorq(-4000, 4000, -4000, 0, sLedge, 0); quad(-4000, 0, 0, 4000, 0, 0, 4000, sLedge, 0, -4000, sLedge, 0, 0); floorq(-4000, 4000, 0, 4000, 0, 0); }
    else { floorq(-4000, 4000, -4000, 3000, 0, 0); floorq(-4000, 4000, 3000, 4000, 0, 1); }                   /* exit strip from z=3000 */
    floorq(4000, 5000, -4000, 4000, -600, 2);                                                                    /* pit with a void floor beyond x=4000 */
    sMesh.s[1].data[0] = 1 << 8; sMesh.s[2].data[0] = SURFACETYPE0(0, 0, 0, 0, 0, FLOOR_PROPERTY_12, 0, 0); sMesh.ns = 3;
    floorq(-5000, -4000, -4000, 4000, -600, 0); Mesh_Water(&sMesh, -5000, -4000, 1000, 8000, -20);            /* deep water beyond x=-4000 */
    if (sHookWall > 0) { quad(-300, 0, sHookWall, -300, 400, sHookWall, 300, 400, sHookWall, 300, 0, sHookWall, 3); sMesh.s[3].data[1] = SURFACETYPE1(0, 0, 0, 0, 1, 0, 0, 0); sMesh.ns = 4; }
    Mesh_Finish(&sMesh); Sim_LoadScene(&sMesh); sExits[0] = ENTRANCE(MILK_BAR, 0); play->setupExitList = sExits;
    gActorOverlayTable[ACTOR_ELF_MSG].profile = &Elf_Msg_Profile; gActorOverlayTable[ACTOR_ELF_MSG3].profile = &Elf_Msg3_Profile;
    gActorOverlayTable[ACTOR_ELF_MSG4].profile = &Elf_Msg4_Profile; gActorOverlayTable[ACTOR_ELF_MSG5].profile = &Elf_Msg5_Profile;
    gActorOverlayTable[ACTOR_EN_ELF].profile = &En_Elf_Profile; gActorOverlayTable[ACTOR_EN_HORSE].profile = &En_Horse_Profile;
    gActorOverlayTable[ACTOR_EN_DOOR].profile = &En_Door_Profile; gActorOverlayTable[ACTOR_ARMS_HOOK].profile = &Arms_Hook_Profile;
    gSaveContext.save.day = 1; gSaveContext.save.time = CLOCK_TIME(12, 0); gSaveContext.save.hasTatl = true; R_TIME_SPEED = 3; gSaveContext.save.cutsceneIndex = 0; gSaveContext.nextCutsceneIndex = 0xFFEF;
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    INV_CONTENT(ITEM_OCARINA_OF_TIME) = ITEM_OCARINA_OF_TIME; INV_CONTENT(ITEM_MASK_GORON) = ITEM_MASK_GORON; INV_CONTENT(ITEM_HOOKSHOT) = ITEM_HOOKSHOT;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_POTION_RED;
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_OCARINA_OF_TIME; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_DOWN) = ITEM_MASK_GORON; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = ITEM_POTION_RED;
    C_SLOT_EQUIP(0, EQUIP_SLOT_C_RIGHT) = SLOT_BOTTLE_1;
    for (i = 0; i < 11; i++) { sCs[i].priority = (i == 6 || i == 7) ? 1 : 500; sCs[i].length = -1; sCs[i].csCamId = kCam[i]; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE; sCs[i].additionalCsId = i < 9 ? i + 1 : CS_ID_NONE;
        sCs[i].endSfx = CS_END_SFX_NONE; sCs[i].hudVisibility = CS_HUD_VISIBILITY_ALL; sCs[i].endCam = CS_END_CAM_0; }
    if (sNoDeathCs) sCs[6].csCamId = CS_CAM_ID_NONE;
    CutsceneManager_Init(play, sCs, 11); Play_AssignPlayerCsIdsFromScene(play, 0);
    gSim.camYaw = 0; sNpc = NULL; H = NULL; gTextShown = 0; sF = 0; sNpcOn = 0;
    Sim_Spawn(sForm, linkX, linkZ < 0 ? sLedge : 0, linkZ, BANG(yawDeg));
    gP->actor.draw = NULL;
    Play_AssignPlayerCsIdsFromScene(play, 0);   /* Player_Init asks for the spawn point's id (z_player.c:11143); the made-up spawn has none, so the scene's first id is given here */
    if (sShowIds) { sShowIds = 0; printf("scene cutscene ids found for Link (ocarina, get item, bottle, show, moon warp, mask, death, revive, song warp, entrance):"); for (i = 0; i < PLAYER_CS_ID_MAX; i++) printf(" %d", play->playerCsIds[i]); printf("\n"); }
}
enum { Z1, Z3, Z4 }; static const char* const kZ[3] = { "Elf_Msg (round)", "Elf_Msg3 (square)", "Elf_Msg4 (round, second spot)" };
static Actor* sZone;
/* half = 4 * |rot.x| units, high = 4 * rot.z units; force=1: the "stop" kind (rot.x < 0); force=0: THE CONTROL, one sign changed, same size */
static Actor* Zone(int kind, double x, double y, double z, int rx, int rz, int force, int text) {
    static const s16 id[3] = { ACTOR_ELF_MSG, ACTOR_ELF_MSG3, ACTOR_ELF_MSG4 };
    if (kind == Z4) Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_ELF_MSG5, x + 200, y, z, 0, 0, 0, 0x7F00 | text);
    return sZone = Actor_Spawn(&gPlay.actorCtx, &gPlay, id[kind], x, y, z, force ? -rx : rx, 0, rz, (5 << 8) | text);
}
static int Frozen(void) { return CutsceneManager_GetCurrentCsId() == TALK && gPlay.msgCtx.msgMode == MSGMODE_NONE && gP->actionFunc != Player_Action_Talk; }
static const char* act(void) {
    void* f = (void*)gP->actionFunc;
    return f == Player_Action_Idle ? "standing" : f == Player_Action_Talk ? "TALKING" : f == Player_Action_36 ? "GOING THROUGH DOOR" : f == Player_Action_63 ? "OCARINA OUT" : f == Player_Action_86 ? "TRANSFORMING"
         : f == Player_Action_67 ? "DRINKING" : f == Player_Action_65 ? "HOLDING UP ITEM" : f == Player_Action_24 ? "DYING" : f == Player_Action_62 ? "DYING IN WATER" : f == Player_Action_13 ? "running" : f == Player_Action_52 ? "riding" : f == Player_Action_25 ? "in the air"
         : f == Player_Action_WaitForPutAway ? "putting item away" : "other";
}
static int Clock(void) { return gSaveContext.save.time; }
static void Show(const char* tag) {
    static const char* csn; int c = CutsceneManager_GetCurrentCsId(); csn = c == CS_ID_NONE ? "none" : c == TALK ? "TALK" : c == CS_ID_GLOBAL_DOOR ? "DOOR" : c == 10 ? "actor's" : c < 10 ? "Link's" : "other";
    printf("  f%-4d %-26s Link (%7.1f,%6.1f,%7.1f) %-9s %-18s cutscene %-7s clock %02d:%02d:%02d text %04X hearts %.2f\n", sF, tag, gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z,
        gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND ? "on ground" : "off grnd", act(), csn, Clock() * 24 / 65536, (int)((long long)Clock() * 1440 / 65536 % 60), (int)((long long)Clock() * 86400 / 65536 % 60),
        gPlay.msgCtx.msgMode != MSGMODE_NONE ? gPlay.msgCtx.currentTextId : 0, gSaveContext.save.saveInfo.playerData.health / 16.0);
}
static int TextDone(void) { return gPlay.msgCtx.msgMode == MSGMODE_TEXT_DONE; }

/* ---- the moves, controller only ---- */
enum { M_RUN, M_ROLL, M_SIDEHOP, M_BACKFLIP, M_JUMPSLASH, M_LEDGE, M_SPIN, NM };
static const char* const kM[NM] = { "run", "roll (A)", "sidehop (Z + left + A)", "backflip (Z + back + A)", "jump attack (Z + forward + A)", "run off a ledge", "Deku spin (run, A)" };
/* sends one frame of the move; t counts from the press. All moves travel in +z: Link first faces the right way */
static int sHold = 1;
static void Move(int m, int t) {
    switch (m) {
        case M_RUN: Step(0, 127, 0); break;
        case M_ROLL: Step(0, 127, t == 0 ? BTN_A : 0); break;
        case M_SPIN: Step(0, 127, t == 0 ? BTN_A : 0); break;
        case M_SIDEHOP: Step(0, t < 2 ? 127 : 0, BTN_Z | (t == 0 ? BTN_A : 0)); break;       /* Link faces -x, stick to the camera's up = his side */
        case M_BACKFLIP: Step(0, t < 2 ? 127 : 0, BTN_Z | (t == 0 ? BTN_A : 0)); break;      /* Link faces -z */
        case M_JUMPSLASH: Step(0, t < 2 ? 127 : 0, BTN_Z | (t == 0 ? BTN_A : 0)); break;
        default: Step(0, 127, 0); break;
    }
}
static int faceOf(int m) { return m == M_SIDEHOP ? -90 : m == M_BACKFLIP ? 180 : 0; }
static void Prep(int m, double z) {   /* stand (or run up) so that the move starts about at z */
    World(z, 0, faceOf(m)); Wait(20);
    if (m == M_JUMPSLASH) { Step(0, 0, BTN_B); Wait(30); }
    if (m >= M_SIDEHOP && m <= M_JUMPSLASH) { gSim.camYaw = 0; Step(0, 0, BTN_Z); Step(0, 0, BTN_Z); Step(0, 0, BTN_Z); }
}
static void FreeRun(int m, double z0, int runup, float* zz, float* yy, int* gr, int n) {   /* free run without a zone, to get the move's reach */
    int i; Prep(m, z0); for (i = 0; i < runup; i++) Step(0, 127, 0);
    for (i = 0; i < n; i++) { Move(m, i); zz[i] = gP->actor.world.pos.z; yy[i] = gP->actor.world.pos.y; gr[i] = gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND; }
}
static void Moves(void) {
    int m, i; float z[60], y[60]; int g[60]; printf("== MOVES without a zone: how far and how fast (scene is level, or a ledge of the stated height)\n");
    for (m = 0; m < NM; m++) { static const int H1[] = { 40, 60, 100, 160, 240 }; int h, nh = (m == M_LEDGE) ? 5 : 1;
        for (h = 0; h < nh; h++) { int off = -1, on = -1; float mx = 0; sLedge = nh > 1 ? H1[h] : 0; sForm = m == M_SPIN ? PLAYER_FORM_DEKU : PLAYER_FORM_HUMAN;
            FreeRun(m, nh > 1 ? -200 : -600, nh > 1 ? 0 : (m == M_ROLL || m == M_SPIN) ? 20 : 0, z, y, g, 60);
            for (i = 1; i < 60; i++) { if (z[i] - z[i - 1] > mx) mx = z[i] - z[i - 1]; if (off < 0 && !g[i]) off = i; if (off >= 0 && on < 0 && g[i]) on = i; }
            if (off > 0) printf("  %-30s ledge %3.0f: leaves the ground on frame %d at z=%.0f, lands on frame %d at z=%.0f: %d frames in the air, %.0f units, at most %.1f units a frame\n", kM[m], sLedge, off, z[off - 1], on, z[on], on - off, z[on] - z[off - 1], mx);
            else printf("  %-30s stays on the ground, at most %.1f units a frame\n", kM[m], mx); } }
    sLedge = 0; sForm = PLAYER_FORM_HUMAN;
}
/* one crossing: 'T' text opened, 'F' the state (cutscene TALK running, no text, Link free), '-' nothing happened. gap = units from Link (or the ledge edge) to the zone's near rim */
static char Cross(int kind, int m, int gap, int rx, int rz, int force, double side) {
    double z0 = m == M_LEDGE ? -200 : -600, from = m == M_LEDGE ? 0 : z0; int i, run = (m == M_ROLL || m == M_SPIN || m == M_RUN) ? 20 : 0, n = m == M_LEDGE ? 75 : 45;
    double R = 4.0 * rx, near = kind == Z3 ? R : sqrt(R * R - side * side);
    sForm = m == M_SPIN ? PLAYER_FORM_DEKU : PLAYER_FORM_HUMAN;
    Prep(m, z0);
    if (run) { for (i = 0; i < run; i++) Step(0, 127, 0); from = gP->actor.world.pos.z; }
    Zone(kind, side, 0, from + gap + near, rx, rz, force, 0);
    for (i = 0; i < n; i++) { Move(m, i); if (gTextShown) return 'T'; }
    if (m != M_LEDGE && m != M_RUN && m != M_ROLL && m != M_SPIN) Wait(20);
    sForm = PLAYER_FORM_HUMAN;
    return gTextShown ? 'T' : Frozen() ? 'F' : CutsceneManager_GetCurrentCsId() != CS_ID_NONE ? '?' : '-';
}
static void CrossRow(const char* nm, int kind, int m, int rx, int rz, int force, double side) {
    int g, f = 0, t = 0, o = 0, q = 0; char line[64];
    for (g = 1; g <= 60; g++) { char c = Cross(kind, m, g, rx, rz, force, side); line[g - 1] = c; if (c == 'F') f++; else if (c == 'T') t++; else if (c == '?') q++; else o++; } line[60] = 0;
    printf("  %-30s %-29s %3d units wide, %3d high%s: %2d of 60 frozen, %2d text%s | %s\n", nm, kZ[kind], 8 * rx, 4 * rz, force ? "" : " CONTROL", f, t, q ? " ?" : "", line);
}
static void Sweep(void) {
    int m, rx, k; printf("\n== CROSSINGS. Link moves straight at the zone. Each letter is one starting distance (1 to 60 units from the zone's rim): F = clock frozen and Link free, T = text opened, - = nothing\n");
    for (m = M_RUN; m <= M_JUMPSLASH; m++) { sLedge = 0; for (rx = 1; rx <= 9; rx++) { if (m < M_SIDEHOP && rx != 4) continue; CrossRow(kM[m], Z1, m, rx, 10, 1, 0); if (m == M_SIDEHOP && rx == 4) { CrossRow(kM[m], Z3, m, rx, 10, 1, 0); CrossRow(kM[m], Z4, m, rx, 10, 1, 0); CrossRow(kM[m], Z1, m, rx, 10, 0, 0); } } }
    for (rx = 4; rx <= 12; rx += 4) CrossRow(kM[M_SPIN], Z1, M_SPIN, rx, 10, 1, 0);
    printf(" -- off a ledge, zone on the lower ground, distance counted from the edge\n");
    for (k = 0; k < 4; k++) { static const int H1[] = { 40, 60, 100, 160 }; sLedge = H1[k]; printf("  ledge %.0f:\n", sLedge); for (rx = 4; rx <= 24; rx += 4) CrossRow(kM[M_LEDGE], Z1, M_LEDGE, rx, k == 0 ? 25 : 50, 1, 0); CrossRow(kM[M_LEDGE], Z1, M_LEDGE, 8, 10, 1, 0); CrossRow(kM[M_LEDGE], Z1, M_LEDGE, 8, 50, 0, 0); }
    sLedge = 0;
    printf(" -- cutting across the rim of a big round zone (200 units across) instead of its middle; 'side' = how far off centre Link passes\n");
    for (k = 0; k < 7; k++) { static const int sd[] = { 80, 88, 92, 95, 97, 98, 99 }; printf("  side %d, %.0f units of zone on his line:\n", sd[k], 2 * sqrt(10000 - sd[k] * sd[k])); CrossRow(kM[M_SIDEHOP], Z1, M_SIDEHOP, 25, 10, 1, sd[k]); }
}

/* ---- into the state by controller: a sidehop over a 40-unit wide zone. force=0 is the control: same inputs, one sign of the zone's size changed ---- */
static int sQuiet = 1;
static void Freeze(int force) {
    int i; sLedge = 0; sForm = PLAYER_FORM_HUMAN; Prep(M_SIDEHOP, -600); Zone(Z1, 0, 0, -600 + 10 + 20, 5, 10, force, 0);
    for (i = 0; i < 12; i++) { Move(M_SIDEHOP, i); if (!sQuiet && (i < 9)) Show(i == 0 ? "Z + stick + A" : "Z held"); }
    Wait(20); if (!sQuiet) Show("20 frames later");
}
static void FreezeDeku(int force) {   /* the same as a Deku: run up, spin (A) through a 64-unit wide zone, run on */
    int i; sLedge = 0; sForm = PLAYER_FORM_DEKU; Prep(M_SPIN, -600); for (i = 0; i < 20; i++) Step(0, 127, 0);
    Zone(Z1, 0, 0, gP->actor.world.pos.z + 20 + 32, 8, 10, force, 0); for (i = 0; i < 40; i++) Move(M_SPIN, i); Wait(20); sForm = PLAYER_FORM_HUMAN;
}
static void Hit(int dmg) { gSaveContext.save.saveInfo.playerData.health = 0x30; dmg = 0x30; func_800B8D50(&gPlay, NULL, 5.0f, gP->actor.shape.rot.y, 4.0f, dmg); }   /* what enemies call */
static const char* kSide[2] = { "CONTROL", "GLITCH " };
static void Demo(void) { int k; sQuiet = 0; for (k = 0; k < 2; k++) { printf("\n== DEMO %s: one sidehop over a zone 40 units wide (zone rim 10 units from Link). Controller only\n", kSide[k]); Freeze(k); Wait(1180); Show("one minute later"); { int i; for (i = 0; i < 20; i++) Step(0, 127, 0); } Show("ran forward 1 s"); } sQuiet = 1; }
static void ClockTest(void) {
    int k; printf("\n== CLOCK: 1200 frames (one minute) after the crossing, Link stands still, then runs\n");
    for (k = 0; k < 2; k++) { int c0, c1; Freeze(k); c0 = Clock(); Wait(1200); c1 = Clock(); printf("  %s clock moved %d steps in 1200 frames = %.1f game minutes\n", kSide[k], (u16)(c1 - c0), (u16)(c1 - c0) * 1440.0 / 65536); }
}
static void Refused(void) {
    int k, i; printf("\n== WHAT IS REFUSED. Same crossing, then the same buttons\n");
    for (k = 0; k < 2; k++) {
        printf("  -- %s\n", kSide[k]);
        Freeze(k); sNpc = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_ELF_MSG5, gP->actor.world.pos.x - 50, 0, gP->actor.world.pos.z, 0, 0, 0, 0x7F3F); sNpc->update = NpcUpdate; sNpc->textId = 0x1000; Wait(3);
        gTextShown = 0; Step(0, 0, BTN_A); Wait(20); printf("  talk to a villager (A):            text %04X, Link %s\n", gTextShown, act());
        Freeze(k); { TransitionActorEntry* t = &sTrans[0]; t->sides[0].room = t->sides[1].room = 0; t->sides[0].bgCamIndex = t->sides[1].bgCamIndex = -1; t->id = ACTOR_EN_DOOR; t->pos.x = gP->actor.world.pos.x - 35; t->pos.y = 0; t->pos.z = gP->actor.world.pos.z;
            t->rotY = (90 << 7) | 0x7F; t->params = ENDOOR_PARAMS_SCHEDULE(ENDOOR_SCH_TYPE_HONEY_DARLING_SHOP); gPlay.transitionActors.list = sTrans; gPlay.transitionActors.count = 1; Actor_SpawnTransitionActors(&gPlay, &gPlay.actorCtx); }
        Wait(5); i = gP->doorType; Step(0, 0, BTN_A); Step(0, 0, 0); { const char* a = act(); Wait(60); printf("  wooden door (A):                   door offered %d, Link then %s; after 60 frames %s\n", i, a, act()); }
        Freeze(k); Step(0, 0, BTN_CLEFT); { int seen = 0; for (i = 0; i < 40; i++) { Step(0, 0, 0); if (gP->actionFunc == Player_Action_63) seen = 1; } printf("  ocarina (C):                       taken out: %s, Link %s\n", seen ? "yes" : "NO", act()); }
        Freeze(k); { int seen = 0, st = 0; for (i = 0; i < 60; i++) { if (CutsceneManager_IsNext(10)) { CutsceneManager_Start(10, NULL); st = i + 1; break; } CutsceneManager_Queue(10); Step(0, 0, 0); } printf("  another actor asks for its scene:  %s\n", st ? "granted" : "never granted in 60 frames"); }
        Freeze(k); Step(0, 0, BTN_CDOWN); { int seen = 0; for (i = 0; i < 120; i++) { Step(0, 0, 0); if (gP->actionFunc == Player_Action_86) seen++; } printf("  put on the Goron Mask (C):         transformation played: %s, form afterwards %d (1 = Goron), clock stopped after it: %s\n", seen ? "yes" : "NO", gSaveContext.save.playerForm, Frozen() ? "yes" : "no"); }
        Freeze(k); gSaveContext.save.saveInfo.playerData.health = 0x20; Step(0, 0, BTN_CRIGHT); { int seen = 0; for (i = 0; i < 200; i++) { Step(0, 0, 0); if (gP->actionFunc == Player_Action_67) seen++; } printf("  drink a red potion (C):            drank for %d frames, slot now %02X, Link %s, state still on: %s\n", seen, gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1], act(), Frozen() ? "yes" : "no"); }
        Freeze(k); { Actor* it = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_ELF_MSG5, gP->actor.world.pos.x - 20, 0, gP->actor.world.pos.z, 0, 0, 0, 0x7F3E); int seen = 0; it->draw = NULL; gTextShown = 0; it->xzDistToPlayer = 20; it->playerHeightRel = 0;
            for (i = 0; i < 12 && it->parent == NULL; i++) { Actor_OfferGetItem(it, &gPlay, GI_HEART_PIECE, 60.0f, 60.0f); Step(0, 0, 0); }
            for (i = 0; i < 90; i++) { Step(0, 0, 0); if (gP->actionFunc == Player_Action_65) seen++; if (TextDone()) { Step(0, 0, BTN_A); } }
            printf("  is handed a heart piece:           taken %s, held up for %d frames, text %04X, Link %s, state still on: %s\n", it->parent ? "yes" : "NO", seen, gTextShown, act(), Frozen() ? "yes" : "no"); }
        Freeze(k); Step(0, 0, BTN_START); printf("  pause menu (START):                %s\n", gPlay.pauseCtx.state != PAUSE_STATE_OFF ? "opens" : "refused");
    }
}
static float dist0; static Vec3f sP0;
static void Mark(void) { sP0 = gP->actor.world.pos; }
static double Far(void) { double x = gP->actor.world.pos.x - sP0.x, z = gP->actor.world.pos.z - sP0.z; return sqrt(x * x + z * z); }
static void Zero(void) {
    int k, i, v; printf("\n== ZERO HEARTS. Link stands free, the harness makes the game's own enemy-hit call for all his hearts, then the stick is held forward\n");
    for (v = 0; v < 2; v++) for (k = 0; k < 2; k++) {
        sNoDeathCs = v; Freeze(k); Hit(0x140); Step(0, 0, 0); Wait(40); Mark();
        printf("  %s%s: hearts %.1f, Link %s, game over state %d;", kSide[k], v ? " in a scene WITHOUT a death camera entry" : "", gSaveContext.save.saveInfo.playerData.health / 16.0, act(), gPlay.gameOverCtx.state);
        for (i = 0; i < 200; i++) Step(0, 127, (i % 20) == 10 ? BTN_A : 0);
        printf(" 200 frames of stick and A: moved %.1f units, Link %s, game over state %d;", Far(), act(), gPlay.gameOverCtx.state);
        Wait(1200); printf(" a minute later: Link %s, state %d, clock stopped %s\n", act(), gPlay.gameOverCtx.state, Frozen() ? "yes" : "no");
        if (k && !v) { Step(0, 0, BTN_START); printf("          START: menu %s", gPlay.pauseCtx.state ? "opens" : "refused"); gPlay.pauseCtx.state = 0;
            Health_ChangeBy(&gPlay, 0x10); Wait(2); Mark(); for (i = 0; i < 40; i++) Step(0, 127, 0); printf("; then one heart is given back by the harness: 40 frames of stick move him %.0f units\n", Far()); }
        if (k && !v) { Freeze(k); Hit(0x140); Wait(40); CutsceneManager_Stop(TALK); Wait(20); printf("          same, but the state is ended by the harness while he has no hearts: Link %s, game over state %d\n", act(), gPlay.gameOverCtx.state); }
    }
    sNoDeathCs = 0;
}
static void Leave(void) {
    int k, i; printf("\n== EXITS, VOIDS, WATER (Link is run there with the stick; the long way is skipped by placing him 100 units before it)\n");
    for (k = 0; k < 2; k++) { static const struct { const char* n; double x, z, sx, sy; } L[3] = { { "floor exit", 0, 2900, 0, 127 }, { "pit with a void floor", 3900, 0, -127, 0 }, { "deep water", -3900, 0, 127, 0 } }; int l, form;
        for (l = 0; l < 3; l++) for (form = 0; form < (l == 2 ? 2 : 1); form++) { int hit = -1; double lo = 0; if (form) FreezeDeku(k); else Freeze(k);
            gP->actor.world.pos.x = L[l].x; gP->actor.world.pos.z = L[l].z; gP->actor.prevPos = gP->actor.world.pos; Wait(2);
            for (i = 0; i < 600; i++) { if (i < (form ? 70 : 160)) Step(L[l].sx, L[l].sy, 0); else Step(0, 0, 0); if (gP->actor.world.pos.y < lo) lo = gP->actor.world.pos.y; if (l == 2 && form && (i % 40) == 0 && k) printf("      frame %3d: Deku Link at x %.0f y %.0f, %s, hops left %d\n", i, gP->actor.world.pos.x, gP->actor.world.pos.y, act(), gP->remainingHopsCounter); if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) { hit = i; break; } }
            printf("  %s %-24s %s%s (next entrance %04X, respawn flag %d), Link at y %.0f, hearts %.1f, cutscene id still TALK: %s\n", kSide[k], form ? "deep water, Deku Link" : L[l].n, hit >= 0 ? "scene change starts" : "no scene change", "", (u16)gPlay.nextEntrance, gSaveContext.respawnFlag, gP->actor.world.pos.y, gSaveContext.save.saveInfo.playerData.health / 16.0, CutsceneManager_GetCurrentCsId() == TALK ? "yes" : "no"); }
    }
    Freeze(1); CutsceneManager_Init(&gPlay, sCs, 11); printf("  the game's CutsceneManager_Init, which every scene load calls (z_scene.c:485): cutscene id afterwards %d (-1 = none)\n", CutsceneManager_GetCurrentCsId());
}
static void Ends(void) {
    int i, c0; printf("\n== WHAT ENDS IT\n");
    Freeze(1); gTextShown = 0; for (i = 0; i < 20 && !gTextShown; i++) Step(0, -127, 0); Show("ran back into the zone"); for (i = 0; i < 60 && !TextDone(); i++) Step(0, 0, 0); Step(0, 0, BTN_A); Wait(30); c0 = Clock(); Wait(100); printf("  text %04X opened, closed with A: cutscene id %d, clock moved %d in 100 frames, zone %s\n", gTextShown, CutsceneManager_GetCurrentCsId(), Clock() - c0, sZone->update == NULL || gSaveContext.save.time == 0 ? "gone" : "still there?");
    Freeze(1); Zone(Z1, 0, 0, gP->actor.world.pos.z + 150, 12, 10, 0, 1); gTextShown = 0; for (i = 0; i < 40 && !gTextShown; i++) Step(0, 127, 0); for (i = 0; i < 60 && !TextDone(); i++) Step(0, 0, 0); Step(0, 0, BTN_A); Wait(30); c0 = Clock(); Wait(100);
    printf("  walked into ANOTHER spot where Tatl speaks (text %04X): cutscene id %d, clock moved %d in 100 frames\n", gTextShown, CutsceneManager_GetCurrentCsId(), Clock() - c0);
    Freeze(1); c0 = Clock(); for (i = 0; i < 24000; i++) Step(0, 0, 0); printf("  20 minutes of waiting: cutscene id %d, clock moved %d\n", CutsceneManager_GetCurrentCsId(), Clock() - c0);
}


/* ---- Epona: A next to her to mount, then stick up through a zone of any size ---- */
static void Mount(void) {
    int i; FillHorse(); sLedge = 0; sForm = PLAYER_FORM_HUMAN; World(-3500, 70, -90); gPlay.sceneId = SCENE_ROMANYMAE;
    H = (EnHorse*)Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_HORSE, 0, 0, -3500, 0, 0, 0, ENHORSE_PARAMS(ENHORSE_PARAM_4000, ENHORSE_1)); H->actor.shape.shadowDraw = NULL;
    Wait(20); for (i = 0; i < 8 && !(gP->stateFlags1 & PLAYER_STATE1_800000); i++) { Step(60, 0, 0); } for (i = 0; i < 20 && !(gP->stateFlags1 & PLAYER_STATE1_800000); i++) { Step(0, 0, (i & 1) ? BTN_A : 0); }
    Wait(60);
}
static void Epona(void) {
    int k, i, rx; printf("\n== EPONA. A beside her mounts, then the stick is held up\n");
    for (k = 1; k >= 0; k--) for (rx = 5; rx <= 125; rx *= 5) { double top = 0; Mount(); if (gP->actionFunc != Player_Action_52) { printf("  not mounted: Link %s at %.0f, horse at %.0f\n", act(), gP->actor.world.pos.x, H->actor.world.pos.x); return; }
        Zone(Z1, 0, 0, -3500 + 500 + 4 * rx, rx, 50, k, 0); gTextShown = 0;
        for (i = 0; i < 260 && gP->actor.world.pos.z < -3000 + 8 * rx + 200; i++) { Step(0, 127, 0); if (H->actor.speed > top) top = H->actor.speed; }
        printf("  %s zone %4d units wide: text %04X, clock frozen %s, Link %s at z=%.0f, top speed %.1f\n", kSide[k], 8 * rx, gTextShown, Frozen() ? "yes" : "no", act(), gP->actor.world.pos.z, top); }
    for (k = 0; k < 2; k++) { Mount(); Zone(Z1, 0, 0, -3500, 25, 50, 0, 0); if (k) { CutsceneManager_Start(TALK, NULL); }
        Actor_Kill(sZone); Mark(); for (i = 0; i < 60; i++) Step(0, 127, 0); printf("  %s Epona with the state already on (started by the harness while mounted): 60 frames of stick move her %.0f units\n", kSide[k], Far()); }
    H = NULL;
}
static void Hookshot(void) {
    int k, i, rx; printf("\n== HOOKSHOT across a zone to a hookable wall 500 units away (Z held; C draws it, C again fires; hand height and level aim are stand-ins)\n");
    for (k = 1; k >= 0; k--) for (rx = 5; rx <= 40; rx += 7) { double top = 0, z0; int fly = 0; sLedge = 0; sHookWall = 500; sForm = PLAYER_FORM_HUMAN; World(0, 0, 0); BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_HOOKSHOT; Wait(20);
        Zone(Z1, 0, 0, 40 + 4 * rx, rx, 25, k, 0); gTextShown = 0;
        for (i = 0; i < 140; i++) { int b = BTN_Z; if (i == 5) b |= BTN_CLEFT; if (i >= 40 && i < 44) b |= BTN_CLEFT; z0 = gP->actor.world.pos.z; Step(0, 0, i > 100 ? 0 : b); if (gP->actor.world.pos.z - z0 > top) top = gP->actor.world.pos.z - z0; if (gP->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT) fly++; }
        printf("  %s zone %3d units wide: pulled for %d frames at up to %.0f units a frame, Link ends at z=%.0f (%s), text %04X, clock frozen %s\n", kSide[k], 8 * rx, fly, top, gP->actor.world.pos.z, act(), gTextShown, Frozen() ? "yes" : "no"); }
    sHookWall = 0;
}
extern void Player_Action_94(Player*, PlayState*);
static void Glide(void) {
    int k, i, rx; printf("\n== DEKU GLIDE. The harness puts Deku Link 250 units up and gives one frame of the game's own updraft, which starts the real flower glide; then stick up\n");
    for (k = 1; k >= 0; k--) for (rx = 10; rx <= 60; rx += 10) { double top = 0, z0; int fly = 0; sLedge = 0; sForm = PLAYER_FORM_DEKU; World(-1500, 0, 0); Wait(20); gP->actor.world.pos.y = gP->actor.prevPos.y = 250; gP->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND; gP->windSpeed = 20; gP->windAngleX = 0x4000;
        Zone(Z1, 0, 0, -1500 + 100 + 4 * rx, rx, 250, k, 0); gTextShown = 0;
        for (i = 0; i < 400; i++) { z0 = gP->actor.world.pos.z; Step(0, 127, 0); if (gP->actionFunc == Player_Action_94) { fly++; if (gP->actor.world.pos.z - z0 > top) top = gP->actor.world.pos.z - z0; } else if (gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND) break; }
        printf("  %s zone %3d units wide: glided %d frames, up to %.1f units a frame, landed at z=%.0f (zone ends at %.0f), text %04X, clock frozen %s\n", kSide[k], 8 * rx, fly, top, gP->actor.world.pos.z, -1400.0 + 8 * rx, gTextShown, Frozen() ? "yes" : "no"); }
    sForm = PLAYER_FORM_HUMAN;
}
static void Spin(void) {
    int rx; printf("\n== DEKU SPIN on the ground: how wide a zone can he spin through? (run-up 20 frames, A, stick held; 60 starting distances)\n"); sLedge = 0;
    for (rx = 10; rx <= 40; rx += 5) CrossRow(kM[M_SPIN], Z1, M_SPIN, rx, 10, 1, 0); CrossRow(kM[M_SPIN], Z1, M_SPIN, 10, 10, 0, 0);
}

int main(int argc, char** argv) {
    const char* a = argc > 1 ? argv[1] : "all"; int all = !strcmp(a, "all");
    if (all || !strcmp(a, "moves")) Moves();
    if (all || !strcmp(a, "sweep")) Sweep();
    if (all || !strcmp(a, "demo")) Demo();
    if (all || !strcmp(a, "clock")) ClockTest();
    if (all || !strcmp(a, "refused")) Refused();
    if (all || !strcmp(a, "zero")) Zero();
    if (all || !strcmp(a, "leave")) Leave();
    if (all || !strcmp(a, "ends")) Ends();
    if (all || !strcmp(a, "spin")) Spin();
    if (all || !strcmp(a, "epona")) Epona();
    if (all || !strcmp(a, "hookshot")) Hookshot();
    if (all || !strcmp(a, "glide")) Glide();
    return 0;
}
