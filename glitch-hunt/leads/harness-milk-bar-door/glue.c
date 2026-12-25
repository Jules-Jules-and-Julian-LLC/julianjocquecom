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
extern int gOvlLoads; extern s32 sDoorIsMilkBarMember;
size_t Overlay_Load(uintptr_t a, uintptr_t b, void* c, void* d, void* e) { gOvlLoads++; sDoorIsMilkBarMember = false; return 0; }
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }

/* ---- camera: the harness aims the camera, the stick is read through the real Lib_GetControlStickData ---- */
s16 Camera_GetInputDirYaw(Camera* c) { return gSim.camYaw; }
s16 Camera_GetCamDirYaw(Camera* c) { return gSim.camYaw; }
Camera* Play_GetCamera(PlayState* play, s16 id) { return play->cameraPtrs[(id == CAM_ID_NONE) ? play->activeCamId : id]; }
/* sub-camera bookkeeping the real cutscene manager calls (same effect as z_play.c:1614-1656, no camera motion) */
s16 Play_CreateSubCamera(PlayState* play) { play->cameraPtrs[1] = &play->subCameras[0]; return 1; }
s16 Play_GetActiveCamId(PlayState* play) { return play->activeCamId; }
s32 Play_ChangeCameraStatus(PlayState* play, s16 id, s16 st) { if (st == CAM_STATUS_ACTIVE) play->activeCamId = id; return 0; }
void Play_ClearCamera(PlayState* play, s16 id) { if (id > 0) play->cameraPtrs[id] = NULL; }

s32 Cutscene_GetCueChannel(PlayState* p, u16 t) { return -1; }
void Play_AssignPlayerCsIdsFromScene(PlayState* p, s32 csId) {
    s32 i; for (i = 0; i < PLAYER_CS_ID_MAX; i++) p->playerCsIds[i] = CS_ID_NONE;
}
s16 Play_GetOriginalSceneId(s16 id) { return id; }

/* ---- text box: a small stand-in that types for 8 frames and then waits. Closing, its countdown and the state the player code
 * reads are the game's own Message_CloseTextbox / Message_GetState / Message_ShouldAdvance (extracted at build time, see build.sh). */
extern bool Message_ShouldAdvance(PlayState*); extern void Message_CloseTextbox(PlayState*);
int gTextShown;
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) {
    MessageContext* m = &p->msgCtx; m->currentTextId = id; m->msgLength = 1; m->msgMode = MSGMODE_TEXT_DISPLAYING; m->stateTimer = 8;
    m->textboxEndType = TEXTBOX_ENDTYPE_DEFAULT; m->nextTextId = 0xFFFF; m->ocarinaMode = OCARINA_MODE_END; gTextShown = id;
}
void Message_ContinueTextbox(PlayState* p, u16 id) { Message_StartTextbox(p, id, NULL); }
void Glue_MsgTick(PlayState* p) {   /* stands in for Message_Update; the closing case mirrors z_message.c:5765-5846 */
    MessageContext* m = &p->msgCtx;
    if (m->msgMode == MSGMODE_TEXT_DISPLAYING) { if (--m->stateTimer <= 0) m->msgMode = MSGMODE_TEXT_DONE; }
    else if (m->msgMode == MSGMODE_TEXT_DONE) { if (Message_ShouldAdvance(p)) Message_CloseTextbox(p); }
    else if (m->msgMode == MSGMODE_TEXT_CLOSING) { if (--m->stateTimer == 0) { m->msgLength = 0; m->msgMode = MSGMODE_NONE; m->currentTextId = 0; } }
}
int gAButton;   /* what the game asks the A button icon to say */
void Interface_SetAButtonDoAction(PlayState* p, u16 a) { gAButton = a; }
/* overlay loader: only counts, and clears the flag as the real one does with a freshly loaded overlay's zero-initialised data
 * (loadfragment2.c: bzero of bssSize). Used by the "reload" test only. */
int gOvlLoads;

/* ---- effects ---- */
static u8 sEffBuf[0x400];
void* Effect_GetByIndex(s32 i) { return sEffBuf; }

f32 nearbyintf(f32 x) { int i; __asm__("cvtss2si %1, %0" : "=r"(i) : "x"(x)); return i; }
f64 nearbyint(f64 x) { int i; __asm__("cvtsd2si %1, %0" : "=r"(i) : "x"(x)); return i; }
s32 Health_ChangeBy(PlayState* p, s16 a) { gSim.damage -= a; return 1; }  /* health is not modelled; damage is counted */
void* KaleidoManager_GetRamAddr(void* vram) { return vram; }   /* the player overlay is linked in, not relocated */
