/* Lead c005-1: a second game over puts Link back into Sakon's Hideout. Link, both game overs, the respawn code, the entrance table, the
 * scene start, the first-room choice, the fade, Kafei's schedule and the Sun's Mask on its belt are the game's own code (see build.sh).
 * MADE UP HERE: the rooms (flat floors), where things stand in them, the switch numbers, the thing that hurts Link, sound, pictures, cutscenes. */
#include "global.h"
#include "sim.h"
#include "z64transition.h"
#include "command_macros_base.h"
#include "overlays/actors/ovl_En_Test3/z_en_test3.h"
#include "overlays/actors/ovl_Obj_Nozoki/z_obj_nozoki.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int sprintf(char*, const char*, ...);
extern void* memset(void*, int, unsigned int); extern void* memcpy(void*, const void*, unsigned int);
extern void* mmap(void*, unsigned int, int, int, int, long); extern void exit(int);
extern double sqrt(double); extern double floor(double); extern double atan2(double, double);
extern void Play_SpawnScene(PlayState* this, s32 sceneId, s32 spawn); extern void Play_UpdateMain(PlayState* this); extern void Play_Init(GameState*);
extern void func_80169EFC(PlayState*); extern void func_80169FDC(PlayState*); extern s32 Inventory_ConsumeFairy(PlayState*);
extern s32 sSakonHideoutPhase, sExists, D_80BA36B0, D_80BA36B4; extern f32 D_80BA36B8;       /* memory of Kafei's and the belt's code files */

Sim gSim; static PlayState gPlay; static GraphicsContext sGfxCtx;
#define P (GET_PLAYER(&gPlay))
#define SW sHideoutSwitch
static int sHideoutSwitch = 0x50, sDoorKind;
void Sim_Fatal(const char* m) { printf("FATAL %s\n", m); exit(3); }

/* ---- stand-ins ---- */
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) { }
u8 Message_GetState(MessageContext* m) { return TEXT_STATE_NONE; }
s16 CutsceneManager_IsNext(s16 id) { return true; }
s32 Camera_CheckValidMode(Camera* c, s16 m) { return 0; }
s16 CutsceneManager_GetAdditionalCsId(s16 id) { return (id >= 5 && id < 8) ? id + 1 : CS_ID_NONE; }   /* 5-8: made-up numbers for the belt's cutscenes */
static f32 sJump; void Environment_SetTimeJump(f32 m) { sJump = m; }
/* the code of the fade is linked in, not loaded: make the game's relocation arithmetic come out as zero (from ../../machine/native-warps/harness/a_race.c) */
TransitionOverlayStatus TransitionOverlay_Load(TransitionOverlay* o) { o->loadInfo.addr = o->vramStart ? (void*)((uintptr_t)o->vramStart - 0x80000000u) : NULL; return 0; }

