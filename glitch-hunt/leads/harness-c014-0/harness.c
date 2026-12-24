/*
 * Lead c014-0: a rolling Goron that lands from a fast fall ignores the wall in front of it for that frame.
 *
 * REAL game code, compiled unmodified from the decomp (build.sh):
 *   z_player.c (whole player overlay), z_player_lib.c, z_actor.c, z_bgcheck.c, z_bg_collect.c, sys_math3d.c,
 *   sys_math_atan.c, z_lib.c, sins.c, coss.c
 * Each frame of a trial is one call of the real Player_UpdateCommon with a controller state (stick, A button).
 *
 * NOT game code (this file + generated stand-ins):
 *   - the collision mesh. SYNTHETIC: flat floors and upright walls. No ROM scene data is used anywhere.
 *   - services the player calls but that do not decide movement: animation playback (every one-shot animation
 *     reports "finished" at once), camera yaw, audio, effects, memory. See the stand-in list below.
 */
#include "z64player.h"
#include "global.h"
#include "z64horse.h"

extern int printf(const char*, ...);
extern int sscanf(const char*, const char*, ...);
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern int strcmp(const char*, const char*);

/* from the real z_player.c */
void Player_UpdateCommon(Player* this, PlayState* play, Input* input);
void Player_Action_Idle(Player* this, PlayState* play);
void Player_Action_96(Player* this, PlayState* play);
s32 Player_SetAction(PlayState* play, Player* this, PlayerActionFunc actionFunc, s32 arg3);
void Player_InitItemAction(PlayState* play, Player* this, PlayerItemAction itemAction);
void func_808309CC(PlayState* play, Player* this);
extern PlayerAgeProperties sPlayerAgeProperties[PLAYER_FORM_MAX];
/* from the real z_player_lib.c */
void func_80123140(PlayState* play, Player* player);

/* ---- hand-written stand-ins ---- */
SaveContext gSaveContext;
RegEditor* gRegEditor;
s16 gCamYaw;
static Camera sCam;
s16 Camera_GetInputDirYaw(Camera* c) { return gCamYaw; }
Camera* Play_GetCamera(PlayState* p, s16 id) { return &sCam; }
s32 PlayerAnimation_Update(PlayState* p, SkelAnime* s) { return true; }
s16 CutsceneManager_GetCurrentCsId(void) { return -1; }
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t m) { return calloc(1, n + 16); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return calloc(1, n + 16); }
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
f32 __libm_qnan_f = __builtin_nanf(""); /* libm_vals.s; only returned for a NaN input */
static u8 sEffect[0x400];
void* Effect_GetByIndex(s32 i) { return sEffect; }

/* ---- synthetic collision mesh ---- */
#define MAXV 96
#define MAXP 64
static Vec3s sVtx[MAXV];
static CollisionPoly sPoly[MAXP];
static SurfaceType sSurf[1];
static CollisionHeader sHeader;
static int sNumV, sNumP;
static CollisionHeader sDynaHeader;
static DynaPolyActor sObj; /* stands for any door, gate, block or platform */
static int sUseDyna;

static int V(int x, int y, int z) {
    sVtx[sNumV].x = x; sVtx[sNumV].y = y; sVtx[sNumV].z = z;
    return sNumV++;
}
static void addTri(int a, int b, int c) {
    CollisionPoly* p = &sPoly[sNumP++];
    f64 ax = sVtx[a].x, ay = sVtx[a].y, az = sVtx[a].z;
    f64 ux = sVtx[b].x - ax, uy = sVtx[b].y - ay, uz = sVtx[b].z - az;
    f64 vx = sVtx[c].x - ax, vy = sVtx[c].y - ay, vz = sVtx[c].z - az;
    f64 nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    f64 len = __builtin_sqrt(nx * nx + ny * ny + nz * nz), d;
    nx /= len; ny /= len; nz /= len;
    p->type = 0;
    p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx * 32767.0); p->normal.y = (s16)(ny * 32767.0); p->normal.z = (s16)(nz * 32767.0);
    d = -(nx * ax + ny * ay + nz * az);
    p->dist = (s16)(d < 0 ? d - 0.5 : d + 0.5);
}
static void addQuad(int a, int b, int c, int d) { addTri(a, b, c); addTri(a, c, d); }
#define X0 -3000
#define X1 3000
static void floorQ(int y, int z0, int z1) { addQuad(V(X0, y, z0), V(X0, y, z1), V(X1, y, z1), V(X1, y, z0)); }      /* faces up */
static void slopeQ(int y0, int z0, int y1, int z1) { addQuad(V(X0, y0, z0), V(X0, y1, z1), V(X1, y1, z1), V(X1, y0, z0)); }
static void wallNear(int z, int y0, int y1) { addQuad(V(X0, y0, z), V(X0, y1, z), V(X1, y1, z), V(X1, y0, z)); }     /* faces -z, towards the player */
static void wallFar(int z, int y0, int y1) { addQuad(V(X0, y0, z), V(X1, y0, z), V(X1, y1, z), V(X0, y1, z)); }      /* faces +z */

