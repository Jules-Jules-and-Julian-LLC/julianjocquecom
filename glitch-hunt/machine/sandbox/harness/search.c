/* Random search for ways through walls and floors.
 *
 * Real code: everything that moves the player (Player_Update through Actor_UpdateAll, all of z_bgcheck.c).
 * Harness: the rooms, the pad scripts, a few enemy-side writes (knockback request, shield bounce flag, push from
 * another actor's cylinder, a moving block) made exactly where the game's own actors make them, and the oracle.
 *
 * usage: search run  SEED SECONDS OUT.jsonl [FORM ACT GEO]   random search (-1 = any)
 *        search replay  'form act geo speedless-numbers...'   one case with a frame trace (numbers as printed in "case")
 *        search min  FILE.jsonl OUT.jsonl                      minimise each case in FILE
 */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...); extern int fprintf(void*, const char*, ...); extern int sprintf(char*, const char*, ...);
extern void* fopen(const char*, const char*); extern int fclose(void*); extern int fflush(void*); extern char* fgets(char*, int, void*);
extern int sscanf(const char*, const char*, ...); extern char* strstr(const char*, const char*); extern int strcmp(const char*, const char*);
extern int atoi(const char*); extern double strtod(const char*, char**); extern long time(long*); extern long clock(void);
extern double sin(double); extern double cos(double); extern double tan(double); extern double fabs(double); extern double sqrt(double); extern double floor(double); extern double asin(double);
extern void* memset(void*, int, unsigned int); extern void* memcpy(void*, const void*, unsigned int);
extern void* mmap(void*, unsigned int, int, int, int, long); extern void* signal(int, void (*)(int));
extern int __sigsetjmp(void*, int); extern void siglongjmp(void*, int); extern void exit(int); extern int abs(int);
typedef struct { void* a; void* b; void* c; void* d; } DlInfo; extern int dladdr(void*, DlInfo*);

#define RAD (3.14159265358979 / 180)
#define WAIST (268 * 0.1f)      /* the wall check height Player_ProcessSceneCollision passes */
enum { A_RUN, A_ROLL, A_BACKFLIP, A_SIDEHOP, A_JUMPATK, A_GROLL, A_GSPIKE, A_GPOUND, A_DSPIN, A_SWIM, A_DOLPHIN, A_KNOCK, A_BIGHIT, A_RECOIL,
       A_PUSHOC, A_HOPRUN, A_ZWALK, A_DLAUNCH, A_MAX };
static const char* sActN[A_MAX] = { "run", "roll", "backflip", "sidehop", "jump attack", "goron roll", "goron spikes", "goron pound from roll", "deku spin",
    "swim", "zora fast swim", "knockback", "big hit (speed 23)", "shield recoil", "run + pushed by another actor", "run off ledge", "z-target walk", "deku flower launch" };
static const char* sFormN[5] = { "fierce deity", "goron", "zora", "deku", "human" };
enum { G_WALL, G_CORNER, G_PILLAR_CORNER, G_SEAM, G_RAMPWALL, G_DOWNWALL, G_CROSSSLOPE, G_LEAN, G_LEDGE, G_LOWCEIL, G_STAIRS, G_BOX, G_SLAB, G_WATER,
       G_VALLEY, G_GAP, G_BLOCK, G_DOOR, G_MAX };
static const char* sGeoN[G_MAX] = { "single wall", "inner corner", "outer corner", "wall seams", "ramp up into wall", "ramp down into wall", "cross slope along wall",
    "leaning wall", "ledge with wall behind", "low ceiling", "stairs into wall", "small closed room", "thin slab", "water pool", "steep valley", "wall with gap below or low top",
    "moving block", "thin two-sided door" };

struct Case; static int caseYaw(const struct Case* c); static void refPoint(const struct Case* c, double* u, double* v);
extern void* stdout; extern unsigned alarm(unsigned);
typedef struct Case {
    int form, act, geo, frames;
    double g[8];              /* geometry numbers, meaning per geometry */
    double a[4];              /* action numbers */
    double u, v, dy;          /* start position in the room's own axes: u along the main wall, v towards it, dy above the floor */
    int yaw;                  /* facing, relative to the room (0 = straight at the main wall) */
} Case;
typedef struct Hit { int kind, frame, stay, poly, sub; float px, py, pz, x, y, z, speed, step; unsigned flags; void* fn; int wallSame; } Hit;

/* ---- harness memory that snapshots must not touch ---- */
typedef struct Img { Player p; Input in; int f; float y; } Img;
typedef struct Host {
    unsigned long long rng; long frames, cases, hits, crashes, skipped; long nAct[A_MAX], nGeo[G_MAX]; long hAct[A_MAX][G_MAX][5]; long att[5][A_MAX][G_MAX][12], hit[5][A_MAX][G_MAX][12]; int jb[64];
    Img img[5][A_MAX][24]; int nImg[5][A_MAX];
} Host;
static Host* H;
static Mesh sMesh, sBlk;
static double sPhi, sOx, sOz;                 /* room axes -> world */
static double rnd(void) { H->rng ^= H->rng << 13; H->rng ^= H->rng >> 7; H->rng ^= H->rng << 17; return (double)((H->rng >> 11) & 0x1FFFFFFFFFFFFFULL) / 9007199254740992.0; }
static double U(double a, double b) { return a + (b - a) * rnd(); }
static int I(int n) { return (int)(rnd() * n); }

/* ================= rooms ================= */
static void TR(double u, double y, double v, double* o) { o[0] = sOx + u * cos(sPhi) + v * sin(sPhi); o[1] = y; o[2] = sOz - u * sin(sPhi) + v * cos(sPhi); }
static void quad(Mesh* m, double u0, double y0, double v0, double u1, double y1, double v1, double u2, double y2, double v2, double u3, double y3, double v3) {
    double a[3], b[3], c[3], d[3]; TR(u0, y0, v0, a); TR(u1, y1, v1, b); TR(u2, y2, v2, c); TR(u3, y3, v3, d); Mesh_Quad(m, a, b, c, d, 0);
}
/* wall from (u0,v0) to (u1,v1); the front is on the left-hand side when walking u0->u1 with v pointing up the page mirrored: front = (-dv, du) flipped below */
static void wall(Mesh* m, double u0, double v0, double u1, double v1, double yb, double yt) { quad(m, u0, yb, v0, u0, yt, v0, u1, yt, v1, u1, yb, v1); }
static void floorQ(Mesh* m, double u0, double v0, double u1, double v1, double y) { quad(m, u0, y, v0, u0, y, v1, u1, y, v1, u1, y, v0); }
static void ceilQ(Mesh* m, double u0, double v0, double u1, double v1, double y) { quad(m, u0, y, v0, u1, y, v0, u1, y, v1, u0, y, v1); }