/* ---- cartridge: synthetic files at made-up addresses, delivered gLat frames after the request ---- */
#define CART 0x70000000u
#define OBJ 0x60000000u
typedef struct { u32 vrom, size; const void* data; } CartFile;
static CartFile sCart[32]; static int sNCart; static u32 sCartPos = CART; static int gLat = 2;
static struct { OSMesgQueue* q; int left; } sPend[64];
static u32 cartAdd(const void* data, u32 size) { u32 v = sCartPos; sCart[sNCart].vrom = v; sCart[sNCart].size = size; sCart[sNCart++].data = data; sCartPos += (size + 0xFFF) & ~0xFFF; return v; }
static s32 cartCopy(void* ram, u32 vrom, u32 size) {
    int i;
    if (vrom >= OBJ && vrom < CART) { memset(ram, 0, size); return 1; }     /* object files: right size, no content */
    for (i = 0; i < sNCart; i++) if (sCart[i].vrom == vrom) { memcpy(ram, sCart[i].data, size); return 1; }
    return 0;
}
s32 Cart_Read(DmaRequest* req, void* ram, uintptr_t vrom, size_t size, OSMesgQueue* q) {
    int i;
    if (!cartCopy(ram, vrom, size)) return 0;
    req->vromAddr = vrom;
    for (i = 0; i < 64; i++) if (sPend[i].q == NULL || sPend[i].q == q) { sPend[i].q = q; sPend[i].left = gLat; return 1; }
    Sim_Fatal("too many transfers"); return 1;
}
s32 DmaMgr_RequestSync(void* ram, uintptr_t vrom, size_t size) { cartCopy(ram, vrom, size); return 0; }
void osCreateMesgQueue(OSMesgQueue* q, OSMesg* m, s32 c) { int i; for (i = 0; i < 64; i++) if (sPend[i].q == q) sPend[i].q = NULL; }
s32 osRecvMesg(OSMesgQueue* q, OSMesg* m, s32 f) {    /* asked once per frame by Room_ProcessRoomRequest and Object_UpdateEntries */
    int i; for (i = 0; i < 64; i++) if (sPend[i].q == q) { if (--sPend[i].left > 0) return -1; sPend[i].q = NULL; }
    return 0;
}
RomFile gObjectTable[OBJECT_ID_MAX]; ObjectId gObjectTableSize = OBJECT_ID_MAX;
s16 gPlayerFormObjectIds[PLAYER_FORM_MAX] = { OBJECT_LINK_BOY, OBJECT_LINK_GORON, OBJECT_LINK_ZORA, OBJECT_LINK_NUTS, OBJECT_LINK_CHILD };

