/* Lead c152-0, "lift a bush while its room unloads". Link, the bushes, the loading planes, the room change, the actor lists and
 * the actor heap are the game's own code (see build.sh). MADE UP HERE: the scene (flat floor, two rooms joined by a plane, one pack
 * of bushes), the cartridge that hands over the files, the camera, where Link's hands are. Started as a copy of
 * ../harness-room-loads-twice/harness/twice.c (scene builder, cartridge, frame loop). */
#include "global.h"
#include "sim.h"
#include "z_en_item00.h"
#include "command_macros_base.h"
#include "overlays/actors/ovl_Obj_Grass/z_obj_grass.h"
#include "overlays/actors/ovl_Obj_Grass_Carry/z_obj_grass_carry.h"
#include "overlays/actors/ovl_Obj_Grass_Unit/z_obj_grass_unit.h"
extern void Player_Action_37(Player*, PlayState*); extern void Player_Action_WaitForPutAway(Player*, PlayState*); extern Vec3f* sPlayerCurBodyPartPos;
#include "overlays/actors/ovl_En_Holl/z_en_holl.h"
#include "overlays/actors/ovl_En_Elforg/z_en_elforg.h"
#include "overlays/actors/ovl_Door_Ana/z_door_ana.h"
#include "overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
#include "overlays/actors/ovl_En_Box/z_en_box.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int atoi(const char*);
extern void* memset(void*, int, unsigned int); extern void* memcpy(void*, const void*, unsigned int);
extern void* mmap(void*, unsigned int, int, int, int, long); extern void exit(int);
extern double sqrt(double); extern double floor(double); extern double atan2(double, double);
extern void func_808354A4(PlayState* play, s32 exitIndex, s32 arg2);
extern void Play_SpawnScene(PlayState* this, s32 sceneId, s32 spawn);

Sim gSim; static PlayState gPlay; static GraphicsContext sGfxCtx; static int sVerbose = 1;
#define P ((Player*)gPlay.actorCtx.actorLists[ACTORCAT_PLAYER].first)
#define SCENE SCENE_MITURIN     /* any dungeon scene id, so that keys and stray fairies are counted by the real code */
void Sim_Fatal(const char* m) { printf("FATAL %s\n", m); exit(3); }

/* ---- text box and cutscene stand-ins ---- */
static int sMsg, sBoxes; static u32 sBoxId[64];
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) { sMsg = 8; if (sBoxes < 64) sBoxId[sBoxes] = id; sBoxes++; }
u8 Message_GetState(MessageContext* m) { return sMsg == 0 ? TEXT_STATE_NONE : sMsg == 1 ? TEXT_STATE_CLOSING : TEXT_STATE_FADING; }
s16 CutsceneManager_IsNext(s16 id) { return true; }
s32 Camera_CheckValidMode(Camera* c, s16 m) { return 0; }
s16 CutsceneManager_GetAdditionalCsId(s16 id) { return CS_ID_NONE; }

/* ---- cartridge: synthetic files at made-up addresses, delivered gLat frames after the request ---- */
#define CART 0x70000000u
#define OBJ 0x60000000u
typedef struct { u32 vrom, size; const void* data; } CartFile;
static CartFile sCart[16]; static int sNCart; static u32 sCartPos = CART; static int gLat = 2;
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
SceneTableEntry gSceneTable[SCENE_MAX];

