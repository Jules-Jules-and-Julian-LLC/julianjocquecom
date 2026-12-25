/*
 * When does Epona jump a fence, and how can she get over one she should refuse?
 *
 * REAL game code, compiled unmodified from the decomp (build.sh): z_en_horse.c (all of Epona), z_bg_umajump.c (the fence object),
 * z_actor.c, z_bgcheck.c, z_bg_collect.c, z_bg_item.c, z_collision_check.c, z_skelanime.c, z_horse.c, maths files.
 *
 * NOT game code:
 *   - every mesh here is SYNTHETIC (flat or sloped ground, box or plane fences). No ROM scene data is used anywhere.
 *   - the height curve of the two jump animations is SYNTHETIC (it lives in the ROM). It only matters after take-off;
 *     nothing about whether a jump is accepted depends on it. Tests that depend on it say so.
 *   - drawing, sound, rumble and memory are stand-ins (tools/autostub.py and below).
 */
#include "global.h"
#include "z64horse.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"
#include "overlays/actors/ovl_Bg_Umajump/z_bg_umajump.h"
#include "assets/objects/object_horse_link_child/object_horse_link_child.h"
#include "assets/objects/object_umajump/object_umajump.h"

extern int printf(const char*, ...);
extern int sscanf(const char*, const char*, ...);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern int strcmp(const char*, const char*);

/* real z_en_horse.c */
void EnHorse_Init(Actor*, PlayState*);
void EnHorse_Update(Actor*, PlayState*);
void EnHorse_StartGalloping(EnHorse*);
void EnHorse_StartWalking(EnHorse*);
void EnHorse_StartTrotting(EnHorse*);
void EnHorse_UpdateBgCheckInfo(EnHorse*, PlayState*);
void EnHorse_CheckFloors(EnHorse*, PlayState*);
void EnHorse_LowJumpInit(EnHorse*, PlayState*);
void EnHorse_HighJumpInit(EnHorse*, PlayState*);
/* real z_bg_umajump.c */
void BgUmajump_Init(Actor*, PlayState*);
void BgUmajump_Update(Actor*, PlayState*);

/* ---- stand-ins ---- */
SaveContext gSaveContext;
RegEditor* gRegEditor;
f32 gFramerateDivisorHalf = 1.5f, gFramerateDivisorThird = 1.0f; /* game.c:36-37 with divisor 3 = 20 updates a second */
uintptr_t gSegments[NUM_SEGMENTS];
static u8 sArena[0x180000];
static u32 sArenaPos;
static void* grab(u32 n) {
    void* p = &sArena[sArenaPos];
    n = (n + 31) & ~15;
    if (sArenaPos + n > sizeof(sArena)) { printf("arena full\n"); __builtin_trap(); }
    sArenaPos += n;
    return memset(p, 0, n);
}
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t m) { return grab(n); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return grab(n); }
void* ZeldaArena_Malloc(size_t n) { return calloc(1, n + 16); }
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
f32 Rand_ZeroOne(void) { return 0.5f; }
f32 Rand_CenteredFloat(f32 s) { return 0.0f; }
f32 Rand_ZeroFloat(f32 s) { return 0.0f; }
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }

/* ---- synthetic animations: only the root height curve matters ---- */
#define FR 64
static s16 sData[9][FR + 2];
static JointIndex sIdx[2] = { { 0, 1, 0 }, { 0, 0, 0 } };
#define AN(sym) AnimationHeader sym
AN(gEponaIdleAnim); AN(gEponaWhinnyAnim); AN(object_horse_link_child_Anim_005F64); AN(object_horse_link_child_Anim_004DE8);
AN(gEponaWalkAnim); AN(gEponaTrotAnim); AN(gEponaGallopAnim); AN(object_horse_link_child_Anim_0035B0);
AN(object_horse_link_child_Anim_003D38);
SkeletonHeader gEponaSkel;
static StandardLimb sLimb;
static void* sLimbs[1] = { &sLimb };
static void setAnim(AnimationHeader* a, int slot, int frames, f32 peakUnits) {
    int i;
    a->common.frameCount = frames; a->frameData = sData[slot]; a->jointIndices = sIdx; a->staticIndexMax = 1;
    for (i = 0; i < FR; i++) { /* half sine: up to the peak in the middle, back to 0 at the last frame */
        f32 t = (f32)i / (frames - 1);
        sData[slot][1 + i] = (t > 1.0f) ? 0 : (s16)(peakUnits / 0.00648f * Math_SinS((s16)(t * 0x7FFF)));
    }
}
static f32 sPeakLow = 50.0f, sPeakHigh = 95.0f; /* units; SYNTHETIC */
static void setAnims(void) {
    setAnim(&gEponaIdleAnim, 0, 40, 0); setAnim(&gEponaWhinnyAnim, 1, 40, 0);
    setAnim(&object_horse_link_child_Anim_005F64, 2, 45, 0); setAnim(&object_horse_link_child_Anim_004DE8, 3, 40, 0);
    setAnim(&gEponaWalkAnim, 4, 24, 0); setAnim(&gEponaTrotAnim, 5, 16, 0); setAnim(&gEponaGallopAnim, 6, 12, 0);
    setAnim(&object_horse_link_child_Anim_0035B0, 7, 34, sPeakLow);
    setAnim(&object_horse_link_child_Anim_003D38, 8, 44, sPeakHigh);
    gEponaSkel.limbCount = 1; gEponaSkel.segment = sLimbs;
}
void Skin_Init(GameState* g, Skin* skin, SkeletonHeader* s, AnimationHeader* a) { SkelAnime_InitSkin(g, &skin->skelAnime, s, a); }

/* ---- synthetic meshes ---- */
#define MAXV 200
#define MAXP 200
typedef struct { Vec3s v[MAXV]; CollisionPoly p[MAXP]; int nv, np; } Mesh;
static Mesh sScene, sObjA, sObjB;
static Mesh* M = &sScene;
static SurfaceType sSurf[3] = { { SURFACETYPE0(0, 0, 0, 0, 0, 0, 0, 0), 0 },    /* plain */
                                { SURFACETYPE0(0, 0, 0, 0, 0, 0, 0, 1u), 0 },   /* "no horses" */
                                { SURFACETYPE0(0, 0, FLOOR_TYPE_7, 0, 0, 0, 0, 0), 0 } };
static CollisionHeader sHeader;
CollisionHeader object_umajump_Colheader_001438, object_umajump_Colheader_001558;
static int sType; /* surface used for the next polygons */
static f32 rnd(f64 d) { return (d < 0) ? (int)(d - 0.5) : (int)(d + 0.5); }
static int V(f32 x, f32 y, f32 z) { Vec3s* v = &M->v[M->nv]; v->x = rnd(x); v->y = rnd(y); v->z = rnd(z); return M->nv++; }
static void tri(int a, int b, int c) {
    CollisionPoly* p = &M->p[M->np++];
    Vec3s *A = &M->v[a], *B = &M->v[b], *C = &M->v[c];
    f64 ux = B->x - A->x, uy = B->y - A->y, uz = B->z - A->z, vx = C->x - A->x, vy = C->y - A->y, vz = C->z - A->z;
    f64 nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = __builtin_sqrt(nx * nx + ny * ny + nz * nz);
    p->type = sType; p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx / l * 32767.0); p->normal.y = (s16)(ny / l * 32767.0); p->normal.z = (s16)(nz / l * 32767.0);
    p->dist = rnd(-(nx * A->x + ny * A->y + nz * A->z) / l);
}
#define X 1500
static int sHalfW = X;
static void quad(int a, int b, int c, int d) { tri(a, b, c); tri(a, c, d); }
static void ground(f32 y0, f32 z0, f32 y1, f32 z1) { quad(V(-X, y0, z0), V(-X, y1, z1), V(X, y1, z1), V(X, y0, z0)); }
static void front(f32 z, f32 y0, f32 y1) { int w = sHalfW; quad(V(-w, y0, z), V(-w, y1, z), V(w, y1, z), V(w, y0, z)); }  /* faces -z: towards her */
static void back(f32 z, f32 y0, f32 y1) { int w = sHalfW; quad(V(-w, y0, z), V(w, y0, z), V(w, y1, z), V(-w, y1, z)); }   /* faces +z */
static void top(f32 y, f32 z0, f32 z1) { int w = sHalfW; quad(V(-w, y, z0), V(-w, y, z1), V(w, y, z1), V(w, y, z0)); }
/* a fence with its front face at z: thickness t (0 = a bare two-sided sheet), with or without a solid top */
static void fence(f32 z, f32 t, f32 base, f32 h, int hasTop) {
    front(z, base, h); back(z + t, base, h);
    if (hasTop && t > 0) top(h, z, z + t);
}

