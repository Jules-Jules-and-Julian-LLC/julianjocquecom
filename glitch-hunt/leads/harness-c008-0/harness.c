/*
 * Lead c008-0: when a frame's translucent draw list (POLY_XLU) overflows its 0x800-command buffer, the graph thread
 * never submits the frame and never waits for the previous one, so game logic runs unthrottled.
 *
 * REAL game code, compiled unmodified from the decomp (see real_files.txt): graph.c, sched.c, game.c, the arenas,
 * z_actor.c (Actor_UpdateAll / Actor_DrawAll, freeze rules), z_rcp.c, matrix + math, collision, the soft-sprite and
 * trail effect systems with all their overlays, and the actors En_Clear_Tag (explosion burst), En_Bom, En_Hanabi.
 *
 * NOT game code (this file + generated stand-ins, listed by `c008 stubs`):
 *   - the N64 OS and hardware: message queues, timers, video interrupt (59.94 Hz), RSP and RDP task duration. These run
 *     on a VIRTUAL clock. The scheduler thread is the real Sched_ThreadEntry, run as a coroutine with higher priority.
 *   - the CPU cost of one game update. It is a PARAMETER (nobody measured it on a console for this lead).
 *   - the floor: a SYNTHETIC flat floor of a chosen floor type. No ROM scene data is used.
 *   - the Player: a zeroed struct with state flags set by the scenario, no player code runs.
 */
#include "global.h"
#include "scheduler.h"
#include "buffers.h"
#include "regs.h"
#include "sys_cfb.h"
#include "z64effect.h"
#include "z64effect_ss.h"
#include "overlays/actors/ovl_En_Clear_Tag/z_en_clear_tag.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Hanabi/z_en_hanabi.h"
#include <ucontext.h>

extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
extern int atoi(const char*);
extern double atof(const char*);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memmove(void*, const void*, unsigned int);
extern void exit(int);

/* ------------------------------------------------ virtual clock, OS and RCP ------------------------------------ */
#define MS(x) ((u64)((x) * 46875.0)) /* osGetTime() counts at 46.875 MHz */
static u64 gNow;                      /* virtual time */
static double gRspMs = 12, gRdpMs = 30; /* how long the RCP needs for one frame (parameter) */
static double gCpuMs = 20;              /* CPU cost of one game update (parameter) */
static u64 gNextVi, gSpAt, gDpAt, gTimerAt;
static OSTimer* gTimer; static OSMesgQueue* gTimerQ; static OSMesg gTimerMsg;
static OSMesgQueue *gSpQ, *gDpQ; static OSMesg gSpMsg, gDpMsg;
static void *gFbNext, *gFbCur;
static int gFrame; static u32 gTasksStarted, gSwaps, gTimeouts; static u64 gLastSwapAt, gLongestHold; /* how long one picture stayed on screen */

static ucontext_t gGraphCtx, gSchedCtx;
static int gInSched, gSchedAlive;
static void (*gSchedEntry)(void*); static void* gSchedArg;
static char gSchedStack[0x40000];
extern Scheduler gScheduler;
Scheduler gScheduler;

static void SchedTramp(void) { gSchedEntry(gSchedArg); }
static void RunSched(void) { if (gSchedAlive && !gInSched) { gInSched = 1; swapcontext(&gGraphCtx, &gSchedCtx); gInSched = 0; } }

void osCreateMesgQueue(OSMesgQueue* q, OSMesg* m, s32 c) { q->mtQueue = q->fullQueue = NULL; q->validCount = q->first = 0; q->msgCount = c; q->msg = m; }
s32 osSendMesg(OSMesgQueue* q, OSMesg m, s32 f) {
    if (q->validCount >= q->msgCount) { if (f == OS_MESG_NOBLOCK) return -1; printf("HARNESS: blocking send on a full queue\n"); exit(2); }
    q->msg[(q->first + q->validCount) % q->msgCount] = m; q->validCount++;
    if (q == &gScheduler.interruptQueue) RunSched(); /* the scheduler outranks the graph thread */
    return 0;
}
s32 osJamMesg(OSMesgQueue* q, OSMesg m, s32 f) { return osSendMesg(q, m, f); }

