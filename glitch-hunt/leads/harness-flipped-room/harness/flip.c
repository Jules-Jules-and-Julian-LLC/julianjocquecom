/* Lead c056-0: leave a rotating room of Stone Tower Temple between the light arrow's hit and the turning.
 * The rotating room, its block, the sliding doors, Link, bow, light arrow, cutscene manager, room change and collision are the game's
 * own code (see build.sh). This file builds a MADE-UP room around the numbers in z_bg_ikana_rotaryroom.c and presses the buttons. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Arrow/z_en_arrow.h"
#include "overlays/actors/ovl_Bg_Ikana_Rotaryroom/z_bg_ikana_rotaryroom.h"
#include "overlays/actors/ovl_Bg_Ikana_Block/z_bg_ikana_block.h"
#include "overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
extern int atoi(const char*);
extern void* memset(void*, int, unsigned int);
extern void EnArrow_Draw(Actor*, PlayState*);
extern s32 gLoadDelay, gDoorCam;
#define FLAG1 0x10
#define FLAG2 0x11
#define CS_TURN 5

/* ---- options ---- */
static int gType = 0;       /* 0 = block room (original name room05), 1 = falling-rock room (room06) */
static int gCeil = 170;     /* made up: height of the ceiling above the pivot; it becomes the floor at -gCeil after a turn */
static int gFlipDoor = 0;   /* made up: does the shell also have a doorway at the turned height? */
static int gDoorRot = 0;    /* 1: doors face the other way (rotY 270 instead of 90) */
static int gCsLen = -1;     /* length of the turning cutscene in the scene file (unknown) */
static int gVerbose = 0;
static int gFix = 0;        /* control: flag is put back until the turning starts */

/* ---- stand-ins for the draw pass and camera ---- */
static Gfx sGfxBuf[4][0x4000];
Gfx* Gfx_SetupDL57(Gfx* g) { return g; }
s32 Camera_CheckValidMode(Camera* c, s16 m) { return 1; }
s32 Camera_ChangeMode(Camera* camera, s16 mode) { return mode; }
s16 Play_GetActiveCamId(PlayState* p) { return 0; }
void Sim_DrawPass(void) {
    PlayState* play = &gPlay; GraphicsContext* g = play->state.gfxCtx; Actor* a; s32 c;
    g->polyOpa.p = sGfxBuf[0]; g->polyXlu.p = sGfxBuf[1]; g->overlay.p = sGfxBuf[2]; g->polyOpa.d = &sGfxBuf[3][0x4000];
    /* the model is not drawn, so the arrow on the string is put at shoulder height, 20 units along the line of aim */
    if (gP->heldActor != NULL && (gP->stateFlags3 & PLAYER_STATE3_40)) {
        Actor* h = gP->heldActor; s16 yaw = gP->actor.focus.rot.y, pit = gP->actor.focus.rot.x; f32 r = 20.0f * Math_CosS(pit);
        h->world.pos.x = gP->actor.world.pos.x + r * Math_SinS(yaw);
        h->world.pos.y = gP->actor.world.pos.y + 44.0f - 20.0f * Math_SinS(pit);
        h->world.pos.z = gP->actor.world.pos.z + r * Math_CosS(yaw);
        h->world.rot.x = pit; h->world.rot.y = yaw; h->world.rot.z = 0; h->shape.rot = h->world.rot;
    }
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) {
        a->isDrawn = false; a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME;
        if (a->init == NULL && a->draw != NULL) {
            a->isDrawn = true;
            if (a->id == ACTOR_EN_ARROW) {
                ((EnArrow*)a)->arrow.skelAnime.skeleton = NULL;
                Matrix_SetTranslateRotateYXZ(a->world.pos.x, a->world.pos.y, a->world.pos.z, &a->shape.rot);
                Matrix_Scale(a->scale.x, a->scale.y, a->scale.z, MTXMODE_APPLY);
                EnArrow_Draw(a, play);
            }
        }
    }
}