/* ---- the made-up scene ---- */
#define MAXV 96
#define MAXP 96
static struct { Vec3s v[MAXV]; CollisionPoly p[MAXP]; SurfaceType s[2]; CollisionHeader h; int nv, np; } M;
static int vtx(int x, int y, int z) { int i; for (i = 0; i < M.nv; i++) if (M.v[i].x == x && M.v[i].y == y && M.v[i].z == z) return i; if (M.nv >= MAXV) Sim_Fatal("vtx"); M.v[M.nv].x = x; M.v[M.nv].y = y; M.v[M.nv].z = z; return M.nv++; }
static void tri(int a, int b, int c) {
    CollisionPoly* p = &M.p[M.np++]; double ux = M.v[b].x - M.v[a].x, uy = M.v[b].y - M.v[a].y, uz = M.v[b].z - M.v[a].z, vx = M.v[c].x - M.v[a].x, vy = M.v[c].y - M.v[a].y, vz = M.v[c].z - M.v[a].z;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = sqrt(nx * nx + ny * ny + nz * nz);
    if (M.np > MAXP) Sim_Fatal("poly");
    nx /= l; ny /= l; nz /= l; p->type = 0; p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx * 32767); p->normal.y = (s16)(ny * 32767); p->normal.z = (s16)(nz * 32767);
    p->dist = (s16)floor(-(nx * M.v[a].x + ny * M.v[a].y + nz * M.v[a].z) + 0.5);
}
static void quad(int x0, int y0, int z0, int x1, int y1, int z1, int x2, int y2, int z2, int x3, int y3, int z3) {
    int a = vtx(x0, y0, z0), b = vtx(x1, y1, z1), c = vtx(x2, y2, z2), d = vtx(x3, y3, z3); tri(a, b, c); tri(a, c, d);
}
static void floorQ(int x0, int x1, int z0, int z1, int y) { quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0); }
static void wallZ(int x0, int x1, int z, int h, int facing) { if (facing > 0) quad(x0, 0, z, x1, 0, z, x1, h, z, x0, h, z); else quad(x1, 0, z, x0, 0, z, x0, h, z, x1, h, z); }
/* wall along z = w with a doorway of +-60 at every x in door[] */
static void wallWithDoors(int w, const int* door, int n) {
    int i, x = -2000; for (i = 0; i <= n; i++) { int e = (i < n) ? door[i] - 60 : 2000; wallZ(x, e, w + 10, 400, 1); wallZ(x, e, w - 10, 400, -1); if (i < n) x = door[i] + 60; }
}
#define S2(f) (0x02000000u + (u32)&(((SceneFile*)0)->f))
#define S3(f) (0x03000000u + (u32)&(((RoomFile*)0)->f))
typedef struct { SceneCmd cmd[8]; EntranceEntry ent[2]; ActorEntry spawn[1]; RomFile rooms[4]; TransitionActorEntry trans[8]; u16 exits[2]; } SceneFile;
typedef struct { SceneCmd cmd[8]; RoomShapeNormal shape; s16 obj[8]; ActorEntry act[60]; } RoomFile;
static SceneFile sScene; static RoomFile sRoom[4]; static int sNRoom, sNAct[4], sNObj[4], sNTrans, sSize[4];
static u8 sPadRoom[4][0x40000];
static ActorEntry mk(int id, int params, int x, int y, int z) {
    ActorEntry e; memset(&e, 0, sizeof(e)); e.id = id; e.params = params; e.pos.x = x; e.pos.y = y; e.pos.z = z; e.rot.x = 7; e.rot.z = 0x7F; e.rot.y = 0x7F; return e;
}
static void act(int r, int id, int params, int x, int y, int z) { sRoom[r].act[sNAct[r]++] = mk(id, params, x, y, z); }
static void obj(int r, int id) { sRoom[r].obj[sNObj[r]++] = id; }
/* params for a hall: type << 7, plus 7 = "every day" (row 7 of D_801AED48, read by type 0 only) */
static int hall(int type, int behind, int before, int x, int y, int z) {
    TransitionActorEntry* t = &sScene.trans[sNTrans]; t->sides[0].room = behind; t->sides[1].room = before; t->id = ACTOR_EN_HOLL; t->pos.x = x; t->pos.y = y; t->pos.z = z;
    t->rotY = 0x7F; t->params = (type << 7) | 7; return sNTrans++;
}
static void sceneClear(int nrooms) { memset(&M, 0, sizeof(M)); memset(&sScene, 0, sizeof(sScene)); memset(sRoom, 0, sizeof(sRoom)); memset(sNAct, 0, sizeof(sNAct)); memset(sNObj, 0, sizeof(sNObj)); sNTrans = 0; sNRoom = nrooms; sNCart = 0; sCartPos = CART; { int i; for (i = 0; i < 4; i++) sSize[i] = 0x8000; } }
static void sceneFinish(int x, int z, int deg) {
    int i; u32 v; Vec3s lo = { 32000, 32000, 32000 }, hi = { -32000, -32000, -32000 }; SceneCmd* c = sScene.cmd;
    for (i = 0; i < M.nv; i++) { lo.x = MIN(lo.x, M.v[i].x); lo.y = MIN(lo.y, M.v[i].y); lo.z = MIN(lo.z, M.v[i].z); hi.x = MAX(hi.x, M.v[i].x); hi.y = MAX(hi.y, M.v[i].y); hi.z = MAX(hi.z, M.v[i].z); }
    M.h.minBounds = lo; M.h.maxBounds = hi; M.h.numVertices = M.nv; M.h.vtxList = M.v; M.h.numPolygons = M.np; M.h.polyList = M.p; M.h.surfaceTypeList = M.s;
    for (i = 0; i < sNRoom; i++) {
        RoomFile* r = &sRoom[i]; SceneCmd rc[] = { SCENE_CMD_ROOM_BEHAVIOR(0, 0, 0, 0, 0, 0), SCENE_CMD_ROOM_SHAPE(S3(shape)), SCENE_CMD_OBJECT_LIST(sNObj[i], S3(obj)), SCENE_CMD_ACTOR_LIST(sNAct[i], S3(act)), SCENE_CMD_END() };
        if (sNAct[i] == 0) { SceneCmd e = SCENE_CMD_END(); rc[3] = e; }
        memcpy(r->cmd, rc, sizeof(rc)); r->shape.entries = (void*)0x03000000; { u32 k; for (k = 0; k < sizeof(sPadRoom[i]); k++) sPadRoom[i][k] = (u8)(k * 7 + i * 13 + 1); } memcpy(sPadRoom[i], r, sizeof(*r));
        v = cartAdd(sPadRoom[i], sSize[i]); sScene.rooms[i].vromStart = v; sScene.rooms[i].vromEnd = v + sSize[i];
    }
    { SceneCmd sc[] = { SCENE_CMD_ROOM_LIST(sNRoom, S2(rooms)), SCENE_CMD_TRANSITION_ACTOR_LIST(sNTrans, S2(trans)), SCENE_CMD_COL_HEADER(&M.h), SCENE_CMD_ENTRANCE_LIST(S2(ent)),
                        SCENE_CMD_SPECIAL_FILES(NAVI_QUEST_HINTS_NONE, GAMEPLAY_FIELD_KEEP), SCENE_CMD_SPAWN_LIST(1, S2(spawn)), SCENE_CMD_EXIT_LIST(S2(exits)), SCENE_CMD_END() };
      memcpy(c, sc, sizeof(sc)); }
    sScene.spawn[0] = mk(ACTOR_PLAYER, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D), x, 0, z); sScene.spawn[0].rot.y = (deg << 7) | 0x7F; sScene.exits[0] = 0xFFFF;
    v = cartAdd(&sScene, sizeof(sScene)); gSceneTable[SCENE].segment.vromStart = v; gSceneTable[SCENE].segment.vromEnd = v + sizeof(sScene);
}

