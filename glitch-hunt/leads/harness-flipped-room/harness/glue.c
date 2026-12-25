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
extern int printf(const char*, ...);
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
/* ZeldaArena_* are the game's own (z_malloc.c + __osMalloc.c); see Glue_InitActors */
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
s32 gLoadDelay, gLoadLeft; /* frames a room takes to come off the cartridge (unknown for the console, so it is a setting) */
s32 osRecvMesg(OSMesgQueue* q, OSMesg* m, s32 f) { if (q == &gPlay.roomCtx.loadQueue && f == OS_MESG_NOBLOCK && gLoadLeft > 0) { gLoadLeft--; return -1; } return 0; }
const u8* gRealAnim; u32 gRealAnimSize;     /* optional: the ROM's decompressed link_animetion file */
extern u8 _link_animetionSegmentRomStart[];
/* Player pose frames. Synthetic: every pose is "root at the skeleton's base position, all joints zero", so an
 * animation never moves the player by itself. With the real file loaded this is the console's own byte copy. */
s32 DmaMgr_RequestAsync(DmaRequest* req, void* ram, uintptr_t vrom, size_t size, UNK_TYPE u, OSMesgQueue* q, void* msg) {
    if (q == &gPlay.roomCtx.loadQueue) gLoadLeft = gLoadDelay;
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
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }

/* ---- camera: the harness aims the camera, the stick is read through the real Lib_GetControlStickData ---- */
s16 Camera_GetInputDirYaw(Camera* c) { return gSim.camYaw; }
s16 Camera_GetCamDirYaw(Camera* c) { return gSim.camYaw; }

/* ---- messages: always idle (the cutscene manager is the real one) ---- */
s32 Cutscene_GetCueChannel(PlayState* p, u16 t) { return -1; }

/* ---- effects ---- */
static u8 sEffBuf[0x400];
void* Effect_GetByIndex(s32 i) { return sEffBuf; }

f32 nearbyintf(f32 x) { int i; __asm__("cvtss2si %1, %0" : "=r"(i) : "x"(x)); return i; }
f64 nearbyint(f64 x) { int i; __asm__("cvtsd2si %1, %0" : "=r"(i) : "x"(x)); return i; }

/* ---- added for c074-0 ---- */
#include "kaleido_manager.h"
KaleidoMgrOverlay gKaleidoMgrOverlayTable[KALEIDO_OVL_MAX];
KaleidoMgrOverlay* gKaleidoMgrCurOvl = &gKaleidoMgrOverlayTable[KALEIDO_OVL_PLAYER_ACTOR];
void* KaleidoManager_GetRamAddr(void* vram) { return vram; } /* Link's code is linked in, not loaded from the cartridge */
/* these return a structure, so a "return 0" stub would unbalance the stack on i386 */
Vec3s Camera_Update(Camera* camera) { Vec3s v = { 0, 0, 0 }; return v; }
Vec3f Camera_GetQuakeOffset(Camera* camera) { Vec3f v = { 0, 0, 0 }; return v; }
f32 floorf(f32 x) { s32 i = (s32)x; return (f32)((x < i) ? i - 1 : i); }
f32 ceilf(f32 x) { s32 i = (s32)x; return (f32)((x > i) ? i + 1 : i); }
f32 truncf(f32 x) { return (f32)(s32)x; }
f32 roundf(f32 x) { return nearbyintf(x); }

/* AM_FIELD_SIZE (the shared block for the flame's code) is the size of Arrow_Fire's code: 0x20F0 on the console */
__asm__(".bss\n.balign 16\n.globl _ovl_Arrow_FireSegmentStart\n_ovl_Arrow_FireSegmentStart: .skip 0x20F0\n.globl _ovl_Arrow_FireSegmentEnd\n_ovl_Arrow_FireSegmentEnd: .skip 16\n.text\n");
/* Camera stand-in. While the real door camera (Camera_Special9, z_camera.c:6727) runs, "camera done" (CAM_STATE_4) is off; it comes
 * back on update timer1 + (timer2 - 1) + (timer3 - 1). For a sliding door that is 12 + 14 + 9 = 35. gDoorCam overrides it. */