static double sFloorV0;       /* furthest allowed start distance */
static int sHasBlk; static double sBlkVel[3]; static double sBlkPos[3];
static void buildGeo(const Case* c) {
    Mesh* m = &sMesh; const double* g = c->g; double h = g[1]; int i;
    Mesh_Clear(m); sHasBlk = 0; sPhi = g[0] * RAD; sOx = g[6]; sOz = g[7]; sFloorV0 = -900;
    switch (c->geo) {
        case G_WALL:          /* g2: 0 one-sided, else thickness+1 with a back face. g3: floor height difference behind */
            floorQ(m, -900, -1000, 900, 0, 0); floorQ(m, -900, 0, 900, 700, g[3]);
            if (g[2] > 0 && g[4] > 0) wall(m, 900, g[2] - 1, -900, g[2] - 1, MIN(0, g[3]), h);   /* g4: the far face comes first in the file */
            wall(m, -900, 0, 900, 0, MIN(0, g[3]), h);
            if (g[2] > 0 && g[4] <= 0) wall(m, 900, g[2] - 1, -900, g[2] - 1, MIN(0, g[3]), h);
            break;
        case G_CORNER: {      /* interior angle g2; wall A along u at v=0 for u<=0, wall B from the apex back towards the player side */
            double t = g[2] * RAD; floorQ(m, -1400, -1400, 1400, 1400, 0);
            wall(m, -1300, 0, 0, 0, 0, h); wall(m, 0, 0, -1300 * cos(t), -1300 * sin(t), 0, h); break; }
        case G_PILLAR_CORNER: { double t = g[2] * RAD; floorQ(m, -1400, -1400, 1400, 1400, 0);
            wall(m, -1000, 0, 0, 0, 0, h); wall(m, 0, 0, 1000 * cos(t), 1000 * sin(t), 0, h); break; }
        case G_SEAM: { double u = -600, v = 0, u1, v1; int s = 0; floorQ(m, -1400, -1000, 1400, 1000, 0);
            for (i = 0; u < 600; i++) { double L = 30 + fabs(sin(g[2] + 7.1 * i)) * g[3], an = sin(g[4] + 3.3 * i) * g[5] * RAD;
                u1 = u + L * cos(an); v1 = v + L * sin(an); wall(m, u, v, u1, v1, 0, h); u = u1; v = v1; if (++s > 40) break; } break; }
        case G_RAMPWALL: { double t = tan(g[2] * RAD), d = g[3], ve = g[4] > 0 ? 0 : 500 / t; if (ve > 700) ve = 700;
            floorQ(m, -900, -1200, 900, -d, 0); quad(m, -900, 0, -d, -900, (d + ve) * t, ve, 900, (d + ve) * t, ve, 900, 0, -d);
            if (g[4] > 0) floorQ(m, -900, 0, 900, 700, d * t); wall(m, -900, 0, 900, 0, 0, MIN(d * t + h, 2000)); break; }
        case G_DOWNWALL: { double t = tan(g[2] * RAD), d = g[3]; floorQ(m, -900, -1200, 900, -d, d * t);
            quad(m, -900, d * t, -d, -900, 0, 0, 900, 0, 0, 900, d * t, -d); floorQ(m, -900, 0, 900, 700, g[4] > 0 ? 0 : -60);
            wall(m, -900, 0, 900, 0, -60, d * t + h); break; }
        case G_CROSSSLOPE: { double t = tan(g[2] * RAD); quad(m, -500, 500 * t, -1000, -500, 500 * t, 600, 500, -500 * t, 600, 500, -500 * t, -1000);
            wall(m, -500, 0, 500, 0, -500 * fabs(t) - 20, 500 * fabs(t) + h); break; }
        case G_LEAN: { double o = h * tan(g[2] * RAD); floorQ(m, -900, -1200, 900, 0, 0); floorQ(m, -900, 0, 900, 900, 0);   /* g2>0: leans away (faces up a little) */
            quad(m, -900, 0, 0, -900, h, o, 900, h, o, 900, 0, 0); break; }
        case G_LEDGE: { double st = g[2], dp = g[3]; floorQ(m, -900, -1200, 900, 0, 0); wall(m, -900, 0, 900, 0, 0, st); floorQ(m, -900, 0, 900, dp, st);
            wall(m, -900, dp, 900, dp, st, st + h); floorQ(m, -900, dp, 900, dp + 600, g[4] > 0 ? st : 0);
            if (g[5] > 0) { ceilQ(m, -900, -400, 900, dp + 300, st + g[5]); } break; }
        case G_LOWCEIL: floorQ(m, -900, -1200, 900, 700, 0); wall(m, -900, 0, 900, 0, 0, MAX(h, g[2] + 60)); ceilQ(m, -900, -g[3], 900, 0, g[2]);
            wall(m, -900, -g[3], 900, -g[3], g[2], g[2] + 200); break;
        case G_STAIRS: { int n = (int)g[4]; double y = 0, v = -n * g[3]; floorQ(m, -900, -1200, 900, v, 0);
            for (i = 0; i < n; i++) { wall(m, -900, v, 900, v, y, y + g[2]); y += g[2]; floorQ(m, -900, v, 900, v + g[3], y); v += g[3]; }
            wall(m, -900, 0, 900, 0, 0, y + h); floorQ(m, -900, 0, 900, 600, y); break; }
        case G_BOX: { double w = g[2] / 2, l = g[3]; floorQ(m, -1200, -1400, 1200, 1200, 0); wall(m, -w, 0, w, 0, 0, h); wall(m, w, 0, w, -l, 0, h); wall(m, w, -l, -w, -l, 0, h);
            wall(m, -w, -l, -w, 0, 0, h); if (g[4] > 0) ceilQ(m, -w, -l, w, 0, g[4]); sFloorV0 = -l; break; }
        case G_SLAB: { double w = g[2] / 2, d = g[3]; floorQ(m, -900, -1200, 900, 900, 0); if (g[4] > 0) wall(m, w, d, -w, d, 0, h); wall(m, -w, 0, w, 0, 0, h); wall(m, w, 0, w, d, 0, h);
            if (g[4] <= 0) wall(m, w, d, -w, d, 0, h); wall(m, -w, d, -w, 0, 0, h); floorQ(m, -w, 0, w, d, h); break; }
        case G_WATER: { double D = g[2]; floorQ(m, -900, -1200, 900, 600, -D); wall(m, -900, 0, 900, 0, -D, h); if (g[3] > 0) floorQ(m, -900, 0, 900, 600, h);
            { double p[3], lo[2] = { 30000, 30000 }, hi[2] = { -30000, -30000 }; int k; for (k = 0; k < 4; k++) { TR(k & 1 ? 900 : -900, 0, k & 2 ? 0 : -1200, p); lo[0] = MIN(lo[0], p[0]); hi[0] = MAX(hi[0], p[0]); lo[1] = MIN(lo[1], p[2]); hi[1] = MAX(hi[1], p[2]); }
              Mesh_Water(m, lo[0], lo[1], hi[0] - lo[0], hi[1] - lo[1], 0); } break; }
        case G_VALLEY: { double t1 = tan(g[2] * RAD), t2 = tan(g[3] * RAD), d = 400; floorQ(m, -900, -1200, 900, -g[4], 0);
            quad(m, -900, 0, -g[4], -900, d * t1, d - g[4], 900, d * t1, d - g[4], 900, 0, -g[4]);
            quad(m, -900, 0, 0, -900, h, h / t2, 900, h, h / t2, 900, 0, 0); wall(m, -900, 60, 900, 60, 0, h + 200); break; }
        case G_GAP: floorQ(m, -900, -1200, 900, 700, 0); wall(m, -900, 0, 900, 0, g[2], g[2] + h); if (g[3] > 0) { wall(m, 900, g[3], -900, g[3], g[2], g[2] + h); ceilQ(m, -900, 0, 900, g[3], g[2]); floorQ(m, -900, 0, 900, g[3], g[2] + h); } break;
        case G_BLOCK: case G_DOOR: floorQ(m, -900, -1400, 900, 800, 0); if (g[5] > 0) wall(m, -900, 0, 900, 0, 0, h + 200); break;
    }
    /* a deep safety floor so a fall through the world is seen, not lost */
    floorQ(m, -2000, -2000, 2000, 2000, -1500);
    Mesh_Finish(m);
}

