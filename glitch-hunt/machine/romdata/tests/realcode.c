/* Runs the decompilation's own scene, room, collision and actor-list code on the bytes of an image and prints what the
 * game sees. Built by realcode.py together with the unmodified z_scene.c, z_bgcheck.c, z_scene_table.c and yaz0.c for
 * the console's own processor family and byte order (MIPS, big-endian, 32-bit ABI), run under qemu-mips.
 *
 * Input, all big-endian 32-bit: kind, a, b, c, d, length, then the data (padded to 4). Kinds:
 *   1 scene   a = layer, b = entrances, c = exits, d = paths << 16 | cameras   (lists without a stored length)
 *   2 room    a = layer, b = half-day bit for Actor_SpawnSetupActors
 *   3 dyna    a = segmented address or RAM address of the header, b = what pointers are relative to, d = cameras
 *   4 Yaz0    prints size and CRC-32 of what Yaz0_DecompressImpl writes
 */
#include "global.h"
#include "z64door.h"

int printf(const char*, ...);
int open(const char*, int, ...);
int read(int, void*, unsigned);
void* malloc(unsigned);
void* memcpy(void*, const void*, unsigned);
void* memset(void*, int, unsigned);
int fflush(void*);
void exit(int);
void CollisionHeader_GetVirtual(CollisionHeader* colHeader, CollisionHeader** dest);
s32 Yaz0_DecompressImpl(u8* src, u8* dst);
extern u8* sYaz0MaxPtr;
extern size_t sYaz0CurSize;

/* What the rest of the game would provide. */
uintptr_t gSegments[NUM_SEGMENTS];
SaveContext gSaveContext;
RegEditor sRegs, *gRegEditor = &sRegs;
u16 gSceneIdsPerRegion[11][27];
RomFile gObjectTable[OBJECT_ID_MAX];
s16 gPlayerFormObjectIds[PLAYER_FORM_MAX];
u32 gBitFlags[32];
static ActorProfile sPlayerProfile;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
static PlayState sPlay;
static CollisionHeader* sLoaded;

void* Lib_SegmentedToVirtual(void* ptr) { return SEGMENTED_TO_K0(ptr); }        /* same macro as z_lib.c */
f32 Math_SinS(s16 a) { return 0; }
f32 Math_CosS(s16 a) { return 0; }
LightNode* LightContext_InsertLight(PlayState* p, LightContext* l, LightInfo* i) { return 0; }
void Actor_KillAllWithMissingObject(PlayState* p, ActorContext* a) {}
void MapDisp_InitTransitionActorData(PlayState* p, s32 n, TransitionActorEntry* t) {}
void MapDisp_Init(PlayState* p) {}
void MapDisp_InitMapData(PlayState* p, void* s) {}
void MapDisp_InitChestData(PlayState* p, s32 n, void* s) {}
void CutsceneManager_Init(PlayState* p, CutsceneEntry* c, s16 n) {}
void* Play_LoadFile(PlayState* p, RomFile* f) { return 0; }
s32 DmaMgr_RequestSync(void* ram, uintptr_t vrom, size_t size) { return 0; }
u16 AudioSeq_GetActiveSeqId(u8 p) { return 0; }
void Audio_SetSpec(u8 s) {}
void Actor_KillAllOnHalfDayChange(PlayState* p, ActorContext* a) {}
static u32 sHalfDay;
void Actor_InitHalfDaysBit(ActorContext* a) { a->halfDaysBit = sHalfDay; }
/* z_scene.c is linked with --wrap for this one: it would build lookup tables, which random polygons can overflow. */
void __wrap_BgCheck_Allocate(CollisionContext* colCtx, PlayState* play, CollisionHeader* colHeader) { sLoaded = colHeader; }

Actor* Actor_SpawnAsChildAndCutscene(ActorContext* ctx, PlayState* play, s16 id, f32 x, f32 y, f32 z, s16 rx, s16 ry,
                                     s16 rz, s32 params, u32 csId, u32 halfDaysBits, Actor* parent) {
    printf("actor %d at %d %d %d rot %d %d %d params %d cs %d days %d\n", id, (int)x, (int)y, (int)z, rx, ry, rz,
           params, csId, halfDaysBits);
    return 0;
}
/* Actor_SpawnTransitionActors, Actor_SpawnSetupActors and Actor_SpawnEntry, cut out of z_actor.c at build time */
Actor* Actor_SpawnEntry(ActorContext* actorCtx, ActorEntry* actorEntry, PlayState* play);
#include "actor_functions.inc"

static void Vec(Vec3s* v) { printf(" %d %d %d", v->x, v->y, v->z); }