/* ---- looking ---- */
static int count(int id, int room) { s32 c, k = 0; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) k += (a->id == id && a->update != NULL && (room < -1 || a->room == room)); return k; }
static int item(int kind) { s32 c, k = 0; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) k += (a->id == ACTOR_EN_ITEM00 && a->update != NULL && (a->params & 0xFF) == kind); return k; }
static void show(const char* what) {
    if (!sVerbose) return;
    printf("  frame %4d  %-46s Link (%5.0f,%4.0f,%5.0f)  current room %2d, other room %2d%s | heart %d key %d fairy %d chest %d | front room: grotto %d, locked door %d | actors %d\n", gSim.frame, what, P->actor.world.pos.x, P->actor.world.pos.y, P->actor.world.pos.z,
           gPlay.roomCtx.curRoom.num, gPlay.roomCtx.prevRoom.num, gPlay.roomCtx.status ? " (loading)" : "", item(ITEM00_HEART_PIECE), item(ITEM00_SMALL_KEY), count(ACTOR_EN_ELFORG, -2), count(ACTOR_EN_BOX, -2), count(ACTOR_DOOR_ANA, -2), count(ACTOR_EN_DOOR, -2), gPlay.actorCtx.totalLoadedActors);
}
static void counters(const char* what) {
    printf("  %-46s heart pieces %d, max health %d, small keys %d, stray fairies %d, text boxes %d\n", what, GET_QUEST_HEART_PIECE_COUNT, gSaveContext.save.saveInfo.playerData.healthCapacity / 16,
           DUNGEON_KEY_COUNT(gSaveContext.mapIndex), gSaveContext.save.saveInfo.inventory.strayFairies[gSaveContext.dungeonSceneSharedIndex], sBoxes);
}

/* ---- load a scene: Play_Init's order (z_play.c:2150-2337), real functions ---- */
static u32 sHeapSize = 0x100000;
static void loadScene(void) {
    PlayState* play = &gPlay; int i;
    memset(play, 0, sizeof(*play)); gArenaPos = 0; memset(sPend, 0, sizeof(sPend));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = ((u32)i << 24) - K0BASE;   /* native pointers (0x0C......) resolve to themselves */
    gSegments[0] = 0;
    play->state.gfxCtx = &sGfxCtx; play->state.framerateDivisor = 3; R_UPDATE_RATE = 3; play->cameraPtrs[0] = &play->mainCamera;
    CollisionCheck_InitContext(play, &play->colChkCtx); AnimTaskQueue_Reset(&play->animTaskQueue);
    Glue_InitActors();
    Play_SpawnScene(play, SCENE, 0);
    gSaveContext.mapIndex = 0; gSaveContext.dungeonSceneSharedIndex = 0;
    Matrix_Init(&play->state);
    play->transitionTrigger = TRANS_TRIGGER_OFF; play->transitionMode = TRANS_MODE_OFF;
    ZeldaArena_Init((void*)SIM_ZHEAP_ADDR, sHeapSize);
    { static u8 sHud[4][0x4000]; play->interfaceCtx.parameterSegment = sHud[0]; play->interfaceCtx.doActionSegment = sHud[1]; play->interfaceCtx.iconItemSegment = sHud[2]; }
    Actor_SetMovementScale(3);
    Actor_InitContext(play, &play->actorCtx, play->linkActorEntry);
    while (!Room_ProcessRoomRequest(play, &play->roomCtx)) {}
    gSaveContext.respawnFlag = 0; sMsg = 0;
}
static void newGame(void) {
    int i; memset(&gSaveContext, 0, sizeof(gSaveContext)); gSim.frame = 0; sBoxes = 0; memset(sBoxId, 0, sizeof(sBoxId));
    for (i = 0; i < OBJECT_ID_MAX; i++) { gObjectTable[i].vromStart = OBJ + i * 0x10000; gObjectTable[i].vromEnd = OBJ + i * 0x10000 + 0x800; }
    gSaveContext.gameMode = GAMEMODE_NORMAL; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.save.day = 1; gSaveContext.save.time = CLOCK_TIME(12, 0);
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    gSaveContext.save.entrance = ENTRANCE(WOODFALL_TEMPLE, 0);
    memset(gSaveContext.save.saveInfo.equips.buttonItems, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.equips.buttonItems));
    loadScene();
}