/* ---- a moving solid block or a thin two-sided door, as a real DynaPolyActor ---- */
static DynaPolyActor* sBlock;
static void BlockUpdate(Actor* a, PlayState* p) { a->world.pos.x += sBlkVel[0]; a->world.pos.y += sBlkVel[1]; a->world.pos.z += sBlkVel[2]; }
static void BlockInit(Actor* a, PlayState* p) { DynaPolyActor* d = (DynaPolyActor*)a; Actor_SetScale(a, 1.0f); DynaPolyActor_Init(d, 1); DynaPolyActor_LoadMesh(p, d, &sBlk.h); }
static ActorProfile sBlockProfile = { ACTOR_OBJ_OSHIHIKI, ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(DynaPolyActor), BlockInit, NULL, BlockUpdate, NULL };
extern ActorOverlay gActorOverlayTable[];
static void addBlock(const Case* c) {
    const double* g = c->g; double w = g[2] / 2, d = g[3] / 2, h = g[1], o[3], ph = sPhi, ox = sOx, oz = sOz; Mesh* m = &sBlk;
    Mesh_Clear(m); sOx = sOz = 0;
    wall(m, -w, -d, w, -d, 0, h); wall(m, w, -d, w, d, 0, h); wall(m, w, d, -w, d, 0, h); wall(m, -w, d, -w, -d, 0, h);
    floorQ(m, -w, -d, w, d, h); ceilQ(m, -w, -d, w, d, 0); Mesh_Finish(m); sOx = ox; sOz = oz;
    TR(0, g[5] > 0 ? 0 : 0, c->geo == G_DOOR ? 0 : -g[4], o);
    sBlkVel[0] = c->a[2] * sin(ph + c->a[3] * RAD); sBlkVel[1] = 0; sBlkVel[2] = c->a[2] * cos(ph + c->a[3] * RAD);
    if (c->geo == G_DOOR) { sBlkVel[0] = sBlkVel[2] = 0; sBlkVel[1] = c->a[2]; }
    gActorOverlayTable[ACTOR_OBJ_OSHIHIKI].profile = &sBlockProfile;
    sBlock = (DynaPolyActor*)Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_OSHIHIKI, o[0], o[1], o[2], 0, 0, 0, 0);
    sHasBlk = 1;
}

/* ================= pads ================= */
static int sStickYaw;    /* world yaw the stick points to */
static Pad script(const Case* c, int f, int yaw) {
    Pad p = { 0, 0, 0 }; double mag = c->a[0] > 0 ? c->a[0] : 127; int act = c->act;
    gSim.camYaw = yaw; p.y = (signed char)mag;
    switch (act) {
        case A_ROLL: if (f % 14 == 8) p.btn = BTN_A; break;
        case A_BACKFLIP: p.y = f % 20 >= 3 ? -127 : 0; p.btn = BTN_Z; if (f % 20 == 6) p.btn |= BTN_A; break;
        case A_SIDEHOP: p.y = 0; p.x = f % 20 >= 3 ? 127 : 0; p.btn = BTN_Z; if (f % 20 == 6) p.btn |= BTN_A; break;
        case A_JUMPATK: if (f < 14) { p.y = 0; if (f == 1) p.btn = BTN_B; } else { p.btn = BTN_Z; if (f % 26 == 18) p.btn |= BTN_A; } break;
        case A_GROLL: case A_GSPIKE: p.btn = BTN_A; break;
        case A_GPOUND: p.btn = BTN_A; if (f % 40 == 34) p.btn |= BTN_B; break;
        case A_DSPIN: if (f % 18 == 8) p.btn = BTN_A; break;
        case A_SWIM: if (f % 8 < 4) p.btn = 0; break;
        case A_DOLPHIN: p.btn = BTN_A; break;
        case A_BIGHIT: case A_RECOIL: p.y = 0; break;
        case A_KNOCK: p.y = f < 2 ? 0 : (signed char)(c->a[3] > 0 ? 127 : 0); break;
        case A_ZWALK: p.btn = BTN_Z; break;
        default: break;
    }
    return p;
}
/* enemy-side writes, at the point in the frame where the game's own actors make them (before the player updates) */
static void inject(const Case* c, int f, int yaw) {
    if (f == 1 && c->act == A_KNOCK) func_800B8D10(&gPlay, NULL, c->a[1], (s16)(yaw), c->a[2], 3, 0);
    if (f == 1 && c->act == A_BIGHIT) { gP->actor.colChkInfo.damage = 8; gP->cylinder.base.acFlags |= AC_HIT; gP->cylinder.base.ac = &gP->actor; gP->actor.shape.rot.y = yaw; }
    if (f == 1 && c->act == A_RECOIL) { gP->shieldQuad.base.acFlags |= AC_BOUNCED; }
    if (c->act == A_PUSHOC && f >= 1 && f < 1 + (int)c->a[3]) { double a = c->a[2] * RAD + yaw / 32768.0 * 3.14159265358979;
        gP->actor.colChkInfo.displacement.x = c->a[1] * sin(a); gP->actor.colChkInfo.displacement.z = c->a[1] * cos(a); }
}
/* one frame with an injection between the collider pass and the actor update (same order as Play_UpdateMain) */
extern void (*gSimPreUpdate)(void);
static const Case* sCurCase; static int sCurF, sCurYaw;
static void preUpdate(void) { if (sCurCase) inject(sCurCase, sCurF, sCurYaw); }