/* ---- made-up scenes ---- */
#define MAXV 96
#define MAXP 96
typedef struct { Vec3s v[MAXV]; CollisionPoly p[MAXP]; SurfaceType s[4]; CollisionHeader h; int nv, np; } Mesh;
#define S2(f) (0x02000000u + (u32)&(((SceneFile*)0)->f))
#define S3(f) (0x03000000u + (u32)&(((RoomFile*)0)->f))
typedef struct { SceneCmd cmd[8]; EntranceEntry ent[16]; ActorEntry spawn[16]; RomFile rooms[4]; u16 exits[4]; } SceneFile;
typedef struct { SceneCmd cmd[8]; RoomShapeNormal shape; s16 obj[8]; ActorEntry act[8]; } RoomFile;
typedef struct { int sceneId; const char* name; Mesh m; SceneFile sc; RoomFile room[4]; int nact[4]; int nroom; } World;
static World sW[4]; static int sNW; static Mesh* M; static int sType;
static int vtx(int x, int y, int z) { int i; for (i = 0; i < M->nv; i++) if (M->v[i].x == x && M->v[i].y == y && M->v[i].z == z) return i; if (M->nv >= MAXV) Sim_Fatal("vtx"); M->v[M->nv].x = x; M->v[M->nv].y = y; M->v[M->nv].z = z; return M->nv++; }
static void tri(int a, int b, int c) {
    CollisionPoly* p = &M->p[M->np++]; double ux = M->v[b].x - M->v[a].x, uy = M->v[b].y - M->v[a].y, uz = M->v[b].z - M->v[a].z, vx = M->v[c].x - M->v[a].x, vy = M->v[c].y - M->v[a].y, vz = M->v[c].z - M->v[a].z;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = sqrt(nx * nx + ny * ny + nz * nz);
    if (M->np > MAXP) Sim_Fatal("poly");
    nx /= l; ny /= l; nz /= l; p->type = sType; p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx * 32767); p->normal.y = (s16)(ny * 32767); p->normal.z = (s16)(nz * 32767);
    p->dist = (s16)floor(-(nx * M->v[a].x + ny * M->v[a].y + nz * M->v[a].z) + 0.5);
}
static void quad(int x0, int y0, int z0, int x1, int y1, int z1, int x2, int y2, int z2, int x3, int y3, int z3) {
    int a = vtx(x0, y0, z0), b = vtx(x1, y1, z1), c = vtx(x2, y2, z2), d = vtx(x3, y3, z3); tri(a, b, c); tri(a, c, d);
}
static void floorQ(int x0, int x1, int z0, int z1, int y) { quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0); }
static ActorEntry mk(int id, int params, int x, int y, int z) {
    ActorEntry e; memset(&e, 0, sizeof(e)); e.id = id; e.params = params; e.pos.x = x; e.pos.y = y; e.pos.z = z; e.rot.x = 7; e.rot.z = 0x7F; e.rot.y = 0x7F; return e;
}
static World* world(int sceneId, const char* name, int nroom) {
    World* w = &sW[sNW++]; memset(w, 0, sizeof(*w)); w->sceneId = sceneId; w->name = name; w->nroom = nroom; M = &w->m; sType = 0;
    M->s[1].data[0] = SURFACETYPE0(0, 1, 0, 0, 0, 0, 0, 0); M->s[2].data[0] = SURFACETYPE0(0, 2, 0, 0, 0, 0, 0, 0); return w;   /* floor strips that are exit 1 and exit 2 */
}
static void finish(World* w) {
    int i; u32 v; SceneCmd* c = w->sc.cmd; Vec3s lo = { -3000, -100, -3000 }, hi = { 3000, 2000, 3000 };
    M->h.minBounds = lo; M->h.maxBounds = hi; M->h.numVertices = M->nv; M->h.vtxList = M->v; M->h.numPolygons = M->np; M->h.polyList = M->p; M->h.surfaceTypeList = M->s;
    for (i = 0; i < w->nroom; i++) {
        RoomFile* r = &w->room[i]; SceneCmd rc[] = { SCENE_CMD_ROOM_BEHAVIOR(0, 0, 0, 0, 0, 0), SCENE_CMD_ROOM_SHAPE(S3(shape)), SCENE_CMD_OBJECT_LIST(3, S3(obj)), SCENE_CMD_ACTOR_LIST(w->nact[i], S3(act)), SCENE_CMD_END() };
        if (w->nact[i] == 0) { SceneCmd e = SCENE_CMD_END(); rc[3] = e; }
        r->obj[0] = OBJECT_TEST3; r->obj[1] = OBJECT_GI_MSSA; r->obj[2] = OBJECT_SECOM_OBJ; r->shape.entries = (void*)0x03000000; memcpy(r->cmd, rc, sizeof(rc));
        v = cartAdd(r, sizeof(*r)); w->sc.rooms[i].vromStart = v; w->sc.rooms[i].vromEnd = v + sizeof(*r);
    }
    { SceneCmd sc[] = { SCENE_CMD_ROOM_LIST(w->nroom, S2(rooms)), SCENE_CMD_COL_HEADER(&M->h), SCENE_CMD_ENTRANCE_LIST(S2(ent)), SCENE_CMD_SPECIAL_FILES(NAVI_QUEST_HINTS_NONE, GAMEPLAY_FIELD_KEEP),
                        SCENE_CMD_SPAWN_LIST(16, S2(spawn)), SCENE_CMD_EXIT_LIST(S2(exits)), SCENE_CMD_END() }; memcpy(c, sc, sizeof(sc)); }
    v = cartAdd(&w->sc, sizeof(w->sc)); gSceneTable[w->sceneId].segment.vromStart = v; gSceneTable[w->sceneId].segment.vromEnd = v + sizeof(w->sc);
}
static void spawn(World* w, int n, int room, int x, int z) { w->sc.ent[n].spawn = n; w->sc.ent[n].room = room; w->sc.spawn[n] = mk(ACTOR_PLAYER, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D), x, 0, z); w->sc.spawn[n].rot.y = (180 << 7) | 0x7F; }
static void scenes(void) {
    World* w; int i;
    w = world(SCENE_IKANA, "IKANA CANYON", 3); M->s[1].data[1] = SURFACETYPE1(0, sDoorKind, 0, 0, 0, 0, 0, 0); floorQ(-2000, 2000, -1000, 2000, 0); sType = 1; floorQ(-300, 300, -1300, -1000, 0); sType = 2; floorQ(700, 1300, -1300, -1000, 0);
    for (i = 0; i < 16; i++) spawn(w, i, 0, -1500 + i * 10, 1500);
    spawn(w, 0, 0, 0, 500); spawn(w, 4, 2, 1500, 1000); spawn(w, 6, 2, 0, -600);              /* 0: walking in, 4: owl statue, 6: outside the hideout's door */
    w->sc.exits[0] = ENTRANCE(SAKONS_HIDEOUT, 0); w->sc.exits[1] = ENTRANCE(EAST_CLOCK_TOWN, 0); finish(w);
    w = world(SCENE_SECOM, "SAKON'S HIDEOUT", 2); floorQ(-500, 500, -2000, 1000, 0); for (i = 0; i < 16; i++) spawn(w, i, 1, 111, 777);
    w->room[1].act[0] = mk(ACTOR_EN_TEST3, 1 << 5, 300, 0, 400); w->room[1].act[1] = mk(ACTOR_OBJ_NOZOKI, (0x7E << 9) | (1 << 7) | SW, -300, 0, 0);
    w->room[1].act[1].rot.x = w->room[1].act[1].rot.z = 7; w->room[1].act[1].rot.y = 5; w->nact[1] = 2; finish(w);
    w = world(SCENE_TOWN, "EAST CLOCK TOWN", 1); floorQ(-2000, 2000, -1000, 2000, 0); sType = 1; floorQ(-300, 300, -1300, -1000, 0); for (i = 0; i < 16; i++) spawn(w, i, 0, 0, 0); w->sc.exits[0] = ENTRANCE(IKANA_CANYON, 0); finish(w);
}
static World* here(void) { int i; for (i = 0; i < sNW; i++) if (sW[i].sceneId == gPlay.sceneId) return &sW[i]; Sim_Fatal("unknown scene"); return 0; }