/* ---- one frame: Play_UpdateMain's order (z_play.c:979-1027), real functions ---- */
static void step(int sx, int sy, int btn) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state); Actor* a; s32 c;
    in->prev = in->cur; in->cur.button = btn; in->cur.stick_x = sx; in->cur.stick_y = sy; in->press.button = btn & ~in->prev.button; in->rel.button = 0; in->rel.stick_x = sx; in->rel.stick_y = sy;
    Actor_SetMovementScale(3); AnimTaskQueue_Reset(&play->animTaskQueue);
    Object_UpdateEntries(&play->objectCtx); play->gameplayFrames++; play->state.frames++;
    Room_ProcessRoomRequest(play, &play->roomCtx);
    CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx); CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
    Actor_UpdateAll(play, &play->actorCtx);
    if (sMsg) sMsg--;
    AnimTaskQueue_Update(play, &play->animTaskQueue);
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a; a = a->next) { a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; a->isDrawn = (a->init == NULL && a->draw != NULL); } /* everything on screen */
    for (c = 0; c < PLAYER_BODYPART_MAX; c++) { P->bodyPartsPos[c] = P->actor.world.pos; P->bodyPartsPos[c].y += 30.0f; }   /* set by the player's draw code in the game */
    { Vec3f h = P->actor.world.pos; Gfx *d1 = NULL, *d2 = NULL; Vec3s r0 = { 0, 0, 0 };    /* where the hand is: stand-in (40 up, 12 ahead). What is written: real code */
      h.y += 40; h.x += 12 * Math_SinS(P->actor.shape.rot.y); h.z += 12 * Math_CosS(P->actor.shape.rot.y); sPlayerCurBodyPartPos = &h;
      Matrix_SetTranslateRotateYXZ(h.x, h.y, h.z, &P->actor.shape.rot); Player_PostLimbDrawGameplay(play, PLAYER_LIMB_LEFT_HAND, &d1, &d2, &r0, &P->actor);
      sPlayerCurBodyPartPos = &P->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND]; *sPlayerCurBodyPartPos = h; Player_PostLimbDrawGameplay(play, PLAYER_LIMB_RIGHT_HAND, &d1, &d2, &r0, &P->actor); }
    gSim.frame++;
}
static void waitF(int n) { while (n--) step(0, 0, 0); }
/* hold the stick towards a point until Link is there */
static int walk(double x, double z, int max) {
    int i;
    for (i = 0; i < max; i++) {
        double dx = x - P->actor.world.pos.x, dz = z - P->actor.world.pos.z, d = sqrt(dx * dx + dz * dz);
        if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) return 2;
        if (d < 12.0) { step(0, 0, 0); return 1; }
        gSim.camYaw = (s16)(s32)(atan2(dx, dz) * (32768.0 / 3.14159265358979));
        step(0, d < 40 ? 25 : 60, 0);
    }
    return 0;

}
/* ================================================ the bush runs ================================================ */
/* Room 0 (z > 0) owns the pack of bushes, room 1 (z < 0) lies behind the plane at z = 0. The pack is the game's circle pattern (one bush
 * in the middle, eight at 80 units); its centre stands 80 - b in front of the plane, so its outermost bush is b units PAST the plane. */