/* ================= run-up library: real player states recorded on a flat training floor ================= */
static int formAllows(int form, int act) {
    switch (act) {
        case A_GROLL: case A_GSPIKE: case A_GPOUND: return form == PLAYER_FORM_GORON;
        case A_DSPIN: case A_DLAUNCH: return form == PLAYER_FORM_DEKU;
        case A_DOLPHIN: return form == PLAYER_FORM_ZORA;
        case A_SWIM: return form == PLAYER_FORM_HUMAN || form == PLAYER_FORM_ZORA || form == PLAYER_FORM_FIERCE_DEITY;
        case A_JUMPATK: return form == PLAYER_FORM_HUMAN || form == PLAYER_FORM_ZORA || form == PLAYER_FORM_FIERCE_DEITY;
        case A_ROLL: case A_BACKFLIP: case A_SIDEHOP: return form != PLAYER_FORM_GORON && !(act == A_ROLL && form == PLAYER_FORM_DEKU);
        case A_RECOIL: return form != PLAYER_FORM_GORON && form != PLAYER_FORM_DEKU;
    }
    return 1;
}
static void makeImages(void) {
    int form, act, f; Case c; memset(&c, 0, sizeof(c));
    for (form = 0; form < 5; form++) for (act = 0; act < A_MAX; act++) {
        int n = 0, start = 22, len = 60, water = (act == A_SWIM || act == A_DOLPHIN);
        H->nImg[form][act] = 0; if (!formAllows(form, act)) continue;
        c.form = form; c.act = act; sPhi = sOx = sOz = 0;
        Mesh_Clear(&sMesh); floorQ(&sMesh, -3000, -8000, 3000, 8000, water ? -400 : 0); if (water) Mesh_Water(&sMesh, -3000, -8000, 6000, 16000, 0); Mesh_Finish(&sMesh);
        Sim_LoadScene(&sMesh); Sim_Spawn(form, 0, water ? -60 : 0, -6000, 0);
        for (f = 0; f < start; f++) { Pad q = { 0, 0, 0 }; Sim_Step(q); }
        if (act == A_GSPIKE) len = 110; if (act == A_KNOCK || act == A_BIGHIT || act == A_RECOIL) len = 1;
        for (f = 0; f < len; f++) {
            int take = (act == A_GSPIKE) ? (f >= 80) : (act == A_KNOCK || act == A_BIGHIT || act == A_RECOIL) ? 1 : (f >= 12);
            sCurCase = NULL;
            if (take && n < 24 && (len < 10 || f % 2 == 0)) { Img* im = &H->img[form][act][n++]; im->p = *gP; im->in = gPlay.state.input[0]; im->f = f; im->y = gP->actor.world.pos.y; }
            Sim_Step(script(&c, f, 0));
        }
        H->nImg[form][act] = n;
    }
}
/* turn a recorded state by dyaw and put it down at x,y,z */
static void putImage(const Img* im, int yaw, float x, float y, float z) {
    Actor keep = gP->actor; float s = Math_SinS(yaw), co = Math_CosS(yaw), vx, vz; Vec3f v;
    *gP = im->p; gPlay.state.input[0] = im->in;
    gP->actor.next = keep.next; gP->actor.prev = keep.prev; gP->actor.overlayEntry = keep.overlayEntry;
    gP->actor.world.rot.y += yaw; gP->actor.shape.rot.y += yaw; gP->yaw += yaw; gP->actor.home.rot.y += yaw; gP->actor.focus.rot.y += yaw; gP->unk_B28 += yaw; gP->parallelYaw += yaw;
    vx = gP->actor.velocity.x; vz = gP->actor.velocity.z; gP->actor.velocity.x = vx * co + vz * s; gP->actor.velocity.z = vz * co - vx * s;
    v.x = x; v.y = y; v.z = z; gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = v; gP->fallStartHeight = y;
    gP->actor.floorPoly = gP->actor.wallPoly = NULL; gP->actor.floorBgId = gP->actor.wallBgId = BGCHECK_SCENE;
}

/* ================= oracle ================= */
typedef struct { double x, y, z; } D3;
static D3 vtx(Mesh* m, int i) { D3 r; r.x = m->v[i].x; r.y = m->v[i].y; r.z = m->v[i].z; return r; }
/* does the segment p->q go through triangle i of m from the front to the back? */
static int crosses(Mesh* m, int i, D3 p, D3 q, double* dq) {
    CollisionPoly* t = &m->p[i]; D3 a = vtx(m, t->flags_vIA & 0x1FFF), b = vtx(m, t->flags_vIB & 0x1FFF), c = vtx(m, t->vIC), n, h; double dp, s, l; int k;
    n.x = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y); n.y = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z); n.z = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    l = sqrt(n.x * n.x + n.y * n.y + n.z * n.z); n.x /= l; n.y /= l; n.z /= l;
    dp = n.x * (p.x - a.x) + n.y * (p.y - a.y) + n.z * (p.z - a.z); *dq = n.x * (q.x - a.x) + n.y * (q.y - a.y) + n.z * (q.z - a.z);
    if (dp < 0 || *dq >= 0) return 0;
    s = dp / (dp - *dq); h.x = p.x + (q.x - p.x) * s; h.y = p.y + (q.y - p.y) * s; h.z = p.z + (q.z - p.z) * s;
    for (k = 0; k < 3; k++) { D3 e0 = k == 0 ? a : k == 1 ? b : c, e1 = k == 0 ? b : k == 1 ? c : a; double cx, cy, cz;
        cx = (e1.y - e0.y) * (h.z - e0.z) - (e1.z - e0.z) * (h.y - e0.y); cy = (e1.z - e0.z) * (h.x - e0.x) - (e1.x - e0.x) * (h.z - e0.z); cz = (e1.x - e0.x) * (h.y - e0.y) - (e1.y - e0.y) * (h.x - e0.x);
        if (cx * n.x + cy * n.y + cz * n.z < -1e-6 * l) return 0; }
    return 1;
}
static double planeDist(Mesh* m, int i, D3 q) { CollisionPoly* t = &m->p[i]; D3 a = vtx(m, t->flags_vIA & 0x1FFF), b = vtx(m, t->flags_vIB & 0x1FFF), c = vtx(m, t->vIC), n; double l;
    n.x = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y); n.y = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z); n.z = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    l = sqrt(n.x * n.x + n.y * n.y + n.z * n.z); return (n.x * (q.x - a.x) + n.y * (q.y - a.y) + n.z * (q.z - a.z)) / l; }
/* is q (x,z) inside the triangle's or its quad partner's outline? */
static int underTri(Mesh* m, int i, D3 q) { int j, k; for (j = 0; j < 2; j++) { CollisionPoly* t; int pos = 0, neg = 0; if (j) i ^= 1; if (i >= m->np) continue; t = &m->p[i];
    for (k = 0; k < 3; k++) { D3 a = vtx(m, t->vtxData[k] & 0x1FFF), b = vtx(m, t->vtxData[(k + 1) % 3] & 0x1FFF); double c = (b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x); if (c > 1e-9) pos++; if (c < -1e-9) neg++; }
    if (!(pos && neg)) return 1; } return 0; }
static double botOf(Mesh* m, int i) { double r = 1e9; int k; for (k = 0; k < 3; k++) r = MIN(r, m->v[m->p[i].vtxData[k] & 0x1FFF].y); return r; }
static double topOf(Mesh* m, int i) { double r = -1e9; int k; for (k = 0; k < 3; k++) r = MAX(r, m->v[m->p[i].vtxData[k] & 0x1FFF].y); return r; }

/* position after the collision step of this frame, seen from outside (linker wrap, the real function runs) */
static Vec3f sAfterBg, sBeforeBg; static CollisionPoly* sWallAfterBg; static u16 sFlagsAfterBg; static u32 sBgFlags;
void __real_Actor_UpdateBgCheckInfo(PlayState*, Actor*, f32, f32, f32, u32);
void __wrap_Actor_UpdateBgCheckInfo(PlayState* p, Actor* a, f32 h, f32 r, f32 ch, u32 fl) {
    if ((Player*)a == gP) sBeforeBg = a->world.pos;
    __real_Actor_UpdateBgCheckInfo(p, a, h, r, ch, fl);
    if ((Player*)a == gP) { sAfterBg = a->world.pos; sWallAfterBg = a->wallPoly; sFlagsAfterBg = a->bgCheckFlags; sBgFlags = fl; }
}

static D3 waist(Vec3f v) { D3 r; r.x = v.x; r.y = (double)v.y + WAIST; r.z = v.z; return r; }
static const char* fnName(void* f) { DlInfo d; if (dladdr(f, &d) && d.c) return d.c; return "?"; }
static int sTrace;
enum { K_NONE, K_WALL, K_FLOOR, K_BLOCK, K_CRASH };