static void Post(OSMesgQueue* q, OSMesg m) { if (q != NULL) osSendMesg(q, m, OS_MESG_NOBLOCK); }
static OSScMsg gRetrace = { OS_SC_RETRACE_MSG };
static u64 NextEvent(void) {
    u64 t = gNextVi;
    if (gSpAt && gSpAt < t) t = gSpAt;
    if (gDpAt && gDpAt < t) t = gDpAt;
    if (gTimerAt && gTimerAt < t) t = gTimerAt;
    return t;
}
static void RunEventsUntil(u64 t) {
    while (NextEvent() <= t) {
        u64 e = NextEvent();
        gNow = e;
        if (gSpAt == e) { gSpAt = 0; Post(gSpQ, gSpMsg); }
        else if (gDpAt == e) { gDpAt = 0; Post(gDpQ, gDpMsg); }
        else if (gTimerAt == e) { gTimerAt = 0; gTimeouts++; Post(gTimerQ, gTimerMsg); }
        else { gNextVi = e + MS(16.6833); if (gFbCur != gFbNext) { gFbCur = gFbNext; gSwaps++; if (gLastSwapAt && gFrame > 10 && e - gLastSwapAt > gLongestHold) gLongestHold = e - gLastSwapAt; gLastSwapAt = e; } Post(&gScheduler.interruptQueue, (OSMesg)&gRetrace); }
    }
    if (t > gNow) gNow = t;
}
s32 osRecvMesg(OSMesgQueue* q, OSMesg* m, s32 f) {
    while (q->validCount == 0) {
        if (f == OS_MESG_NOBLOCK) return -1;
        if (gInSched) swapcontext(&gSchedCtx, &gGraphCtx); /* scheduler goes to sleep */
        else RunEventsUntil(NextEvent());                  /* graph thread sleeps until something happens */
    }
    if (m != NULL) *m = q->msg[q->first];
    q->first = (q->first + 1) % q->msgCount; q->validCount--;
    return 0;
}
void osSetEventMesg(OSEvent e, OSMesgQueue* q, OSMesg m) {
    if (e == OS_EVENT_SP) { gSpQ = q; gSpMsg = m; } else if (e == OS_EVENT_DP) { gDpQ = q; gDpMsg = m; }
}
int osSetTimer(OSTimer* t, OSTime cd, OSTime iv, OSMesgQueue* q, OSMesg m) { gTimer = t; gTimerAt = gNow + cd; gTimerQ = q; gTimerMsg = m; return 0; }
int osStopTimer(OSTimer* t) { gTimerAt = 0; return 0; }
OSTime osGetTime(void) { return gNow; }
void osCreateThread(OSThread* t, OSId id, void* e, void* a, void* sp, OSPri p) { gSchedEntry = e; gSchedArg = a; }
void osStartThread(OSThread* t) {
    getcontext(&gSchedCtx); gSchedCtx.uc_stack.ss_sp = gSchedStack; gSchedCtx.uc_stack.ss_size = sizeof(gSchedStack); gSchedCtx.uc_link = NULL;
    makecontext(&gSchedCtx, SchedTramp, 0); gSchedAlive = 1; RunSched();
}
void* osViGetNextFramebuffer(void) { return gFbNext; }
void* osViGetCurrentFramebuffer(void) { return gFbCur; }
void osViSwapBuffer(void* fb) { gFbNext = fb; }
void osSpTaskLoad(OSTask* t) {}
void osSpTaskStartGo(OSTask* t) { gTasksStarted++; gSpAt = gNow + MS(gRspMs); gDpAt = gNow + MS(gRdpMs); }
void osWritebackDCacheAll(void) {}