static void Mesh(CollisionHeader* h, int cameras) {
    CollisionContext* ctx = &sPlay.colCtx;
    Vec3f corner[3];
    int i, j;

    ctx->colHeader = h;
    printf("bounds"); Vec(&h->minBounds); Vec(&h->maxBounds); printf("\n");
    printf("counts %d %d %d\n", h->numVertices, h->numPolygons, h->numWaterBoxes);
    for (i = 0; i < h->numVertices; i++) { printf("v"); Vec(&h->vtxList[i]); printf("\n"); }
    for (i = 0; i < h->numPolygons; i++) {
        CollisionPoly* p = &h->polyList[i];
        CollisionPoly_GetVertices(p, h->vtxList, corner);
        printf("p %d %d %d %d", p->type, COLPOLY_VTX_INDEX(p->flags_vIA), COLPOLY_VTX_INDEX(p->flags_vIB), p->vIC);
        Vec(&p->normal);
        printf(" %d %d %d", p->dist, COLPOLY_VTX_FLAGS_MASKED(p->flags_vIA) >> 13, COLPOLY_VTX_FLAGS_MASKED(p->flags_vIB) >> 13);
        for (j = 0; j < 3; j++) printf(" %d %d %d", (int)corner[j].x, (int)corner[j].y, (int)corner[j].z);
        if (h->surfaceTypeList != NULL) {
#define S(f) f(ctx, p, BGCHECK_SCENE)
            printf(" type %u %u cam %d exit %d floor %d wall %d prop %d soft %d horse %d", SurfaceType_GetData(ctx, p, BGCHECK_SCENE, 0),
                   SurfaceType_GetData(ctx, p, BGCHECK_SCENE, 1), S(SurfaceType_GetBgCamIndex), S(SurfaceType_GetSceneExitIndex),
                   S(SurfaceType_GetFloorType), S(SurfaceType_GetWallType), S(SurfaceType_GetFloorProperty),
                   S(SurfaceType_IsSoft), S(SurfaceType_IsHorseBlocked));
            printf(" mat %d effect %d light %d echo %d hook %d speed %d dir %d hurt %d", S(SurfaceType_GetMaterial),
                   S(SurfaceType_GetFloorEffect), S(SurfaceType_GetLightSettingIndex), S(SurfaceType_GetEcho),
                   S(SurfaceType_IsHookshotSurface), S(SurfaceType_GetConveyorSpeed), S(SurfaceType_GetConveyorDirection),
                   S(SurfaceType_IsWallDamage));
        }
        printf("\n");
    }
    for (i = 0; i < h->numWaterBoxes; i++) {
        WaterBox* w = &h->waterBoxes[i];
        printf("w"); Vec(&w->minPos);
        printf(" %d %d props %u cam %d light %d room %d off %d\n", w->xLength, w->zLength, w->properties,
               WaterBox_GetBgCamIndex(ctx, w), WaterBox_GetLightSettingIndex(ctx, w), WATERBOX_ROOM(w->properties),
               (w->properties & WATERBOX_IS_DISABLED) != 0);
    }
    for (i = 0; i < cameras; i++) {
        int n = BgCheck_GetBgCamCountImpl(ctx, i, BGCHECK_SCENE);
        printf("c %d %d", BgCheck_GetBgCamSettingImpl(ctx, i, BGCHECK_SCENE), n);
        for (j = 0; j < n; j++) Vec(&BgCheck_GetBgCamFuncDataImpl(ctx, i, BGCHECK_SCENE)[j]);
        printf("\n");
    }
}

static u8* sBuf;
static void Load(int seg, u8* data, int size) {
    memcpy(sBuf, data, size);
    gSegments[seg] = (uintptr_t)sBuf - K0BASE;
}

static void Fresh(int layer) {
    memset(&sPlay, 0, sizeof(sPlay));
    gSaveContext.sceneLayer = layer;
    sLoaded = NULL;
}