/* returns 1 and fills h when the player goes through something and is still behind it `stay` frames later */
static int runCase(const Case* c, const Img* im, Hit* h) {
    double p0[3]; int f, k, i, yaw = caseYaw(c), hitF = -1; Vec3f prev, cur; Mesh* m = &sMesh; int cand = -1, candKind = 0, stay = 0; float startY; CollisionPoly* fp; s32 bg; Vec3f tp; Vec3f blkOld = { 0, 0, 0 }, blkNow = { 0, 0, 0 };
    memset(h, 0, sizeof(*h));
    TR(c->u, 0, c->v, p0); tp.x = p0[0]; tp.y = 1200; tp.z = p0[2];
    /* floor under the start: highest one-sided floor seen from high above that is not over a ceiling */
    startY = BgCheck_EntityRaycastFloor1(&gPlay.colCtx, &fp, &tp);
    if (startY < -1000 && c->geo != G_WATER) return -1;
    if (c->geo == G_WATER) startY = (c->act == A_SWIM || c->act == A_DOLPHIN) ? MAX(im->y, 12 - c->g[2]) : 0;
    else startY += im->y;
    putImage(im, yaw, p0[0], startY + c->dy, p0[2]);
    /* the start must be a position the game itself would leave him in: push out of walls, then demand it is stable */
    { Vec3f a = gP->actor.world.pos, r; CollisionPoly* wp; s32 b; int n; float rad = gP->ageProperties->wallCheckRadius;
      for (n = 0; n < 4; n++) { if (!BgCheck_EntitySphVsWall3(&gPlay.colCtx, &r, &a, &a, rad, &wp, &b, &gP->actor, WAIST)) break; a.x = r.x; a.z = r.z; }
      if (n == 4) return -1;
      { D3 s, e; double dq, ru, rv; refPoint(c, &ru, &rv); TR(ru, 0, rv, p0); s.x = p0[0]; s.y = (double)a.y + WAIST; s.z = p0[2]; e = waist(a);
        for (i = 0; i < m->np; i++) if (ABS(m->p[i].normal.y) < 0x4000 && crosses(m, i, s, e, &dq)) return -1;
        if (sHasBlk) { D3 q = e; q.x -= sBlock->actor.world.pos.x; q.y -= sBlock->actor.world.pos.y; q.z -= sBlock->actor.world.pos.z; for (i = 0, k = 1; i < sBlk.np; i++) if (planeDist(&sBlk, i, q) > (i < 8 ? rad : 0)) k = 0; if (k) return -1; } }
      gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = a; }
    prev = gP->actor.world.pos; sCurCase = c; sCurYaw = yaw; if (sHasBlk) blkOld = blkNow = sBlock->actor.world.pos;
    for (f = 0; f < c->frames; f++) {
        Vec3f bp = { 0, 0, 0 }; D3 a, b; double dq; void* fn = gP->actionFunc; float vyBefore = gP->actor.velocity.y;
        if (sHasBlk) { bp = blkOld; blkOld = blkNow = sBlock->actor.world.pos; }
        sCurF = f; sAfterBg = prev; sBeforeBg = prev; sWallAfterBg = NULL; sFlagsAfterBg = 0;
        Sim_Step(script(c, im->f + f, yaw + (int)(c->a[1] * (c->act == A_RUN || c->act == A_GROLL ? f : 0)))); H->frames++;
        cur = gP->actor.world.pos;
        if (sTrace) printf("  f%-2d %-28s pos %9.3f %9.3f %9.3f  asked %9.3f %9.3f %9.3f  spd %6.2f vy %6.2f flags %04x%s%s\n", f, fnName(gP->actionFunc), cur.x, cur.y, cur.z, sBeforeBg.x, sBeforeBg.y, sBeforeBg.z, gP->speedXZ, gP->actor.velocity.y, sFlagsAfterBg, (sFlagsAfterBg & 8) ? " WALL" : "", (sFlagsAfterBg & 0x1000) ? " FLOORLINE" : "");
        if (gPlay.haltAllActors) break;
        a = waist(prev); b = waist(cur);
        if (cand < 0) for (i = 0; i < m->np; i++) {
            CollisionPoly* t = &m->p[i];
            if (t->normal.y <= 0x4000 && t->normal.y > -0x6665) { if (crosses(m, i, a, b, &dq) && cur.y < topOf(m, i) - 30 && MAX(prev.y, sBeforeBg.y) + WAIST < topOf(m, i) - 1 && MIN(MIN(prev.y, cur.y), sBeforeBg.y) + WAIST > botOf(m, i) + 1) { cand = i; candKind = K_WALL; } }
            else if (t->normal.y > 0x4000) { D3 a2 = a, b2 = b; a2.y -= WAIST - 1; b2.y -= WAIST - 1; if (crosses(m, i, a2, b2, &dq) && dq < -3 && underTri(m, i, b2)) { cand = i; candKind = K_FLOOR; } }
            if (cand >= 0) break;
        }
        if (cand < 0 && sHasBlk) { D3 a2 = a, b2 = b; Vec3f bq = blkNow; a2.x -= bp.x; a2.y -= bp.y; a2.z -= bp.z; b2.x -= bq.x; b2.y -= bq.y; b2.z -= bq.z;
            for (i = 0; i < 8; i++) if (crosses(&sBlk, i, a2, b2, &dq) && cur.y - bq.y < c->g[1] - 30 && MIN(cur.y, sBeforeBg.y) - MAX(bq.y, bp.y) + WAIST > 1) { cand = i; candKind = K_BLOCK; break; } }
        if (cand >= 0 && h->kind == 0) {
            h->kind = candKind; h->frame = f; h->poly = cand; h->px = prev.x; h->py = prev.y; h->pz = prev.z; h->x = cur.x; h->y = cur.y; h->z = cur.z;
            h->speed = gP->speedXZ; h->step = sqrtf(SQ(sBeforeBg.x - prev.x) + SQ(sBeforeBg.z - prev.z)); h->flags = sFlagsAfterBg; h->fn = fn; stay = 0;
            { D3 s = waist(sAfterBg); double d2 = candKind == K_BLOCK ? -1 : planeDist(m, cand, candKind == K_FLOOR ? (s.y -= WAIST - 1, s) : s); D3 w = waist(sBeforeBg); double d3 = candKind == K_BLOCK ? -1 : planeDist(m, cand, w);
              int cw = sWallAfterBg ? (int)(sWallAfterBg - gPlay.colCtx.colHeader->polyList) : -1;
              h->wallSame = (cw == cand || (cw ^ 1) == cand);
              if (d2 > 0 && candKind != K_BLOCK) h->sub = 1;                                     /* action code moved him after the collision step */
              else if ((sBgFlags & UPDBGCHECKINFO_FLAG_200) && (sFlagsAfterBg & 0x1000) && !(sFlagsAfterBg & BGCHECKFLAG_WALL)) h->sub = 2; /* goron: wall result thrown away */
              else if (d3 > 0 && candKind != K_BLOCK) h->sub = 3;                                 /* the step itself stayed in front; the push-out went through */
              else if (!(sBgFlags & UPDBGCHECKINFO_FLAG_1)) h->sub = 4;                           /* wall check switched off */
              else if (sFlagsAfterBg & BGCHECKFLAG_WALL) h->sub = 5;                              /* a wall was hit, another (or this one) was still passed */
              else h->sub = 6;
              if ((h->sub == 3 || h->sub == 5) && candKind != K_FLOOR && sWallAfterBg) { CollisionPoly* t = candKind == K_BLOCK ? &sBlk.p[cand] : &m->p[cand];
                  double dot = ((double)t->normal.x * sWallAfterBg->normal.x + (double)t->normal.z * sWallAfterBg->normal.z) / (32767.0 * 32767.0);
                  if (dot < -0.9 && (candKind == K_BLOCK || c->geo == G_WALL || c->geo == G_SLAB || c->geo == G_GAP)) h->sub = 7; else if (!h->wallSame) h->sub = 8; } }                                                                  /* no wall reported at all */
        } else if (cand >= 0) {
            D3 q = b; double d; int bad = 0;
            if (candKind == K_BLOCK) { Vec3f bq = blkNow; q.x -= bq.x; q.y -= bq.y; q.z -= bq.z; d = planeDist(&sBlk, cand, q); if (cur.y - bq.y > c->g[1] - 25 || cur.y - bq.y + WAIST < 1) bad = 1; }
            else if (candKind == K_FLOOR) { q.y -= WAIST - 1; d = planeDist(m, cand, q); if (!underTri(m, cand, q)) bad = 1; } else { d = planeDist(m, cand, q); if (cur.y > topOf(m, cand) - 25) bad = 1; }
            if (d < -0.5 && !bad) stay++; else { cand = -1; h->kind = 0; stay = 0; }
        }
        prev = cur;
    }
    sCurCase = NULL; h->stay = stay;
    return h->kind != 0 && stay >= 4;
}

