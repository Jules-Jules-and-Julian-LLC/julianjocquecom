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
#include "overlays/actors/ovl_En_Bom_Chu/z_en_bom_chu.h"
#include "overlays/actors/ovl_Obj_Tsubo/z_obj_tsubo.h"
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
    gSaveContext.respawnFlag = 0; sMsg = 0; CutsceneManager_Init(play, NULL, 0);
}
static void newGame(void) {
    int i; memset(&gSaveContext, 0, sizeof(gSaveContext)); gSim.frame = 0; sBoxes = 0; memset(sBoxId, 0, sizeof(sBoxId));
    for (i = 0; i < OBJECT_ID_MAX; i++) { gObjectTable[i].vromStart = OBJ + i * 0x10000; gObjectTable[i].vromEnd = OBJ + i * 0x10000 + 0x800; }
    gSaveContext.gameMode = GAMEMODE_NORMAL; gSaveContext.save.playerForm = PLAYER_FORM_HUMAN; gSaveContext.save.day = 1; gSaveContext.save.time = CLOCK_TIME(12, 0);
    gSaveContext.save.saveInfo.playerData.health = gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    gSaveContext.save.entrance = ENTRANCE(EAST_CLOCK_TOWN, 0);
    memset(gSaveContext.save.saveInfo.equips.buttonItems, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.equips.buttonItems));
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_BOMBCHU; C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_BOMBCHU; gSaveContext.save.saveInfo.inventory.items[SLOT_BOMBCHU] = ITEM_BOMBCHU; AMMO(ITEM_BOMBCHU) = 10;
    loadScene();
}

/* ---- drawing: hand height is made up, what is done with the hands is the game's own Player_PostLimbDrawGameplay ---- */
extern Vec3f* sPlayerCurBodyPartPos;
void Player_PostLimbDrawGameplay(PlayState*, s32, Gfx**, Gfx**, Vec3s*, Actor*);
static int gHand = 52;   /* hands above his feet while carrying; MADE UP, the real pose is in the game file */
static void drawLink(void) {
    Player* p = P; int i; Vec3f* b = p->bodyPartsPos; Gfx *d1 = NULL, *d2 = NULL; Vec3s rot = { 0, 0, 0 }; Vec3f o = p->actor.world.pos;
    f32 s = Math_SinS(p->actor.shape.rot.y), c = Math_CosS(p->actor.shape.rot.y), h = (p->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) ? gHand : 20;
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) { b[i] = o; b[i].y += 30; }
    b[PLAYER_BODYPART_LEFT_HAND].x = o.x + s * 5 + c * 8; b[PLAYER_BODYPART_LEFT_HAND].z = o.z + c * 5 - s * 8; b[PLAYER_BODYPART_LEFT_HAND].y = o.y + h;
    b[PLAYER_BODYPART_RIGHT_HAND].x = o.x + s * 5 - c * 8; b[PLAYER_BODYPART_RIGHT_HAND].z = o.z + c * 5 + s * 8; b[PLAYER_BODYPART_RIGHT_HAND].y = o.y + h;
    sPlayerCurBodyPartPos = &b[PLAYER_BODYPART_LEFT_HAND]; Matrix_SetTranslateRotateYXZ(b[PLAYER_BODYPART_LEFT_HAND].x, b[PLAYER_BODYPART_LEFT_HAND].y, b[PLAYER_BODYPART_LEFT_HAND].z, &p->actor.shape.rot);
    Player_PostLimbDrawGameplay(&gPlay, PLAYER_LIMB_LEFT_HAND, &d1, &d2, &rot, &p->actor);
    sPlayerCurBodyPartPos = &b[PLAYER_BODYPART_RIGHT_HAND];
    Player_PostLimbDrawGameplay(&gPlay, PLAYER_LIMB_RIGHT_HAND, &d1, &d2, &rot, &p->actor);
}
static Actor* overlapping(u32 addr, u32 size); extern int oSeenH;
/* ---- one frame: the order of Play_Update, Play_Draw, CutsceneManager_Update (z_play.c:979-1027, 1335, 1486-1515) ---- */
static void step(int sx, int sy, int btn) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state); Actor* a; s32 c;
    in->prev = in->cur; in->cur.button = btn; in->cur.stick_x = sx; in->cur.stick_y = sy; in->press.button = btn & ~in->prev.button; in->rel.button = 0; in->rel.stick_x = sx; in->rel.stick_y = sy;
    Actor_SetMovementScale(3); AnimTaskQueue_Reset(&play->animTaskQueue);
    Object_UpdateEntries(&play->objectCtx); play->gameplayFrames++; play->state.frames++;
    Room_ProcessRoomRequest(play, &play->roomCtx);
    CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx); CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
    Actor_UpdateAll(play, &play->actorCtx);
    msgUpdate(play);
    AnimTaskQueue_Update(play, &play->animTaskQueue);
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a; a = a->next) { a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; a->isDrawn = (a->init == NULL && a->draw != NULL); } /* everything on screen */
    if (oSeenH >= 0 && P->heldActor != NULL && P->heldActor->id != ACTOR_EN_BOM_CHU && overlapping((u32)P->heldActor, 4) == P->heldActor) P->heldActor->isDrawn = oSeenH;      /* seen=0: the held thing is not drawn, seen=1: it is */
    drawLink();
    CutsceneManager_Update(); CutsceneManager_ClearWaiting();
    gSim.frame++;
}
static void waitF(int n) { while (n--) step(0, 0, 0); }