/* ---- looking ---- */
static Actor* find(int id) { s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id && a->update != NULL) return a; return NULL; }
static const char* sceneOf(int ent) { int i, s = Entrance_GetSceneIdAbsolute(ent); static char b[64]; for (i = 0; i < sNW; i++) if (sW[i].sceneId == s) { sprintf(b, "%s entrance %d", sW[i].name, (ent >> 4) & 31); return b; } return "?"; }
static void show(const char* what) {
    int m = (int)(((float)(u16)gSaveContext.save.time) * 1440.0f / 65536.0f); EnTest3* k = (EnTest3*)find(ACTOR_EN_TEST3); ObjNozoki* n = (ObjNozoki*)find(ACTOR_OBJ_NOZOKI);
    printf("  frame %4d %02d:%02d  %-44s %s room %d, Link (%4.0f,%4.0f), health %d/16 | game-over point: %s\n", gSim.frame, m / 60, m % 60, what, here()->name, gPlay.roomCtx.curRoom.num, P->actor.world.pos.x, P->actor.world.pos.z, gSaveContext.save.saveInfo.playerData.health, sceneOf(gSaveContext.respawn[RESPAWN_MODE_TOP].entrance));
    if (k != NULL) printf("                    Kafei: schedule %d (7 = inside the hideout), step %d, at (%.0f,%.0f)", k->scheduleResult, sSakonHideoutPhase, k->player.actor.world.pos.x, k->player.actor.world.pos.z);
    if (n != NULL) printf("; mask %.0f units from the hole, belt switch %s", sqrt((n->dyna.actor.world.pos.x - n->dyna.actor.home.pos.x) * (n->dyna.actor.world.pos.x - n->dyna.actor.home.pos.x) + (n->dyna.actor.world.pos.z - n->dyna.actor.home.pos.z) * (n->dyna.actor.world.pos.z - n->dyna.actor.home.pos.z)), Flags_GetSwitch(&gPlay, SW) ? "ON" : "off");
    if (k || n) printf("\n");
}