/* ------------------------------------------------ memory, objects, tables -------------------------------------- */
void* malloc(size_t n) { return calloc(1, n + 64); }
void* ZeldaArena_Malloc(size_t n) { return calloc(1, n + 64); }
void* ZeldaArena_MallocR(size_t n) { return calloc(1, n + 64); }
void ZeldaArena_Free(void* p) {}
void free(void* p) {}
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, unsigned int n) { memmove(d, s, n); }
f32 sqrtf(f32 x) { f32 r; __asm__("sqrtss %1, %0" : "=x"(r) : "x"(x)); return r; }
f32 floorf(f32 x) { return __builtin_floor((double)x); }
f32 ceilf(f32 x) { return -(f32)__builtin_floor(-(double)x); }
f32 truncf(f32 x) { return x < 0 ? -(f32)__builtin_floor(-(double)x) : __builtin_floor((double)x); }
f32 roundf(f32 x) { return x < 0 ? -(f32)__builtin_floor(-(double)x + 0.5) : __builtin_floor((double)x + 0.5); }
f32 nearbyintf(f32 x) { int i; __asm__("cvtss2si %1, %0" : "=r"(i) : "x"(x)); return i; }
f64 nearbyint(f64 x) { int i; __asm__("cvtsd2si %1, %0" : "=r"(i) : "x"(x)); return i; }
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }
static RegEditor sRegs;
RegEditor* gRegEditor = &sRegs;
SaveContext gSaveContext;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
ActorId gMaxActorId = ACTOR_ID_MAX;
extern ActorProfile En_Clear_Tag_Profile, En_Bom_Profile, En_Hanabi_Profile, Object_Kankyo_Profile;
volatile OSTime gIrqMgrRetraceTime = (OSTime)(16.6833 * 46875.0); /* irqmgr.c measures this on the console */
void guPerspectiveF(float mf[4][4], u16* perspNorm, float fovy, float aspect, float n, float f, float scale);
void guLookAtF(float mf[4][4], float, float, float, float, float, float, float, float, float);
void Play_GetScreenPos(PlayState* play, Vec3f* w, Vec3f* s) { /* same arithmetic as z_play.c:1604-1612 */
    f32 invW; Actor_GetProjectedPos(play, w, s, &invW);
    s->x = SCREEN_WIDTH / 2 + s->x * invW * (SCREEN_WIDTH / 2); s->y = SCREEN_HEIGHT / 2 - s->y * invW * (SCREEN_HEIGHT / 2);
}
#define DEFINE_EFFECT_SS(name, _enumValue) extern EffectSsProfile name##_Profile;
#define DEFINE_EFFECT_SS_UNSET(_enumValue)
#include "tables/effect_ss_table.h"
#undef DEFINE_EFFECT_SS
#undef DEFINE_EFFECT_SS_UNSET
#define DEFINE_EFFECT_SS(name, _enumValue) { { 0, 0 }, NULL, NULL, NULL, &name##_Profile, 1 },
#define DEFINE_EFFECT_SS_UNSET(_enumValue) { 0 },
EffectSsOverlay gEffectSsOverlayTable[EFFECT_SS_TYPE_MAX] = {
#include "tables/effect_ss_table.h"
};
static const char* sStubName[512]; static int sStubCount[512], sNumStub;
void Harness_StubHit(const char* n) {
    int i; for (i = 0; i < sNumStub; i++) if (sStubName[i] == n) { sStubCount[i]++; return; }
    if (sNumStub < 512) { sStubName[sNumStub] = n; sStubCount[sNumStub++] = 1; }
}