typedef struct { int b, lat, type, z0, k, hold, bow, rHold, belt, room, dx, fwd, ret, drawn, cut; } T;   /* see base() */
typedef struct { char c; int press, latch, req, fin, grab, bz; Actor* carry; } R;
static Actor* find(int id) { s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id) return a; return NULL; }
static int listed(void* p) { s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a == p) return 1; return 0; }
static void (*sExtra)(void);
static void place(const T* t) {
    sceneClear(2); floorQ(-2000, 2000, -2000, 2000, 0); 
    hall(t->type, 1, 0, 0, 0, 0); act(t->room, ACTOR_OBJ_GRASS_UNIT, 0, t->dx, 0, 80 - t->b); if (sExtra) sExtra(); if (t->belt) { int i; for (i = 0; i < M.np; i++) M.p[i].flags_vIB |= COLPOLY_IS_FLOOR_CONVEYOR << 13; }
    gLat = t->lat; sceneFinish(0, t->z0, t->fwd ? 180 : 0); newGame();
    if (t->bow) { gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW; Inventory_ChangeUpgrade(UPG_QUIVER, 1); gSaveContext.save.saveInfo.inventory.ammo[SLOT_BOW] = 30;
        BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_BOW; C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_BOW; }
    if (t->bow || t->rHold) SET_EQUIP_VALUE(EQUIP_TYPE_SHIELD, EQUIP_VALUE_SHIELD_HERO), Player_SetEquipmentData(&gPlay, P);
    gSaveContext.hudVisibility = HUD_VISIBILITY_ALL; gSim.camYaw = t->fwd ? 0x8000 : 0;
    { int i; for (i = 0; i < 200 && (P->stateFlags1 & PLAYER_STATE1_20000000); i++) step(0, 0, 0); } waitF(12); if (t->bow) { step(0, 0, BTN_CLEFT); waitF(25); }
    if (t->cut) { ObjGrass* g = (ObjGrass*)find(ACTOR_OBJ_GRASS); int i; for (i = 0; i < 12; i++) { ObjGrassElement* e = &g->grassGroups[0].elements[i]; if (ABS(e->pos.x) > 5 || ABS(e->pos.z + t->b) > 5) e->flags |= OBJ_GRASS_ELEM_REMOVED; } waitF(2); }
    if (t->belt) M.s[0].data[1] = SURFACETYPE1(0, 0, 0, 0, 0, t->belt, 32, 0);   /* the floor starts to move, towards -z, once Link is ready */
}
static R trial(const T* t, int talk) {
    R r; int f, busy = 0; memset(&r, 0, sizeof(r)); r.c = '.'; r.press = r.latch = r.req = r.fin = r.grab = -1; place(t); r.carry = NULL; r.bz = -t->b;
    for (f = 0; f < 90; f++) {
        int back = f < t->k && !(t->ret && r.req >= 0), btn = t->fwd ? 0 : BTN_Z; Actor* in;
        if (f == t->k) btn |= BTN_A; if (t->rHold && f >= t->k && f < t->k + t->rHold) btn |= BTN_R;
        step(0, t->belt ? 0 : back ? (t->fwd ? t->hold : -t->hold) : (t->ret && f < t->k) ? t->hold : 0, btn); if (t->drawn && find(ACTOR_OBJ_GRASS_CARRY)) { Actor* a; for (a = gPlay.actorCtx.actorLists[ACTORCAT_PROP].first; a; a = a->next) a->isDrawn = true; } in = P->interactRangeActor;
        if (f == t->k) r.press = f;
        if (r.latch < 0 && (P->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR)) { r.latch = f; r.carry = in; }
        if (r.req < 0 && (gPlay.roomCtx.status || gPlay.roomCtx.curRoom.num != 0)) r.req = f;
        if (r.fin < 0 && r.req >= 0 && gPlay.roomCtx.prevRoom.num < 0 && gPlay.roomCtx.status == 0) r.fin = f;
        if (r.grab < 0 && P->heldActor) { r.grab = f; r.c = listed(P->heldActor) ? 'c' : 'X'; }
        if (talk) printf("    %3d  z %6.1f  bush %5.1f away  room %d/%d%s  %s%s%s%s\n", f, P->actor.world.pos.z, (double)ABS(P->actor.world.pos.z - r.bz), gPlay.roomCtx.curRoom.num, gPlay.roomCtx.prevRoom.num, gPlay.roomCtx.status ? " loading" : "        ",
            f == t->k ? "A pressed " : "", r.latch == f ? "Link starts to lift " : "", r.fin == f ? "OLD ROOM UNLOADED " : "", r.grab == f ? (r.c == 'X' ? "HANDS CLOSE ON DELETED BUSH" : "hands close on a real bush") : "");
        if (talk > 1) { Player* q = P; ObjGrass* g = (ObjGrass*)find(ACTOR_OBJ_GRASS); printf("         action %p flags1 %08X flags2 %08X flags3 %08X cs %d speed %.1f yaw %d draw-held %p interact %p | packs %d, liftable %p\n", q->actionFunc, q->stateFlags1, q->stateFlags2, q->stateFlags3, q->csAction, q->speedXZ, q->actor.shape.rot.y, q->heldActor, q->interactRangeActor, g ? g->activeGrassGroups : -1, g ? g->carryGrassElem : 0); }
        if (r.grab >= 0 && f > r.grab) break; if (r.latch < 0 && f > t->k + 3) break;
    }
    return r;
}
static T base(void) { T t; memset(&t, 0, sizeof(t)); t.b = 20; t.lat = 2; t.type = EN_HOLL_TYPE_TRANSPARENT; t.z0 = -44; t.hold = 60; return t; }
/* b: bush this far past the plane; lat: frames the room file takes; type: kind of plane; z0: where Link starts; k: frame of the A press; hold: stick;
 * bow: bow drawn first; rHold: R held this many frames from the A press; belt: floor moves (1 to 3); room: owner of the pack; cut: the pack's other bushes were cut beforehand; ret: step forward again once the
 * load has begun; drawn: CONTROL, the stand-in bush is marked as drawn */