static PlayState* play;
static Player* pl;
static EnHorse* ho;
static void header(CollisionHeader* h, Mesh* m) {
    int i;
    memset(h, 0, sizeof(*h));
    h->minBounds.x = h->minBounds.y = h->minBounds.z = 32000; h->maxBounds.x = h->maxBounds.y = h->maxBounds.z = -32000;
    for (i = 0; i < m->nv; i++) {
        h->minBounds.x = MIN(h->minBounds.x, m->v[i].x); h->maxBounds.x = MAX(h->maxBounds.x, m->v[i].x);
        h->minBounds.y = MIN(h->minBounds.y, m->v[i].y); h->maxBounds.y = MAX(h->maxBounds.y, m->v[i].y);
        h->minBounds.z = MIN(h->minBounds.z, m->v[i].z); h->maxBounds.z = MAX(h->maxBounds.z, m->v[i].z);
    }
    h->numVertices = m->nv; h->vtxList = m->v; h->numPolygons = m->np; h->polyList = m->p; h->surfaceTypeList = sSurf;
}
static void begin(void) { M = &sScene; M->nv = M->np = 0; sType = 0; sHalfW = X; memset(M->p, 0, sizeof(M->p)); }
static void commit(void) { /* hand the mesh to the real loader */
    header(&sHeader, &sScene);
    sArenaPos = 0;
    memset(&play->colCtx, 0, sizeof(play->colCtx));
    BgCheck_Allocate(&play->colCtx, play, &sHeader);
}

static void horse(f32 x, f32 y, f32 z, s16 yaw, f32 speed) { /* real init, then "Link is riding and galloping" */
    static u8 once;
    if (!once) {
        once = 1;
        ho->actor.id = ACTOR_EN_HORSE; ho->actor.category = ACTORCAT_BG; ho->actor.params = ENHORSE_PARAMS(ENHORSE_PARAM_4000, ENHORSE_0);
        ho->actor.update = EnHorse_Update;
        EnHorse_Init(&ho->actor, play);
        ho->actor.update(&ho->actor, play); /* real wait-for-object step: loads the skeleton, switches to EnHorse_Update */
    }
    ho->actor.child = &pl->actor; pl->rideActor = &ho->actor; pl->stateFlags1 = PLAYER_STATE1_800000;
    ho->playerControlled = true; ho->stateFlags = ENHORSE_DRAW; ho->unk_1EC = 0; ho->postDrawFunc = NULL;
    ho->noInputTimer = 0; ho->noInputTimerMax = 0; ho->numBoosts = 6; ho->boostTimer = 0; ho->boostRegenTime = 0;
    ho->actor.world.pos.x = x; ho->actor.world.pos.y = y; ho->actor.world.pos.z = z;
    ho->actor.world.rot.y = ho->actor.shape.rot.y = yaw; ho->actor.shape.rot.x = 0;
    ho->actor.velocity.x = ho->actor.velocity.y = ho->actor.velocity.z = 0.0f; ho->actor.gravity = -3.5f; ho->actor.speed = speed;
    ho->actor.terminalVelocity = -20.0f;
    ho->actor.bgCheckFlags = BGCHECKFLAG_GROUND; ho->actor.floorBgId = ho->actor.wallBgId = BGCHECK_SCENE;
    ho->actor.floorPoly = ho->actor.wallPoly = NULL; ho->actor.prevPos = ho->lastPos = ho->actor.world.pos;
    ho->yFront = ho->yBack = y; ho->unk_3E8 = 0.0f;
    ho->curStick.x = ho->lastStick.x = 0; ho->curStick.z = ho->lastStick.z = 60;
    memset(play->state.input, 0, sizeof(play->state.input));
    EnHorse_StartGalloping(ho);
}

/* one 1/20 s: same order as Actor_UpdateAll (z_actor.c:2626, 2651, 2743, 2791) and EnHorse_Draw (z_en_horse.c:4722) */
static Actor* sFence;
static void (*sPropHook)(void);
static void step(int pressA, int sx, int sy) {
    Input* in = &play->state.input[0];
    in->press.button = pressA ? BTN_A : 0; in->rel.stick_x = in->cur.stick_x = sx; in->rel.stick_y = in->cur.stick_y = sy;
    ho->actor.prevPos = ho->actor.world.pos;
    ho->actor.update(&ho->actor, play);
    DynaPoly_UpdateContext(play, &play->colCtx.dyna);
    if (sFence != NULL) sFence->update(sFence, play);
    if (sPropHook != NULL) sPropHook();
    DynaPoly_UpdateBgActorTransforms(play, &play->colCtx.dyna);
    ho->stateFlags |= ENHORSE_DRAW;
    if (ho->postDrawFunc != NULL) ho->postDrawFunc(ho, play);
}

/* a single decision: horse standing at this spot on her real floor with her real tilt, moving at this speed. 0 no, 1 low, 2 high */
static int sBrake;
static f32 sLag; /* in motion she still has the tilt of the spot she was at one update ago, this many units back; 0 = standing still */
static int decide(f32 x, f32 yGuess, f32 z, s16 yaw, f32 speed) {
    s16 tilt = 0;
    if (sLag > 0.0f) {
        CollisionPoly* fl; s32 bg; Vec3f q; f32 y;
        q.x = x - sLag * Math_SinS(yaw); q.y = yGuess + 60.0f; q.z = z - sLag * Math_CosS(yaw);
        y = BgCheck_EntityRaycastFloor3(&play->colCtx, &fl, &bg, &q);
        if (y == BGCHECK_Y_MIN) return 0;
        horse(q.x, y, q.z, yaw, 0.0f); EnHorse_UpdateBgCheckInfo(ho, play); EnHorse_CheckFloors(ho, play); tilt = ho->actor.shape.rot.x;
    }
    horse(x, yGuess, z, yaw, 0.0f);
    EnHorse_UpdateBgCheckInfo(ho, play); /* finds the floor */
    EnHorse_CheckFloors(ho, play);       /* sets the tilt */
    if (sLag > 0.0f) ho->actor.shape.rot.x = tilt;
    ho->actor.world.pos.x = x; ho->actor.world.pos.z = z; ho->actor.prevPos = ho->lastPos = ho->actor.world.pos;
    ho->stateFlags = ENHORSE_DRAW; EnHorse_StartGalloping(ho); ho->postDrawFunc = NULL;
    ho->actor.velocity.y = 0.0f; ho->actor.speed = speed;
    EnHorse_UpdateBgCheckInfo(ho, play);
    sBrake = (ho->stateFlags & ENHORSE_FORCE_REVERSING) ? 1 : 0;
    return (ho->postDrawFunc == EnHorse_LowJumpInit) ? 1 : (ho->postDrawFunc == EnHorse_HighJumpInit) ? 2 : 0;
}
static const char* JN[] = { "no", "low", "high" };
#define DEG(d) ((s16)((d) * (65536.0f / 360.0f)))
#define SIN(d) Math_SinS(DEG(d))
#define COS(d) Math_CosS(DEG(d))
static f32 tand(f32 d) { return SIN(d) / COS(d); }

