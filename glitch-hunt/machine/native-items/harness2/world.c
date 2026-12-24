/* Stand-in world for the full-player harness: a flat floor, no walls, no water, one room.
 * Everything here replaces hardware, assets or the scene, never item, player, text or menu logic.
 * Functions not listed here or compiled from the game are "return 0" stubs (build/v2/auto_stubs.c). */
#include "global.h"
#include "z64horse.h"
#include "sys_cfb.h"
#include "PR/gs2dex.h"
#include "harness.h"
#include "world_data.h"
extern void* malloc(unsigned int);
extern void* calloc(unsigned int, unsigned int);
extern void free(void*);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern void* memmove(void*, const void*, unsigned int);
extern int memcmp(const void*, const void*, unsigned int);

Harness gH;
extern PlayState* sPlay;

/* ---- data owned by units that are not compiled ---- */
RegEditor* gRegEditor;
uintptr_t gSegments[NUM_SEGMENTS];
Vec3f gSfxDefaultPos;
f32 gSfxDefaultFreqAndVolScale = 1.0f;
s8 gSfxDefaultReverb;
void* gWorkBuffer;
OcarinaSongButtons gOcarinaSongButtons[OCARINA_SONG_MAX];
static u8 sScarecrowSong[0x200];
u8* gScarecrowSpawnSongPtr = sScarecrowSong;
s32 gHorseIsMounted, D_801BDAA0, gHorsePlayedEponasSong;
f32 gFramerateDivisorHalf = 1.5f; /* actors run at 20 fps: framerate divisor 3 */
GfxMasterList D_0E000000;
u64 gspS2DEX2_fifoTextStart[1], gspS2DEX2_fifoDataStart[1];
void TitleSetup_Init(GameState* gs) {}
void DayTelop_Init(GameState* gs) {}
void FileSelect_Init(GameState* gs) {}
u8 gDisablePlayerCsActionStartPos;
f32 gFramerateDivisorThird = 1.0f;
s16 gPlayerFormObjectIds[PLAYER_FORM_MAX] = { OBJECT_LINK_BOY, OBJECT_LINK_GORON, OBJECT_LINK_ZORA, OBJECT_LINK_NUTS, OBJECT_LINK_CHILD }; /* same as object_table.c */
RomFile gObjectTable[OBJECT_ID_MAX];
SceneTableEntry gSceneTable[SCENE_MAX];
/* video and graphics globals: only their addresses matter, nothing is drawn */
static OSViMode sViMode; OSViMode* gActiveViMode = &sViMode;
s16 gCfbHeight = 240, gCfbWidth = 320; s32 gScreenHeight = 240, gScreenWidth = 320;
const u64 gCircleTex[1]; Gfx gEmptyDL[1]; Gfx gSetupDLs[SETUPDL_MAX][6];
vs32 gIrqMgrResetStatus; u8 gSysCfbHiResEnabled; u32 gViConfigFeatures; f32 gViConfigXScale = 1.0f, gViConfigYScale = 1.0f; u16* gZBufferPtr;
f32 cosf(f32 x) { return __builtin_cosl(x); }
f32 sinf(f32 x) { return __builtin_sinl(x); }

/* ---- libc-like ---- */
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, unsigned int n) { memmove(d, s, n); }
int bcmp(const void* a, const void* b, unsigned int n) { return memcmp(a, b, n); }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }

/* ---- allocators: real heap so AddressSanitizer guards every block; everything is freed at the next case ---- */
#define MAX_ALLOCS 4096
#define MAX_OBJS 256
/* kept on the heap, so restoring .data/.bss between cases neither leaks these blocks nor frees them twice */
static struct Persist { void* allocs[MAX_ALLOCS]; int n; struct { s16 id; u8* mem; } obj[MAX_OBJS]; int nObj; }* P;
static void* track(void* p) { if (P->n < MAX_ALLOCS) P->allocs[P->n++] = p; return p; }
void Harness_FreeAll(void) { while (P->n > 0) free(P->allocs[--P->n]); }
void* ZeldaArena_Malloc(size_t size) { return track(calloc(1, size ? size : 1)); }
void* ZeldaArena_MallocR(size_t size) { return ZeldaArena_Malloc(size); }
void* ZeldaArena_Calloc(size_t n, size_t size) { return ZeldaArena_Malloc(n * size); }
void ZeldaArena_Free(void* p) {}
void* THA_AllocTailAlign16(TwoHeadArena* tha, size_t size) { return ZeldaArena_Malloc(size); }
void* THA_AllocTailAlign(TwoHeadArena* tha, size_t size, uintptr_t mask) { return ZeldaArena_Malloc(size); }

/* ---- RNG: same LCG constants as the game, reset with every case ---- */
static u32 sRand = 1;
void Harness_SeedRand(u32 s) { sRand = s; }
u32 Rand_Next(void) { sRand = sRand * 1664525 + 1013904223; return sRand; }
f32 Rand_ZeroOne(void) { return (Rand_Next() >> 9) * (1.0f / 8388608.0f); }
f32 Rand_Centered(void) { return Rand_ZeroOne() - 0.5f; }