static int sTalk = 1;
static void one(const char* s, T t) { R r = trial(&t, sTalk); (void)r; printf("  RESULT %s: %s\n\n", s, r.c == 'X' ? "Link holds a DELETED bush" : r.c == 'c' ? "Link holds a normal bush" : "no lift"); }

static int gK = 30;
static int row(T t, int show) { int n = 0; R r; for (t.k = 0; t.k < gK; t.k++) { r = trial(&t, 0); n += r.c == 'X'; if (show) printf("%c", r.c); } return n; }
static void sweepLoad(void) {
    int l, z; T t = base(); printf("LOAD TIME. Bush 20 past the plane, Link starts 44 past it, holds Z and the stick back. One letter per frame of the A press (0, 1, 2 ...):\n  X deleted bush in hand, c normal bush in hand, . no lift\n"); gK = 16;
    for (l = 1; l <= 10; l++) { int tot = 0, best = 0, n = 0, lo = 99; t.lat = l; t.z0 = -44; printf("  load %2d frames: ", l); row(t, 1);
        for (z = -49; z <= -36; z++) { int w; t.z0 = z; w = row(t, 0); tot += w; n++; if (w > best) best = w; if (w < lo) lo = w; } printf("   working frames, starts 36 to 49 past: %d to %d, mean %.1f\n", lo, best, (double)tot / n); }
}
static void sweepBush(void) {
    int b, l, z; T t = base(); gK = 16; printf("WHERE THE BUSH MUST BE. Working press frames, summed over 14 starts (Link 36 to 49 past the plane), stick back only:\n  bush past plane  load 1  load 2  load 3  load 5\n");
    for (b = -10; b <= 30; b += 5) { printf("  %8d      ", b); for (l = 1; l <= 5; l += (l == 3) ? 2 : 1) { int n = 0; for (z = -49; z <= -36; z++) { t.b = b; t.lat = l; t.z0 = z; n += row(t, 0); } printf("%8d", n); } printf("\n"); }
}
static void sweepReturn(void) {
    int b, l; T t = base(); t.ret = 1; t.z0 = -47; gK = 26; printf("STEP BACK OVER THE LINE, THEN FORWARD AGAIN (forward from the frame after the load begins; faster than a person). Working press frames:\n  bush past plane  load 2   3   4   5   6   8  10  12\n"); 
    for (b = 10; b >= -50; b -= 10) { static const int L[8] = { 2, 3, 4, 5, 6, 8, 10, 12 }; printf("  %8d      ", b); for (l = 0; l < 8; l++) { t.b = b; t.lat = L[l]; printf("%4d", row(t, 0)); } printf("\n"); }
}