/* ------------------------------------------------ synthetic floor ---------------------------------------------- */
static Vec3s sVtx[4] = { { -8000, 0, -8000 }, { -8000, 0, 8000 }, { 8000, 0, 8000 }, { 8000, 0, -8000 } };
static CollisionPoly sPoly[2]; static SurfaceType sSurf[1]; static CollisionHeader sHeader;
static WaterBox sWater[1];
static void BuildFloor(PlayState* play, int floorType, int water) {
    int i;
    for (i = 0; i < 2; i++) { sPoly[i].type = 0; sPoly[i].flags_vIA = 0; sPoly[i].flags_vIB = 1 + i; sPoly[i].vIC = 2 + i; sPoly[i].normal.y = 32767; sPoly[i].dist = 0; }
    sSurf[0].data[0] = (floorType & 0x1F) << 13; /* SurfaceType_GetFloorType: data0 >> 13 & 0x1F */
    memset(&sHeader, 0, sizeof(sHeader));
    sHeader.minBounds.x = sHeader.minBounds.z = -8000; sHeader.minBounds.y = -500;
    sHeader.maxBounds.x = sHeader.maxBounds.z = 8000; sHeader.maxBounds.y = 3000;
    sHeader.numVertices = 4; sHeader.vtxList = sVtx; sHeader.numPolygons = 2; sHeader.polyList = sPoly; sHeader.surfaceTypeList = sSurf;
    if (water) { sWater[0].minPos.x = sWater[0].minPos.z = -8000; sWater[0].minPos.y = 5; sWater[0].xLength = sWater[0].zLength = 16000; sWater[0].properties = 0x3F << 13;
                 sHeader.numWaterBoxes = 1; sHeader.waterBoxes = sWater; }
    BgCheck_Allocate(&play->colCtx, play, &sHeader);
}

/* ------------------------------------------------ the game state ----------------------------------------------- */
static GraphicsContext gGfxCtx;
static PlayState* gPlay;
static Player* gPl;
static int gFill;     /* extra POLY_XLU commands per frame, standing in for the rest of a scene */
static int gFillOpa, gSnow, gRain;
static void (*gScenario)(PlayState*, int);
void Graph_Init(GraphicsContext*); void Graph_Update(GraphicsContext*, GameState*);