/* ================================================================== */
static void t1(void) {
    static f32 sp[] = { 8.0f, 8.1f, 10.0f, 12.7f, 12.8f, 13.0f, 13.7f, 13.8f, 13.9f, 14.5f, 15.0f };
    int i, d, h;
    printf("T1 flat ground, solid fence 10 thick, straight on. Heights 1..80, distances 20..260, every whole unit.\n");
    printf("   speed | jump | fence heights taken | distances taken\n");
    for (i = 0; i < ARRAY_COUNT(sp); i++) {
        int hm = 999, hM = 0, dm = 999, dM = 0, kind = 0, n = 0;
        for (h = 1; h <= 80; h++) {
            begin(); ground(0, -1200, 0, 1200); fence(0, 10, 0, h, 1); commit();
            for (d = 20; d <= 260; d++) {
                int r = decide(3, 0, -d, 0, sp[i]);
                if (r) { n++; kind = r; hm = MIN(hm, h); hM = MAX(hM, h); dm = MIN(dm, d); dM = MAX(dM, d); }
            }
        }
        if (n) printf("   %5.1f | %-4s | %2d to %2d             | %3d to %3d   (%d accepted of %d)\n", sp[i], JN[kind], hm, hM, dm, dM, n, 80 * 241);
        else printf("   %5.1f | none | -                   | -\n", sp[i]);
    }
}
static void t2(void) {
    int a;
    printf("T2 angle. Fence 30 tall, 10 thick, speed 14.5. Angle off straight-on; 190 units away along her nose, then 100 units (too close).\n");
    begin(); ground(0, -1200, 0, 1200); fence(0, 10, 0, 30, 1); commit();
    { int last = -9, lb = -9;
      for (a = 0; a <= 85; a++) {
        int r = decide(3 - 190 * SIN(a), 0, -190 * COS(a), DEG(a), 14.5f), b;
        decide(3 - 100 * SIN(a), 0, -100 * COS(a), DEG(a), 14.5f); b = sBrake;
        if (r != last || b != lb) printf("   from %2d degrees: jump %-4s | too close: %s\n", a, JN[r], b ? "brakes and backs up" : "no reaction");
        last = r; lb = b;
      } }
    /* a perfectly jumpable fence, straight on, but the ground where she should land is wrong */
    { int i, r; static const char* n[] = { "fine", "80 lower", "marked \"no horses\"", "missing" };
      for (i = 0; i < 4; i++) {
        begin(); ground(0, -1200, 0, 150); fence(0, 10, 0, 30, 1);
        if (i == 1) sType = 0;
        if (i == 2) sType = 1;
        if (i != 3) ground(i == 1 ? -80 : 0, 150, i == 1 ? -80 : 0, 1200);
        commit(); r = decide(3, 0, -190, 0, 14.5f);
        printf("   straight on, landing ground %s: jump %s, %s\n", n[i], JN[r], sBrake ? "brakes and backs up" : "no reaction");
      } }
}
static void t3(void) {
    int t, a;
    printf("T3 thin fences with a solid top, 40 tall, speed 14.5, 190 units along her nose: angles at which she jumps\n");
    for (t = 0; t <= 8; t++) {
        int lo = -1, hi = -1;
        begin(); ground(0, -1200, 0, 1200); fence(0, t, 0, 40, 1); commit();
        for (a = 0; a <= 70; a++) if (decide(3 - 190 * SIN(a), 0, -190 * COS(a), DEG(a), 14.5f)) { if (lo < 0) lo = a; hi = a; }
        if (lo < 0) printf("   %d thick: never\n", t); else printf("   %d thick: %d to %d degrees%s\n", t, lo, hi, lo ? "  (head-on she refuses)" : "");
    }
}
/* uniform hill, straight on, fence at z=0. slope > 0: she climbs */
static void hill(f32 deg, f32 t, f32 h, int hasTop, int dig) {
    f32 k = tand(deg);
    begin(); ground(-900 * k, -900, 900 * k, 900); fence(0, t, -dig, h, hasTop); commit();
}
static void t4(void) {
    static f32 sp[] = { 10.0f, 13.0f, 14.5f };
    int s, i, d, dig;
    printf("T4 climbing towards a 100-tall fence with NO solid top (a bare sheet). On the flat she always refuses it. Distances at which she jumps:\n");
    for (dig = 0; dig <= 20; dig += 10) {
        printf("   sheet reaches %d units below the ground\n   slope |  speed 10  |  speed 13  | speed 14.5\n", dig);
        for (s = 0; s <= 30; s += 2) {
            printf("   %3d   |", s);
            hill(s, 0, 100, 0, dig);
            for (i = 0; i < 3; i++) {
                int lo = 0, hi = 0, n = 0;
                for (d = 60; d <= 240; d++) if (decide(3, -d * tand(s), -d, 0, sp[i])) { if (!lo) lo = d; hi = d; n++; }
                if (n) printf(" %3d to %3d%c|", lo, hi, n == hi - lo + 1 ? ' ' : '*'); else printf("     -      |");
            }
            printf("\n");
        }
    }
}
static void t5(void) {
    static f32 sp[] = { 10.0f, 13.0f, 14.5f };
    int s, i, d, h, p;
    printf("T5 coming DOWN towards a solid fence 10 thick: tallest fence she takes (flat limits 25, 46, 72)\n   a) even slope\n   slope | speed 10 | speed 13 | speed 14.5\n");
    for (s = 0; s <= 20; s += 2) {
        int best[3] = { 0, 0, 0 };
        for (h = 10; h <= 200; h++) {
            hill(-s, 10, h, 1, 10);
            for (i = 0; i < 3; i++) for (d = 80; d <= 230; d += 5) if (decide(3, d * tand(s), -d, 0, sp[i])) best[i] = h;
        }
        printf("   %3d   |  %3d     |  %3d     |  %3d\n", s, best[0], best[1], best[2]);
    }
    printf("   b) from a flat bank this much higher than the ground at the fence (ramp 60 long, fence 100 past its foot)\n   bank  | speed 10 | speed 13 | speed 14.5\n");
    for (p = 0; p <= 60; p += 10) {
        int best[3] = { 0, 0, 0 };
        for (h = 10; h <= 200; h++) {
            begin(); ground(p, -900, p, -160); ground(p, -160, 0, -100); ground(0, -100, 0, 900); fence(0, 10, 0, h, 1); commit();
            for (i = 0; i < 3; i++) for (d = 80; d <= 230; d += 5) if (decide(3, d > 160 ? p : 0, -d, 0, sp[i])) best[i] = h;
        }
        printf("   %3d   |  %3d     |  %3d     |  %3d\n", p, best[0], best[1], best[2]);
    }
}