/* ---- load a scene: Play_Init's order (z_play.c:2210-2337), real functions ---- */
static void loadScene(void) {
    PlayState* play = &gPlay; int i, flag = gSaveContext.respawnFlag, ent = gSaveContext.save.entrance;
    memset(play, 0, sizeof(*play)); gArenaPos = 0; memset(sPend, 0, sizeof(sPend));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = ((u32)i << 24) - K0BASE;
    gSegments[0] = 0;
    /* the console reads an actor's code file from the cartridge again after a scene change, which resets its memory; here it is linked in, so reset by hand */
    sSakonHideoutPhase = sExists = D_80BA36B0 = D_80BA36B4 = 0; D_80BA36B8 = 0;
    play->state.gfxCtx = &sGfxCtx; play->state.framerateDivisor = 3; play->state.running = 1; R_UPDATE_RATE = 3; play->cameraPtrs[0] = &play->mainCamera;
    CollisionCheck_InitContext(play, &play->colChkCtx); AnimTaskQueue_Reset(&play->animTaskQueue); Glue_InitActors();
    Play_SpawnScene(play, Entrance_GetSceneIdAbsolute(gSaveContext.save.entrance), Entrance_GetSpawnNum(gSaveContext.save.entrance));
    if (sJump != 0) { gSaveContext.save.time += CLOCK_TIME_F(0, sJump); sJump = 0; }     /* Environment_JumpForwardInTime (z_kankyo.c:3514), called at every scene start (580); that file is not linked in */
    Matrix_Init(&play->state); play->transitionTrigger = TRANS_TRIGGER_OFF; play->transitionMode = TRANS_MODE_OFF; ZeldaArena_Init((void*)SIM_ZHEAP_ADDR, 0x100000);
    { static u8 sHud[4][0x4000]; play->interfaceCtx.parameterSegment = sHud[0]; play->interfaceCtx.doActionSegment = sHud[1]; play->interfaceCtx.iconItemSegment = sHud[2]; }
    Actor_SetMovementScale(3); Actor_InitContext(play, &play->actorCtx, play->linkActorEntry);
    while (!Room_ProcessRoomRequest(play, &play->roomCtx)) {}
    gSaveContext.respawnFlag = 0;                                             /* z_play.c:2337 */
    printf("  >> loaded %s, respawn number %d\n", sceneOf(ent), flag);
}
static void newGame(void) {
    int i; memset(&gSaveContext, 0, sizeof(gSaveContext)); gSim.frame = 0; sNW = 0; sNCart = 0; sCartPos = CART;
    for (i = 0; i < OBJECT_ID_MAX; i++) { gObjectTable[i].vromStart = OBJ + i * 0x10000; gObjectTable[i].vromEnd = OBJ + i * 0x10000 + 0x800; }
    scenes();
    gSaveContext.gameMode = GAMEMODE_NORMAL; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.save.day = 3; gSaveContext.save.time = CLOCK_TIME(19, 5);
    gSaveContext.save.saveInfo.playerData.health = 0x30; gSaveContext.save.saveInfo.playerData.healthCapacity = 0x50; gSaveContext.nextCutsceneIndex = 0xFFEF;
    SET_WEEKEVENTREG(WEEKEVENTREG_KAFEI_ENTRUSTED_LINK);
    memset(gSaveContext.save.saveInfo.equips.buttonItems, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.equips.buttonItems)); memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.save.entrance = ENTRANCE(IKANA_CANYON, 0); loadScene();
}

