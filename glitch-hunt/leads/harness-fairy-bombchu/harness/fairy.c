/* Lead c079-0: a Bombchu goes off in Link's hands while the Clock Town Stray Fairy's text keeps him frozen.
 * REAL, unmodified: Link (update and the draw step that moves what he holds), Bombchu, bomb, explosion, fairy, pot, dropped items, Boe,
 * ReDead, cutscene manager, collision, actor lists, actor heap. MADE UP: a flat square with one pot, the text box (it opens, waits
 * for A, closes with the real timing), hand height, camera, whatever else stands in the square. */
#include "global.h"
#include "sim.h"
#include "z_en_item00.h"
#include "command_macros_base.h"
#include "overlays/actors/ovl_En_Holl/z_en_holl.h"
#include "overlays/actors/ovl_En_Elforg/z_en_elforg.h"
#include "overlays/actors/ovl_Door_Ana/z_door_ana.h"
#include "overlays/actors/ovl_Door_Shutter/z_door_shutter.h"
#include "overlays/actors/ovl_En_Box/z_en_box.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int atoi(const char*);
extern void* memset(void*, int, unsigned int); extern void* memcpy(void*, const void*, unsigned int);
extern void* mmap(void*, unsigned int, int, int, int, long); extern void exit(int);
extern double sqrt(double); extern double floor(double); extern double atan2(double, double); extern double fabs(double);
extern void func_808354A4(PlayState* play, s32 exitIndex, s32 arg2);
extern void Play_SpawnScene(PlayState* this, s32 sceneId, s32 spawn);

Sim gSim; static PlayState gPlay; static GraphicsContext sGfxCtx; static int sVerbose = 1;
#define P ((Player*)gPlay.actorCtx.actorLists[ACTORCAT_PLAYER].first)
#define SCENE SCENE_TOWN        /* East Clock Town's number; the place itself is made up */
void Sim_Fatal(const char* m) { printf("FATAL %s\n", m); exit(3); }

/* ---- text box: opens, waits for A (never closes by itself), then the timing of Message_CloseTextbox and MSGMODE_TEXT_CLOSING ---- */
static int sMsg, sBoxes, sMsgAge, sMsgTimer; static u32 sBoxId[64];      /* sMsg: 0 none, 1 open, 2 closing */
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) { sMsg = 1; sMsgAge = 0; if (sBoxes < 64) sBoxId[sBoxes] = id; sBoxes++; p->msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING; p->msgCtx.currentTextId = id; }
u8 Message_GetState(MessageContext* m) { return sMsg == 0 ? TEXT_STATE_NONE : (sMsg == 2 && sMsgTimer == 1) ? TEXT_STATE_CLOSING : sMsg == 2 ? TEXT_STATE_FADING : TEXT_STATE_DONE; }
static void msgUpdate(PlayState* p) {      /* called where Play_UpdateMain calls Message_Update, after the actors */
    if (sMsg == 1) { sMsgAge++; if (sMsgAge > 8 && (CONTROLLER1(&p->state)->press.button & BTN_A)) { sMsg = 2; sMsgTimer = 2; p->msgCtx.msgMode = MSGMODE_TEXT_CLOSING; } }
    else if (sMsg == 2 && --sMsgTimer == 0) { sMsg = 0; p->msgCtx.msgMode = MSGMODE_NONE; p->msgCtx.currentTextId = 0; }
}
s32 Camera_CheckValidMode(Camera* c, s16 m) { return 0; }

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