/* ---- whole rides ---- */
typedef struct { int jumps, over, cancelled, frames; f32 z, y, maxY; int kind; f32 takeoffZ, landZ, takeoffSpeed; } Ride;
static int sTrace;
static f32 sAng; /* heading, degrees off straight-on; the start point is moved so that her line still crosses the fence near x=0 */
static int sStick = 60;
static Ride ride(f32 z0, f32 y0, f32 speed, int boostAtFrame, f32 goalZ, int maxF) {
    Ride r;
    int f, was = 0;
    memset(&r, 0, sizeof(r)); r.maxY = -9999;
    horse(3 + z0 * tand(sAng), y0, z0, DEG(sAng), speed);
    play->interfaceCtx.aButtonDoActionDelayed = DO_ACTION_FASTER;
    for (f = 0; f < maxF; f++) {
        int j;
        f32 spd;
        step(f == boostAtFrame, 0, sStick);
        j = (ho->stateFlags & ENHORSE_JUMPING) != 0; spd = ho->actor.speed;
        if (ho->action == ENHORSE_ACTION_LOW_JUMP || ho->action == ENHORSE_ACTION_HIGH_JUMP) {
            if (!was) { r.jumps++; r.kind = (ho->action == ENHORSE_ACTION_LOW_JUMP) ? 1 : 2; r.takeoffZ = ho->actor.world.pos.z; r.takeoffSpeed = spd; }
            was = 1;
        } else if (was) { was = 0; r.landZ = ho->actor.world.pos.z; if (ho->action == ENHORSE_ACTION_MOUNTED_REARING) r.cancelled++; }
        r.maxY = MAX(r.maxY, ho->actor.world.pos.y);
        if (sTrace) printf("   f%03d z=%8.2f y=%7.2f speed=%5.2f act=%2d %s%s\n", f, ho->actor.world.pos.z, ho->actor.world.pos.y, spd, ho->action, j ? "AIR " : "", (ho->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? "WALL" : "");
        if (ho->actor.world.pos.z > goalZ && !was) { r.over = 1; break; }
    }
    r.frames = f; r.z = ho->actor.world.pos.z; r.y = ho->actor.world.pos.y;
    return r;
}
static void t6(void) { /* carrot timing */
    static int hs[] = { 25, 40, 46, 50, 60, 72 };
    int i, z;
    printf("T6 a whole approach at gallop 8.0, stick held forward, ONE carrot pressed this far before the fence (solid, 10 thick, flat).\n");
    printf("   height | carrot distances after which she ends up on the far side (in units; seconds before she would reach the fence)\n");
    for (i = 0; i < ARRAY_COUNT(hs); i++) {
        int in = 0, lo = 0; f32 sLo = 0;
        begin(); ground(0, -4000, 0, 2500); fence(0, 10, 0, hs[i], 1); commit();
        printf("   %3d    |", hs[i]);
        for (z = 40; z <= 3400; z += 4) {
            Ride r = ride(-z, 0, 8.0f, 0, 60, 400);
            int ok = r.over && r.jumps;
            if (ok && !in) { in = 1; lo = z; }
            if ((!ok || z + 4 > 3400) && in) { in = 0; printf(" %d to %d;", lo, z - 4); }
        }
        printf("\n");
    }
    { /* how long is that in seconds: free run after the press */
        int f, d; static int ds[] = { 200, 400, 600, 800, 1000, 1200 };
        begin(); ground(0, -4000, 0, 4000); commit();
        for (d = 0; d < ARRAY_COUNT(ds); d++) {
            horse(3, 0, -ds[d], 0, 8.0f); play->interfaceCtx.aButtonDoActionDelayed = DO_ACTION_FASTER;
            for (f = 0; ho->actor.world.pos.z < 0; f++) step(f == 0, 0, 60);
            printf("   pressing %4d units before = %.2f s before reaching it, speed there %.2f\n", ds[d], f / 20.0f, ho->actor.speed);
        }
        horse(3, 0, -3500, 0, 8.0f);
        { int hi = 0, first = -1, f128 = 0; for (f = 0; f < 200; f++) { step(f == 0, 0, 60); if (ho->actor.speed > 13.8f) { hi++; if (first < 0) first = f; } if (ho->actor.speed >= 12.8f) f128++; }
          printf("   after one carrot: speed over 13.8 from %.2f s to %.2f s (%d updates); 12.8 or more for %.2f s\n", first / 20.0f, (first + hi) / 20.0f, hi, f128 / 20.0f); }
    }
}
static void t7(void) { /* only the first wall is judged */
    int gap, h2, s, kind;
    static const char* kn[] = { "every face marked \"no horses\", top included", "sides marked, top plain", "bare sheet, marked, no top" };
    printf("T7 a legal 30-tall fence, then a forbidden one this far behind it. One carrot about 900 units out, 23 start positions 1 unit apart:\n   how often she ends up beyond BOTH. (Depends on the SYNTHETIC jump curve, peak %.0f.)\n", sPeakHigh);
    for (kind = 0; kind < 3; kind++) {
        printf("   second fence: %s\n   gap  |", kn[kind]);
        for (h2 = 30; h2 <= 110; h2 += 20) printf(" %3d tall |", h2);
        printf("\n");
        for (gap = 20; gap <= 220; gap += 40) {
            printf("   %3d  |", gap);
            for (h2 = 30; h2 <= 110; h2 += 20) {
                int ok = 0;
                begin(); ground(0, -4000, 0, 2500); fence(0, 10, 0, 30, 1); sType = 1;
                if (kind == 2) { fence(gap, 0, 0, h2, 0); }
                else { front(gap, 0, h2); back(gap + 10, 0, h2); if (kind == 1) sType = 0; top(h2, gap, gap + 10); }
                commit();
                for (s = 0; s < 23; s++) { Ride r = ride(-900 - s, 0, 8.0f, 0, gap + 60, 200); ok += r.over; }
                printf("  %2d/23   |", ok);
            }
            printf("\n");
        }
    }
    begin(); ground(0, -4000, 0, 2500); sType = 1; front(0, 0, 30); back(10, 0, 30); sType = 0; top(30, 0, 10); commit();
    { int ok = 0; for (s = 0; s < 23; s++) ok += ride(-900 - s, 0, 8.0f, 0, 60, 200).over; printf("   control: a marked fence (30 tall, plain top) with nothing in front: %d/23\n", ok); }
}
static void t8(void) { /* what stops her when she does not jump */
    int h, i; static f32 sp[] = { 3.0f, 6.0f, 8.0f };
    printf("T8 no jump at all: a 10-thick solid fence marked \"no horses\" on its faces, plain top, ridden into without a carrot\n   height | walk 3 | trot 6 | gallop 8   (THROUGH = she ends up on the far side)\n");
    for (h = 16; h <= 32; h += 1) {
        printf("   %3d    |", h);
        for (i = 0; i < 3; i++) {
            int f;
            begin(); ground(0, -1200, 0, 1200); sType = 1; front(0, 0, h); back(10, 0, h); sType = 0; top(h, 0, 10); commit();
            horse(3, 0, -100, 0, sp[i]);
            for (f = 0; f < 200 && ho->actor.world.pos.z < 100; f++) {
                /* hold the stick just far enough for that gait: 27 = walk, 45 = trot, 60 = gallop */
                step(0, 0, i == 0 ? 27 : i == 1 ? 40 : 60);
            }
            printf(" %-7s|", ho->actor.world.pos.z > 40 ? "THROUGH" : "stopped");
        }
        printf("\n");
    }
}
/* ---- the fence object itself ---- */
static DynaPolyActor sOther; static CollisionHeader sOtherHead; static int sEventAt, sFrame;
static void other(void) { /* some unrelated solid object being removed, exactly what breaking a crate does */
    if (sFrame++ == sEventAt) DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, sOther.bgId);
}
static void objMesh(Mesh* m, CollisionHeader* h, f32 tall) { /* model units are 10x because the actor scale is 0.1 */
    M = m; m->nv = m->np = 0; sType = 0; memset(m->p, 0, sizeof(m->p)); sHalfW = 3000; fence(-50, 100, 0, tall * 10, 1); header(h, m); M = &sScene; sHalfW = X;
}
static BgUmajump* sUma;
static int sRampA; static f32 sRampK; /* foot of a ramp this far before the fence, and its slope; 0 = flat */
static void rampGround(void) {
    if (sRampA == 0) { ground(0, -4000, 0, 2500); return; }
    ground(300 * sRampK, -4000, 300 * sRampK, -sRampA - 300); ground(300 * sRampK, -sRampA - 300, 0, -sRampA); ground(0, -sRampA, 0, 2500);
}
static void uma(int type) {
    begin(); rampGround(); commit();
    memset(sUma, 0, sizeof(*sUma));
    sUma->dyna.actor.id = ACTOR_BG_UMAJUMP; sUma->dyna.actor.category = ACTORCAT_PROP; sUma->dyna.actor.params = type; sUma->dyna.actor.csId = CS_ID_NONE;
    sUma->dyna.actor.update = BgUmajump_Update;
    memset(&sOther, 0, sizeof(sOther)); sOther.actor.scale.x = sOther.actor.scale.y = sOther.actor.scale.z = 0.1f; sOther.actor.world.pos.x = 1400; sOther.actor.world.pos.z = 2000;
    sOther.actor.update = (ActorFunc)step;
    DynaPolyActor_LoadMesh(play, &sOther, &sOtherHead);
    BgUmajump_Init(&sUma->dyna.actor, play);
    sFence = &sUma->dyna.actor;
}
static int umaRide(int start, int ev) {
    int r;
    sEventAt = ev; sFrame = 0; sPropHook = other;
    r = ride(-start, 0, 8.0f, 0, 60, 200).over;
    sPropHook = NULL;
    return r;
}
static void trace8(int h, f32 spd, int stick) {
    int f;
    begin(); ground(0, -1200, 0, 1200); sType = 1; front(0, 0, h); back(10, 0, h); sType = 0; top(h, 0, 10); commit();
    horse(3, 0, -60, 0, spd);
    for (f = 0; f < 45 && ho->actor.world.pos.z < 60; f++) {
        step(0, 0, stick);
        printf("   f%02d z=%7.2f y=%6.2f v=%5.2f act=%2d floorH=%5.1f yF=%5.1f yB=%5.1f %s%s%s\n", f, ho->actor.world.pos.z, ho->actor.world.pos.y, ho->actor.speed, ho->action, ho->actor.floorHeight, ho->yFront, ho->yBack,
               (ho->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? "WALL " : "", (ho->stateFlags & ENHORSE_FORCE_REVERSING) ? "FORCED-BACK " : "", (ho->stateFlags & ENHORSE_OBSTACLE) ? "obstacle" : "");
    }
}
static void t9(void) {
    static int ty[] = { 0, 3, 4, 5, 6 };
    int i, s, e;
    objMesh(&sObjA, &object_umajump_Colheader_001438, 40); objMesh(&sObjB, &object_umajump_Colheader_001558, 40); objMesh(&sObjB, &sOtherHead, 40);
    objMesh(&sObjB, &object_umajump_Colheader_001558, 40);
    printf("T9 the real fence object Bg_Umajump with a SYNTHETIC 40-tall, 10-thick shape. One carrot 900 units out, 23 start positions.\n");
    for (i = 0; i < ARRAY_COUNT(ty); i++) {
        int ok = 0;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        if (ty[i] == 5) SET_WEEKEVENTREG(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS);
        for (s = 0; s < 23; s++) { uma(ty[i]); ok += umaRide(900 + s, -1); }
        printf("   type %d, nothing else happening: jumped over %d/23\n", ty[i], ok);
    }
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    {
        int best = 0, any = 0, tot = 0, first = -1, last = -1, hits[80];
        for (e = 0; e < 60; e++) {
            hits[e] = 0;
            for (s = 0; s < 23; s++) { uma(4); hits[e] += umaRide(900 + s, e); }
            tot += hits[e]; if (hits[e]) { any++; if (first < 0) first = e; last = e; } best = MAX(best, hits[e]);
        }
        printf("   type 4, one unrelated solid object removed at one moment during the ride:\n     tried 60 moments x 23 starts = %d rides, jumped %d times; moments that can work: update %d to %d, best moment %d/23\n     per moment:", 60 * 23, tot, first, last, best);
        for (e = 0; e < 60; e++) if (hits[e]) printf(" %d:%d", e, hits[e]);
        printf("\n");
        { int need = 0; for (s = 0; s < 23; s++) { int w = 0; for (e = 0; e < 60; e++) { uma(4); w += umaRide(900 + s, e); } need += w; } printf("     average number of single updates that work per ride: %.2f (of 20 a second)\n", need / 23.0f); }
    }
    { /* type 6 appearing while the area is already loaded: aliens beaten, second night, 5:30 */
        int ok = 0, before = 0;
        for (s = 0; s < 23; s++) {
            int f;
            memset(&gSaveContext, 0, sizeof(gSaveContext)); SET_WEEKEVENTREG(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS);
            gSaveContext.save.day = 2; gSaveContext.save.isNight = true; gSaveContext.save.time = CLOCK_TIME(5, 20);
            uma(6); horse(3, 0, -3500, 0, 0.0f);
            for (f = 0; f < 5; f++) step(0, 0, 0);
            before += (sUma->dyna.bgId != BGACTOR_NEG_ONE);
            gSaveContext.save.time = CLOCK_TIME(5, 31);
            for (f = 0; f < 5; f++) step(0, 0, 0);
            ok += umaRide(900 + s, -1);
        }
        printf("   type 6, aliens beaten, area entered at 5:20 on night 2: fence there at 5:20 in %d/23; after 5:30 jumped over %d/23\n", before, ok);
        ok = 0;
        for (s = 0; s < 23; s++) {
            memset(&gSaveContext, 0, sizeof(gSaveContext)); SET_WEEKEVENTREG(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS);
            gSaveContext.save.day = 2; gSaveContext.save.isNight = true; gSaveContext.save.time = CLOCK_TIME(5, 31);
            uma(6); ok += umaRide(900 + s, -1);
        }
        printf("   type 6, same night, area entered at 5:31 instead: jumped over %d/23\n", ok);
    }
    memset(&gSaveContext, 0, sizeof(gSaveContext)); sFence = NULL;
}

static int rides(f32 z0, f32 y0, int boost, f32 goal) { int s, ok = 0; for (s = 0; s < 23; s++) { Ride r = ride(z0 - s, y0, 8.0f, boost, goal, 400); ok += r.over && r.jumps; } return ok; }
static void t10(void) {
    int h, i, s, t, a;
    printf("T10a no carrot at all, flat ground, solid fence 10 thick, 23 start positions: rides that end on the far side by jumping\n   height | stick 60 (full) | stick 54 | stick 50\n");
    for (h = 16; h <= 28; h += 1) {
        printf("   %3d    |", h);
        begin(); ground(0, -4000, 0, 2500); fence(0, 10, 0, h, 1); commit();
        for (i = 0; i < 3; i++) { sStick = (i == 0) ? 60 : (i == 1) ? 54 : 50; printf("     %2d/23      |", rides(-900, 0, -1, 60)); }
        sStick = 60; printf("\n");
    }
    { f32 lo = 99, hi = 0; begin(); ground(0, -4000, 0, 4000); commit(); horse(3, 0, -3500, 0, 8.0f); for (i = 0; i < 200; i++) { step(0, 0, 60); if (i > 20) { lo = MIN(lo, ho->actor.speed); hi = MAX(hi, ho->actor.speed); } }
      printf("   speed of a gallop with the stick fully forward and no carrot: %.2f to %.2f\n", lo, hi); }
    begin(); ground(0, -4000, 0, 2500); fence(0, 10, 0, 22, 1); commit();
    { Ride r = ride(-900, 0, 8.0f, -1, 700, 300); printf("   low jump, no carrot: take-off %.0f before the fence, %.0f units long, speed %.1f\n", -r.takeoffZ, r.landZ - r.takeoffZ, r.takeoffSpeed); }
    begin(); ground(0, -4000, 0, 2500); fence(0, 10, 0, 40, 1); commit();
    { Ride r = ride(-600, 0, 8.0f, 0, 700, 300); printf("   high jump after a carrot: take-off %.0f before the fence, %.0f units long, speed %.1f   (landing moment depends on the SYNTHETIC curve)\n", -r.takeoffZ, r.landZ - r.takeoffZ, r.takeoffSpeed); }
    printf("T10b whole rides, one carrot 700 units out (jump curve SYNTHETIC, peak %.0f): far side reached out of 23\n", sPeakHigh);
    printf("   from higher ground: solid fence 10 thick, bank of the given height ending 160 before the fence\n   fence |");
    for (i = 0; i <= 40; i += 10) printf(" bank %2d |", i);
    printf("\n");
    for (h = 60; h <= 110; h += 10) {
        printf("   %3d   |", h);
        for (i = 0; i <= 40; i += 10) { begin(); ground(i, -4000, i, -160); ground(i, -160, 0, -100); ground(0, -100, 0, 2500); fence(0, 10, 0, h, 1); commit(); printf("  %2d/23  |", rides(-700, i, 0, 60)); }
        printf("\n");
    }
    printf("   climbing: a bare sheet with no top, reaching 10 below ground, even slope from 600 before to 600 after\n   sheet |");
    for (s = 8; s <= 16; s += 2) printf(" %2d deg  |", s);
    printf("\n");
    for (h = 40; h <= 100; h += 20) {
        printf("   %3d   |", h);
        for (s = 8; s <= 16; s += 2) { f32 k = tand(s); begin(); ground(-600 * k, -4000, -600 * k, -600); ground(-600 * k, -600, 600 * k, 600); ground(600 * k, 600, 600 * k, 2500); fence(0, 0, -10, h, 0); commit(); printf("  %2d/23  |", rides(-700, -600 * k, 0, 60)); }
        printf("\n");
    }
    printf("   control, same sheets on flat ground: ");
    for (h = 40; h <= 100; h += 20) { begin(); ground(0, -4000, 0, 2500); fence(0, 0, -10, h, 0); commit(); printf(" %d tall %d/23;", h, rides(-700, 0, 0, 60)); }
    printf("\n   at an angle: thin solid fence 60 tall\n   thick |");
    for (a = 0; a <= 60; a += 10) printf(" %2d deg  |", a);
    printf("\n");
    for (t = 2; t <= 6; t++) {
        printf("   %3d   |", t);
        begin(); ground(0, -4000, 0, 2500); fence(0, t, 0, 60, 1); commit();
        for (a = 0; a <= 60; a += 10) { sAng = a; printf("  %2d/23  |", rides(-700 * COS(a), 0, 0, 60)); }
        sAng = 0; printf("\n");
    }
}

static void t11(void) { /* the other way round: down a ramp, a fence without a top standing on the flat beyond its foot */
    int s, a, d, dig, i;
    printf("T11 down a ramp towards a bare 60-tall sheet with no top, standing on the flat this far beyond the foot of the ramp, speed 14.5.\n");
    printf("   Best foot-to-fence distance per slope, length of the stretch where she says yes, and whole rides with one carrot (SYNTHETIC jump curve)\n   slope | sheet ends at ground level    | sheet goes 10 into the ground\n");
    for (s = 8; s <= 32; s += 4) {
        f32 k = tand(s);
        printf("   %3d   |", s);
        for (dig = 0; dig <= 10; dig += 10) {
            int best = 0, bestA = 0, okR = 0, lens;
            for (a = 80; a <= 225; a += 5) {
                int n = 0;
                begin(); ground(300 * k, -a - 1500, 300 * k, -a - 300); ground(300 * k, -a - 300, 0, -a); ground(0, -a, 0, 2500); fence(0, 0, -dig, 60, 0); commit();
                for (d = MAX(a, 145); d <= 232; d++) if (decide(3, (d - a) * k, -d, 0, 14.5f)) n++;
                if (n > best) { best = n; bestA = a; }
            }
            if (best) {
                begin(); ground(300 * k, -bestA - 1500, 300 * k, -bestA - 300); ground(300 * k, -bestA - 300, 0, -bestA); ground(0, -bestA, 0, 2500); fence(0, 0, -dig, 60, 0); commit();
                okR = rides(-700, 300 * k, 0, 60);
                printf(" %3d away: %2d units, %2d/23     |", bestA, best, okR);
            } else printf("            never              |");
        }
        printf("\n");
    }
    printf("   Whole rides out of 23, one carrot pressed 700 units before the fence. Columns: distance from the foot of the ramp to the fence\n");
    for (dig = 2; dig <= 10; dig += 4) {
        printf("   sheet reaching %d into the ground\n   slope |", dig);
        for (a = 100; a <= 260; a += 20) printf(" %3d |", a);
        printf("\n");
        for (s = 6; s <= 30; s += 4) {
            printf("   %3d   |", s);
            for (a = 100; a <= 260; a += 20) { sRampA = a; sRampK = tand(s); begin(); rampGround(); fence(0, 0, -dig, 60, 0); commit(); printf("  %2d |", rides(-700, 300 * sRampK, 0, 60)); }
            printf("\n");
        }
    }
    printf("   how much does the carrot matter? slope 18, foot 180 before, sheet 6 into the ground; carrot pressed this far out: ");
    sRampA = 180; sRampK = tand(18); begin(); rampGround(); fence(0, 0, -6, 60, 0); commit();
    for (d = 200; d <= 1200; d += 100) printf(" %d:%d", d, rides(-d, d > 480 ? 300 * sRampK : MAX(0, (d - 180)) * sRampK, 0, 60));
    printf("  no carrot: %d\n", rides(-700, 300 * sRampK, -1, 60));
    sRampA = 0; begin(); rampGround(); fence(0, 0, -6, 60, 0); commit(); printf("   the same sheet, level ground, carrot pressed 700 out: %d/23\n", rides(-700, 0, 0, 60));
    begin(); ground(20, -4000, 20, -160); ground(20, -160, 0, -100); ground(0, -100, 0, 2500); fence(0, 10, 0, 90, 1); commit();
    printf("   solid fence 90 tall from a bank 20 higher: carrot %d/23, no carrot %d/23\n", rides(-700, 20, 0, 60), rides(-700, 20, -1, 60));
    { int t; static int ty[] = { 4, 5, 6 };
      M = &sObjB; sObjB.nv = sObjB.np = 0; sType = 0; memset(sObjB.p, 0, sizeof(sObjB.p)); sHalfW = 3000; fence(-50, 100, -60, 400, 1); header(&object_umajump_Colheader_001558, &sObjB); M = &sScene; sHalfW = X;
      sOtherHead = object_umajump_Colheader_001558;
      for (t = 0; t < 3; t++) for (i = 0; i < 3; i++) { int ok = 0, st; sRampA = i ? 180 : 0; sRampK = tand(18);
        for (st = 0; st < 23; st++) { memset(&gSaveContext, 0, sizeof(gSaveContext)); if (ty[t] == 5) SET_WEEKEVENTREG(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS); uma(ty[t]); ok += ride(-700 - st, i ? 300 * sRampK : 0, 8.0f, i == 2 ? -1 : 0, 60, 200).over; }
        printf("   real fence object type %d (top switched off; made-up shape 40 tall, 10 thick, 6 into the ground), %s: %d/23\n", ty[t], i == 2 ? "same ramp, no carrot" : i ? "down an 18 degree ramp ending 180 before it" : "flat ground", ok); }
      sFence = NULL; sRampA = 0; memset(&gSaveContext, 0, sizeof(gSaveContext)); }
}

static void t12(void) { /* no slope at all: one small step down on otherwise level ground */
    int h, a, dig, g;
    printf("T12 level ground, one small step down, then a bare 60-tall sheet with no top. Whole rides out of 23, one carrot pressed 700 before the fence (SYNTHETIC jump curve).\n");
    for (g = 0; g < 3; g++) {
        dig = (g == 0) ? 0 : (g == 1) ? 2 : 10;
        printf("   sheet reaching %d into the ground. Columns: distance from the step to the fence\n   step |", dig);
        for (a = 140; a <= 280; a += 20) printf(" %3d |", a);
        printf("\n");
        for (h = 2; h <= 24; h += (h < 12) ? 2 : 4) {
            printf("   %3d  |", h);
            for (a = 140; a <= 280; a += 20) { begin(); ground(h, -4000, h, -a); ground(0, -a, 0, 2500); fence(0, 0, -dig, 60, 0); commit(); printf("  %2d |", rides(-700, h, 0, 60)); }
            printf("\n");
        }
    }
    printf("   how tall may the sheet be? step 10 down 200 before, 10 into the ground:");
    for (h = 40; h <= 160; h += 10) { begin(); ground(10, -4000, 10, -200); ground(0, -200, 0, 2500); fence(0, 0, -10, h, 0); commit(); printf(" %d:%d", h, rides(-700, 10, 0, 60)); }
    printf("  (limit set by the SYNTHETIC curve, peak %.0f)\n   slope 18, foot 180 before, 10 into the ground:", sPeakHigh);
    for (h = 40; h <= 160; h += 10) { sRampA = 180; sRampK = tand(18); begin(); rampGround(); fence(0, 0, -10, h, 0); commit(); printf(" %d:%d", h, rides(-700, 300 * sRampK, 0, 60)); }
    sRampA = 0;
    printf("\n   step without a carrot (step 10, 200 before, 10 into the ground): "); begin(); ground(10, -4000, 10, -200); ground(0, -200, 0, 2500); fence(0, 0, -10, 60, 0); commit(); printf("%d/23\n", rides(-700, 10, -1, 60));
}

/* ================= a real scene file, once a game file exists =================
 * epona scan FILE [step]   FILE = decompressed scene, e.g. extracted/n64-us/baserom/Z2_30GYOSON in the decomp after its own extraction.
 * Loads the scene's own collision into the real code, stands her on a grid over all ground she may use, 24 headings, 3 speeds, and lists every
 * wall for which the real function says "jump". Fence OBJECTS (Bg_Umajump) are placed by the room files and are not part of this. */
extern void* fopen(const char*, const char*);
extern unsigned int fread(void*, unsigned int, unsigned int, void*);
extern unsigned int fwrite(const void*, unsigned int, unsigned int, void*);
extern int fclose(void*);
extern char* strstr(const char*, const char*);
static u8 sFile[0x200000];
static Vec3s rv[8192]; static CollisionPoly rp[16384]; static SurfaceType rs[4096]; static WaterBox rw[128];
static u16 b16(u32 o) { return (sFile[o] << 8) | sFile[o + 1]; }
static u32 b32(u32 o) { return ((u32)b16(o) << 16) | b16(o + 2); }
static int loadScene(const char* path, u32 hdr) {
    static const struct { const char* n; int id; } ids[] = { { "KEIKOKU", SCENE_00KEIKOKU }, { "24KEMONOMITI", SCENE_24KEMONOMITI }, { "F01", SCENE_F01 }, { "KOEPONARACE", SCENE_KOEPONARACE },
        { "20SICHITAI2", SCENE_20SICHITAI2 }, { "20SICHITAI", SCENE_20SICHITAI }, { "30GYOSON", SCENE_30GYOSON }, { "31MISAKI", SCENE_31MISAKI }, { "ROMANYMAE", SCENE_ROMANYMAE }, { "IKANAMAE", SCENE_IKANAMAE }, { "13HUBUKINOMITI", SCENE_13HUBUKINOMITI } };
    void* f = fopen(path, "rb");
    u32 n, o, h = 0, v, p, t, w; int i, maxT = 0;
    if (f == NULL) { printf("cannot open %s\n", path); return 0; }
    n = fread(sFile, 1, sizeof(sFile), f); fclose(f);
    if (hdr) h = hdr; else for (o = 0; o + 8 <= n && sFile[o] != SCENE_CMD_ID_END; o += 8) if (sFile[o] == SCENE_CMD_ID_COL_HEADER) h = b32(o + 4) & 0xFFFFFF;
    if (h == 0 || h + 0x2C > n) { printf("no collision in this file\n"); return 0; }
    for (i = 0; i < ARRAY_COUNT(ids); i++) if (strstr(path, ids[i].n)) { play->sceneId = ids[i].id; break; }
    memset(&sHeader, 0, sizeof(sHeader));
    sHeader.minBounds.x = b16(h); sHeader.minBounds.y = b16(h + 2); sHeader.minBounds.z = b16(h + 4); sHeader.maxBounds.x = b16(h + 6); sHeader.maxBounds.y = b16(h + 8); sHeader.maxBounds.z = b16(h + 10);
    sHeader.numVertices = b16(h + 0xC); v = b32(h + 0x10) & 0xFFFFFF; sHeader.numPolygons = b16(h + 0x14); p = b32(h + 0x18) & 0xFFFFFF; t = b32(h + 0x1C) & 0xFFFFFF; sHeader.numWaterBoxes = b16(h + 0x24); w = b32(h + 0x28) & 0xFFFFFF;
    if (sHeader.numVertices > 8192 || sHeader.numPolygons > 16384 || sHeader.numWaterBoxes > 128) { printf("sizes look wrong\n"); return 0; }
    for (i = 0; i < sHeader.numVertices; i++) { rv[i].x = b16(v + i * 6); rv[i].y = b16(v + i * 6 + 2); rv[i].z = b16(v + i * 6 + 4); }
    for (i = 0; i < sHeader.numPolygons; i++) { u32 q = p + i * 16; rp[i].type = b16(q); rp[i].flags_vIA = b16(q + 2); rp[i].flags_vIB = b16(q + 4); rp[i].vIC = b16(q + 6); rp[i].normal.x = b16(q + 8); rp[i].normal.y = b16(q + 10); rp[i].normal.z = b16(q + 12); rp[i].dist = b16(q + 14); maxT = MAX(maxT, rp[i].type); }
    for (i = 0; i <= maxT && i < 4096; i++) { rs[i].data[0] = b32(t + i * 8); rs[i].data[1] = b32(t + i * 8 + 4); }
    for (i = 0; i < sHeader.numWaterBoxes; i++) { u32 q = w + i * 16; rw[i].minPos.x = b16(q); rw[i].minPos.y = b16(q + 2); rw[i].minPos.z = b16(q + 4); rw[i].xLength = b16(q + 6); rw[i].zLength = b16(q + 8); rw[i].properties = b32(q + 12); }
    sHeader.vtxList = rv; sHeader.polyList = rp; sHeader.surfaceTypeList = rs; sHeader.waterBoxes = rw;
    sArenaPos = 0; memset(&play->colCtx, 0, sizeof(play->colCtx)); BgCheck_Allocate(&play->colCtx, play, &sHeader);
    printf("%s: %d vertices, %d polygons, %d surface types, %d water boxes\n", path, sHeader.numVertices, sHeader.numPolygons, maxT + 1, sHeader.numWaterBoxes);
    return 1;
}
/* epona fence FILE: the two shapes of the standard fence object. FILE = extracted/n64-us/baserom/object_umajump */
static void fenceShape(const char* path) {
    static const u32 at[2] = { 0x1438, 0x1558 }; int k, i;
    for (k = 0; k < 2; k++) {
        if (!loadScene(path, at[k])) return;
        printf(" shape 0x%X (actor scale 0.1 applied), used by %s\n", at[k], k ? "types 3, 4, 5, 6" : "types 0 and 1");
        for (i = 0; i < sHeader.numPolygons; i++) { CollisionPoly* p = &rp[i]; f32 ny = p->normal.y / 32767.0f; Vec3s *A = &rv[COLPOLY_VTX_INDEX(p->flags_vIA)], *B = &rv[COLPOLY_VTX_INDEX(p->flags_vIB)], *C = &rv[p->vIC];
            printf("   %-7s x %6.1f..%6.1f  y %6.1f..%6.1f  z %6.1f..%6.1f  %s\n", ny > 0.5f ? "top" : ny < -0.8f ? "bottom" : "side", MIN(MIN(A->x, B->x), C->x) * 0.1f, MAX(MAX(A->x, B->x), C->x) * 0.1f, MIN(MIN(A->y, B->y), C->y) * 0.1f, MAX(MAX(A->y, B->y), C->y) * 0.1f, MIN(MIN(A->z, B->z), C->z) * 0.1f, MAX(MAX(A->z, B->z), C->z) * 0.1f, SurfaceType_IsHorseBlocked(&play->colCtx, p, BGCHECK_SCENE) ? "NO HORSES" : ""); }
    }
}
typedef struct { Vec3s n; s16 dist; int hits[3], tall, notop, over; f32 mLo, mHi, tLo, tHi, wx, wy, wz, x, y, z, spd, best; int deg; } Face;
static Face sFace[2048]; static int sFaces;
static void probe(f32 x, f32 y, f32 z, int deg, f32 spd, int tier) {
    s16 yaw = DEG(deg);
    Vec3f a, b, hit, q, h2, sx; CollisionPoly *w = NULL, *fl, *w2; s32 bg; f32 len, topY, footY, maxY, meas, tru, land; int i, k; Face* F = NULL;
    if (!decide(x, y, z, yaw, spd)) return;
    y = ho->actor.world.pos.y; len = (spd < 12.8f) ? 160.0f : 230.0f; land = (spd < 12.8f) ? 276.0f : 390.0f;
    a.x = x; a.y = y + 19.0f; a.z = z; b = a; b.x += len * Math_SinS(yaw); b.z += len * Math_CosS(yaw); b.y += len * Math_SinS(-ho->actor.shape.rot.x);
    if (!BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &w, true, false, false, true, &bg) || w == NULL) return;
    len = sqrtf(Math3D_Vec3fDistSq(&a, &hit));
    q.x = x + (len + 5.0f) * Math_SinS(yaw); q.z = z + (len + 5.0f) * Math_CosS(yaw); q.y = y + 120.0f; topY = BgCheck_EntityRaycastFloor3(&play->colCtx, &fl, &bg, &q);
    maxY = MAX(MAX(rv[COLPOLY_VTX_INDEX(w->flags_vIA)].y, rv[COLPOLY_VTX_INDEX(w->flags_vIB)].y), rv[w->vIC].y);
    q.x = hit.x - 3.0f * Math_SinS(yaw); q.z = hit.z - 3.0f * Math_CosS(yaw); q.y = MAX(maxY, y) + 10.0f; footY = BgCheck_EntityRaycastFloor3(&play->colCtx, &fl, &bg, &q);
    meas = topY - y; tru = maxY - footY;
    for (i = 0; i < sFaces; i++) if (sFace[i].n.x == w->normal.x && sFace[i].n.y == w->normal.y && sFace[i].n.z == w->normal.z && ABS(sFace[i].dist - w->dist) < 2 && fabsf(sFace[i].wx - hit.x) + fabsf(sFace[i].wz - hit.z) < 700.0f) { F = &sFace[i]; break; }
    if (F == NULL) { if (sFaces >= ARRAY_COUNT(sFace)) return; F = &sFace[sFaces++]; memset(F, 0, sizeof(*F)); F->n = w->normal; F->dist = w->dist; F->wx = hit.x; F->wy = footY; F->wz = hit.z; F->mLo = F->tLo = 9999; F->mHi = F->tHi = -9999; F->x = x; F->y = y; F->z = z; F->deg = deg; F->spd = spd; }
    F->hits[tier]++; F->mLo = MIN(F->mLo, meas); F->mHi = MAX(F->mHi, meas); F->tLo = MIN(F->tLo, tru); F->tHi = MAX(F->tHi, tru);
    k = 0;
    if (tru > 72.6f) { F->tall++; k = 1; }                    /* taller than any level approach allows */
    if (fabsf(topY - maxY) > 4.0f && tru > 30.0f) { F->notop++; k = 1; } /* what she measured is not the top of this wall */
    for (i = 0; i < 4; i++) { /* a "no horses" wall further along the flight */
        sx.x = x + (len + 12.0f) * Math_SinS(yaw); sx.z = z + (len + 12.0f) * Math_CosS(yaw); sx.y = y + 10.0f + i * 25.0f; h2 = sx; h2.x = x + land * Math_SinS(yaw); h2.z = z + land * Math_CosS(yaw);
        if (BgCheck_EntityLineTest1(&play->colCtx, &sx, &h2, &q, &w2, true, false, false, true, &bg) && w2 != NULL && SurfaceType_IsHorseBlocked(&play->colCtx, w2, bg)) { F->over++; k = 1; break; }
    }
    { f32 c = Math_CosS(BINANG_ROT180(yaw - Math_Atan2S(w->normal.x, w->normal.z))) + (k ? 2.0f : 0.0f); /* example to show: flagged first, then the straightest */
      if (c > F->best + 0.001f) { F->best = c; F->x = x; F->y = y; F->z = z; F->deg = deg; F->spd = spd; } }
}
static void scan(int st) {
    static f32 sp[] = { 9.0f, 13.0f, 14.5f };
    int i, k, spots = 0; f32 x, z;
    for (i = 0; i < sHeader.numPolygons; i++) {
        CollisionPoly* p = &rp[i]; Vec3s *A = &rv[COLPOLY_VTX_INDEX(p->flags_vIA)], *B = &rv[COLPOLY_VTX_INDEX(p->flags_vIB)], *C = &rv[p->vIC];
        f32 ny = p->normal.y / 32767.0f, x0 = MIN(MIN(A->x, B->x), C->x), x1 = MAX(MAX(A->x, B->x), C->x), z0 = MIN(MIN(A->z, B->z), C->z), z1 = MAX(MAX(A->z, B->z), C->z);
        if (ny < 0.81915206f || SurfaceType_IsHorseBlocked(&play->colCtx, p, BGCHECK_SCENE) || SurfaceType_GetFloorType(&play->colCtx, p, BGCHECK_SCENE) == FLOOR_TYPE_7) continue;
        for (x = __builtin_ceilf(x0 / st) * st; x <= x1; x += st) for (z = __builtin_ceilf(z0 / st) * st; z <= z1; z += st) {
            f32 y; WaterBox* wb; f32 wy;
            if (!Math3D_TriChkPointParaYIntersectInsideTri(&(Vec3f){ A->x, A->y, A->z }, &(Vec3f){ B->x, B->y, B->z }, &(Vec3f){ C->x, C->y, C->z }, p->normal.x / 32767.0f, ny, p->normal.z / 32767.0f, p->dist, z, x, &y, 0.0f)) continue;
            if (BgCheck_GetWaterSurfaceNoBgId(play, &play->colCtx, x, z, &wy, &wb) == true && y < wy) continue;
            spots++;
            for (k = 0; k < 24 * 3 * 2; k++) { sLag = (k & 1) ? sp[(k / 2) % 3] * 1.5f : 0.0f; probe(x, y, z, (k / 6) * 15, sp[(k / 2) % 3], (k / 2) % 3); }
        }
    }
    sLag = 0.0f;
    printf("%d standing spots %d apart, 24 headings, 3 speeds, standing still and in motion. Walls she would jump: %d\n", spots, st, sFaces);
    printf("TALL = taller than she could ever take from the level (trick 2), NOTOP = she measured something else than its top (tricks 1 and 5), OVER = a \"no horses\" wall lies in the flight path (trick 6)\n");
    printf("  wall at x,y,z            | its height | she read   | times at speed 9/13/14.5 | flags\n");
    for (k = 1; k >= 0; k--) for (i = 0; i < sFaces; i++) { Face* F = &sFace[i];
        if ((F->tall + F->notop + F->over > 0) != k) continue;
        printf("  %6.0f %6.0f %6.0f     | %3.0f to %3.0f | %3.0f to %3.0f | %5d %5d %5d        |%s%s%s  try: stand %.0f %.0f %.0f, heading %d degrees, speed %.1f\n", F->wx, F->wy, F->wz, F->tLo, F->tHi, F->mLo, F->mHi, F->hits[0], F->hits[1], F->hits[2], F->tall ? " TALL" : "", F->notop ? " NOTOP" : "", F->over ? " OVER" : "", F->x, F->y, F->z, F->deg, F->spd);
    }
}
/* plumbing test: write a MADE-UP scene in the game's file layout, read it back, scan it */
static void w16(u32 o, int v) { sFile[o] = v >> 8; sFile[o + 1] = v; }
static void w32(u32 o, u32 v) { w16(o, v >> 16); w16(o + 2, v); }
static void writeScene(const char* path) {
    u32 h = 0x20, v = 0x50, p, t; int i; void* f;
    p = v + ((sScene.nv * 6 + 7) & ~7); t = p + sScene.np * 16; header(&sHeader, &sScene); memset(sFile, 0, sizeof(sFile));
    sFile[0] = SCENE_CMD_ID_COL_HEADER; w32(4, 0x02000000 | h); sFile[8] = SCENE_CMD_ID_END;
    w16(h, sHeader.minBounds.x); w16(h + 2, sHeader.minBounds.y); w16(h + 4, sHeader.minBounds.z); w16(h + 6, sHeader.maxBounds.x); w16(h + 8, sHeader.maxBounds.y); w16(h + 10, sHeader.maxBounds.z);
    w16(h + 0xC, sScene.nv); w32(h + 0x10, 0x02000000 | v); w16(h + 0x14, sScene.np); w32(h + 0x18, 0x02000000 | p); w32(h + 0x1C, 0x02000000 | t);
    for (i = 0; i < sScene.nv; i++) { w16(v + i * 6, sScene.v[i].x); w16(v + i * 6 + 2, sScene.v[i].y); w16(v + i * 6 + 4, sScene.v[i].z); }
    for (i = 0; i < sScene.np; i++) { CollisionPoly* q = &sScene.p[i]; u32 o = p + i * 16; w16(o, q->type); w16(o + 2, q->flags_vIA); w16(o + 4, q->flags_vIB); w16(o + 6, q->vIC); w16(o + 8, q->normal.x); w16(o + 10, q->normal.y); w16(o + 12, q->normal.z); w16(o + 14, q->dist); }
    for (i = 0; i < 3; i++) { w32(t + i * 8, sSurf[i].data[0]); w32(t + i * 8 + 4, sSurf[i].data[1]); }
    f = fopen(path, "wb"); fwrite(sFile, 1, t + 24, f); fclose(f);
}
static void selftest(const char* path) {
    f32 k = tand(12);
    begin(); sHalfW = 600;
    ground(30, -2600, 30, -1960); ground(30, -1960, 0, -1900); ground(0, -1900, 0, 1400); ground(0, 1400, 1200 * k, 2600); ground(1200 * k, 2600, 1200 * k, 3400);
    fence(-1800, 10, 0, 90, 1);                     /* 90 tall, a 30-unit bank on one side: expect TALL from the bank side only */
    fence(-900, 10, 0, 40, 1);                      /* ordinary: expect no flag */
    fence(0, 10, 0, 30, 1); sType = 1; fence(80, 0, 0, 70, 0); sType = 0; /* marked sheet behind a legal fence: expect OVER */
    fence(900, 10, 0, 100, 1);                      /* 100 tall on the level: expect not listed */
    fence(2000, 0, 600 * k - 10, 600 * k + 60, 0);  /* sheet without a top on a 12 degree hill: expect NOTOP from below */
    writeScene(path);
    if (loadScene(path, 0)) scan(40);
}