/* ================= random cases ================= */
static void randGeo(Case* c, int geo) {
    double* g = c->g; int i; for (i = 0; i < 8; i++) g[i] = 0; c->geo = geo;
    g[0] = I(3) == 0 ? 90 * I(4) : U(0, 360); g[1] = I(4) == 0 ? U(30, 80) : U(80, 400); g[6] = floor(U(-2000, 2000)); g[7] = floor(U(-2000, 2000));
    switch (geo) {
        case G_WALL: g[2] = I(3) == 0 ? 0 : 1 + I(9); g[3] = I(2) ? 0 : U(-100, 60); g[4] = I(2); break;
        case G_CORNER: g[2] = U(20, 170); break;
        case G_PILLAR_CORNER: g[2] = U(10, 170) * (I(4) ? 1 : -0.2); break;
        case G_SEAM: g[2] = U(0, 6); g[3] = U(5, 200); g[4] = U(0, 6); g[5] = U(1, 30); break;
        case G_RAMPWALL: g[2] = U(5, 78); g[3] = I(2) ? U(4, 60) : U(4, 300); g[4] = I(2); break;
        case G_DOWNWALL: g[2] = U(5, 70); g[3] = U(10, 300); g[4] = I(2); break;
        case G_CROSSSLOPE: g[2] = U(-58, 58); break;
        case G_LEAN: g[2] = U(-35, 32); break;
        case G_LEDGE: g[2] = U(5, 180); g[3] = I(2) ? U(1, 40) : U(1, 200); g[4] = I(2); g[5] = I(3) ? 0 : U(20, 120); break;
        case G_LOWCEIL: g[2] = U(20, 100); g[3] = U(10, 200); break;
        case G_STAIRS: g[2] = U(5, 45); g[3] = U(8, 70); g[4] = 1 + I(8); break;
        case G_BOX: g[2] = U(45, 320); g[3] = U(45, 320); g[4] = I(2) ? 0 : U(40, 120); break;
        case G_SLAB: g[2] = U(2, 90); g[3] = I(2) ? U(1, 8) : U(1, 70); g[4] = I(2); break;
        case G_WATER: g[2] = U(40, 400); g[1] = U(0, 130); g[3] = I(3); break;
        case G_VALLEY: g[2] = U(35, 78); g[3] = U(60, 89); g[4] = U(0, 60); break;
        case G_GAP: g[1] = U(4, 80); g[2] = I(2) ? 0 : U(1, 70); g[3] = I(2) ? 0 : U(2, 40); break;
        case G_BLOCK: g[1] = U(40, 200); g[2] = U(20, 300); g[3] = U(20, 200); g[4] = U(0, 200); g[5] = I(2); break;
        case G_DOOR: g[1] = U(60, 200); g[2] = U(40, 200); g[3] = U(1, 20); break;
    }
}
static void randAct(Case* c, int form, int act) {
    c->form = form; c->act = act; c->a[0] = c->a[1] = c->a[2] = c->a[3] = 0; c->dy = 0;
    if ((act == A_RUN || act == A_GROLL) && I(3) == 0) { c->a[0] = 60 + I(67); c->a[1] = U(-900, 900); }
    if (act == A_KNOCK) { static const double sp[] = { 2, 4, 5, 6, 7, 8, 10, 12, 20 }; c->a[1] = sp[I(9)]; c->a[2] = I(2) ? U(0, 10) : 0; c->a[3] = I(2); }
    if (act == A_PUSHOC) { c->a[1] = I(3) ? U(1, 25) : U(25, 70); c->a[2] = U(-180, 180); c->a[3] = 1 + I(5); }
    if (c->geo == G_BLOCK) { c->a[2] = act == A_KNOCK || act == A_PUSHOC ? 0 : U(-12, 12); if (act != A_KNOCK && act != A_PUSHOC) c->a[3] = I(2) ? 0 : U(-90, 90); }
    if (c->geo == G_DOOR) { c->a[2] = act == A_KNOCK || act == A_PUSHOC ? 0 : (I(2) ? 0 : U(-12, 12)); }
    if (I(5) == 0 && c->geo != G_WATER) c->dy = U(0, 300);
    if (act == A_HOPRUN) c->dy = U(40, 500);
    c->frames = c->dy > 0 ? 40 : 24;
}
static int moveOff(int act) { return act == A_BACKFLIP || act == A_RECOIL ? 0x8000 : act == A_SIDEHOP ? 0x4000 : 0; }
static void randStart(Case* c) {
    double lim = c->geo == G_BOX ? c->g[3] : 160;
    c->u = c->geo == G_CORNER ? -U(2, 200) : c->geo == G_SLAB || c->geo == G_BOX ? U(-0.6, 0.6) * c->g[2] : c->geo == G_BLOCK || c->geo == G_DOOR ? U(-0.7, 0.7) * c->g[2] : c->geo == G_PILLAR_CORNER ? U(-60, 60) : U(-200, 200);
    c->v = -U(1, lim); if (c->geo == G_RAMPWALL && I(2)) c->v = -c->g[3] - U(0, 45); if (c->geo == G_LEDGE || c->geo == G_STAIRS) c->v = c->geo == G_LEDGE ? U(-150, c->g[3]) : U(-150 - c->g[4] * c->g[3], 0);
    if (c->geo == G_BLOCK) c->v = U(-260, 0) - c->g[4]; if (c->geo == G_CORNER) c->v = -U(1, 300) * rnd();
    if (c->geo == G_CORNER) { double r = U(3, 260), t = U(0, c->g[2]) * RAD; c->u = -r * cos(t); c->v = -r * sin(t); }
    c->yaw = (s16)(moveOff(c->act) + (I(3) ? (int)U(-14000, 14000) : I(4) ? I(65536) - 32768 : 0));
}
static int caseYaw(const Case* c) { return (int)(c->g[0] / 180.0 * 32768.0) + c->yaw; }