/* ---- time ---- */
OSTime osGetTime(void) { return gH.osTime; }
u32 osGetCount(void) { return (u32)gH.osTime; }

/* ---- message text: one letter + the end code the talking actor's code expects for that text id ---- */
extern u8 _message_data_staticSegmentRomStart[]; /* absolute symbol, set by the linker: 16 "ROM" bytes per text id */
MessageTableEntry* gHarnessTextTable;
enum { END_DONE = 0xBF, END_EVENT = 0x19, END_PAUSE = 0xD2, END_CHOICE = 0xC2, END_CHOICE3 = 0xC3 };
static int text_end(u16 id) {
    static const u16 two[] = { 0x29CF, 0x29EF, 0x29D0, 0x29D5, 0x29D6, 0x29DE, 0x83E, 0xC3E, 0x15E3, 0x15EE, 0x15F3, 0x15F8, 0x1606, 0x160B, 0x1612, 0x1617, 0x1620, 0x162D, 0x15EA };
    static const u16 three[] = { 0xC3B };
    static const u16 done[] = { 0x1389, 0x138A, 0x138B, 0x838, 0x88E, 0x147D, 0x147E };
    int i;
    if (id == 0xFF) return END_PAUSE;
    if (id < 0x100) return END_DONE; /* get-item and system texts */
    for (i = 0; i < ARRAY_COUNT(two); i++) if (two[i] == id) return END_CHOICE;
    for (i = 0; i < ARRAY_COUNT(three); i++) if (three[i] == id) return END_CHOICE3;
    for (i = 0; i < ARRAY_COUNT(done); i++) if (done[i] == id) return END_DONE;
    return END_EVENT;
}
s32 DmaMgr_RequestSync(void* ram, uintptr_t vrom, size_t size) {
    uintptr_t base = (uintptr_t)_message_data_staticSegmentRomStart;
    if (vrom >= base && vrom < base + 16 * 0x4000) {
        u8* m = ram; int e = text_end((vrom - base) / 16), i = 11;
        memset(m, 0, 16);
        m[2] = 0xFE; m[3] = m[4] = 0xFF; m[6] = 20; m[9] = m[10] = 0xFF; /* header: no icon, no next text, 20 rupees */
        if (e == END_CHOICE || e == END_CHOICE3) { m[i++] = e; m[i++] = 'A'; m[i++] = END_DONE; }
        else { m[i++] = 'A'; m[i++] = e; if (e != END_DONE) m[i++] = END_DONE; }
    }
    return 0;
}

/* ---- objects: zero-filled buffers with animation/skeleton headers at their real offsets ---- */
static u8* sKeep;
static u8* object_memory(s16 id) {
    int i; u32 max = 0; u8* m;
    if (id == GAMEPLAY_KEEP || id <= 0) return sKeep;
    for (i = 0; i < P->nObj; i++) if (P->obj[i].id == id) return P->obj[i].mem;
    for (i = 0; i < ARRAY_COUNT(sNpcAnims); i++) if (sNpcAnims[i].obj == id && sNpcAnims[i].off > max) max = sNpcAnims[i].off;
    for (i = 0; i < ARRAY_COUNT(sSkels); i++) if (sSkels[i].obj == id && sSkels[i].off > max) max = sSkels[i].off;
    m = calloc(1, max + 0x4000);
    for (i = 0; i < ARRAY_COUNT(sNpcAnims); i++) if (sNpcAnims[i].obj == id) {
        AnimationHeader* h = (AnimationHeader*)(m + sNpcAnims[i].off);
        h->common.frameCount = 100; h->frameData = (void*)(0x06000000 + max + 0x20); h->jointIndices = (void*)(0x06000000 + max + 0x2000);
    }
    for (i = 0; i < ARRAY_COUNT(sSkels); i++) if (sSkels[i].obj == id) ((SkeletonHeader*)(m + sSkels[i].off))->limbCount = sSkels[i].limbs;
    if (P->nObj < MAX_OBJS) { P->obj[P->nObj].id = id; P->obj[P->nObj++].mem = m; }
    return m;
}
s32 Object_GetSlot(ObjectContext* objectCtx, s16 objectId) {
    int i;
    for (i = 0; i < objectCtx->numEntries; i++) if (ABS(objectCtx->slots[i].id) == objectId) return i;
    if (i >= ARRAY_COUNT(objectCtx->slots)) return OBJECT_SLOT_NONE;
    objectCtx->slots[i].id = objectId; objectCtx->slots[i].segment = object_memory(objectId); objectCtx->numEntries = i + 1;
    return i;
}
s32 Object_IsLoaded(ObjectContext* objectCtx, s32 slot) { return slot >= 0; }
s32 Object_SpawnPersistent(ObjectContext* objectCtx, s16 id) { return Object_GetSlot(objectCtx, id); }
void* func_8012F73C(ObjectContext* objectCtx, s32 slot, s16 id) { objectCtx->slots[slot].id = id; return objectCtx->slots[slot].segment = object_memory(id); }
void World_Init(void) {
    int i;
    P = calloc(1, sizeof(*P));
    gHarnessTextTable = calloc(0x4001, sizeof(MessageTableEntry));
    sKeep = calloc(1, 0x100000);
    for (i = 0; i < ARRAY_COUNT(sPlayerAnims); i++) ((PlayerAnimationHeader*)(sKeep + sPlayerAnims[i].off))->common.frameCount = sPlayerAnims[i].frames;
    for (i = 0; i <= 0x4000; i++) { gHarnessTextTable[i].textId = i < 0x4000 ? i : 0xFFFF; gHarnessTextTable[i].segment = (char*)_message_data_staticSegmentRomStart + 16 * i; }
}