int main(int argc, char** argv) {
    int i, only = 0;
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = ((uintptr_t)i << 24) + 0x80000000u; /* native address = "segmented" address */
    play = calloc(1, sizeof(PlayState)); pl = calloc(1, sizeof(Player)); ho = calloc(1, sizeof(EnHorse) + 64); sUma = calloc(1, sizeof(BgUmajump));
    gRegEditor = calloc(1, sizeof(RegEditor));
    play->state.framerateDivisor = 3; Actor_SetMovementScale(3); /* z_play.c:937 */
    play->sceneId = SCENE_30GYOSON; /* Great Bay Coast: matters only for the few scene exceptions in the horse code */
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &pl->actor; pl->actor.id = ACTOR_PLAYER;
    setAnims(); begin(); ground(0, -4000, 0, 2500); commit();
    horse(0, 0, 0, 0, 0.0f);
    if (argc > 2 && !strcmp(argv[1], "scan")) { int st = 40; if (argc > 3) sscanf(argv[3], "%d", &st); if (loadScene(argv[2], 0)) scan(st); return 0; }
    if (argc > 2 && !strcmp(argv[1], "fence")) { fenceShape(argv[2]); return 0; }
    if (argc > 2 && !strcmp(argv[1], "selftest")) { selftest(argv[2]); return 0; }
    if (argc > 1) sscanf(argv[1], "%d", &only);
    if (argc > 4) { int h, st; f32 v; sscanf(argv[2], "%d", &h); sscanf(argv[3], "%f", &v); sscanf(argv[4], "%d", &st); trace8(h, v, st); return 0; }
    { void (*T[])(void) = { t1, t2, t3, t4, t5, t6, t7, t8, t9, t10, t11, t12 };
      for (i = 0; i < ARRAY_COUNT(T); i++) if (!only || only == i + 1) { T[i](); printf("\n"); } }
    return 0;
}