static void sweepForward(void) {
    int b, l, z; T t = base(); t.fwd = 1; t.cut = 1; gK = 34; printf("RUN FORWARD OVER THE PLANE, BUSH BEYOND IT, no Z, the pack's other bushes cut before. Working press frames, summed over 14 starts (Link 60 to 73 before the plane):\n  bush past plane  load 1  load 2  load 3  load 5\n");
    for (b = 40; b <= 130; b += 10) { printf("  %8d      ", b); for (l = 1; l <= 5; l += (l == 3) ? 2 : 1) { int n = 0; for (z = 60; z <= 73; z++) { t.b = b; t.lat = l; t.z0 = z; n += row(t, 0); } printf("%8d", n); } printf("\n"); }
    t.b = 80; t.lat = 2; t.z0 = 60; printf("  one start, bush 80 past, load 2, A on frame 0 to 33: "); row(t, 1); printf("\n");
}
static void sweepBow(void) {
    int l, h; T t = base(); t.bow = 1; gK = 20; printf("BOW IN HAND, then the same step back and A, R held for n frames from the A press. Letters as above:\n");
    for (l = 2; l <= 12; l += 5) for (h = 0; h <= 20; h += 10) { t.lat = l; t.rHold = h; printf("  load %2d, R held %2d frames: ", l, h); row(t, 1); printf("\n"); }
}
static void sweepBelt(void) {
    int v, h; T t = base(); gK = 40; printf("MOVING FLOOR carrying Link over the line, he stands still facing the bush (starts 44 past the plane, load 2):\n");
    for (v = 1; v <= 3; v++) for (h = 0; h <= 60; h += 60) { t.belt = v; t.bow = h > 0; t.rHold = h; printf("  floor speed %d, %s ", v, h ? "bow + R held:" : "empty hands: "); row(t, 1); printf("\n"); }
    printf("The same floor, bush on the NEAR side (30 before the plane), Link starts 5 past the plane, bow in hand, Z and R held 60 frames:\n"); t.b = -30; t.z0 = -5; t.bow = 1; t.rHold = 60;
    for (v = 1; v <= 3; v++) { t.belt = v; printf("  floor speed %d: ", v); row(t, 1); printf("\n"); }
}
static void sweepVisible(void) {
    int b, z; T t = base(); t.fwd = 1; t.cut = 1; t.type = EN_HOLL_TYPE_DEFAULT; gK = 62; printf("BLACK OPENING (visible plane), run forward from 160 to 173 in front, old room goes at 150 past. Working press frames summed over 14 starts:\n");
    for (b = 140; b <= 220; b += 10) { int n = 0; t.b = b; for (z = 160; z <= 173; z++) { t.z0 = z; n += row(t, 0); } printf("  bush %3d past: %d\n", b, n); }
}
/* sunrise: what z_en_test4.c does at 6:00 and 18:00 is flip play->numSetupActors; the next Actor_UpdateAll then removes what does not belong to the new half day */
static void sunrise(void) {
    int f, bits = 0, k, ctl; T t = base(); printf("SUNSET. The bush is lifted at 18:00 sharp, no plane near. One run per frame of the A press (0 to 5 before the change):\n");
  for (ctl = 0; ctl < 2; ctl++) { printf(ctl ? "  CHECK of the test itself, stand-in marked by hand as day-only: " : "  as in the game: ");
    for (k = 0; k < 6; k++) { t.z0 = -40; place(&t); if (ctl) { Actor* a; for (a = gPlay.actorCtx.actorLists[ACTORCAT_PROP].first; a; a = a->next) if (a->id == ACTOR_OBJ_GRASS_CARRY) a->halfDaysBits = HALFDAYBIT_DAWNS; }
        for (f = 0; f < 12; f++) { if (f == 6) { gSaveContext.save.time = CLOCK_TIME(18, 1); gPlay.numSetupActors = ABS_ALT(gPlay.numSetupActors); } step(0, 0, BTN_Z | (f == 6 - k ? BTN_A : 0)); }
        bits = find(ACTOR_OBJ_GRASS_CARRY) ? find(ACTOR_OBJ_GRASS_CARRY)->halfDaysBits : -1; printf("%c", P->heldActor == NULL ? '.' : listed(P->heldActor) ? 'c' : 'X'); }
    printf("   half days the stand-in belongs to: 0x%X (all of them: 0x%X), half day now 0x%X\n", bits, HALFDAYBIT_ALL, gPlay.actorCtx.halfDaysBit); }
}

/* ---- what happens to the memory afterwards. Room lists: Ikana Graveyard, night 1, from ../../machine/heap/data/scenes (community list, actors without
 * code here are blocks of the right size that do nothing). OUR ASSUMPTION: the pack sits at the end of its room's list; positions are made up. */