typedef struct {
    int drop;      /* height of the upper platform above the landing floor (0 = no ledge, flat run) */
    int wallDist;  /* wall plane: distance past the lip of the ledge */
    int wallTop;   /* top of the wall */
    int behind;    /* height of the floor behind the wall; -9999 = nothing there */
    int thick;     /* >0: the wall has a second face this many units behind the first (fence, gate) */
    int skirtH, skirtW; /* >0: a steep ramp in front of the wall, that high and that deep */
    int rampH, rampW;   /* >0: the platform ends in a launch ramp rising that much over that length, up to `drop` */
    int dyna;           /* 1: the wall is a moving-object (DynaPoly) wall, 2: the landing floor is one */
} Geo;

static PlayState* play;
static Player* pl;

static void build(const Geo* g) {
    int far = g->wallDist + 900, pv, pp;

    sNumV = sNumP = 0;
    memset(sPoly, 0, sizeof(sPoly));
    /* run-up platform, optional launch ramp, cliff face */
    floorQ(g->drop - g->rampH, -4200, -g->rampW);
    if (g->rampW > 0) {
        slopeQ(g->drop - g->rampH, -g->rampW, g->drop, 0);
    }
    if (g->drop > 0) {
        wallFar(0, 0, g->drop);
    }
    if (g->skirtW > 0) {
        slopeQ(0, g->wallDist - g->skirtW, g->skirtH, g->wallDist);
    }
    if (g->thick > 0) {
        wallFar(g->wallDist + g->thick, 0, g->wallTop);
    }
    if (g->behind > -9999) {
        floorQ(g->behind, g->wallDist, far);
    }
    if (g->dyna != 2) floorQ(0, 0, g->wallDist - g->skirtW);
    if (g->dyna != 1) wallNear(g->wallDist, g->skirtH, g->wallTop);

    memset(&sHeader, 0, sizeof(sHeader));
    sHeader.minBounds.x = X0; sHeader.minBounds.y = -600; sHeader.minBounds.z = -4200;
    sHeader.maxBounds.x = X1; sHeader.maxBounds.y = 1500; sHeader.maxBounds.z = far;
    sHeader.numVertices = pv = sNumV; sHeader.vtxList = sVtx;
    sHeader.numPolygons = pp = sNumP; sHeader.polyList = sPoly;
    sHeader.surfaceTypeList = sSurf;
    memset(&play->colCtx, 0, sizeof(play->colCtx));
    BgCheck_Allocate(&play->colCtx, play, &sHeader); /* real */

    sUseDyna = g->dyna;
    if (g->dyna) { /* same quad, but owned by an actor, registered and updated by the real DynaPoly code */
        int i;

        if (g->dyna == 1) wallNear(g->wallDist, g->skirtH, g->wallTop); else floorQ(0, 0, g->wallDist - g->skirtW);
        for (i = pp; i < sNumP; i++) { /* vertex numbers count from the object's own list */
            sPoly[i].flags_vIA -= pv; sPoly[i].flags_vIB -= pv; sPoly[i].vIC -= pv;
        }
        memset(&sDynaHeader, 0, sizeof(sDynaHeader));
        sDynaHeader.numVertices = sNumV - pv; sDynaHeader.vtxList = &sVtx[pv];
        sDynaHeader.numPolygons = sNumP - pp; sDynaHeader.polyList = &sPoly[pp];
        sDynaHeader.surfaceTypeList = sSurf;
        memset(&sObj, 0, sizeof(sObj));
        sObj.actor.id = ACTOR_BG_LADDER; sObj.actor.category = ACTORCAT_BG;
        sObj.actor.scale.x = sObj.actor.scale.y = sObj.actor.scale.z = 1.0f;
        sObj.actor.update = (ActorFunc)build; /* only has to be non-NULL */
        sObj.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, &sObj.actor, &sDynaHeader);
        DynaPoly_UpdateContext(play, &play->colCtx.dyna);
        DynaPoly_UpdateBgActorTransforms(play, &play->colCtx.dyna);
    }
}