/* ---- one frame: the game's own Play_UpdateMain. A blow is a made-up 1-heart attack that overlaps Link. ---- */
static int sScene;     /* counts scene loads */
static ColliderCylinder sBlow; static Actor sBlowActor; static int sHurt;
static void step(int sx, int sy, int btn) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state); Actor* a; s32 c;
    in->prev = in->cur; in->cur.button = btn; in->cur.stick_x = sx; in->cur.stick_y = sy; in->press.button = btn & ~in->prev.button; in->rel.button = 0; in->rel.stick_x = sx; in->rel.stick_y = sy;
    if (sHurt) {
        static ColliderCylinderInit ci = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER }, { ELEM_MATERIAL_UNK0, { 0xF7CFFFFF, 0x00, 0x10 }, { 0, 0, 0 }, ATELEM_ON | ATELEM_SFX_NORMAL, ACELEM_NONE, OCELEM_NONE }, { 60, 80, 0, { 0, 0, 0 } } };
        sBlowActor.update = (ActorFunc)1; sBlowActor.world.pos = P->actor.world.pos; sBlowActor.world.pos.z += 20; Collider_InitAndSetCylinder(play, &sBlow, &sBlowActor, &ci);
        sBlow.dim.pos.x = sBlowActor.world.pos.x; sBlow.dim.pos.y = sBlowActor.world.pos.y; sBlow.dim.pos.z = sBlowActor.world.pos.z; CollisionCheck_SetAT(play, &play->colChkCtx, &sBlow.base);
    }
    if (play->transitionTrigger == TRANS_TRIGGER_START && play->transitionMode == TRANS_MODE_OFF) play->transitionType = TRANS_TYPE_FADE_BLACK;      /* only the look of the change */
    Play_UpdateMain(play); play->state.frames++;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a; a = a->next) { a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; a->isDrawn = (a->init == NULL && a->draw != NULL); }
    for (c = 0; c < PLAYER_BODYPART_MAX; c++) { P->bodyPartsPos[c] = P->actor.world.pos; P->bodyPartsPos[c].y += 30.0f; }
    if (play->gameOverCtx.state == GAMEOVER_INACTIVE && play->transitionMode == TRANS_MODE_OFF) gSaveContext.save.time += 3;                       /* the clock, 3 per frame */
    gSim.frame++;
    if (!play->state.running) { sScene++; Actor_CleanupContext(&play->actorCtx, play); loadScene(); }        /* the game's next state is Play_Init again */
}
static void waitF(int n) { while (n--) step(0, 0, 0); }
static void walk(double x, double z, int max) {        /* hold the stick towards a point until Link is there or the scene changes */
    int i, s = sScene;
    for (i = 0; i < max && s == sScene; i++) {
        double dx = x - P->actor.world.pos.x, dz = z - P->actor.world.pos.z, d = sqrt(dx * dx + dz * dz);
        if (d < 12.0) { step(0, 0, 0); return; }
        gSim.camYaw = (s16)(s32)(atan2(dx, dz) * (32768.0 / 3.14159265358979)); step(0, d < 40 ? 25 : 60, 0);
    }
}
static int die(void) {                                 /* stand in the blows until the game has loaded a scene again; 0 if it did not */
    int i, s = sScene, f = gSim.frame, dead = 0; for (i = 0; i < 600 && s == sScene; i++) { sHurt = (gSaveContext.save.saveInfo.playerData.health > 0) && !(P->stateFlags1 & PLAYER_STATE1_DEAD) && !dead; step(0, 0, 0);
        if (!dead && s == sScene && gPlay.gameOverCtx.state != GAMEOVER_INACTIVE) { dead = 1; printf("  frame %4d        health 0, game-over step %d (1 = dying, 20 = revived by a fairy), %d frames after the first blow\n", gSim.frame, gPlay.gameOverCtx.state, gSim.frame - f); f = gSim.frame; } }
    sHurt = 0; if (s != sScene) printf("  frame %4d        next scene, %d frames after health 0\n", gSim.frame, gSim.frame - f);
    return s != sScene;
}
static void enter(void) { walk(0, -1200, 400); waitF(10); show("walked in through the door"); }
static void warp(int ent, int flag, const char* what) { gPlay.nextEntrance = ent; gSaveContext.respawnFlag = flag; gPlay.transitionTrigger = TRANS_TRIGGER_START; { int s = sScene; while (s == sScene) step(0, 0, 0); } waitF(10); show(what); }
static void verdict(void) { printf("  RESULT: Link is in %s, room %d, at (%.0f, %.0f).\n\n", here()->name, gPlay.roomCtx.curRoom.num, P->actor.world.pos.x, P->actor.world.pos.z); }
static void start(const char* t) { printf("%s\n", t); newGame(); waitF(5); show("start, outside"); }
static void first(void) { enter(); Flags_SetSwitch(&gPlay, SW); waitF(150); show("pressed the first switch, waited 150 frames"); die(); waitF(10); show("woke up after the first game over"); }