/* ---- who is where ---- */
static u32 instSize(Actor* a) { extern u32 Glue_InstSize(s32); return Glue_InstSize(a->id); }
static Actor* overlapping(u32 addr, u32 size) {
    s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if ((u32)a < addr + size && (u32)a + instSize(a) > addr) return a; return NULL;
}
static Actor* find(int id) { s32 c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id) return a; return NULL; }

/* ---- the run ---- */
static int oFairy = 1, oPot = 60, oDrop = 1, oBoe = 0, oClose = 20, oEarly = 0, oRd = 0, oFill = 0, oSeed = 1, oHeart = 0, oAfter = 0, oTail = 260, oLog = 1, oLate = 0, oKill = 1, oPull = 1, oWait = 12, gDelta, oRooms = 0;
int oSeenH = -1;
static u32 rs; static u32 rnd(u32 n) { rs = rs * 1103515245u + 12345u; return ((rs >> 16) & 0x7FFF) % n; }
typedef struct { int fText, fBlast, fFreed, fIn, inId, exact, fFree, heldAtFree, heldFrames, fDrop, health, maxIn; } Res;
static const char* nm(Actor* a) { return a ? Glue_ActorName(a->id) : "nothing"; }
/* made-up neighbours: random actors that do nothing (real sizes), some removed again so that the heap has holes */
static void fill(int n) {
    extern s32 Glue_NumActors(void), Glue_ActorIdAt(s32), Glue_IsReal(s32); extern u32 Glue_InstSize(s32); Actor* got[400]; int k = 0, i; ActorContext* ac = &gPlay.actorCtx;
    rs = oSeed * 7919 + 17;
    for (i = 0; i < n * 20 && k < n; i++) { int id = Glue_ActorIdAt(rnd(Glue_NumActors())), m = 1 + rnd(4), j; if (Glue_IsReal(id) || Glue_InstSize(id) < 0x144 || Glue_InstSize(id) > 0x1000) continue;
        Glue_SetDummy(id, ACTORCAT_PROP, GAMEPLAY_KEEP); for (j = 0; j < m && k < n; j++) { Actor* a = Actor_Spawn(ac, &gPlay, id, 1500, 0, 1500, 0, 0, 0, 0); if (a) got[k++] = a; } }
    for (i = 0; i < k; i++) if (rnd(100) < 25) Actor_Kill(got[i]);
    waitF(3);
}
static void ev(const char* w) { if (oLog) printf("  frame %4d  %s\n", gSim.frame, w); }
static Res run(void) {
    Res r; int i, n = 0, blast = -1, lastState = -1; Actor *chu = NULL, *pot = NULL; u32 at = 0; Actor* seen = NULL; Actor* prevHeld; int freeSeen = 0, wasFrozen = 0;
    memset(&r, 0, sizeof(r)); r.fText = r.fBlast = r.fFreed = r.fIn = r.fFree = r.fDrop = -1;
    sceneClear(oRooms ? 2 : 1); floorQ(-2000, 2000, -2000, 2000, 0);
    if (oRooms) { int d = 0; wallWithDoors(-600, &d, 1); hall(oRooms == 2 ? EN_HOLL_TYPE_TRANSPARENT : EN_HOLL_TYPE_DEFAULT, 1, 0, 0, 0, -600); obj(1, OBJECT_TSUBO); obj(1, OBJECT_RD); obj(1, OBJECT_MKK); for (i = 0; i < 20; i++) act(1, i & 1 ? ACTOR_OBJ_TSUBO : ACTOR_EN_ITEM00, i & 1 ? (OBJ_TSUBO_TYPE_2 << 7) : (ITEM00_HEART_PIECE | ((8 + i) << 8)), -700 + 70 * i, 0, -1500); } obj(0, OBJECT_TSUBO); obj(0, OBJECT_RD); obj(0, OBJECT_MKK);
    if (oFairy) act(0, ACTOR_EN_ELFORG, STRAY_FAIRY_PARAMS(0x07, STRAY_FAIRY_AREA_CLOCK_TOWN, STRAY_FAIRY_TYPE_CLOCK_TOWN), 0, 20, 0);
    sceneFinish(0, 200, 180); newGame(); waitF(5);
    if (oFill) fill(oFill);
    if (oPot) pot = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_TSUBO, oPot, 0, 0, 0, 0, oBoe, (OBJ_TSUBO_TYPE_2 << 7) | oDrop);
    if (oRd) Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_RD, 0, 0, -120, 0, 0, 0, oRd - 1);
    waitF(10);
    waitF(20); if (oPull) { step(0, 0, BTN_CLEFT); for (i = 0; i < 40 && P->heldActor == NULL; i++) step(0, 0, BTN_CLEFT); chu = P->heldActor; }
    if (chu == NULL) { printf("  no Bombchu in hand: heldItemAction %d itemAction %d flags %08X %08X %08X csAction %d cam %d health %d trans %d/%d unk_1887D %d csId %d\n", P->heldItemAction, P->itemAction, P->stateFlags1, P->stateFlags2, P->stateFlags3, P->csAction, gPlay.activeCamId, gSaveContext.save.saveInfo.playerData.health, gPlay.transitionTrigger, gPlay.transitionMode, gPlay.unk_1887D, CutsceneManager_GetCurrentCsId()); return r; }
    at = (u32)chu; if (oLog) printf("  frame %4d  C-left: Link holds %s, block %08X, fuse %d\n", gSim.frame, nm(chu), at, ((EnBomChu*)chu)->timer);
    r.health = gSaveContext.save.saveInfo.playerData.health;
    for (i = 0; i < 900; i++) {
        int sy = 0, btn = 0, sx = 0; f32 z = P->actor.world.pos.z; Actor* o; int frozen = P->actor.freezeTimer != 0;
        gSim.camYaw = 0x8000;
        if (sMsg == 0 && r.fText < 0 && !frozen && blast < 0 && !freeSeen) {      /* stick towards the fairy (or towards the middle of the square) */
            Actor* t = oFairy ? find(ACTOR_EN_ELFORG) : NULL; double dx = (t ? t->world.pos.x : 0) - P->actor.world.pos.x, dz = (t ? t->world.pos.z : 0) - z;
            if (sqrt(dx * dx + dz * dz) > 10) { gSim.camYaw = (s16)(s32)(atan2(dx, dz) * (32768.0 / 3.14159265358979)); sy = 60; } }
        if (sMsg == 1 && blast >= 0 && gSim.frame - blast >= oClose) btn = (i & 1) ? BTN_A : 0;
        if (sMsg == 1 && oEarly && gSim.frame - r.fText >= oEarly) btn = (i & 1) ? BTN_A : 0;
        if (freeSeen && oAfter) { int k = gSim.frame - r.fFree; if (k > 10 && k < 40) sy = 60; if (k == 45 || k == 46) btn = BTN_A; }
        if (oLog == 2 && blast < 0 && i % 10 == 0) printf("    f%d Link z %.1f speed %.1f flags %08X AA5 %d fairy at (%.0f,%.0f,%.0f) dist %.0f h %.0f\n", gSim.frame, z, P->speedXZ, P->stateFlags1, P->unk_AA5, find(ACTOR_EN_ELFORG)->world.pos.x, find(ACTOR_EN_ELFORG)->world.pos.y, find(ACTOR_EN_ELFORG)->world.pos.z, find(ACTOR_EN_ELFORG)->xzDistToPlayer, find(ACTOR_EN_ELFORG)->playerHeightRel);
        if (freeSeen && oRooms) { double dx = 0 - P->actor.world.pos.x, dz = (dx * dx > 400 && P->actor.world.pos.z > -450 ? -450 : -1100) - P->actor.world.pos.z; if (sqrt(dx * dx + dz * dz) > 15) { gSim.camYaw = (s16)(s32)(atan2(dx, dz) * (32768.0 / 3.14159265358979)); sy = 60; } }
        prevHeld = P->heldActor;
        step(sx, sy, btn);
        if (sMsg == 1 && r.fText < 0) { r.fText = gSim.frame; if (oLog) printf("  frame %4d  fairy touched, text 0x%X open, freeze timer %d, still holding %s, fuse %d\n", gSim.frame, sBoxId[0], P->actor.freezeTimer, nm(P->heldActor), ((EnBomChu*)chu)->timer); }
        if (oRd && !wasFrozen && P->actor.freezeTimer != 0) { wasFrozen = 1; if (oLog) printf("  frame %4d  ReDead stare: freeze timer %d, holding %s, fuse %d\n", gSim.frame, P->actor.freezeTimer, nm(P->heldActor), blast < 0 ? ((EnBomChu*)chu)->timer : 0); }
        if (blast < 0 && find(ACTOR_EN_BOM)) { blast = r.fBlast = gSim.frame; if (oLog) printf("  frame %4d  the Bombchu goes off in his hands (freeze timer %d, text %d)\n", gSim.frame, P->actor.freezeTimer, sMsg); }
        if (blast >= 0) {
            o = overlapping(at, 0x1E0);
            if (r.fFreed < 0 && (o == NULL || o->id != ACTOR_EN_BOM_CHU)) { r.fFreed = gSim.frame; if (oLog) printf("  frame %4d  its memory is given back; Link still points at it: %s\n", gSim.frame, (u32)P->heldActor == at ? "YES" : "no"); }
            if (oLate && r.fFreed >= 0 && gSim.frame == r.fFreed + oWait) { Actor_Spawn(&gPlay.actorCtx, &gPlay, oLate, 300, 0, 300, 0, 0, 0, 0); o = overlapping(at, 0x1E0); }
            if (r.fFreed >= 0 && o != seen) {
                if (o) { if (r.fIn < 0) { r.fIn = gSim.frame; r.inId = o->id; r.exact = (u32)o == at; gDelta = (int)(at - (u32)o); } if (oLog) printf("  frame %4d  %s (type %d) now sits %s (starts %d bytes before it), at (%.0f,%.0f,%.0f)\n", gSim.frame, nm(o), o->params & 0xFF, (u32)o == at ? "EXACTLY on the spot" : "across the spot", (int)(at - (u32)o), o->world.pos.x, o->world.pos.y, o->world.pos.z); }
                else ev("the spot is empty again");
                seen = o;
            }
            if (!freeSeen && P->actor.freezeTimer == 0 && sMsg == 0 && r.fFreed >= 0) {
                freeSeen = 1; r.fFree = gSim.frame; ev("Link is let go; his next update is his first free one");
                step(0, 0, 0); r.heldAtFree = P->heldActor != NULL;
                if (oLog) printf("  frame %4d  FIRST FREE FRAME: Link holds %s%s, spot holds %s, health %d of %d\n", gSim.frame, P->heldActor ? nm(P->heldActor) : "nothing, the pointer was dropped", P->heldActor ? " (never picked up)" : "", nm(overlapping(at, 0x1E0)), gSaveContext.save.saveInfo.playerData.health, r.health);
            }
            if (oRooms && oLog && gPlay.roomCtx.curRoom.num * 10 + gPlay.roomCtx.prevRoom.num != lastState) { lastState = gPlay.roomCtx.curRoom.num * 10 + gPlay.roomCtx.prevRoom.num; printf("  frame %4d  current room %d, other room %d, Link at z %.0f holds %s, that thing belongs to room %d\n", gSim.frame, gPlay.roomCtx.curRoom.num, gPlay.roomCtx.prevRoom.num, P->actor.world.pos.z, nm(P->heldActor), P->heldActor ? P->heldActor->room : -9); }
            if (freeSeen) {
                if (P->heldActor != NULL) { r.heldFrames++; if (oLog && (r.heldFrames % 60) == 1) printf("  frame %4d  carrying: Link (%.0f,%.0f,%.0f), thing (%.0f,%.0f,%.0f), its angle %04X, Link's %04X\n", gSim.frame, P->actor.world.pos.x, P->actor.world.pos.y, P->actor.world.pos.z, P->heldActor->world.pos.x, P->heldActor->world.pos.y, P->heldActor->world.pos.z, (u16)P->heldActor->shape.rot.y, (u16)P->actor.shape.rot.y); }
                else if (r.fDrop < 0 && (prevHeld != NULL || !r.heldAtFree)) { r.fDrop = gSim.frame; if (oLog && r.heldAtFree) { o = overlapping(at, 0x1E0); printf("  frame %4d  no longer held (after %d free frames)%s", gSim.frame, r.heldFrames, o ? "" : ": it is gone\n"); if (o) printf(": %s speed %.1f, upward speed %.1f, angle %04X\n", nm(o), o->speed, o->velocity.y, (u16)o->world.rot.y); } }
                if (++n > oTail) break;
            }
        }
    }
    r.health -= gSaveContext.save.saveInfo.playerData.health;
    return r;
}
static int key(const char* a, const char* k, int* v) { const char* q = a; while (*k) if (*q++ != *k++) return 0; if (*q != '=') return 0; *v = atoi(q + 1); return 1; }
static const char* DROP[32] = { "none", "green rupee", "blue rupee", "none", "red rupee", "purple rupee", "none", "gold rupee", "compass", "mushroom", "heart", "3 hearts", "heart piece", "heart container", "small magic", "big magic", "fairy", "stray fairy", "none", "10 nuts", "none", "bombs", "none", "none", "none", "stick", "none", "none", "none", "none", "10 arrows", "30 arrows" };
int main(int argc, char** argv) {
    extern void setbuf(void*, char*); extern void* stdout; int i, all = 0, timing = 0, heap = 0, hands = 0, dist = 0; Res r;
    struct { const char* k; int* v; } K[] = { { "fairy", &oFairy }, { "pot", &oPot }, { "drop", &oDrop }, { "boe", &oBoe }, { "close", &oClose }, { "early", &oEarly }, { "redead", &oRd }, { "hand", &gHand }, { "wait", &oWait }, { "rooms", &oRooms }, { "seen", &oSeenH }, { "fill", &oFill }, { "seed", &oSeed },
        { "after", &oAfter }, { "tail", &oTail }, { "log", &oLog }, { "late", &oLate }, { "drops", &all }, { "timing", &timing }, { "heap", &heap }, { "hands", &hands }, { "dist", &dist } };
    setbuf(stdout, NULL);
    if (mmap((void*)SIM_ZHEAP_ADDR, SIM_ARENA_ADDR + SIM_ARENA_SIZE - SIM_ZHEAP_ADDR, 3, 0x32, -1, 0) != (void*)SIM_ZHEAP_ADDR) Sim_Fatal("could not map 0x80400000");
    for (i = 1; i < argc; i++) { u32 k; for (k = 0; k < ARRAY_COUNT(K); k++) if (key(argv[i], K[k].k, K[k].v)) break; if (k == ARRAY_COUNT(K)) { printf("unknown option %s\n", argv[i]); return 1; } }
    if (all) { oLog = 0; for (i = 0; i < 32; i++) { oDrop = i; r = run(); printf("  pot with %-15s -> first in the spot: %-10s %-8s | in Link's hands on his first free frame: %s, for %d frames\n", DROP[i], r.fIn < 0 ? "nothing" : Glue_ActorName(r.inId), r.fIn < 0 ? "" : r.exact ? "exactly" : "across", r.heldAtFree ? "YES" : "no", r.heldFrames); } return 0; }
    if (timing) { oLog = 0; for (i = 0; i <= timing; i += 1) { oClose = i; r = run(); printf("  A from %3d frames after the blast: let go %3d frames after it, holds something: %s (%d frames)\n", i, r.fFree - r.fBlast, r.heldAtFree ? "YES" : "no", r.heldFrames); } return 0; }
    if (hands) { oLog = 0; for (i = 40; i <= 60; i += 2) { gHand = i; r = run(); printf("  hands %d above his feet: in his hands on the first free frame: %s (%d of %d free frames)\n", i, r.heldAtFree ? "YES" : "no", r.heldFrames, oTail); } return 0; }
    if (dist) { oLog = 0; for (i = 40; i <= 200; i += 10) { int k, y = 0; oPot = i; for (k = 0; k < 10; k++) { r = run(); y += r.heldAtFree; } printf("  pot %3d from the fairy's home: held when free in %d of 10\n", i, y); } return 0; }
    if (heap) { int ex = 0, ac = 0, no = 0, held = 0; oLog = 0; for (i = 1; i <= heap; i++) { oSeed = i; r = run(); if (r.fIn < 0) no++; else if (r.exact) ex++; else { ac++; printf("    list %d: %s starts %d bytes before the spot, held on the first free frame: %s\n", i, Glue_ActorName(r.inId), gDelta, r.heldAtFree ? "YES" : "no"); } held += r.heldAtFree; } printf("  %d made-up neighbour lists of %d actors: landed exactly on the spot %d, across it %d, elsewhere or nothing %d; still in his hands when he is free: %d\n", heap, oFill, ex, ac, no, held); return 0; }
    r = run();
    if (oRooms) { Actor* a = P->heldActor; int alive = a != NULL && overlapping((u32)a, 4) == a; printf("  AT THE END: Link's pointer %s\n", a == NULL ? "is empty" : alive ? "points at a living thing" : "points at memory that belongs to NOTHING (a true stale reference)"); }
    printf("  RESULT: text %d, blast %d, memory free %d, something in it %d, let go %d, held on first free frame %s, held %d free frames, hearts lost %d/16\n", r.fText, r.fBlast, r.fFreed, r.fIn, r.fFree, r.heldAtFree ? "YES" : "no", r.heldFrames, r.health);
    return 0;
}
