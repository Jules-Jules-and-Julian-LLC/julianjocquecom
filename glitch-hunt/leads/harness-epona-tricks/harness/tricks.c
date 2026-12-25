/* Leads c103-0, c102-1, c103-3: three Epona tricks. Every frame is one call of the game's own Play_Main; Link and Epona are moved by
 * stick and buttons only. MADE UP HERE: the field, walls, trench, ramp and exit strips, Epona's skeleton (only the seat, 70 up, and the
 * head), Link's drawn height, the ocarina's text window, and the attack in "damage". */
#include "global.h"
#include "sim.h"
#include "z64skin.h"
#include "z64shrink_window.h"
#include "z64horse.h"
#include "z64message.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int atoi(const char*); extern int sprintf(char*, const char*, ...);
extern void* memset(void*, int, unsigned int); extern double sqrt(double);
extern ActorProfile En_Horse_Profile; extern ActorOverlay gActorOverlayTable[]; extern s32 gHorseIsMounted;
extern void Play_Main(GameState*); extern void KaleidoScopeCall_Init(PlayState*); extern void Player_SpawnHorse(PlayState*, Player*);
extern void CutsceneManager_Init(PlayState*, CutsceneEntry*, s16); extern s32 EnHorse_GetMountSide(EnHorse*, PlayState*);
#define A(n) extern void Player_Action_##n(Player*, PlayState*);
A(52) A(53) A(63) A(67) A(69) A(70) A(Idle) A(86) A(87) A(13) A(WaitForPutAway) A(43) A(Talk) A(11) A(CsAction) A(Falling) A(Run) A(TurnInPlace) A(HoldActor) A(84) A(82) A(83)
#undef A
void Interface_Draw(PlayState* p) {} void Interface_LoadItemIconImpl(PlayState* p, u8 b) {}

/* ---- synthetic horse skeleton: the seat is a point of joint 5, joint 13 = head sphere ---- */
#define NL 50
static SkinLimb sL[NL]; static void* sSeg[NL]; static SkinLimbModif sNoModif[1]; static SkinAnimatedLimbData sSkinLimb5 = { 128, 0, sNoModif, NULL };
SkeletonHeader gEponaSkel = { sSeg, NL };
static void Skeleton(void) {
    int i;
    for (i = 0; i < NL; i++) {
        sL[i].child = (i == 0) ? 1 : LIMB_DONE; sL[i].sibling = (i == 0 || i == NL - 1) ? LIMB_DONE : i + 1;
        sL[i].segmentType = (i == 5) ? SKIN_LIMB_TYPE_ANIMATED : 0; sL[i].segment = (i == 5) ? (void*)&sSkinLimb5 : NULL; sSeg[i] = &sL[i];
    }
    sL[13].jointPos.z = (s16)(45 / 0.00648f); sL[13].jointPos.y = (s16)(60 / 0.00648f);
}
static void Attack(PlayState* play);
static void LinkDraw(Actor* a, PlayState* play) { Player* p = (Player*)a; int i; for (i = 0; i < PLAYER_BODYPART_MAX; i++) p->bodyPartsPos[i] = a->world.pos; p->bodyPartsPos[PLAYER_BODYPART_HEAD].y += 35.0f; Attack(play); }

/* ---- the ocarina's staff window: opens when asked, B closes it (z_message.c does the same with much more drawing) ---- */
void Message_DisplayOcarinaStaff(PlayState* p, u16 a) { p->msgCtx.ocarinaMode = OCARINA_MODE_ACTIVE; }