/* ---- room lists for the game's own room-change code ---- */
static ActorEntry sEnt[8][8]; static int sNEnt[8];
static TransitionActorEntry sTrans[8]; static int sNTrans;
static RomFile sRomFiles[8];
s32 Scene_ExecuteCommands(PlayState* play, SceneCmd* seg) {
    s32 r = play->roomCtx.curRoom.num;
    play->numSetupActors = sNEnt[r]; play->setupActorList = sEnt[r]; play->actorCtx.halfDaysBit = 0; return 0;
}
static void addTrans(int r0, int r1, int x, int y) {
    TransitionActorEntry* t = &sTrans[sNTrans++]; memset(t, 0, sizeof(*t));
    t->sides[0].room = gDoorRot ? r1 : r0; t->sides[1].room = gDoorRot ? r0 : r1; t->sides[0].bgCamIndex = t->sides[1].bgCamIndex = -1;
    t->id = ACTOR_DOOR_SHUTTER; t->params = DOORSHUTTER_TYPE_0 << 7; t->pos.x = x; t->pos.y = y; t->rotY = ((gDoorRot ? 270 : 90) << 7) | 0x7F;
}

/* ---- the made-up shapes ---- */
static Mesh sScene, sShell, sBlockMesh;
CollisionHeader object_ikana_obj_Colheader_006368, object_ikana_obj_Colheader_0084F8, gameplay_dangeon_keep_Colheader_007498;
static double K = 1;
static void q(Mesh* m, double ax, double ay, double az, double bx, double by, double bz, double cx, double cy, double cz, double dx, double dy, double dz) {
    double a[3] = { ax * K, ay * K, az * K }, b[3] = { bx * K, by * K, bz * K }, c[3] = { cx * K, cy * K, cz * K }, d[3] = { dx * K, dy * K, dz * K };
    Mesh_Quad(m, a, b, c, d, 0);
}
static void flr(Mesh* m, double x0, double x1, double z0, double z1, double y) { if (x1 > x0 && z1 > z0) q(m, x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0); }
static void cei(Mesh* m, double x0, double x1, double z0, double z1, double y) { if (x1 > x0 && z1 > z0) q(m, x0, y, z0, x1, y, z0, x1, y, z1, x0, y, z1); }
static void wx(Mesh* m, double x, double z0, double z1, double y0, double y1, int s) { if (z1 > z0 && y1 > y0) { if (s > 0) q(m, x, y0, z0, x, y1, z0, x, y1, z1, x, y0, z1); else q(m, x, y0, z0, x, y0, z1, x, y1, z1, x, y1, z0); } }
static void wz(Mesh* m, double z, double x0, double x1, double y0, double y1, int s) { if (x1 > x0 && y1 > y0) { if (s > 0) q(m, x0, y0, z, x1, y0, z, x1, y1, z, x0, y1, z); else q(m, x0, y0, z, x0, y1, z, x1, y1, z, x1, y0, z); } }
/* one storey: a floor (or ceiling) at y0 with a 70 x 70 pit 110 deep round (px, pz) */
static void slab(Mesh* m, int up, double y, double X, double Z, double px, double pz, double depth) {
    void (*f)(Mesh*, double, double, double, double, double) = up ? flr : cei; double h = 35, yb = up ? y - depth : y + depth, lo = MIN(y, yb), hi = MAX(y, yb);
    if (depth <= 0) { f(m, -X, X, -Z, Z, y); return; }
    f(m, -X, px - h, -Z, Z, y); f(m, px + h, X, -Z, Z, y); f(m, px - h, px + h, -Z, pz - h, y); f(m, px - h, px + h, pz + h, Z, y); f(m, px - h, px + h, pz - h, pz + h, yb);
    wx(m, px - h, pz - h, pz + h, lo, hi, 1); wx(m, px + h, pz - h, pz + h, lo, hi, -1); wz(m, pz - h, px - h, px + h, lo, hi, 1); wz(m, pz + h, px - h, px + h, lo, hi, -1);
}
static void endWall(Mesh* m, double x, double Z, double y0, double y1, double dy, int s) { /* wall with a 100 x 130 doorway standing on dy */
    int two = gFlipDoor; double lo = dy, hi = dy + 130, lo2 = -dy - 130, hi2 = -dy;
    wx(m, x, -Z, -50, y0, y1, s); wx(m, x, 50, Z, y0, y1, s); wx(m, x, -50, 50, y0, lo, s);
    if (two) { wx(m, x, -50, 50, hi, lo2, s); wx(m, x, -50, 50, hi2, y1, s); } else wx(m, x, -50, 50, hi, y1, s);
}
static int doorX(void) { return gType ? 435 : 375; }
static int doorY(void) { return gType ? -180 : -170; }
static void shapes(void) {
    double X = doorX() - 5, Z = 260, dy = doorY(), c = gCeil;
    Mesh_Clear(&sScene); K = 1;
    flr(&sScene, X, 1500, -120, 120, dy); flr(&sScene, -1500, -X, -120, 120, dy);          /* rooms 1 and 2: floors at door height */
    wx(&sScene, 1500, -120, 120, dy, dy + 400, -1);
    Mesh_Finish(&sScene);
    Mesh_Clear(&sShell); K = 10;                                                            /* the turning shell; actor scale is 0.1 */
    slab(&sShell, 1, dy, X, Z, gType ? 0 : 225, gType ? 0 : -210, gType ? 0 : 110);         /* start pit of the block, bottom at -280 (file) */
    slab(&sShell, 0, c, X, Z, 0, 0, 0);
    endWall(&sShell, X, Z, dy, c, dy, -1); endWall(&sShell, -X, Z, dy, c, dy, 1);
    wz(&sShell, -Z, -X, X, dy, c, 1); wz(&sShell, Z, -X, X, dy, c, -1);
    Mesh_Finish(&sShell);
    object_ikana_obj_Colheader_006368 = object_ikana_obj_Colheader_0084F8 = sShell.h;
    Mesh_Clear(&sBlockMesh); flr(&sBlockMesh, -30, 30, -30, 30, 60); cei(&sBlockMesh, -30, 30, -30, 30, 0);
    wx(&sBlockMesh, 30, -30, 30, 0, 60, 1); wx(&sBlockMesh, -30, -30, 30, 0, 60, -1); wz(&sBlockMesh, 30, -30, 30, 0, 60, 1); wz(&sBlockMesh, -30, -30, 30, 0, 60, -1);
    Mesh_Finish(&sBlockMesh); gameplay_dangeon_keep_Colheader_007498 = sBlockMesh.h; K = 1;
}