static void Sim_Main(GameState* s) { /* the calls of Play_UpdateMain / Play_DrawMain that matter here, same order */
    PlayState* play = (PlayState*)s;
    GraphicsContext* gfxCtx = s->gfxCtx;
    int i;
    gSegments[4] = gSegments[5] = gSegments[6] = 0;
    play->gameplayFrames++;
    if (gScenario != NULL) gScenario(play, gFrame);
    CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx);
    CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
    if (!play->haltAllActors) Actor_UpdateAll(play, &play->actorCtx);
    Effect_UpdateAll(play); EffectSs_UpdateAll(play); EffFootmark_Update(play);

    func_8012CF0C(gfxCtx, true, true, 0, 0, 0);
    OPEN_DISPS(gfxCtx);
    gSPSegment(POLY_XLU_DISP++, 0x04, NULL); gSPSegment(POLY_XLU_DISP++, 0x05, NULL); gSPSegment(POLY_XLU_DISP++, 0x02, NULL);
    POLY_OPA_DISP = Gfx_SetFogWithSync(POLY_OPA_DISP, 0, 0, 0, 0, 996, 1000); POLY_XLU_DISP = Gfx_SetFogWithSync(POLY_XLU_DISP, 0, 0, 0, 0, 996, 1000);
    gSPSegment(POLY_XLU_DISP++, 0x01, NULL);
    for (i = 0; i < gFill; i++) { gDPPipeSync(POLY_XLU_DISP++); }
    for (i = 0; i < gFillOpa; i++) { gDPPipeSync(POLY_OPA_DISP++); }
    CLOSE_DISPS(gfxCtx);
    if (play->envCtx.precipitation[PRECIP_RAIN_CUR] != 0) Environment_DrawRain(play, &play->view, gfxCtx); /* z_play.c:1326 */
    Actor_DrawAll(play, &play->actorCtx);
    RunEventsUntil(gNow + MS(gCpuMs)); /* CPU time of this update passes; interrupts and the scheduler run meanwhile */
}
static void Dummy(Actor* a, PlayState* p) {}
static void Sim_Init(GameState* s) {
    PlayState* play = (PlayState*)s;
    s->main = Sim_Main; s->destroy = NULL;
    Matrix_Init(s);
    SkinMatrix_Clear(&play->billboardMtxF);
    gPl = calloc(1, sizeof(Player));
    gPl->actor.id = ACTOR_PLAYER; gPl->actor.category = ACTORCAT_PLAYER; gPl->actor.update = Dummy; gPl->actor.world.pos.x = 5000.0f;
    gPl->actor.flags = ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_UPDATE_DURING_OCARINA; gPl->actor.room = -1;
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &gPl->actor; play->actorCtx.actorLists[ACTORCAT_PLAYER].length = 1;
    play->skyboxId = SKYBOX_NONE;
    { /* a camera 300 units behind and 120 above the scene centre, normal 60 degree view */
        MtxF p, v; u16 n;
        play->cameraPtrs[CAM_ID_MAIN] = &play->mainCamera; play->mainCamera.play = play;
        play->view.eye.x = 0; play->view.eye.y = 120; play->view.eye.z = 300; play->view.at.x = 0; play->view.at.y = 50; play->view.at.z = 0;
        guPerspectiveF(p.mf, &n, 60, 4.0f / 3.0f, 10, 12800, 1);
        guLookAtF(v.mf, 0, 120, 300, 0, 50, 0, 0, 1, 0);
        SkinMatrix_MtxFMtxFMult(&p, &v, &play->viewProjectionMtxF);
    }
    play->envCtx.stormState = STORM_STATE_ON; /* room behaviour flag of rooms with weather */
    if (gRain) { play->envCtx.precipitation[PRECIP_SOS_MAX] = 60; play->envCtx.precipitation[PRECIP_RAIN_CUR] = 60; } /* Song of Storms, full strength */
    LightContext_Init(play, &play->lightCtx);
    EffFootmark_Init(play); Effect_Init(play); EffectSs_InitInfo(play, 100); /* 100: z_play.c:2183 */
    CollisionCheck_InitContext(play, &play->colChkCtx);
}
static char sFb[3][64];
static void Boot(int floorType, int water) {
    extern u16 (*gZBufferLoRes)[SCREEN_WIDTH * SCREEN_HEIGHT];
    u64 stack[64];
    gActorOverlayTable[ACTOR_EN_CLEAR_TAG].profile = &En_Clear_Tag_Profile;
    gActorOverlayTable[ACTOR_EN_BOM].profile = &En_Bom_Profile;
    gActorOverlayTable[ACTOR_OBJECT_KANKYO].profile = &Object_Kankyo_Profile;
    gActorOverlayTable[ACTOR_EN_HANABI].profile = &En_Hanabi_Profile;
    gFramebuffers[0] = sFb[0]; gFramebuffers[1] = sFb[1]; gFbCur = gFbNext = sFb[2];
    gZBufferPtr = calloc(1, 320 * 240 * 2);
    gNow = MS(1); gNextVi = MS(16);
    Sched_Init(&gScheduler, stack, 15, 0, 0, NULL); /* real; starts the real scheduler thread */
    Graph_Init(&gGfxCtx);
    gPlay = calloc(1, sizeof(PlayState));
    GameState_Init(&gPlay->state, Sim_Init, &gGfxCtx); /* real: posts the first "previous frame done" message */
    BuildFloor(gPlay, floorType, water);
    gSaveContext.save.saveInfo.playerData.health = 0x30;
}
typedef struct { int xlu, dropped, opa; double ms; } FrameLog;
static FrameLog Step(void) {
    FrameLog l; u64 t0 = gNow; u32 idx = gGfxCtx.gfxPoolIdx;
    Graph_Update(&gGfxCtx, &gPlay->state); /* real graph.c: update, draw, overflow test, submit or not */
    l.xlu = gGfxCtx.polyXlu.p - gGfxCtx.polyXluBuffer; l.dropped = gGfxCtx.gfxPoolIdx == idx; l.ms = (gNow - t0) / 46875.0; gFrame++;
    l.opa = 0x3380 - ((Gfx*)gGfxCtx.polyOpa.d - gGfxCtx.polyOpa.p); /* commands plus matrices allocated from the tail */
    return l;
}
static int CountSs(void) { int i, n = 0; EffectSs* t = EffectSs_GetTable(); for (i = 0; i < 100; i++) n += t[i].life > -1; return n; }
static int CountTags(void) { int n = 0; Actor* a; for (a = gPlay->actorCtx.actorLists[ACTORCAT_ITEMACTION].first; a; a = a->next) n += a->id == ACTOR_EN_CLEAR_TAG; return n; }

#include "scenarios.inc"