int main(int argc, char** argv) {
    extern void setbuf(void*, char*); extern void* stdout; const char* m = argc > 1 ? argv[1] : ""; int i;
    setbuf(stdout, NULL); if (mmap((void*)SIM_ZHEAP_ADDR, SIM_ARENA_ADDR + SIM_ARENA_SIZE - SIM_ZHEAP_ADDR, 3, 0x32, -1, 0) != (void*)SIM_ZHEAP_ADDR) Sim_Fatal("could not map 0x80400000");
    if (!strcmp(m, "retry")) { start("TWO GAME OVERS: one in the hideout, one in the canyon"); first(); die(); waitF(10); show("woke up after the second game over"); verdict(); }
    else if (!strcmp(m, "finish")) {
        start("FINISH ON THE SECOND TRY: as above at 01:30, then the belt is won"); first(); gSaveContext.save.time = CLOCK_TIME(1, 30); die(); waitF(10); show("woke up after the second game over");
        Flags_SetSwitch(&gPlay, SW); waitF(90); Flags_SetSwitch(&gPlay, 0x7E); waitF(5); show("last switch pressed (flag set by the harness)");
        waitF(60); show("60 frames later"); printf("  the game's own 'Kafei has the mask' flag: %s; 'mask was lost' flag: %s\n", CHECK_WEEKEVENTREG(WEEKEVENTREG_ESCAPED_SAKONS_HIDEOUT) ? "SET" : "not set", CHECK_WEEKEVENTREG(WEEKEVENTREG_90_02) ? "SET" : "not set"); verdict(); }
    else if (!strcmp(m, "lost")) {
        start("THE MASK IS LOST FIRST, then two game overs, then the belt is won"); enter(); Flags_SetSwitch(&gPlay, SW); waitF(30); D_80BA36B4 = 1;   /* the cutscene that lets the belt run past its first 100 units */
        for (i = 0; i < 4000 && !(gPlay.actorCtx.flags & ACTORCTX_FLAG_5); i++) step(0, 0, 0); waitF(100); show("the mask fell into the hole");
        printf("  'mask was lost' flag: %s\n", CHECK_WEEKEVENTREG(WEEKEVENTREG_90_02) ? "SET" : "not set"); die(); waitF(10); show("woke up after the first game over"); die(); waitF(10); show("woke up after the second game over");
        Flags_SetSwitch(&gPlay, SW); waitF(90); Flags_SetSwitch(&gPlay, 0x7E); waitF(65); show("last switch pressed (flag set by the harness)");
        printf("  the game's own 'Kafei has the mask' flag: %s; 'mask was lost' flag: %s\n", CHECK_WEEKEVENTREG(WEEKEVENTREG_ESCAPED_SAKONS_HIDEOUT) ? "SET" : "not set", CHECK_WEEKEVENTREG(WEEKEVENTREG_90_02) ? "SET" : "not set"); verdict(); }
    else if (!strcmp(m, "otherdoor")) { sDoorKind = 2; start("IF THE HIDEOUT'S DOOR IS THE OTHER KIND OF EXIT (floor effect 2, loads with number -2, z_player.c:6382-6388)"); first(); die(); waitF(10); show("woke up after the second game over"); verdict(); }
    else if (!strcmp(m, "pit")) { start("A fall that ends ON the ground of a pit inside the hideout (z_player.c:6498-6506: the number is overwritten with -5)"); enter(); { int s = sScene; func_80169EFC(&gPlay); gSaveContext.respawnFlag = -5; while (s == sScene) step(0, 0, 0); } waitF(10); show("put outside"); verdict(); }
    else if (!strcmp(m, "bombs")) {            /* same call as the Blast Mask makes, z_player.c:3867 */
        start("HOW MUCH THE BLAST MASK HURTS"); waitF(60); for (i = 0; i < 5; i++) { int h = gSaveContext.save.saveInfo.playerData.health; Actor* b = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_BOM, P->actor.focus.pos.x, P->actor.focus.pos.y, P->actor.focus.pos.z, 0, 0, 0, 0);
            if (b == NULL) Sim_Fatal("no bomb"); ((EnBom*)b)->timer = 0; waitF(100); printf("  one blast costs %d/16 of a heart\n", h - gSaveContext.save.saveInfo.playerData.health); } }
    else if (!strcmp(m, "kept")) { SW = 0x10; start("RETRY, BUT THE FIRST SWITCH IS ONE THE GAME REMEMBERS (number below 0x40)"); first(); die(); waitF(10); show("woke up after the second game over"); waitF(120); show("120 frames later, nothing pressed"); verdict(); }
    else if (!strcmp(m, "loop")) { start("FOUR ROUNDS"); enter(); for (i = 0; i < 4; i++) { die(); waitF(10); show("after the game over inside"); die(); waitF(10); show("after the game over outside"); } verdict(); }
    else if (!strcmp(m, "nevermet")) { start("CONTROL: game over in the canyon without having been in the hideout"); die(); waitF(10); show("woke up"); verdict(); }
    else if (!strcmp(m, "town")) { start("CONTROL: another area between the two game overs"); first(); walk(1000, -600, 400); walk(1000, -1200, 400); waitF(5); show("walked to another area"); walk(0, -1200, 400); waitF(5); show("and back"); die(); waitF(10); show("woke up after the second game over"); verdict(); }
    else if (!strcmp(m, "soar")) { start("CONTROL: Song of Soaring to the canyon's own owl between the two (the song's end result is set by the harness: entrance 4, number 0)"); first(); warp(ENTRANCE(IKANA_CANYON, 4), 0, "landed at the owl"); die(); waitF(10); show("woke up after the second game over"); verdict(); }
    else if (!strcmp(m, "soarout")) { start("CONTROL: leaves the hideout by the Song of Soaring instead of a game over (z_en_test7.c:659)"); enter(); warp(ENTRANCE(IKANA_CANYON, 6), 0, "outside the door"); die(); waitF(10); show("woke up after a game over"); verdict(); }
    else if (!strcmp(m, "void")) { start("A fall into a pit (func_80169EFC) in the canyon between the two"); first(); { int s = sScene; func_80169EFC(&gPlay); while (s == sScene) step(0, 0, 0); } waitF(10); show("back from the pit"); die(); waitF(10); show("woke up after the second game over"); verdict(); }
    else if (!strcmp(m, "voidin")) { start("A fall or time-out (func_80169EFC) INSIDE instead of the first game over"); enter(); { int s = sScene; func_80169EFC(&gPlay); while (s == sScene) step(0, 0, 0); } waitF(10); show("put outside"); die(); waitF(10); show("woke up after ONE game over"); verdict(); }
    else if (!strcmp(m, "fairy")) { start("CONTROL: a bottled fairy at the second death"); first(); gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_FAIRY; i = die(); show(i ? "scene changed" : "no scene change"); printf("  fairy still in the bottle: %s\n", gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] == ITEM_FAIRY ? "yes" : "no"); verdict(); }
    else printf("usage: retry MODE (see run.sh)\n");
    return 0;
}