s32 gDoorCam, gDoorCamLeft;
Camera* Play_GetCamera(PlayState* play, s16 camId) { return &play->mainCamera; }
s32 Camera_ChangeDoorCam(Camera* c, Actor* d, s16 i, f32 a, s16 t1, s16 t2, s16 t3) { gDoorCamLeft = gDoorCam ? gDoorCam : t1 + t2 + t3 - 2; gPlay.mainCamera.stateFlags &= ~CAM_STATE_4; return -1; }
void Glue_CameraTick(void) { if (gDoorCamLeft > 0) gDoorCamLeft--; if (gDoorCamLeft == 0) gPlay.mainCamera.stateFlags |= CAM_STATE_4; }
/* ---- overlay loading. The allocation (which block, which size, which end of the heap) is done by the game's own
 * Actor_LoadOverlay; only the copy from the cartridge is replaced: Overlay_Load points the profile at native code. */
#define FAKE_VRAM(id) (0x40000000u + (u32)(id) * 0x20000u)
typedef struct { s16 id; u32 ovl, inst; u8 type; const char* name; } OvlInfo;
static OvlInfo sInfo[] = {
#include "overlays.inc"
};
static ActorProfile* sProf[ACTOR_ID_MAX];
static ActorProfile sDummy[ACTOR_ID_MAX];
static u32 sInst[ACTOR_ID_MAX], sOvl[ACTOR_ID_MAX];
static const char* sName[ACTOR_ID_MAX];
size_t Overlay_Load(uintptr_t a, uintptr_t b, void* vs, void* ve, void* ram) {
    s32 id = ((u32)vs - 0x40000000u) / 0x20000u;
    gActorOverlayTable[id].profile = (ActorProfile*)((u32)sProf[id] + ((u32)vs - (u32)ram));
    return 0;
}
static void Dummy_Update(Actor* a, PlayState* p) {}
const char* Glue_ActorName(s32 id) { return (id >= 0 && id < ACTOR_ID_MAX && sName[id]) ? sName[id] : "?"; }
u32 Glue_InstSize(s32 id) { return sInst[id]; }
u32 Glue_OvlSize(s32 id) { return sOvl[id]; }
s32 gGlueOverlays = 1; /* 0: no overlay allocations at all */
#define REALACT(X) X(Player) X(En_Arrow) X(Arrow_Light) X(Door_Shutter) X(Bg_Ikana_Rotaryroom) X(Bg_Ikana_Block)
#define DECL(n) extern ActorProfile n##_Profile;
REALACT(DECL)
void Glue_InitActors(void) {
    u32 i;
    for (i = 0; i < ARRAY_COUNT(sInfo); i++) {
        s32 id = sInfo[i].id; ActorProfile* d = &sDummy[id]; ActorOverlay* o = &gActorOverlayTable[id];
        /* any actor whose code is not compiled in: right sizes, does nothing */
        d->id = id; d->type = ACTORCAT_PROP; d->flags = ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
        d->objectId = GAMEPLAY_KEEP; d->instanceSize = sInfo[i].inst; d->init = d->destroy = d->update = d->draw = Dummy_Update;
        sProf[id] = d; sInst[id] = sInfo[i].inst; sOvl[id] = sInfo[i].ovl; sName[id] = sInfo[i].name;
        memset(o, 0, sizeof(*o));
        o->profile = d; o->allocType = sInfo[i].type;
        if (sInfo[i].ovl != 0 && gGlueOverlays) { o->vramStart = (void*)FAKE_VRAM(id); o->vramEnd = (void*)(FAKE_VRAM(id) + sInfo[i].ovl); }
    }
#define PUT(n) { s32 id = n##_Profile.id; if (n##_Profile.instanceSize != sInst[id]) printf("SIZE MISMATCH %s native 0x%X console 0x%X\n", #n, n##_Profile.instanceSize, sInst[id]); \
        sProf[id] = &n##_Profile; if (gActorOverlayTable[id].vramStart == NULL) gActorOverlayTable[id].profile = &n##_Profile; }
    REALACT(PUT)
}
void Glue_SetCategory(s32 id, s32 cat) { sDummy[id].type = cat; }