static void spawnGoron(int drop, f32 z, s16 yaw) {
    memset(pl, 0, sizeof(*pl));
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    gSaveContext.save.playerForm = PLAYER_FORM_GORON;
    gSaveContext.save.saveInfo.playerData.health = 0x30;
    gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    gSaveContext.save.saveInfo.playerData.magic = 0x30;
    pl->actor.id = ACTOR_PLAYER;
    pl->actor.category = ACTORCAT_PLAYER;
    pl->transformation = PLAYER_FORM_GORON;
    pl->ageProperties = &sPlayerAgeProperties[PLAYER_FORM_GORON];
    pl->currentBoots = pl->prevBoots = PLAYER_BOOTS_GORON;
    pl->actor.floorBgId = pl->actor.wallBgId = BGCHECK_SCENE;
    pl->csId = CS_ID_NONE;
    pl->actor.world.pos.y = drop;
    pl->actor.world.pos.z = z;
    pl->actor.world.rot.y = pl->actor.shape.rot.y = pl->yaw = yaw;
    pl->actor.home.pos = pl->actor.prevPos = pl->actor.world.pos;
    pl->actor.bgCheckFlags = BGCHECKFLAG_GROUND;
    pl->actor.terminalVelocity = -20.0f;
    pl->fallStartHeight = drop;
    func_80123140(play, pl); /* real: loads the Goron row of the physics table (gravity -1.4, run limit 6.0) */
    Actor_SetMovementScale(3); /* real; z_play.c:937 passes framerateDivisor 3 (20 fps) */
    pl->itemAction = pl->heldItemAction = PLAYER_IA_NONE; /* as Player_Init, z_player.c:11185-11189 */
    pl->heldItemId = ITEM_NONE;
    Player_InitItemAction(play, pl, PLAYER_IA_NONE); /* real */
    func_808309CC(play, pl); /* real, as Player_InitCommon: sets the upper-body handler */
    Player_SetAction(play, pl, Player_Action_Idle, 1); /* real */
    gCamYaw = yaw;
}

/* one 20 fps game frame: real Player_UpdateCommon with this controller state */
static u16 sPrevBtn;
static void step(u16 btn, s8 sx, s8 sy) {
    Input in;

    memset(&in, 0, sizeof(in));
    in.cur.button = btn;
    in.press.button = btn & ~sPrevBtn;
    in.rel.button = sPrevBtn & ~btn;
    in.cur.stick_x = in.rel.stick_x = sx;
    in.cur.stick_y = in.rel.stick_y = sy;
    sPrevBtn = btn;
    if (sUseDyna) DynaPoly_UpdateContext(play, &play->colCtx.dyna); /* z_actor.c:2743 order */
    Player_UpdateCommon(pl, play, &in);
    if (sUseDyna) DynaPoly_UpdateBgActorTransforms(play, &play->colCtx.dyna); /* z_actor.c:2791 */
    /* what Actor_UpdateAll does with collider pushes between frames; there are no other actors here */
    pl->actor.colChkInfo.displacement.x = pl->actor.colChkInfo.displacement.y = pl->actor.colChkInfo.displacement.z = 0;
}

typedef enum { R_WALL, R_THROUGH, R_OTHER } Res;
typedef struct {
    Res res;
    int landFrame;    /* frame of the landing that went through */
    f32 landDy;       /* height change asked for on that frame */
    f32 dist;         /* distance to the wall plane before that frame */
    f32 prevY;        /* height above the landing floor before that frame */
    f32 z, y;         /* final position */
    int ground;
    f32 speed;        /* roll speed on leaving the ledge */
    int spiked;
} Out;

static int sHideRoll; /* control: 1 = hide the two "rolling" state bits from the collision call while airborne */

static const char* pname(CollisionPoly* p) {
    if (p == NULL) return "none";
    return (p->normal.y > 16383) ? "FLOOR" : "wall";
}

/* runs one attempt from standing still. zStart: standing position on the upper platform (negative = before the lip).
 * Buttons: frames 1-2 stick up; from frame 3 on hold A with the stick up. Nothing else is ever pressed. */
