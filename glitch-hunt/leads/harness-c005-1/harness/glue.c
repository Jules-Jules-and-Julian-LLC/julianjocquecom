/* Hand-written stand-ins for the parts of the game that are NOT under test (OS, DMA, camera, cutscene manager,
 * effects, allocator). None of this is game logic. Everything not listed here is a generated "return 0" stub. */
#include "global.h"
#include "z64dma.h"
#include "z64effect.h"
#include "z64horse.h"
#include "sim.h"
extern void* memset(void*, int, unsigned int);
extern void* memmove(void*, const void*, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);

/* ---- globals owned by untested files, with the values the game gives them ---- */
static RegEditor sRegs;
RegEditor* gRegEditor = &sRegs;
f32 gFramerateDivisorHalf = 1.5f;   /* game.c: divisor 3 / 2 */
f32 gFramerateDivisorThird = 1.0f;  /* game.c: divisor 3 / 3 */
uintptr_t gSegments[NUM_SEGMENTS];
u8 gDisablePlayerCsActionStartPos;
s32 gHorseIsMounted;
f32 gSfxDefaultFreqAndVolScale = 1.0f;
s8 gSfxDefaultReverb = 0;
Vec3f gSfxDefaultPos;
s32 gDbgCamEnabled;
f32 __libm_qnan_f = 0.0f;
extern ActorProfile Player_Profile;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
ActorId gMaxActorId = ACTOR_ID_MAX;

/* ---- arena: bump allocator inside the snapshot region ---- */
u8 gArena[SIM_ARENA_SIZE] __attribute__((aligned(16)));
u32 gArenaPos;
static void* bump(size_t n) {
    void* p = &gArena[gArenaPos];
    gArenaPos += (n + 15) & ~15;
    if (gArenaPos > SIM_ARENA_SIZE) { Sim_Fatal("arena full"); }
    memset(p, 0, n);
    return p;
}
void* ZeldaArena_Malloc(size_t n) { return bump(n); }
void* ZeldaArena_MallocR(size_t n) { return bump(n); }
void ZeldaArena_Free(void* p) {}
void* THA_AllocTailAlign(TwoHeadArena* tha, size_t n, uintptr_t m) { return bump(n); }
void* THA_AllocTailAlign16(TwoHeadArena* tha, size_t n) { return bump(n); }
void* malloc(size_t n) { return bump(n); }
void free(void* p) {}

/* ---- libc-like ---- */
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, unsigned int n) { memmove(d, s, n); }
f32 sqrtf(f32 x) { f32 r; __asm__("sqrtss %1, %0" : "=x"(r) : "x"(x)); return r; }   /* sqrt.s is correctly rounded on both CPUs */

/* ---- OS / DMA ---- */
void osCreateMesgQueue(OSMesgQueue* q, OSMesg* m, s32 c) {}
s32 osRecvMesg(OSMesgQueue* q, OSMesg* m, s32 f) { return 0; }
const u8* gRealAnim; u32 gRealAnimSize;     /* optional: the ROM's decompressed link_animetion file */
extern u8 _link_animetionSegmentRomStart[];
/* Player pose frames. Synthetic: every pose is "root at the skeleton's base position, all joints zero", so an
 * animation never moves the player by itself. With the real file loaded this is the console's own byte copy. */
s32 DmaMgr_RequestAsync(DmaRequest* req, void* ram, uintptr_t vrom, size_t size, UNK_TYPE u, OSMesgQueue* q, void* msg) {
    u32 off = vrom - (uintptr_t)_link_animetionSegmentRomStart;
    s16* d = ram; u32 i;
    if (gRealAnim != NULL && off + size <= gRealAnimSize) {
        for (i = 0; i < size / 2; i++) d[i] = (s16)((gRealAnim[off + 2 * i] << 8) | gRealAnim[off + 2 * i + 1]);
        return 0;
    }
    memset(ram, 0, size);
    d[0] = -57; d[1] = 3377; d[2] = 0;       /* sPlayerSkeletonBaseTransl */
    Sim_SyntheticRoot(off, d);
    return 0;
}
void Overlay_Load(void) {}
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }

/* ---- camera: the harness aims the camera, the stick is read through the real Lib_GetControlStickData ---- */
s16 Camera_GetInputDirYaw(Camera* c) { return gSim.camYaw; }
s16 Camera_GetCamDirYaw(Camera* c) { return gSim.camYaw; }

/* ---- cutscene manager, messages: always idle ---- */
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
s16 CutsceneManager_IsNext(s16 id) { return false; }
s16 CutsceneManager_Start(s16 id, Actor* a) { return id; }
s16 CutsceneManager_Stop(s16 id) { return CS_ID_NONE; }
s32 Cutscene_GetCueChannel(PlayState* p, u16 t) { return -1; }

/* ---- effects ---- */
static u8 sEffBuf[0x400];
void* Effect_GetByIndex(s32 i) { return sEffBuf; }

f32 nearbyintf(f32 x) { int i; __asm__("cvtss2si %1, %0" : "=r"(i) : "x"(x)); return i; }
f64 nearbyint(f64 x) { int i; __asm__("cvtsd2si %1, %0" : "=r"(i) : "x"(x)); return i; }
s32 Health_ChangeBy(PlayState* p, s16 a) { gSim.damage -= a; return 1; }  /* health is not modelled; damage is counted */

/* ---- added for c022-2 ---- */
#include "kaleido_manager.h"
extern void KaleidoScope_Draw(PlayState* play);
KaleidoMgrOverlay gKaleidoMgrOverlayTable[KALEIDO_OVL_MAX];
KaleidoMgrOverlay* gKaleidoMgrCurOvl = NULL;
/* z_kaleido_manager.c without the ROM copy: both overlays are linked in, only "which one is loaded" is tracked */
void KaleidoManager_LoadOvl(KaleidoMgrOverlay* ovl) { gKaleidoMgrCurOvl = ovl; }
void KaleidoManager_ClearOvl(KaleidoMgrOverlay* ovl) { gKaleidoMgrCurOvl = NULL; }
static void NoMenuPicture(PlayState* play) {}          /* the menu's picture is textures only; its state machine is real */
void* KaleidoManager_GetRamAddr(void* vram) { return (vram == (void*)KaleidoScope_Draw) ? (void*)NoMenuPicture : vram; }
Gfx* Gfx_SetFogWithSync(Gfx* gfx, s32 r, s32 g, s32 b, s32 a, s32 n, s32 f) { return gfx; }
Gfx* Gfx_SetFog2(Gfx* gfx, s32 r, s32 g, s32 b, s32 a, s32 n, s32 f) { return gfx; }
static Lights sNoLights;
Lights* LightContext_NewLights(LightContext* c, GraphicsContext* g) { return &sNoLights; }
Gfx* Gfx_SetFog(Gfx* gfx, s32 r, s32 g, s32 b, s32 a, s32 n, s32 f) { return gfx; }
Gfx* Gfx_SetupDL(Gfx* gfx, u32 i) { return gfx; }
Gfx* Gfx_SetupDL52_NoCD(Gfx* gfx) { return gfx; }
Gfx* Gfx_DrawTexQuad4b(Gfx* gfx, TexturePtr t, s32 fmt, s16 w, s16 h, u16 p) { return gfx; }
/* these two return a structure, so a "return 0" stub would unbalance the stack on i386 */
Vec3s Camera_Update(Camera* camera) { Vec3s v = { 0, 0, 0 }; return v; }
Vec3f Camera_GetQuakeOffset(Camera* camera) { Vec3f v = { 0, 0, 0 }; return v; }
/* libc/fp.s (assembly in the game) */
f32 floorf(f32 x) { s32 i = (s32)x; return (f32)((x < i) ? i - 1 : i); }
f32 ceilf(f32 x) { s32 i = (s32)x; return (f32)((x > i) ? i + 1 : i); }
f32 truncf(f32 x) { return (f32)(s32)x; }
f32 roundf(f32 x) { return nearbyintf(x); }
/* game.c GameState_SetFramerateDivisor, same three assignments as the game's */
void GameState_SetFramerateDivisor(GameState* gameState, s32 divisor) {
    R_UPDATE_RATE = divisor; gameState->framerateDivisor = divisor;
    gFramerateDivisorHalf = divisor / 2.0f; gFramerateDivisorThird = divisor / 3.0f;
}