static void SceneJob(u32* a, u8* data, int size) {
    EntranceEntry *entrances, none[1] = { { 0, 0 } };
    int i, j;

    /* The real data lists entrances before spawns; the stand-ins shuffle them. So find the list first, then run again. */
    Fresh(a[0]);
    Load(2, data, size);
    sPlay.setupEntranceList = none;
    Scene_ExecuteCommands(&sPlay, (SceneCmd*)sBuf);
    entrances = sPlay.setupEntranceList;
    for (i = 0; i < a[1]; i++) {
        Fresh(a[0]);
        Load(2, data, size);
        sPlay.setupEntranceList = entrances;
        sPlay.curSpawn = i;
        Scene_ExecuteCommands(&sPlay, (SceneCmd*)sBuf);
        printf("start %d %d ", sPlay.setupEntranceList[i].spawn, sPlay.setupEntranceList[i].room);
        Actor_SpawnEntry(&sPlay.actorCtx, sPlay.linkActorEntry, &sPlay);
    }
    for (i = 0; i < sPlay.roomList.count; i++)
        printf("room %u %u\n", sPlay.roomList.romFiles[i].vromStart, sPlay.roomList.romFiles[i].vromEnd);
    for (i = 0; i < sPlay.transitionActors.count; i++) {
        TransitionActorEntry* t = &sPlay.transitionActors.list[i];
        printf("door %d %d %d %d %d", t->id, t->sides[0].room, t->sides[0].bgCamIndex, t->sides[1].room, t->sides[1].bgCamIndex);
        Vec(&t->pos);
        printf(" params %d\n", t->params);
    }
    for (j = -1; j < 128; j++) {
        printf("in room %d\n", j);
        sPlay.roomCtx.curRoom.num = j;
        sPlay.roomCtx.prevRoom.num = -1;
        Actor_SpawnTransitionActors(&sPlay, &sPlay.actorCtx);
    }
    for (i = 0; i < a[2]; i++) printf("exit %d\n", sPlay.setupExitList[i]);
    for (i = 0; i < (a[3] >> 16); i++) {
        Path* p = &sPlay.setupPathList[i];
        Vec3s* points = Lib_SegmentedToVirtual(p->points);
        printf("path %d %d %d", p->count, p->additionalPathIndex, p->customValue);
        for (j = 0; j < p->count; j++) Vec(&points[j]);
        printf("\n");
    }
    Mesh(sLoaded, a[3] & 0xFFFF);
}

static void RoomJob(u32* a, u8* data, int size) {
    int i, n;

    Fresh(a[0]);
    Load(3, data, size);
    Scene_ExecuteCommands(&sPlay, (SceneCmd*)sBuf);
    n = sPlay.numSetupActors;
    printf("actors %d\n", n);
    for (i = 0; i < n; i++) Actor_SpawnEntry(&sPlay.actorCtx, &sPlay.setupActorList[i], &sPlay);
    printf("objects %d\n", sPlay.objectCtx.numEntries);
    for (i = 0; i < sPlay.objectCtx.numEntries; i++) printf("object %d\n", -sPlay.objectCtx.slots[i].id);
    printf("on half-day %d\n", a[1]);
    sHalfDay = a[1];
    Actor_SpawnSetupActors(&sPlay, &sPlay.actorCtx);
}

static void DynaJob(u32* a, u8* data, int size) {
    int seg = SEGMENT_NUMBER(a[0]);
    CollisionHeader* h;

    memcpy(sBuf, data, size);
    gSegments[seg] = (uintptr_t)sBuf - K0BASE - SEGMENT_OFFSET(a[1]);
    CollisionHeader_GetVirtual((CollisionHeader*)a[0], &h);
    Mesh(h, a[3]);
}

static void Yaz0Job(u8* data) {
    static u8 out[0x200000];
    u32 size = *(u32*)(data + 4), crc = ~0, i, j;

    sYaz0MaxPtr = 0;
    sYaz0CurSize = 0;                      /* all of the input is already in memory */
    Yaz0_DecompressImpl(data, out);
    for (i = 0; i < size; i++)
        for (crc ^= out[i], j = 0; j < 8; j++) crc = crc >> 1 ^ (0xEDB88320 & -(crc & 1));
    printf("yaz0 %u %u\n", size, ~crc);
}

int main(int argc, char** argv) {
    int fd = open(argv[1], 0), total = 0, got;
    u8* all = malloc(0x4000000);
    u32* p = (u32*)all;

    while ((got = read(fd, all + total, 0x100000)) > 0) total += got;
    sBuf = (u8*)(((uintptr_t)malloc(0x400000) + 63) & ~63);
    memset(gSceneIdsPerRegion, 0xFF, sizeof(gSceneIdsPerRegion));
    gActorOverlayTable[ACTOR_PLAYER].profile = &sPlayerProfile;
    while ((u8*)p < all + total) {
        printf("job %d\n", p[0]);
        if (p[0] == 1) SceneJob(p + 1, (u8*)(p + 6), p[5]);
        if (p[0] == 2) RoomJob(p + 1, (u8*)(p + 6), p[5]);
        if (p[0] == 3) DynaJob(p + 1, (u8*)(p + 6), p[5]);
        if (p[0] == 4) Yaz0Job((u8*)(p + 6));
        fflush(0);
        p += 6 + (p[5] + 3) / 4;
    }
    fflush(0);
    return 0;
}