/* a point that is certainly in front of every wall */
static void refPoint(const Case* c, double* u, double* v) {
    *u = 0; *v = sFloorV0 * 0.5;
    if (c->geo == G_CORNER) { *u = -cos(c->g[2] * RAD / 2) * 500; *v = -sin(c->g[2] * RAD / 2) * 500; }
    if (c->geo == G_BLOCK || c->geo == G_DOOR) *v = -900;
}
static int bucket(const Case* c) { const double* g = c->g; int b = 0;
    if (c->geo == G_CORNER) b = g[2] / 15; if (c->geo == G_WALL) b = g[2] <= 0 ? 11 : (int)(g[2] - 0.5); if (c->geo == G_DOOR || c->geo == G_SLAB) b = (int)(g[3] + 0.5);
    if (c->geo == G_DOWNWALL) b = g[2] / 6; return b < 0 ? 0 : b > 11 ? 11 : b; }
static void crash(int s) { siglongjmp(H->jb, s); }
static void caseStr(const Case* c, char* o) { o += sprintf(o, "%d %d %d %d", c->form, c->act, c->geo, c->frames); { int i; for (i = 0; i < 8; i++) o += sprintf(o, " %.6g", c->g[i]); for (i = 0; i < 4; i++) o += sprintf(o, " %.6g", c->a[i]); sprintf(o, " %.6g %.6g %.6g %d", c->u, c->v, c->dy, c->yaw); } }
static int readCase(const char* s, Case* c, int* img) { char* e; double x[25]; int i; for (i = 0; i < 21; i++) { x[i] = strtod(s, &e); if (e == s) return 0; s = e; }
    c->form = x[0]; c->act = x[1]; c->geo = x[2]; c->frames = x[3]; for (i = 0; i < 8; i++) c->g[i] = x[4 + i]; for (i = 0; i < 4; i++) c->a[i] = x[12 + i]; c->u = x[16]; c->v = x[17]; c->dy = x[18]; c->yaw = x[19]; *img = x[20]; return 1; }
static const char* sSubN[] = { "?", "moved by action code after the collision step", "goron: wall result discarded (floor-line flag)", "push-out moved him through", "wall check disabled by the action", "hit a wall and still passed", "no wall reported", "thin wall: its far face pushed him out on the far side", "squeezed: another wall pushed him through this one" };
static const char* sKindN[] = { "none", "wall", "floor", "block", "crash" };
static void emit(void* out, const Case* c, int img, const Hit* h) {
    char s[600]; double ny = h->kind == K_BLOCK ? 0 : sMesh.p[h->poly].normal.y / 32767.0; caseStr(c, s);
    fprintf(out, "{\"form\":\"%s\",\"action\":\"%s\",\"room\":\"%s\",\"through\":\"%s\",\"cause\":\"%s\",\"sub\":%d,\"poly_ny\":%.3f,\"frame\":%d,\"stay\":%d,\"speed\":%.2f,\"step\":%.2f,\"flags\":\"%04x\",\"fn\":\"%s\",\"dy\":%.2f,\"case\":\"%s %d\"}\n",
        sFormN[c->form], sActN[c->act], sGeoN[c->geo], sKindN[h->kind], sSubN[h->sub], h->sub, ny, h->frame, h->stay, h->speed, h->step, h->flags, fnName(h->fn), h->y - h->py, s, img);
}
static void sceneFor(const Case* c) { buildGeo(c); Sim_LoadScene(&sMesh); if (c->geo == G_BLOCK || c->geo == G_DOOR) addBlock(c); Sim_Spawn(c->form, 0, 0, -3000, 0); { Pad q = { 0, 0, 0 }; Sim_Step(q); } Sim_Save(0); }