/* ---- finding things ---- */
static Actor* find(int id, int n) { s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id && a->update != NULL && n-- == 0) return a; return NULL; }
static BgIkanaRotaryroom* rot(void) { return (BgIkanaRotaryroom*)find(ACTOR_BG_IKANA_ROTARYROOM, 0); }
static Actor* door(int side) { int i; Actor* d; for (i = 0; (d = find(ACTOR_DOOR_SHUTTER, i)) != NULL; i++) if ((d->home.pos.x > 0) == (side > 0)) return d; return NULL; }
extern void func_80B818C8(Actor*, PlayState*); extern void func_80B8198C(Actor*, PlayState*); extern void func_80B819F0(Actor*, PlayState*); extern void func_80B81A80(Actor*, PlayState*);
extern void func_80B81BA0(Actor*, PlayState*); extern void func_80B81DC8(Actor*, PlayState*);
static const char* phase(void) {
    BgIkanaRotaryroom* r = rot(); void* f; if (r == NULL) return "room gone"; f = (void*)r->unk_200;
    return f == func_80B818C8 ? "ready" : f == func_80B8198C ? "waits for block" : f == func_80B819F0 ? "waits for cutscene" : f == func_80B81A80 ? "shaking" : f == func_80B81BA0 ? "TURNING" : f == func_80B81DC8 ? "settling" : "?";
}
static Pad pad(int x, int y, int btn) { Pad p; p.x = x; p.y = y; p.btn = btn; return p; }
static int flag(int f) { return Flags_GetSwitch(&gPlay, f) != 0; }
static int F;
static int gSide = 1; /* which door Link uses: +1 the one at +x, -1 the one at -x */
static void show(int f) {
    Actor* d = door(gP->actor.world.pos.x > 0 ? 1 : -1); EnArrow* a = (EnArrow*)find(ACTOR_EN_ARROW, 0); BgIkanaRotaryroom* r = rot(); extern s16 CutsceneManager_GetCurrentCsId(void);
    BgIkanaBlock* b = (BgIkanaBlock*)find(ACTOR_BG_IKANA_BLOCK, 0);
    printf("  %4d Link (%5.0f,%5.0f,%5.0f) %-14s flag %d | room %-18s tilt %4d | cs %3d csAction %d | rooms %d/%d", f, gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, Sim_ActionName(), flag(FLAG1), phase(),
           r ? (int)((u16)r->dyna.actor.shape.rot.x * 360 / 65536) : -1, CutsceneManager_GetCurrentCsId(), gP->csAction, gPlay.roomCtx.curRoom.num, gPlay.roomCtx.prevRoom.num);
    if (d) printf(" | door y %4.0f rot %04X,%04X,%04X room %d", d->world.pos.y, (u16)d->shape.rot.x, (u16)d->shape.rot.y, (u16)d->shape.rot.z, d->room);
    if (b) printf(" | block (%.0f,%.0f,%.0f) st %X", b->dyna.actor.world.pos.x, b->dyna.actor.world.pos.y, b->dyna.actor.world.pos.z, b->unk_17C);
    if (a) printf(" | arrow (%.0f,%.0f,%.0f)", a->actor.world.pos.x, a->actor.world.pos.y, a->actor.world.pos.z);
    if (gVerbose > 1) printf(" | doorType %d flags1 %08X AA5 %d", gP->doorType, gP->stateFlags1, gP->unk_AA5);
    printf("\n");
}
const char* Sim_ActionName(void) {
    extern void Player_Action_Idle(Player*, PlayState*); extern void Player_Action_35(Player*, PlayState*); extern void Player_Action_43(Player*, PlayState*); extern void Player_Action_CsAction(Player*, PlayState*);
    void* f = (void*)gP->actionFunc;
    return f == Player_Action_Idle ? "standing" : f == Player_Action_35 ? "DOOR" : f == Player_Action_43 ? "aiming" : f == Player_Action_CsAction ? "held by scene" : "moving";
}
static int gPrevFlag, gHitF, gArrowF;
static void step(Pad p) {
    BgIkanaRotaryroom* r;
    Sim_Step(p); F++;
    if (gFix) { /* control: what a corrected game would do. The saved flag is held back until the shaking has started */
        static int held; const char* ph = phase(); int w = !strcmp(ph, "waits for block") || !strcmp(ph, "waits for cutscene");
        if (w && !held) { held = 1 + flag(FLAG1); if (held == 2) Flags_UnsetSwitch(&gPlay, FLAG1); else Flags_SetSwitch(&gPlay, FLAG1); }
        if (!strcmp(ph, "shaking") && held) { if (held == 2) Flags_SetSwitch(&gPlay, FLAG1); else Flags_UnsetSwitch(&gPlay, FLAG1); held = 0; }
        if (!strcmp(ph, "room gone")) held = 0;
    }
    if (flag(FLAG1) != gPrevFlag) { gHitF = F; gPrevFlag = flag(FLAG1); }
    r = rot();
    { /* print a line whenever something the reader cares about changed */
        static int last; Actor* d = door(gP->actor.world.pos.x > 0 ? 1 : -1); extern s16 CutsceneManager_GetCurrentCsId(void); const char* ph = phase(); const char* c; int key = 0;
        for (c = ph; *c; c++) key = key * 31 + *c; for (c = Sim_ActionName(); *c; c++) key = key * 31 + *c;
        key = key * 31 + CutsceneManager_GetCurrentCsId(); key = key * 31 + gPlay.roomCtx.curRoom.num * 7 + gPlay.roomCtx.prevRoom.num; key = key * 31 + flag(FLAG1);
        if (d) { key = key * 31 + (d->shape.rot.x != 0); key = key * 31 + (((DoorShutter*)d)->slidingDoor.unk_15C != 0); key = key * 31 + (d->velocity.y > 0) + 2 * (d->world.pos.y == d->home.pos.y); key = key * 31 + (d->room); }
        if (gVerbose > 1 || (gVerbose && (key != last || F % 60 == 0))) show(F);
        last = key;
    }
}