/* ---- collision world: an endless floor at y = 0 ---- */
static CollisionPoly sFloor;
static CollisionHeader sColHeader;
f32 gHarnessFloorY;
static f32 floor_hit(CollisionPoly** poly, s32* bgId, Vec3f* pos) {
    sFloor.normal.y = 0x7FFF;
    if (bgId) *bgId = BGCHECK_SCENE;
    if (pos->y < gHarnessFloorY) { if (poly) *poly = NULL; return BGCHECK_Y_MIN; }
    if (poly) *poly = &sFloor;
    return gHarnessFloorY;
}
f32 BgCheck_EntityRaycastFloor1(CollisionContext* c, CollisionPoly** p, Vec3f* pos) { return floor_hit(p, NULL, pos); }
f32 BgCheck_EntityRaycastFloor2(PlayState* play, CollisionContext* c, CollisionPoly** p, Vec3f* pos) { return floor_hit(p, NULL, pos); }
f32 BgCheck_EntityRaycastFloor2_1(PlayState* play, CollisionContext* c, CollisionPoly** p, Vec3f* pos) { return floor_hit(p, NULL, pos); }
f32 BgCheck_EntityRaycastFloor3(CollisionContext* c, CollisionPoly** p, s32* bgId, Vec3f* pos) { return floor_hit(p, bgId, pos); }
f32 BgCheck_EntityRaycastFloor5(CollisionContext* c, CollisionPoly** p, s32* bgId, Actor* a, Vec3f* pos) { return floor_hit(p, bgId, pos); }
f32 BgCheck_EntityRaycastFloor5_2(PlayState* play, CollisionContext* c, CollisionPoly** p, s32* bgId, Actor* a, Vec3f* pos) { return floor_hit(p, bgId, pos); }
f32 BgCheck_EntityRaycastFloor5_3(PlayState* play, CollisionContext* c, CollisionPoly** p, s32* bgId, Actor* a, Vec3f* pos) { return floor_hit(p, bgId, pos); }
f32 BgCheck_CameraRaycastFloor1(CollisionContext* c, CollisionPoly** p, Vec3f* pos) { return floor_hit(p, NULL, pos); }
f32 BgCheck_AnyRaycastFloor1(CollisionContext* c, CollisionPoly* p, Vec3f* pos) { return 0.0f; }
CollisionHeader* BgCheck_GetCollisionHeader(CollisionContext* c, s32 bgId) { return &sColHeader; }
f32 func_800C411C(CollisionContext* c, CollisionPoly** p, s32* bgId, Actor* a, Vec3f* pos) { return floor_hit(p, bgId, pos); }
f32 func_800C3FA0(CollisionContext* c, CollisionPoly** p, Vec3f* pos) { return floor_hit(p, NULL, pos); }
f32 func_800C40B4(PlayState* play, CollisionContext* c, CollisionPoly** p, s32* bgId, Actor* a, Vec3f* pos) { return floor_hit(p, bgId, pos); }

/* ---- small queries ---- */
static u32 sEffectMem[0x800]; /* sword trail effects: Link writes colours into them */
void* Effect_GetByIndex(s32 index) { return sEffectMem; }
static Vec3s sZeroVec;
Vec3s Camera_Update(Camera* camera) { return sZeroVec; }
static Vec3f sZeroVecF;
Vec3f Camera_GetQuakeOffset(Camera* camera) { return sZeroVecF; }
void Hit_Record(int kind, const char* file, unsigned line, unsigned col, long value, const char* what);
void _exit(int);
NORETURN void _dbg_hungup(const char* file, int lineNum) { Hit_Record(3, "oracle", 99, lineNum, lineNum, file); _exit(3); }
s32 FrameAdvance_Update(FrameAdvanceContext* f, Input* input) { return true; }
s32 ShrinkWindow_Letterbox_GetSize(void) { return 0; }
static OcarinaStaff sStaff;
OcarinaStaff* AudioOcarina_GetPlaybackStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetPlayingStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetRecordingStaff(void) { return &sStaff; }
void Audio_PlaySfx(u16 sfxId) { gH.sfxCount++; gH.lastSfx = sfxId; }
void* MapDisp_AllocDungeonMap(PlayState* play, void* heap) { return heap; }