int main(int argc, char** argv) {
    int i, form_, act_, geo_; void* out; Hit h; Case c;
    H = mmap(0, sizeof(Host), 3, 0x22, -1, 0);
    gSimPreUpdate = preUpdate;
    makeImages();
    if (argc > 2 && strcmp(argv[1], "replay") == 0) {
        int img; if (!readCase(argv[2], &c, &img)) return 2; sceneFor(&c); Sim_Load(0); sTrace = 1; i = runCase(&c, &H->img[c.form][c.act][img], &h);
        printf("result %d kind %s frame %d stay %d sub %s\n", i, sKindN[h.kind], h.frame, h.stay, sSubN[h.sub]); emit(stdout, &c, img, &h); return 0;
    }
    if (argc > 2 && strcmp(argv[1], "map") == 0) {   /* success rates on a fixed grid for the three wall groups */
        int form, act, p, q, k, first = 1; static const char* mn[3] = { "thin wall", "sharp corner", "v notch" }; int kind;
        out = fopen(argv[2], "w"); H->rng = 0x2545F4914F6CDD1DULL; signal(11, crash); signal(8, crash); signal(14, crash);
        for (kind = 0; kind < 3; kind++) for (form = 0; form < 5; form++) for (act = 0; act < A_MAX; act++) {
            if (!formAllows(form, act) || H->nImg[form][act] == 0 || act == A_SWIM || act == A_DOLPHIN || act == A_HOPRUN || act == A_DLAUNCH || act == A_PUSHOC) continue;
            for (p = 0; p < (kind == 0 ? 7 : 8); p++) for (q = 0; q < 2; q++) {
                long n = 0, ok = 0; float smin = 1e9f, smax = 0; if (kind == 2 && q) continue;
                memset(&c, 0, sizeof(c)); c.form = form; c.act = act; c.g[1] = 300;
                if (kind == 0) { c.geo = G_WALL; c.g[2] = 1 + p; c.g[4] = q; } if (kind == 1) { c.geo = G_CORNER; c.g[2] = 20 + 10 * p; } if (kind == 2) { c.geo = G_DOWNWALL; c.g[2] = 55 + 3 * p; c.g[3] = 60; }
                if (__sigsetjmp(H->jb, 1)) { H->crashes++; continue; }
                alarm(30); sceneFor(&c);
                for (k = 0; k < 300; k++) { int r, img = I(H->nImg[form][act]); double R = gP->ageProperties->wallCheckRadius;
                    c.frames = 24; c.a[1] = c.a[2] = c.a[3] = 0; if (act == A_KNOCK) { static const double sp[] = { 5, 8, 10, 12, 20 }; c.a[1] = sp[k % 5]; }
                    c.u = U(-100, 100); c.v = -(R + U(0, 36)); c.yaw = (s16)(moveOff(act) + (kind == 0 && q == 1 && k % 2 ? U(-8192, 8192) : kind == 1 ? U(-16384, 16384) : U(-546, 546)));
                    if (kind == 1) { double a = U(0.2, 0.8) * c.g[2] * RAD, rr = U(1.05, 1.6) * R / sin(MIN(a, c.g[2] * RAD - a)); c.u = -rr * cos(a); c.v = -rr * sin(a); if (q == 0) c.yaw = (s16)(moveOff(act) + (90 - c.g[2] / 2 - U(-25, 25)) * 32768 / 180); }
                    if (kind == 2) { c.v = -c.g[3] - U(0, 40); if (act == A_KNOCK || act == A_BIGHIT || act == A_RECOIL) c.v = -c.g[3] * U(0.3, 1.1); c.frames = 40; }
                    Sim_Load(0); r = runCase(&c, &H->img[form][act][img], &h); if (r < 0) continue; n++; if (r && h.kind == K_WALL) { ok++; smin = MIN(smin, h.step); smax = MAX(smax, h.step); } }
                fprintf(out, "%s{\"map\":\"%s\",\"form\":\"%s\",\"action\":\"%s\",\"%s\":%g,\"%s\":%d,\"attempts\":%ld,\"pass\":%ld,\"step_min\":%.2f,\"step_max\":%.2f}", first ? "[" : ",\n", mn[kind], sFormN[form], sActN[act],
                    kind == 0 ? "thickness" : kind == 1 ? "corner_deg" : "slope_deg", kind == 0 ? c.g[2] - 1 : c.g[2], kind == 0 ? "far_face_first" : kind == 1 ? "random_heading" : "-", q, n, ok, ok ? smin : 0, smax); first = 0;
            }
            fflush(out);
        }
        fprintf(out, "]\n"); fclose(out); printf("map frames %ld crashes %ld\n", H->frames, H->crashes); return 0;
    }
    if (argc > 3 && strcmp(argv[1], "min") == 0) {
        static char line[2000]; void* in = fopen(argv[2], "r"); out = fopen(argv[3], "w"); H->rng = 88172645463325252ULL; signal(11, crash); signal(8, crash); signal(14, crash);
        while (fgets(line, sizeof(line), in)) {
            char* q = strstr(line, "\"case\":\""); int img, k, n = 0, ok = 0, sub, kind; Case b; Hit hb; if (q == NULL || !readCase(q + 8, &c, &img)) continue;
            if (__sigsetjmp(H->jb, 1)) { H->crashes++; continue; }
            alarm(20); sceneFor(&c); Sim_Load(0); if (runCase(&c, &H->img[c.form][c.act][img], &h) != 1) { fprintf(out, "{\"lost\":1}\n"); continue; } sub = h.sub; kind = h.kind; b = c; hb = h;
            for (k = 0; k < 40; k++) {   /* one simplification at a time, kept only if the same kind of hit with the same cause remains */
                int j = k % 20; c = b; if (j == 0) c.g[0] = 0; else if (j == 1) c.g[6] = c.g[7] = 0; else if (j == 2) c.dy = 0; else if (j == 3) c.yaw = 0; else if (j == 4) c.yaw = c.yaw / 1820 * 1820;
                else if (j == 5) c.u = 0; else if (j == 6) c.u = floor(c.u + 0.5); else if (j == 7) c.v = floor(c.v + 0.5); else if (j < 13) c.g[j - 7] = floor(c.g[j - 7] / 10 + 0.5) * 10; else if (j < 18) c.g[j - 12] = floor(c.g[j - 12] + 0.5); else if (j == 18) c.g[1] = 300; else c.a[0] = 0;
                if (c.geo == G_WALL || c.geo == G_SLAB || c.geo == G_DOOR) { if (j >= 8 && j < 13) continue; }
                sceneFor(&c); Sim_Load(0); if (runCase(&c, &H->img[c.form][c.act][img], &h) == 1 && h.sub == sub && h.kind == kind) { b = c; hb = h; }
            }
            sceneFor(&b); for (k = 0; k < 300; k++) { int r; c = b; c.u += U(-6, 6); c.v += U(-14, 14); c.yaw += (int)U(-546, 546); Sim_Load(0); r = runCase(&c, &H->img[c.form][c.act][img], &h); if (r >= 0) { n++; ok += r; } }
            sceneFor(&b); Sim_Load(0); runCase(&b, &H->img[b.form][b.act][img], &hb); { char s[600]; caseStr(&b, s); fprintf(out, "{\"repeat_pct\":%.1f,\"repeat_n\":%d,\"g\":[%.6g,%.6g,%.6g,%.6g,%.6g,%.6g],\"yaw_deg\":%.1f,\"hit\":", n ? ok * 100.0 / n : 0.0, n, b.g[1], b.g[2], b.g[3], b.g[4], b.g[5], b.a[2], b.yaw / 182.04); emit(out, &b, img, &hb); fprintf(out, "}\n"); }
        }
        fclose(out); return 0;
    }
    if (argc < 5) { printf("see the header of search.c for usage\n"); return 2; }
    {
        long t0 = time(NULL), dur = atoi(argv[3]); int ff = argc > 5 ? atoi(argv[5]) : -1, fa = argc > 6 ? atoi(argv[6]) : -1, fg = argc > 7 ? atoi(argv[7]) : -1; long lastFlush = t0;
        H->rng = 0x9E3779B97F4A7C15ULL * (unsigned long long)(atoi(argv[2]) + 1); for (i = 0; i < 10; i++) rnd();
        out = fopen(argv[4], "w");
        signal(11, crash); signal(8, crash); signal(14, crash);
        while (time(NULL) - t0 < dur) {
            Case base; int form, act, k, geo; memset(&base, 0, sizeof(base));
            do { form = ff >= 0 ? ff : I(5); act = fa >= 0 ? fa : I(A_MAX); } while (!formAllows(form, act) || H->nImg[form][act] == 0);
            geo = fg >= 0 ? fg : (act == A_SWIM || act == A_DOLPHIN) ? G_WATER : I(G_MAX);
            randGeo(&base, geo); base.form = form; randAct(&base, form, act);
            if (__sigsetjmp(H->jb, 1)) { H->crashes++; continue; }
            alarm(4); sceneFor(&base);
            for (k = 0; k < 24; k++) {
                int img = I(H->nImg[form][act]), r; c = base; if (geo != G_BLOCK && geo != G_DOOR) randAct(&c, form, act); randStart(&c);
                Sim_Load(0); H->cases++; H->nAct[act]++; H->nGeo[geo]++;
                r = runCase(&c, &H->img[form][act][img], &h);
                if (r < 0) { H->skipped++; continue; }
                H->att[form][act][geo][bucket(&c)]++; H->hit[form][act][geo][bucket(&c)] += r;
                if (r) { H->hits++; if (H->hAct[act][geo][form]++ < 400) emit(out, &c, img, &h); }
            }
        }
        { int b; for (form_ = 0; form_ < 5; form_++) for (act_ = 0; act_ < A_MAX; act_++) for (geo_ = 0; geo_ < G_MAX; geo_++) for (b = 0; b < 12; b++) if (H->att[form_][act_][geo_][b])
            fprintf(out, "{\"rate\":1,\"form\":\"%s\",\"action\":\"%s\",\"room\":\"%s\",\"bucket\":%d,\"attempts\":%ld,\"hits\":%ld}\n", sFormN[form_], sActN[act_], sGeoN[geo_], b, H->att[form_][act_][geo_][b], H->hit[form_][act_][geo_][b]); }
        fprintf(out, "{\"summary\":1,\"seed\":%d,\"seconds\":%ld,\"cases\":%ld,\"skipped\":%ld,\"frames\":%ld,\"hits\":%ld,\"crashes\":%ld}\n", atoi(argv[2]), dur, H->cases, H->skipped, H->frames, H->hits, H->crashes);
        fclose(out);
        printf("cases %ld skipped %ld frames %ld hits %ld crashes %ld\n", H->cases, H->skipped, H->frames, H->hits, H->crashes);
    }
    return 0;
}
