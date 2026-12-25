/* tatl-time-stop driver: Tatl's "stop and listen" zones in a MADE-UP field. Harness code, not game code.
 * Real code that runs: see README.md. Link is moved by stick and buttons only, except where a line says "placed" or "hit by the harness". */
#include "global.h"
#include "sim.h"
#include "z64skin.h"
#include "z64horse.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "overlays/actors/ovl_En_Door/z_en_door.h"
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
static int sF, sForm = PLAYER_FORM_HUMAN; static Actor* sNpc; static int sNpcOn; static EnHorse* H; static int sFrozenSince;
static double sLedge = 0;   /* height of the high ground at z < 0; 0 = level field */

static void quad(double ax, double ay, double az, double bx, double by, double bz, double cx, double cy, double cz, double dx, double dy, double dz, int t) {
    double a[3] = { ax, ay, az }, b[3] = { bx, by, bz }, c[3] = { cx, cy, cz }, d[3] = { dx, dy, dz }; Mesh_Quad(&sMesh, a, b, c, d, t);
}
static void floorq(double x0, double x1, double z0, double z1, double y, int t) { quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0, t); }

static void NpcUpdate(Actor* a, PlayState* play) {   /* made-up villager: offers a talk with the game's own Actor_OfferTalk, every frame */
    a->textId = 0x1000; if (Actor_TalkOfferAccepted(a, &play->state)) return; Actor_OfferTalk(a, play, 100.0f);
}
/* ---- synthetic horse skeleton (as in ../harness-c022-2) ---- */
static SkinLimb sL[50]; static void* sSeg[50]; SkeletonHeader gEponaSkel_unused;
static void Step(double sx, double sy, int btn) {   /* one 1/20 s: Play_Main order (z_play.c:937-1060, 1486-1515) */
    Pad p; int i; PlayState* play = &gPlay; p.x = (int)sx; p.y = (int)sy; p.btn = btn;
    if (sNpc != NULL && sNpcOn && sNpc->update == NULL) sNpc = NULL;
    if (play->pauseCtx.state == PAUSE_STATE_OFF) Sim_Step(p);
    Glue_MsgTick(play); KaleidoSetup_Update(play);
    Environment_UpdateTime(play, &play->envCtx, &play->pauseCtx, &play->msgCtx, &play->gameOverCtx);
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) gP->bodyPartsPos[i] = gP->actor.world.pos;
    gP->bodyPartsPos[PLAYER_BODYPART_HEAD].y += 38; gP->actor.focus.pos = gP->bodyPartsPos[PLAYER_BODYPART_HEAD];
    gP->leftHandWorld.pos = gP->actor.world.pos; gP->leftHandWorld.pos.y += 30;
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
    sMesh.s[1].data[0] = 1 << 8; sMesh.s[2].data[0] = FLOOR_PROPERTY_12 << 13 << 0; sMesh.s[2].data[0] = SURFACETYPE0(0, 0, 0, 0, FLOOR_PROPERTY_12, 0, 0, 0); sMesh.ns = 3;
    floorq(-5000, -4000, -4000, 4000, -600, 0); Mesh_Water(&sMesh, -5000, -4000, 1000, 8000, -20);            /* deep water beyond x=-4000 */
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
    play->playerCsIds[0] = play->playerCsIds[0];
    Sim_Spawn(sForm, linkX, linkZ < 0 ? sLedge : 0, linkZ, BANG(yawDeg));
    gP->actor.draw = NULL;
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
enum { M_RUN, M_ROLL, M_SIDEHOP, M_BACKFLIP, M_JUMPSLASH, M_LEDGE, M_LEDGEROLL, M_SPIN, NM };
static const char* const kM[NM] = { "run", "roll (A)", "sidehop (Z + left + A)", "backflip (Z + back + A)", "jump attack (Z + forward + A)", "run off a ledge", "roll off a ledge", "Deku spin (run, A)" };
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
    for (m = 0; m < NM; m++) { static const int H1[] = { 40, 60, 100, 160, 240 }; int h, nh = (m == M_LEDGE || m == M_LEDGEROLL) ? 5 : 1;
        for (h = 0; h < nh; h++) { int off = -1, on = -1; float mx = 0; sLedge = nh > 1 ? H1[h] : 0; sForm = m == M_SPIN ? PLAYER_FORM_DEKU : PLAYER_FORM_HUMAN;
            FreeRun(m, nh > 1 ? -200 : -600, nh > 1 ? 0 : (m == M_ROLL || m == M_SPIN) ? 20 : 0, z, y, g, 60);
            for (i = 1; i < 60; i++) { if (z[i] - z[i - 1] > mx) mx = z[i] - z[i - 1]; if (off < 0 && !g[i]) off = i; if (off >= 0 && on < 0 && g[i]) on = i; }
            if (off > 0) printf("  %-30s ledge %3.0f: leaves the ground on frame %d at z=%.0f, lands on frame %d at z=%.0f: %d frames in the air, %.0f units, at most %.1f units a frame\n", kM[m], sLedge, off, z[off - 1], on, z[on], on - off, z[on] - z[off - 1], mx);
            else printf("  %-30s stays on the ground, at most %.1f units a frame\n", kM[m], mx); } }
    sLedge = 0; sForm = PLAYER_FORM_HUMAN;
}
int main(int argc, char** argv) {
    const char* a = argc > 1 ? argv[1] : "all"; int all = !strcmp(a, "all");
    if (all || !strcmp(a, "moves")) Moves();
    return 0;
}