/* ---- world ---- */
static CutsceneEntry sCs[8];
static u8 sHudPics[0x8000];
static void start(float x, float z, int yaw, int flip, int inRoom) {
    PlayState* play = &gPlay; int i; ActorEntry* e;
    shapes(); sNTrans = 0; memset(sNEnt, 0, sizeof(sNEnt)); memset(sEnt, 0, sizeof(sEnt));
    Sim_LoadScene(&sScene); Matrix_Init(&play->state);
    play->sceneId = SCENE_INISIE_N;
    play->interfaceCtx.doActionSegment = play->interfaceCtx.iconItemSegment = play->interfaceCtx.parameterSegment = (void*)sHudPics;
    for (i = 0; i < 8; i++) { sRomFiles[i].vromStart = 0x1000 * i; sRomFiles[i].vromEnd = 0x1000 * i + 0x100; }
    play->roomList.romFiles = sRomFiles; play->roomList.count = 8;
    play->roomCtx.bufPtrs[0] = play->roomCtx.bufPtrs[1] = &sHudPics[0x6000];
    for (i = 0; i < 8; i++) { sCs[i].priority = 10; sCs[i].length = gCsLen; sCs[i].csCamId = CS_CAM_ID_NONE; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE; sCs[i].additionalCsId = CS_ID_NONE; sCs[i].endSfx = CS_END_SFX_NONE; sCs[i].endCam = CS_END_CAM_0; }
    CutsceneManager_Init(play, sCs, 8);
    e = &sEnt[0][sNEnt[0]++]; e->id = ACTOR_BG_IKANA_ROTARYROOM; e->params = gType | (FLAG1 << 1) | (FLAG2 << 8); e->rot.x = 7; e->rot.z = 0x7F; e->rot.y = CS_TURN;
    addTrans(0, 1, doorX(), doorY()); addTrans(2, 0, -doorX(), doorY());
    play->transitionActors.list = sTrans; play->transitionActors.count = sNTrans;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.magicCapacity = 0x60;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW; Inventory_ChangeUpgrade(UPG_QUIVER, 1); gSaveContext.save.saveInfo.inventory.ammo[SLOT_BOW] = 30;
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_BOW_LIGHT; C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_ARROW_LIGHT;
    gSaveContext.hudVisibility = HUD_VISIBILITY_ALL;
    if (flip) Flags_SetSwitch(play, FLAG1);
    play->roomCtx.curRoom.num = inRoom; Scene_ExecuteCommands(play, NULL);
    Sim_Spawn(PLAYER_FORM_HUMAN, x, doorY(), z, yaw);
    Actor_SpawnTransitionActors(play, &play->actorCtx);
    gPrevFlag = flag(FLAG1); gHitF = 0; F = 0;
    { int v = gVerbose; gVerbose = 0; for (i = 0; i < 30; i++) step(pad(0, 0, 0)); gVerbose = v; }
    gHitF = 0; F = 0;
}
/* stick value (at most 60, what a real stick gives) that turns the aim by about d binary degrees in one frame (z_player.c:13279, 13290) */
static int stickFor(int d) {
    int best = 0, k, e = 1 << 30, a = d < 0 ? -d : d;
    for (k = 0; k <= 60; k++) { int g = (int)((1.0f - Math_CosS(k * 0xC8)) * 1500.0f), x = a - g; if (x < 0) x = -x; if (x < e) { e = x; best = k; } }
    return d < 0 ? -best : best;
}
/* hold C-left until a light arrow is on the string, and aim: up by `deg` degrees, body facing `yaw`. Frames used, or -1 */
static int aimAt(int deg, int yaw) {
    int i, ready; int wantP = -(deg * 65536 / 360);
    for (i = 0; i < 120; i++) {
        int dp = (s16)(wantP - gP->actor.focus.rot.x), dy = (s16)(yaw - gP->actor.focus.rot.y), in = gP->unk_AA5 == PLAYER_UNKAA5_3 && gP->heldActor != NULL;
        ready = in && gP->heldActor->id == ACTOR_EN_ARROW && gP->heldActor->child && gP->unk_ACE > 0;
        if (ready && ABS(dp) < 100 && ABS(dy) < 100) return i;
        step(pad(in ? -stickFor(dy) : 0, in ? stickFor(dp) : 0, BTN_CLEFT));
    }
    return -1;
}
#include "scenarios.inc.c"