static Out trial(const Geo* g, f32 zStart, s16 yaw, int wantSpikes, int verbose) {
    Out o;
    int f, after = 0, left = 0;

    memset(&o, 0, sizeof(o));
    o.res = R_OTHER;
    sPrevBtn = 0;
    spawnGoron(g->drop, zStart, yaw);
    gSaveContext.save.saveInfo.playerData.magic = wantSpikes ? 0x30 : 0;
    for (f = 1; f < 900; f++) {
        f32 zb = pl->actor.world.pos.z, yb = pl->actor.world.pos.y, vb = pl->actor.velocity.y, gb = pl->actor.gravity;

        if ((sHideRoll == 2) || (sHideRoll && !(pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND))) {
            pl->stateFlags3 &= ~(PLAYER_STATE3_1000 | PLAYER_STATE3_80000);
        }
        step((f >= 3) ? BTN_A : 0, 0, 60);
        if (sHideRoll && wantSpikes && (pl->unk_B86[1] != 0)) {
            pl->stateFlags3 |= PLAYER_STATE3_80000;
        }
        if (!left && !(pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
            left = f;
            o.speed = pl->speedXZ;
            o.spiked = (pl->stateFlags3 & PLAYER_STATE3_80000) != 0;
        }
        if (verbose && ((verbose > 1) || (g->wallDist - zb < 130.0f))) {
            printf("  f%03d speed=%5.2f  z %7.2f -> %7.2f  y %6.2f -> %6.2f  %s %s %s wallPoly=%s\n", f, pl->speedXZ,
                   zb, pl->actor.world.pos.z, yb, pl->actor.world.pos.y,
                   (pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND) ? "ground" : "air   ",
                   (pl->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? "WALL" : "-   ",
                   (pl->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_1000) ? "FLOOR-HIT-FIRST" : "-              ",
                   pname(pl->actor.wallPoly));
        }
        if (zb < g->wallDist && pl->actor.world.pos.z > g->wallDist && o.res == R_OTHER) {
            o.res = R_THROUGH;
            o.landFrame = f;
            o.landDy = ((vb + gb < -20.0f) ? -20.0f : (vb + gb)) * 1.5f;
            o.dist = g->wallDist - zb;
            o.prevY = yb;
        }
        if ((pl->actor.bgCheckFlags & BGCHECKFLAG_WALL) && o.res == R_OTHER) {
            o.res = R_WALL;
            o.landFrame = f;
            o.dist = g->wallDist - zb;
        }
        if (o.res != R_OTHER && ++after > 5) break;
        if (pl->actor.world.pos.y < -550.0f) break;
    }
    o.z = pl->actor.world.pos.z;
    o.y = pl->actor.world.pos.y;
    o.ground = (pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    return o;
}

static const char* rn(Res r) { return r == R_THROUGH ? "THROUGH THE WALL" : r == R_WALL ? "stopped by the wall" : "neither"; }

typedef struct { int n, through, wall, other; f32 first; f32 dMin, dMax, dyMin, dyMax; } Sw;

/* start positions 0.25 apart over one full step, so every alignment of the roll with the ledge is covered once */
static Sw sweep(const Geo* g, int spikes, s16 yaw) {
    f32 s, len = spikes ? 27.0f : 23.4f;
    Sw w;

    memset(&w, 0, sizeof(w));
    w.dMin = 999.0f; w.dyMin = 999.0f; w.dyMax = -999.0f;
    build(g);
    for (s = 0.0f; s < len; s += 0.25f) {
        Out o = trial(g, -2000.0f + s, yaw, spikes, 0);

        w.n++;
        if (o.res == R_THROUGH) {
            if (!w.through) w.first = -2000.0f + s;
            w.through++;
            if (o.dist < w.dMin) w.dMin = o.dist;
            if (o.dist > w.dMax) w.dMax = o.dist;
            if (o.landDy < w.dyMin) w.dyMin = o.landDy;
            if (o.landDy > w.dyMax) w.dyMax = o.landDy;
        } else if (o.res == R_WALL) {
            w.wall++;
        } else {
            w.other++;
        }
    }
    return w;
}

/* for one drop height: every wall distance in a 60-unit band around the landing point, every alignment */
static void dropRow(int drop, int spikes) {
    int wd, tot = 0, th = 0, bestW = 0, wmin = 0, wmax = 0;
    f32 best = 0.0f, dMin = 999.0f, dMax = 0.0f, dyMin = 999.0f, dyMax = -999.0f;
    int land;
    Geo far = { drop, 2500, 400, 0, 0, 0, 0, 0, 0, 0 };
    Out o;

    /* where does an unobstructed roll touch down? */
    build(&far);
    trial(&far, -2000.0f, 0, spikes, 0);
    land = 0;
    {
        int f;
        sPrevBtn = 0;
        spawnGoron(drop, -2000.0f, 0);
        gSaveContext.save.saveInfo.playerData.magic = spikes ? 0x30 : 0;
        for (f = 1; f < 400; f++) {
            step((f >= 3) ? BTN_A : 0, 0, 60);
            if ((pl->actor.world.pos.z > 0.0f) && (pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) { land = pl->actor.world.pos.z; break; }
        }
    }
    for (wd = land - 30; wd < land + 45; wd += 3) {
        Geo g = { drop, wd, 400, 0, 0, 0, 0, 0, 0, 0 };
        Sw w = sweep(&g, spikes, 0);

        tot += w.n;
        th += w.through;
        if (w.through) {
            f32 fr = (f32)w.through / w.n;
            if (!wmin) wmin = wd;
            wmax = wd;
            if (fr > best) { best = fr; bestW = wd; }
            if (w.dMin < dMin) dMin = w.dMin;
            if (w.dMax > dMax) dMax = w.dMax;
            if (w.dyMin < dyMin) dyMin = w.dyMin;
            if (w.dyMax > dyMax) dyMax = w.dyMax;
        }
    }
    if (th) {
        printf("  drop %3d: goes through for walls %3d-%3d past the lip; best wall %3d: %2.0f%% of alignments; fall step %.1f..%.1f; wall was %.1f-%.1f ahead\n",
               drop, wmin, wmax, bestW, best * 100.0f, dyMin, dyMax, dMin, dMax);
    } else {
        printf("  drop %3d: never (%d attempts, landing about %d past the lip)\n", drop, tot, land);
    }
}

typedef struct { int tried, through, bestW, wmin, wmax; f32 best, z0; Out o; } Scan;

/* all wall distances from..to, all alignments (0.5 apart) for one shape */
static Scan scan(Geo g, int spikes, f32 deg, int from, int to) {
    Scan r;
    s16 yaw = (s16)(deg * 182.04444f);
    f32 c = Math_CosS(yaw), s, len = (spikes ? 27.0f : 23.4f) * c;

    memset(&r, 0, sizeof(r));
    for (g.wallDist = from; g.wallDist <= to; g.wallDist++) {
        int n = 0, th = 0;
        f32 z0 = 0.0f;

        build(&g);
        for (s = 0.0f; s < len; s += 0.5f) {
            Out o = trial(&g, -2000.0f * c + s, yaw, spikes, 0);
            n++;
            if (o.res == R_THROUGH) {
                if (!th) { z0 = -2000.0f * c + s; if (r.best == 0.0f) { r.o = o; } }
                th++;
            }
        }
        r.tried += n;
        r.through += th;
        if (th) {
            if (!r.wmin) r.wmin = g.wallDist;
            r.wmax = g.wallDist;
            if ((f32)th / n > r.best) { r.best = (f32)th / n; r.bestW = g.wallDist; r.z0 = z0; r.o = trial(&g, z0, yaw, spikes, 0); }
        }
    }
    return r;
}

static void show(const char* label, Scan r) {
    if (r.through) {
        printf("  %-46s THROUGH for walls %d-%d; best %d: %2.0f%% of alignments; ends %.0f behind the wall, y=%.0f, %s\n", label, r.wmin,
               r.wmax, r.bestW, r.best * 100.0f, r.o.z - r.bestW, r.o.y, r.o.ground ? "on a floor" : "falling");
    } else {
        printf("  %-46s never (%d attempts)%s\n", label, r.tried, r.tried ? "" : "  <-- HARNESS ERROR, nothing was run");
    }
}

static int findAny(Geo* g, int spikes, int from, int to, f32* z0) {
    int wd;

    for (wd = from; wd < to; wd++) {
        Sw w;
        g->wallDist = wd;
        w = sweep(g, spikes, 0);
        if (w.through) { *z0 = w.first; return 1; }
    }
    return 0;
}

int main(int argc, char** argv) {
    const char* mode = (argc > 1) ? argv[1] : "demo";
    int i;

    play = calloc(1, sizeof(PlayState));
    pl = calloc(1, sizeof(Player));
    gRegEditor = calloc(1, sizeof(RegEditor));
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &pl->actor;
    play->actorCtx.actorLists[ACTORCAT_PLAYER].length = 1;
    play->cameraPtrs[0] = &sCam;
    play->roomCtx.prevRoom.num = -1;

    if (!strcmp(mode, "demo")) {
        Geo g = { 200, 430, 400, 0, 0, 0, 0, 0, 0, 0 };
        f32 z0 = 0.0f;
        Out o;

        printf("sizeof(Player)=0x%X (the decomp gives 0xD78 for the console)\n", (int)sizeof(Player));
        printf("mesh (synthetic): platform 200 above a flat floor, upright wall facing it, same floor continues behind the wall\n\n");
        if (!findAny(&g, 1, 420, 480, &z0)) { printf("no alignment found\n"); return 1; }
        printf("[1] spiked roll, wall %d past the lip, start z=%.2f\n", g.wallDist, z0);
        build(&g);
        o = trial(&g, z0, 0, 1, 1);
        printf("  RESULT: %s. Now %.1f units behind the wall plane, y=%.1f, %s\n\n", rn(o.res), o.z - g.wallDist, o.y, o.ground ? "on the ground, still rolling" : "airborne");
        printf("[2] CONTROL: same run, but the two rolling bits are hidden from the collision call while airborne\n");
        sHideRoll = 1;
        o = trial(&g, z0, 0, 1, 1);
        sHideRoll = 0;
        printf("  RESULT: %s at z=%.1f (wall %d)\n\n", rn(o.res), o.z, g.wallDist);
        printf("[3] CONTROL: same mesh, start 10 units further back (different alignment)\n");
        o = trial(&g, z0 - 10.0f, 0, 1, 1);
        printf("  RESULT: %s\n\n", rn(o.res));
    } else if (!strcmp(mode, "drops")) {
        static const int d1[] = { 100, 140, 150, 158, 160, 162, 170, 182, 184, 200, 230, 260, 300, 400, 500, 700 };
        static const int d2[] = { 80, 100, 110, 116, 118, 120, 130, 140, 160, 200, 300, 400, 600 };

        printf("[4] spiked roll (speed 18): 25 wall distances x 108 alignments per drop height\n");
        for (i = 0; i < ARRAY_COUNT(d1); i++) dropRow(d1[i], 1);
        printf("[5] plain roll, no magic (speed 15.6): 25 wall distances x 94 alignments per drop height\n");
        for (i = 0; i < ARRAY_COUNT(d2); i++) dropRow(d2[i], 0);
    } else if (!strcmp(mode, "variants")) {
        Geo g = { 200, 0, 400, 0, 0, 0, 0, 0, 0, 0 };
        static const int deg[] = { 0, 10, 20, 30, 40, 43, 46 };
        static const char* const degN[] = { "spiked, head on", "spiked, 10 degrees off", "spiked, 20 degrees off", "spiked, 30 degrees off",
                                            "spiked, 40 degrees off", "spiked, 43 degrees off", "spiked, 46 degrees off" };
        static const int th[] = { 4, 8, 16, 30 };
        static const char* const thN[] = { "gate 4 units thick", "gate 8 units thick", "gate 16 units thick", "block 30 units thick" };
        static const int hi[] = { 20, 40, 50, 55, 60, 70, 80, 90 };
        static const char* const hiN[] = { "ledge 20 high, floor on top", "ledge 40 high, floor on top", "ledge 50 high, floor on top", "ledge 55 high, floor on top",
                                           "ledge 60 high, floor on top", "ledge 70 high, floor on top", "ledge 80 high, floor on top", "ledge 90 high, floor on top" };

        printf("[6] approach angle (drop 200)\n");
        for (i = 0; i < ARRAY_COUNT(deg); i++) show(degN[i], scan(g, 1, deg[i], 270, 470));
        printf("[7] what stands there (drop 200, head on)\n");
        for (i = 0; i < ARRAY_COUNT(th); i++) { Geo h = g; h.thick = th[i]; show(thN[i], scan(h, 1, 0, 420, 465)); }
        { Geo h = g; h.dyna = 1; show("wall is a moving object (door, gate)", scan(h, 1, 0, 420, 465)); }
        { Geo h = g; h.dyna = 2; show("landing floor is a moving object", scan(h, 1, 0, 420, 465)); }
        { Geo h = g; h.behind = -9999; show("nothing at all behind the wall", scan(h, 1, 0, 420, 465)); }
        printf("[8] cliff with a floor on top (drop 300)\n");
        for (i = 0; i < ARRAY_COUNT(hi); i++) { Geo h = g; h.drop = 300; h.behind = h.wallTop = hi[i]; show(hiN[i], scan(h, 1, 0, 525, 575)); }
    } else if (!strcmp(mode, "standins")) {
        /* which generated stand-ins does a complete run-up, fall, pass-through and one wall bounce really call? */
        extern struct { const char* n; unsigned c; } gStub[];
        Geo g = { 200, 433, 400, 0, 0, 0, 0, 0, 0, 1 };

        build(&g);
        trial(&g, -1979.25f, 0, 1, 0);
        trial(&g, -1995.0f, 0, 1, 0);
        trial(&g, -1979.25f, 0, 0, 0);
        for (i = 0; gStub[i].n != NULL; i++) {
            if (gStub[i].c) printf("  %6u %s\n", gStub[i].c, gStub[i].n);
        }
    } else if (!strcmp(mode, "dyna")) {
        int d;
        for (d = 0; d < 3; d++) {
            Geo g = { 200, 433, 400, 0, 0, 0, 0, 0, 0, 0 };
            Out o;
            g.dyna = d;
            build(&g);
            printf("[7b] %s, wall 433, start z=-1979.25\n", d == 0 ? "everything is scene collision" : d == 1 ? "the WALL is a moving object" : "the landing FLOOR is a moving object");
            o = trial(&g, -1979.25f, 0, 1, 1);
            printf("  RESULT: %s (wallBgId %d)\n", rn(o.res), pl->actor.wallBgId);
        }
    } else if (!strcmp(mode, "flat")) {
        /* the no-fall variant: a steep but still floor-class ramp (under 60 degrees) right in front of the wall */
        static const int hw[][2] = { { 24, 24 }, { 30, 24 }, { 36, 24 }, { 27, 18 }, { 30, 18 }, { 20, 12 }, { 25, 15 }, { 40, 24 }, { 50, 30 }, { 24, 20 }, { 40, 30 } };

        printf("[9] flat run into a steep ramp with a wall behind it, no fall at all (spiked, head on)\n");
        for (i = 0; i < ARRAY_COUNT(hw); i++) {
            Geo h = { 0, 0, 400, 0, 0, 0, 0, 0, 0, 0 };
            Scan a, b;
            h.skirtH = hw[i][0]; h.skirtW = hw[i][1];
            a = scan(h, 1, 0, 300, 326);
            sHideRoll = 2; b = scan(h, 1, 0, 300, 326); sHideRoll = 0;
            printf("  ramp %2d high, %2d deep: rolling %4d/%d through, control (rolling bits hidden) %4d/%d through\n", hw[i][0], hw[i][1], a.through, a.tried, b.through, b.tried);
        }
    } else if (!strcmp(mode, "ramps")) {
        static const int rr[][3] = { { 60, 40, 100 }, { 100, 40, 100 }, { 100, 58, 100 }, { 60, 58, 100 }, { 120, 58, 100 }, { 100, 36, 50 }, { 60, 70, 100 }, { 100, 70, 100 } };

        printf("[10] launch ramp at the lip\n");
        for (i = 0; i < ARRAY_COUNT(rr); i++) {
            int sp;
            for (sp = 1; sp >= 0; sp--) {
                Geo h = { 0, 0, 400, 0, 0, 0, 0, 0, 0, 0 };
                Scan r;
                h.drop = rr[i][0]; h.rampH = rr[i][1]; h.rampW = rr[i][2];
                r = scan(h, sp, 0, 100, 900);
                printf("  lip %3d above the landing floor, ramp %d up over %d (%s): ", rr[i][0], rr[i][1], rr[i][2], sp ? "spiked" : "plain ");
                if (r.through) printf("THROUGH for walls %d-%d, best %d: %2.0f%%\n", r.wmin, r.wmax, r.bestW, r.best * 100.0f); else printf("never (%d attempts)\n", r.tried);
            }
        }
    }
    return 0;
}