static Gfx sPool[4][0x4000]; static u8 sMenuRam[0x400000] __attribute__((aligned(16))); static RoomShape sShape; static Mesh sMesh; static CutsceneEntry sCs[8];
static u16 sExits[4]; static EnHorse* H; static int sF, sLog, sDrive = 1, sHit; static Player* sP0;
#define P gP
static float dist(void) { float x = P->actor.world.pos.x - H->actor.world.pos.x, y = P->actor.world.pos.y - H->actor.world.pos.y, z = P->actor.world.pos.z - H->actor.world.pos.z; return sqrt(x * x + y * y + z * z); }
static const char* act(void) {
    static char b[32]; void* f = P->actionFunc;
#define N(n, s) if (f == (void*)Player_Action_##n) return s;
    N(52, "riding") N(53, "dismounting") N(63, "ocarina") N(67, "drinking") N(69, "fairy bottle") N(70, "empties bottle") N(Idle, "standing") N(86, "transform") N(87, "un-transform") N(13, "run") N(WaitForPutAway, "put away") N(43, "first person") N(Talk, "talk") N(CsAction, "cutscene") N(TurnInPlace, "turning") N(11, "shield") N(84, "sword")
    sprintf(b, "%p", f); return b;
}
static ColliderCylinder sAtk; static Actor sFoe;
static ColliderCylinderInit sAtkInit = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEM_MATERIAL_UNK0, { 0xF7CFFFFF, 0, 8 }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NONE, ACELEM_NONE, OCELEM_NONE }, { 40, 120, -40, { 0, 0, 0 } } };
static void Attack(PlayState* play) {     /* an attack laid over Link's body, there for the next collision pass like any enemy's */
    if (sHit) { sAtk.dim.pos.x = P->actor.world.pos.x; sAtk.dim.pos.y = P->actor.world.pos.y; sAtk.dim.pos.z = P->actor.world.pos.z; sFoe.world.pos = P->actor.world.pos; sFoe.world.pos.x += 10; sFoe.update = sFoe.draw = (void*)Attack; sAtk.base.actor = &sFoe; CollisionCheck_SetAT(play, &play->colChkCtx, &sAtk.base); }
}
static void show(const char* w) {
    printf("%5d %-34s Link %-12s (%6.0f,%5.0f,%6.0f) | Epona (%6.0f,%5.0f,%6.0f) speed %4.1f | apart %5.0f | riding flag %d, link to horse %d/%d\n", sF, w, act(), P->actor.world.pos.x, P->actor.world.pos.y, P->actor.world.pos.z,
        H ? H->actor.world.pos.x : 0, H ? H->actor.world.pos.y : 0, H ? H->actor.world.pos.z : 0, H ? H->actor.speed : 0, H ? dist() : 0, !!(P->stateFlags1 & PLAYER_STATE1_800000), P->actor.parent != NULL, H && H->actor.child != NULL);
}
static int Exited(void) { return gPlay.transitionTrigger != TRANS_TRIGGER_OFF; }
static void Frame(int x, int y, int btn) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state); GraphicsContext* g = play->state.gfxCtx; TwoHeadGfxArena* a[4] = { &g->polyOpa, &g->polyXlu, &g->overlay, &g->work }; int i;
    if (Exited()) return;       /* the scene change itself is not run; see "stored" for the arrival */
    for (i = 0; i < 4; i++) { a[i]->start = sPool[i]; a[i]->size = sizeof(sPool[i]); a[i]->p = sPool[i]; a[i]->d = (u8*)sPool[i] + sizeof(sPool[i]); }
    in->prev = in->cur; in->cur.button = btn; in->cur.stick_x = x; in->cur.stick_y = y; in->press.button = btn & ~in->prev.button; in->rel.button = ~btn & in->prev.button; in->rel.stick_x = x; in->rel.stick_y = y;
    if ((play->msgCtx.ocarinaMode == OCARINA_MODE_ACTIVE) && (in->press.button & BTN_B)) play->msgCtx.ocarinaMode = OCARINA_MODE_END;
    if (H && H->skin.vtxTable && H->skin.vtxTable[5].buf[0]) { H->skin.vtxTable[5].buf[0][120].n.ob[1] = H->skin.vtxTable[5].buf[1][120].n.ob[1] = (s16)(57 / 0.00648f); }   /* the saddle: 57 + 13 = the 70 that EnHorse_Init assumes */
    if (P->actor.draw) P->actor.draw = LinkDraw;
    Play_Main(&play->state); sF++;
    if (sLog) { char b[40]; sprintf(b, "stick %4d,%4d btn %04X", x, y, btn); show(b); }
}
static void Wait(int n) { while (n--) Frame(0, 0, 0); }
/* steer Epona to a point with the stick alone (left and right are HER left and right, not the camera's), then let go and wait until she stands. returns frames */
static int Ride(float x, float z) {
    int n = 0; float dx, dz, d;
    while (n < 3000 && !Exited()) {
        dx = x - H->actor.world.pos.x; dz = z - H->actor.world.pos.z; d = sqrt(dx * dx + dz * dz); if (d < 70) break;
        { s16 yaw = Math_Atan2S(dx, dz) - H->actor.shape.rot.y; float m = (d < 250) ? 40 : 127; if (ABS_ALT(yaw) > 0x4000) yaw = (yaw > 0) ? 0x3000 : -0x3000; Frame((int)(-Math_SinS(yaw) * m), (int)(Math_CosS(yaw) * m), 0); } n++;
    }
    while (n < 3200 && !Exited() && (H->actor.speed != 0 || H->action != ENHORSE_ACTION_MOUNTED_IDLE)) { Frame(0, 0, 0); n++; }
    return n;
}
static void Quad(double x0, double y0, double z0, double x1, double y1, double z1, double x2, double y2, double z2, double x3, double y3, double z3, int t) {
    double a[3] = { x0, y0, z0 }, b[3] = { x1, y1, z1 }, c[3] = { x2, y2, z2 }, d[3] = { x3, y3, z3 }; Mesh_Quad(&sMesh, a, b, c, d, t);
}
static void Floor(int x0, int x1, int z0, int z1, int y, int t) { Quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0, t); }
static void WallZ(int x0, int x1, int z, int y0, int y1, int f) { if (f > 0) Quad(x0, y0, z, x1, y0, z, x1, y1, z, x0, y1, z, 0); else Quad(x1, y0, z, x0, y0, z, x0, y1, z, x1, y1, z, 0); }
enum { FLAT, WALL, TRENCH, RAMP, EXIT, THIN, RANCH, RANCHEXIT };
static int sBaseY = 0, sParkX, sParkZ, sParkYaw, sPark;
static int sForm = PLAYER_FORM_HUMAN, sLayer, sScene = SCENE_ROMANYMAE, sBow = 1, sSong = 1, sOwl = 1, sCsList = 1, sHalf = 6000; static float sThick = 10, sWallH = 200;
static u8 sHud[3][0x20000];   /* picture buffers for the screen display, never shown */
/* build the field and start the scene the way Actor_InitContext does: Link first, then the game's own Player_SpawnHorse */
static void Start(int kind, int mounted, float x, float z, int yaw) {
    PlayState* play = &gPlay; int i, w = sHalf; s32 keep = gHorseIsMounted;
    Mesh_Clear(&sMesh); sMesh.ns = 2; sMesh.s[1].data[0] = SURFACETYPE0(0, 1, 0, 0, 0, 0, 0, 0);
    if (kind == TRENCH) { Floor(-w, w, -w, 600, 0, 0); Floor(-w, w, 1000, w, 0, 0); Floor(700, w, 600, 1000, 0, 0); Floor(-w, 700, 600, 1000, -1200, 0); WallZ(-w, 700, 600, -1200, 0, 1); WallZ(-w, 700, 1000, -1200, 0, -1); }
    else if (kind == RAMP) { Floor(-w, w, -w, 600, 0, 0); Quad(700, 0, 600, 700, 500, 2600, w, 500, 2600, w, 0, 600, 0); Floor(-w, 700, 600, 2600, 500, 0); Floor(-w, w, 2600, w, 500, 0); WallZ(-w, 700, 600, 0, 500, -1); }
    else if (kind == EXIT) { Floor(-w, w, -w, 600, 0, 0); Floor(-w, w, 600, 900, 0, 1); Floor(-w, w, 900, w, 0, 0); }
    else if (kind == RANCHEXIT) { Floor(-w, w, -w, -600, sBaseY, 0); Floor(-w, w, -600, -300, sBaseY, 1); Floor(-w, w, -300, w, sBaseY, 0); }
    else Floor(-w, w, -w, w, sBaseY, 0);
    if (kind == RANCH) { int k, r; for (r = 0; r < 2; r++) for (k = 0; k < 4; k++) {      /* made-up pen: a square turned with her, inner face at sThick, 10 thick */
        s16 y = 0x2AAA + k * 0x4000; double d = sThick + r * 10, sn = Math_SinS(y), cs = Math_CosS(y), ax = -1420 + sn * d + cs * d, az = -1285 + cs * d - sn * d, bx = -1420 + sn * d - cs * d, bz = -1285 + cs * d + sn * d;
        if (!r) Quad(ax, sBaseY, az, bx, sBaseY, bz, bx, sBaseY + 60, bz, ax, sBaseY + 60, az, 0); else Quad(bx, sBaseY, bz, ax, sBaseY, az, ax, sBaseY + 60, az, bx, sBaseY + 60, bz, 0); } }
    if (kind == WALL) { WallZ(-w, 700, 600, 0, 400, -1); WallZ(-w, 700, 620, 0, 400, 1); }
    if (kind == THIN) { WallZ(-w, w, 0, 0, sWallH, -1); WallZ(-w, w, sThick, 0, sWallH, 1); Quad(-w, sWallH, 0, -w, sWallH, sThick, w, sWallH, sThick, w, sWallH, 0, 0); }
    Mesh_Finish(&sMesh); Sim_LoadScene(&sMesh);
    play->sceneId = sScene; gSaveContext.sceneLayer = sLayer; play->roomCtx.curRoom.roomShape = &sShape; play->objectCtx.spaceStart = sMenuRam; play->objectCtx.spaceEnd = sMenuRam + sizeof(sMenuRam);
    gActorOverlayTable[ACTOR_EN_HORSE].profile = &En_Horse_Profile;
    ShrinkWindow_Init(); Matrix_Init(&play->state); KaleidoScopeCall_Init(play); Skeleton();
    for (i = 0; i < 8; i++) { sCs[i].priority = 500; sCs[i].length = -1; sCs[i].csCamId = CS_CAM_ID_NONE; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE; sCs[i].additionalCsId = CS_ID_NONE; }
    CutsceneManager_Init(play, sCs, 8);
    for (i = 0; i < PLAYER_CS_ID_MAX; i++) play->playerCsIds[i] = sCsList ? ((i < 8) ? i : CS_ID_NONE) : CS_ID_NONE;
    play->interfaceCtx.doActionSegment = sHud[0]; play->interfaceCtx.iconItemSegment = sHud[1]; play->interfaceCtx.parameterSegment = sHud[2];
    play->setupExitList = sExits; sExits[0] = ENTRANCE(TERMINA_FIELD, 5);
    for (i = 0; i < 5; i++) gSaveContext.buttonStatus[i] = BTN_ENABLED;                 /* z_file_choose_NES.c:2191 */
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW; gSaveContext.save.cutsceneIndex = 0;
    if (sSong) SET_QUEST_ITEM(QUEST_SONG_EPONA);
    gSaveContext.save.saveInfo.horseData.sceneId = SCENE_F01;
    if (sPark) { gSaveContext.save.saveInfo.horseData.sceneId = sScene; gSaveContext.save.saveInfo.horseData.pos.x = sParkX; gSaveContext.save.saveInfo.horseData.pos.z = sParkZ; gSaveContext.save.saveInfo.horseData.pos.y = sBaseY; gSaveContext.save.saveInfo.horseData.yaw = sParkYaw; }
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = sOwl ? ITEM_BOW : ITEM_SWORD_KOKIRI;           /* what the owl save kept / a normal ride */
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_POTION_RED; C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_BOTTLE_1; gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_POTION_RED;
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_DOWN) = ITEM_OCARINA_OF_TIME; C_SLOT_EQUIP(0, EQUIP_SLOT_C_DOWN) = SLOT_OCARINA;
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = ITEM_MASK_BUNNY; C_SLOT_EQUIP(0, EQUIP_SLOT_C_RIGHT) = SLOT_MASK_BUNNY;
    gHorseIsMounted = mounted; gSim.camYaw = 0; H = NULL;
    if (sLayer == 1) gSaveContext.save.entrance = ENTRANCE(ROMANI_RANCH, 0);
    Sim_Spawn(sForm, x, sBaseY, z, yaw); P->actor.draw = LinkDraw; P->actor.shape.shadowDraw = NULL;
    Player_SpawnHorse(play, P);
    { Actor* a = play->actorCtx.actorLists[ACTORCAT_BG].first; for (; a; a = a->next) if (a->id == ACTOR_EN_HORSE) { H = (EnHorse*)a; H->actor.shape.shadowDraw = NULL; } }
    Collider_InitAndSetCylinder(play, &sAtk, &sFoe, &sAtkInit); sFoe.id = ACTOR_EN_BOM;
    sF = 0; sHit = 0;
}
static const int sItemBtn[] = { BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT };
/* press the item, wait until Link is no longer riding and stands, cancelling the ocarina with B. returns frames or -1 */
static int Unseat(int btn, int max) {
    int n = 0; if (btn) { Frame(0, 0, btn); n++; }
    while (n < max && P->actionFunc != Player_Action_Idle) { int b = 0; if (gPlay.msgCtx.ocarinaMode == OCARINA_MODE_ACTIVE) b = (n % 10 == 0) ? BTN_B : 0; Frame(0, 0, b); n++; }
    return (P->actionFunc == Player_Action_Idle) ? n : -1;
}
static void PressA(const char* w) {
    int i, n; char b[80]; show("before A"); Frame(0, 0, BTN_A); show("one frame after A");
    for (n = 1; n < 60 && P->actionFunc != Player_Action_52; n++) Frame(0, 0, 0);
    for (i = 0; i < 40; i++) Frame(0, 0, 0); sprintf(b, "seated (%s)", w); show(b);
}
#include "scenarios.inc.c"