static const s16 kRoomKeeta[] = {
#include "list1.inc"
}, kRoomDampe[] = {
#include "list0.inc"
};
static int gPackFirst;
static void lists(void) { if (gPackFirst) sNAct[0] = 0; int i; for (i = 0; i < ARRAY_COUNT(kRoomKeeta); i++) act(0, kRoomKeeta[i], 0, 800, 0, 800); for (i = 0; i < ARRAY_COUNT(kRoomDampe); i++) act(1, kRoomDampe[i], 0, 800, 0, -800); if (gPackFirst) act(0, ACTOR_OBJ_GRASS_UNIT, 0, 0, 0, 60); }
static u8 sSnap[0x1A0]; static u8* sStale;
static void snap(void) { memcpy(sSnap, sStale, 0x1A0); }
static void diff(const char* what) { int i; printf("  %-34s bytes changed in the old bush block:", what); for (i = 0; i < 0x1A0; i++) if (sStale[i] != sSnap[i] && (i == 0 || sStale[i - 1] == sSnap[i - 1])) { int j = i; while (j < 0x1A0 && sStale[j] != sSnap[j]) j++; printf(" %X-%X", i, j - 1); } printf("\n"); snap(); }
typedef struct ANode { s16 magic, isFree; u32 size; struct ANode *next, *prev; } ANode;   /* the heap's block header (0x10 bytes on the console) */
static void where(const char* what) {
    ANode* n = (ANode*)SIM_ZHEAP_ADDR; u32 a = (u32)sStale; int guard = 0; s32 c; Actor* x;
    for (; n && guard < 5000; n = n->next, guard++) if (a >= (u32)n && a < (u32)n + 0x10 + n->size) break;
    printf("  %-34s old bush at 0x%08X now lies ", what, a); if (!n) { printf("nowhere\n"); return; }
    if (n->isFree) { printf("in a free block of 0x%X bytes, 0x%X from its start\n", n->size, a - (u32)n - 0x10); return; }
    for (c = 0; c < ACTORCAT_MAX; c++) for (x = gPlay.actorCtx.actorLists[c].first; x; x = x->next) if ((u32)x == (u32)n + 0x10) { printf("in actor %03X %s, at its byte %+d (0x%X)\n", x->id, Glue_ActorName(x->id), (int)(a - (u32)x), a - (u32)x); return; }
    for (c = 0; c < ACTOR_ID_MAX; c++) if ((u32)gActorOverlayTable[c].loadedRamAddr == (u32)n + 0x10) { printf("in the program code of actor %03X %s, 0x%X bytes into its 0x%X\n", c, Glue_ActorName(c), a - (u32)n - 0x10, n->size); return; }
    printf("in a used block of 0x%X bytes, 0x%X from its start\n", n->size, a - (u32)n - 0x10);
}
static void after(int thrown) {
    T t = base(); R r; int i; sExtra = lists; t.k = 5; sSize[0] = 0; r = trial(&t, 0); sStale = (u8*)r.carry;
    printf("AFTERWARDS (%s; pack %s in its room's list)\n  lift: %s, held pointer 0x%08X\n", thrown ? "throw it" : "walk back into the bush's room with it", gPackFirst ? "last" : "first", r.c == 'X' ? "deleted bush" : "FAILED", (u32)r.carry); if (r.c != 'X') return;
    where("hands just closed:"); printf("  the game still sees an actor there: id %03X, update %s zero, draw %s zero\n", r.carry->id, r.carry->update ? "not" : "IS", r.carry->draw ? "not" : "IS");
    snap(); for (i = 0; i < 40; i++) step(i < 25 ? 40 : 0, 0, 0); diff("40 frames of carrying, turning:"); printf("  still held: %s\n", P->heldActor == r.carry ? "yes" : "no");
    if (thrown) { step(0, 0, BTN_A); for (i = 0; i < 20; i++) step(0, 0, 0); diff("throwing it (A):"); printf("  hands empty: %s, room still lists %d actors\n", P->heldActor == NULL ? "yes" : "no", gPlay.actorCtx.totalLoadedActors); where("after the throw:"); return; }
    { Actor* d = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_ITEM00, 500, 0, -500, 0, 0, 0, ITEM00_RUPEE_GREEN); printf("  a dropped rupee is put at 0x%08X\n", (u32)d); where("after a rupee has dropped:"); for (i = 0; i < 3; i++) step(0, 0, 0); printf("  still held: %s\n", P->heldActor == r.carry ? "yes" : "no"); }
    for (i = 0; i < 200 && gPlay.roomCtx.curRoom.num != 0; i++) walk(0, 400, 1); for (i = 0; i < 4; i++) { step(0, 0, 0); }
    printf("  walked back: room %d, Link at z %.0f\n", gPlay.roomCtx.curRoom.num, P->actor.world.pos.z); where("bush room loaded again:"); printf("  still held: %s\n", P->heldActor == r.carry ? "yes" : "no");
}
int main(int argc, char** argv) {
    extern void setbuf(void*, char*); extern void* stdout; const char* m = argc > 1 ? argv[1] : ""; T t = base();
    setbuf(stdout, NULL);
    if (mmap((void*)SIM_ZHEAP_ADDR, SIM_ARENA_ADDR + SIM_ARENA_SIZE - SIM_ZHEAP_ADDR, 3, 0x32, -1, 0) != (void*)SIM_ZHEAP_ADDR) Sim_Fatal("could not map 0x80400000");
    if (!strcmp(m, "one")) { t.k = argc > 2 ? atoi(argv[2]) : 3; if (argc > 3) t.lat = atoi(argv[3]); if (argc > 4) t.z0 = atoi(argv[4]); if (argc > 5) t.b = atoi(argv[5]); if (argc > 6) t.bow = atoi(argv[6]); if (argc > 7) t.rHold = atoi(argv[7]); if (argc > 8) t.belt = atoi(argv[8]); if (argc > 9) sTalk = atoi(argv[9]); if (argc > 10) t.fwd = t.cut = atoi(argv[10]);  if (argc > 11) t.type = atoi(argv[11]); one("one", t); }
    else if (!strcmp(m, "basic")) { t.k = 5; one("RECIPE", t); t.drawn = 1; sTalk = 0; one("CONTROL 1 (the stand-in counts as drawn)", t); t.drawn = 0; t.room = 1; one("CONTROL 2 (the pack belongs to the other room)", t); t.room = 0; t.lat = 12; one("CONTROL 3 (the room takes 12 frames, hands close first)", t); }
    else if (!strcmp(m, "load")) sweepLoad(); else if (!strcmp(m, "bush")) sweepBush(); else if (!strcmp(m, "return")) sweepReturn(); else if (!strcmp(m, "forward")) sweepForward(); else if (!strcmp(m, "bow")) sweepBow();
    else if (!strcmp(m, "belt")) sweepBelt(); else if (!strcmp(m, "black")) sweepVisible(); else if (!strcmp(m, "sunset")) sunrise(); else if (!strcmp(m, "after")) { after(1); after(0); gPackFirst = 1; after(0); }
    return 0;
}
