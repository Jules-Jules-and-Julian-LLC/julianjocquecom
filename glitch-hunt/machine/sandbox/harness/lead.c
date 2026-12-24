/* Lead c014-0: a rolling Goron loses all wall collision on a frame where the wall line test hits a floor-class polygon.
 *
 * Real code: every position comes from the real Player_Update (z_player.c, z_actor.c, z_bgcheck.c), pad input only.
 * Harness: the rooms, and for the maps the start point (a real rolling Goron is put down at a chosen distance before the
 * ledge or ramp). The "natural" section places nothing: he spawns standing still and only the pad is used.
 *
 * usage: lead OUT.json      tables go to stdout
 */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...); extern int fprintf(void*, const char*, ...); extern void* fopen(const char*, const char*); extern int fclose(void*);
extern int fflush(void*); extern void* stdout; extern void* memset(void*, int, unsigned int);
extern double tan(double); extern double sin(double); extern double cos(double); extern double fabs(double); extern long clock(void);
extern void* mmap(void*, unsigned int, int, int, int, long);
#define RAD (3.14159265358979 / 180)

/* harness memory outside the snapshot region (Sim_Load rolls every static back) */
typedef struct Host { long frames, trials, passes, controlTrials, controlPasses; int mask, first; void* js; float askY; } Host;
static Host* H;
static Mesh m;
extern int gVoidOut;   /* glue.c: how often the game asked for a fall-out respawn */

/* control experiment: hide UPDBGCHECKINFO_FLAG_200 from the real collision step */
void __real_Actor_UpdateBgCheckInfo(PlayState*, Actor*, f32, f32, f32, u32);
void __wrap_Actor_UpdateBgCheckInfo(PlayState* p, Actor* a, f32 h, f32 r, f32 ch, u32 fl) {
    if (H->mask && (Player*)a == gP) fl &= ~UPDBGCHECKINFO_FLAG_200;
    if ((Player*)a == gP) H->askY = a->world.pos.y;
    __real_Actor_UpdateBgCheckInfo(p, a, h, r, ch, fl);
}

/* ---- rooms ---- */
#define W 2600
static void fl(double z0, double z1, double y) { double a[3] = { -W, y, z0 }, b[3] = { -W, y, z1 }, c[3] = { W, y, z1 }, d[3] = { W, y, z0 }; Mesh_Quad(&m, a, b, c, d, 0); }
static void wl(double z, double y0, double y1, int back) {
    double a[3] = { -W, y0, z }, b[3] = { -W, y1, z }, c[3] = { W, y1, z }, d[3] = { W, y0, z };
    if (back) Mesh_Quad(&m, d, c, b, a, 0); else Mesh_Quad(&m, a, b, c, d, 0);
}
enum { B_SAME, B_NONE, B_LOWER, B_RAISED, B_THICK, B_DYNA, B_MAX };
static const char* sBehind[B_MAX] = { "same floor continues", "nothing behind the wall", "floor 200 lower", "floor 40 higher", "wall 60 thick, floor beyond", "wall is a moving object" };
static double sThick = 60;
static void behind(int b, double zw, double y) {
    if (b == B_SAME) fl(zw, zw + 6000, y);
    if (b == B_LOWER) fl(zw, zw + 6000, y - 200);
    if (b == B_RAISED) fl(zw, zw + 6000, y + 40);
    if (b == B_THICK) { wl(zw + sThick, y, 1400, 1); fl(zw + sThick, zw + 6000, y); }
}
/* upper floor at y = h up to z = 0, flat lower floor y = 0, vertical wall at zw */
static void buildDrop(double h, double zw, int b) {
    Mesh_Clear(&m); fl(-4000, 0, h); fl(0, zw, 0); behind(b == B_DYNA ? B_SAME : b, zw, 0); wl(0, 0, h, 1); if (b != B_DYNA) wl(zw, 0, 1400, 0); Mesh_Finish(&m);
}
/* the wall as a real DynaPolyActor (what doors, gates and push blocks are): a slab 60 thick */
static Mesh sSlab;
static void SlabInit(Actor* a, PlayState* p) { Actor_SetScale(a, 1.0f); DynaPolyActor_Init((DynaPolyActor*)a, 1); DynaPolyActor_LoadMesh(p, (DynaPolyActor*)a, &sSlab.h); }
static void SlabUpdate(Actor* a, PlayState* p) {}
static ActorProfile sSlabProfile = { ACTOR_OBJ_OSHIHIKI, ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(DynaPolyActor), SlabInit, NULL, SlabUpdate, NULL };
extern ActorOverlay gActorOverlayTable[];
static void addSlab(double zw) {
    Mesh keep = m; Mesh_Clear(&m); wl(0, 0, 1400, 0); wl(60, 0, 1400, 1); fl(0, 60, 1400); Mesh_Finish(&m); sSlab = m; Mesh_Finish(&sSlab); m = keep; Mesh_Finish(&m);
    gActorOverlayTable[ACTOR_OBJ_OSHIHIKI].profile = &sSlabProfile;
    Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_OSHIHIKI, 0, 0, zw, 0, 0, 0, 0);
}
/* flat floor z < 0, slope of th degrees from z = 0, vertical wall at zw (zw = distance behind the foot of the slope) */
static void buildRamp(double th, double zw, int b) {
    double t = tan(th * RAD), y = zw * t, e[3] = { -W, y, zw }, f[3] = { W, y, zw }, c[3] = { W, 0, 0 }, d[3] = { -W, 0, 0 };
    Mesh_Clear(&m); fl(-4000, 0, 0); Mesh_Quad(&m, d, e, f, c, 0); behind(b, zw, y); wl(zw, 0, 1400, 0); Mesh_Finish(&m);
}

/* ---- pad ---- */
static const char* sCls[4] = { "plain roll", "spiked roll", "plain roll, half stick", "plain roll, low stick" };
static int stickFor(int cls) { return cls < 2 ? 127 : (cls == 2 ? 48 : 38); }
static Pad rollPad(int cls) { Pad p = { 0, 0, BTN_A }; p.y = stickFor(cls); return p; }
static void spawnAt(int cls, float x, float y, float z, int yaw) {
    Pad q = { 0, 0, 0 }; int i;
    gSim.camYaw = yaw; Sim_Spawn(PLAYER_FORM_GORON, x, y, z, yaw);
    if (cls != 1) gSaveContext.save.saveInfo.playerData.magic = 0;      /* no magic: he never grows spikes */
    for (i = 0; i < 22; i++) { Sim_Step(q); H->frames++; }
}
static float runUp(int cls, float x, float y, float z, int yaw) {
    Pad p = rollPad(cls); int i;
    spawnAt(cls, x, y, z, yaw);
    for (i = 0; i < (cls == 1 ? 76 : 24); i++) { Sim_Step(p); H->frames++; }
    return gP->speedXZ;
}
static void place(float x, float y, float z) { Vec3f v; v.x = x; v.y = y; v.z = z; gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = v; gP->fallStartHeight = y; }

/* ---- one attempt ---- */
typedef struct Out {
    int pass, frame, touched, ground, spiked; float dist, dy, height, step, speed, vy; float endY, endZ; int endGround, back, lineFlag;
} Out;
static int spiky(void) { return (gP->stateFlags3 & PLAYER_STATE3_80000) != 0; }
static void trial(int cls, double zw, int maxf, int after, Out* o, int trace) {
    Pad p = rollPad(cls); int j, b = 0;
    memset(o, 0, sizeof(*o)); H->trials++;
    for (j = 0; j < maxf; j++) {
        Vec3f q = gP->actor.world.pos; float vy;
        Sim_Step(p); H->frames++;
        vy = H->askY - q.y;
        if (trace) printf("    frame %2d  z %8.2f -> %8.2f (wall at %g)  y %7.2f -> %7.2f  speed %5.2f  %s%s%s\n", j, q.z, gP->actor.world.pos.z, zw, q.y, gP->actor.world.pos.y, gP->speedXZ,
            (gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND) ? "ground " : "air ", (gP->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? "WALL " : "", (gP->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_1000) ? "line test hit a floor" : "");
        if (!o->pass && (gP->actor.bgCheckFlags & BGCHECKFLAG_WALL)) { o->touched = 1; if (!trace) break; }
        if (!o->pass && q.z < zw && gP->actor.world.pos.z > zw) {
            o->pass = 1; o->frame = j; o->dist = zw - q.z; o->height = q.y; o->speed = gP->speedXZ; o->spiked = spiky(); o->step = gP->actor.world.pos.z - q.z; o->dy = vy; o->vy = gP->actor.velocity.y;
            o->lineFlag = (gP->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_1000) != 0; b = 0;
        }
        if (o->pass) { if (gP->actor.world.pos.z < zw) { o->back = 1; break; } if (++b > after) break; }
        if (gPlay.haltAllActors || gVoidOut) break;
    }
    if (o->pass && o->back) o->pass = 0;
    H->passes += o->pass;
    o->endY = gP->actor.world.pos.y; o->endZ = gP->actor.world.pos.z; o->endGround = (gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
}
typedef struct Range { int n, pass; double wmin, wmax, best, bestW, sum; int cells; float dmin, dmax, dymin, dymax, hmin, hmax; int noFlag; float speed; } Range;
static void rInit(Range* r) { memset(r, 0, sizeof(*r)); r->dmin = r->dymin = r->hmin = 1e9f; r->dmax = r->dymax = r->hmax = -1e9f; r->wmin = 1e9; r->wmax = -1e9; }
static void rAdd(Range* r, const Out* o, double zw) {
    r->n++; if (!o->pass) return; r->pass++;
    r->dmin = MIN(r->dmin, o->dist); r->dmax = MAX(r->dmax, o->dist); r->dymin = MIN(r->dymin, o->dy); r->dymax = MAX(r->dymax, o->dy); r->hmin = MIN(r->hmin, o->height); r->hmax = MAX(r->hmax, o->height);
    r->wmin = MIN(r->wmin, zw); r->wmax = MAX(r->wmax, zw); if (!o->lineFlag) r->noFlag++;
}
static void sep(void) { fprintf(H->js, "%s", H->first ? "" : ",\n"); H->first = 0; }

/* where does an unobstructed roll touch the lower floor? */
static double landing(int cls, double h) {
    int j; Pad p = rollPad(cls); buildDrop(h, 3000, B_SAME); Sim_LoadScene(&m); runUp(cls, 0, h, -3200, 0); place(0, h, -1);
    for (j = 0; j < 80; j++) { Sim_Step(p); H->frames++; if (gP->actor.world.pos.z > 0 && gP->actor.world.pos.y < 1) return gP->actor.world.pos.z; }
    return 0;
}
/* all start alignments (NPH over one full step) for one wall distance */
#define NPH 54
static int cell(int cls, double h, double zw, int b, double deg, int nph, Range* r) {
    int k, hit = 0, yaw = (int)(deg / 180.0 * 32768); float step; Out o;
    buildDrop(h, zw, b); Sim_LoadScene(&m); r->speed = runUp(cls, 0, h, -3200, yaw); step = r->speed * 1.5f * cos(deg * RAD); Sim_Save(0);
    for (k = 0; k < nph; k++) { Sim_Load(0); place(-300, h, -0.05f - k * step / nph); trial(cls, zw, 60, 4, &o, 0); rAdd(r, &o, zw); hit += o.pass; }
    return hit;
}
static void dropRow(int cls, double h, double deg, Range* r) {
    double land = landing(cls, h) * cos(deg * RAD), zw; rInit(r);
    for (zw = (int)(land - 60 > 25 ? land - 60 : 25); zw <= land + 60; zw += 1) {
        int hit = cell(cls, h, zw, B_SAME, deg, NPH, r); double pc = hit * 100.0 / NPH;
        if (hit) { r->cells++; r->sum += pc; if (pc > r->best) { r->best = pc; r->bestW = zw; } }
    }
}

int main(int argc, char** argv) {
    int cls, k, b; double h, th, zw, deg; Range r; Out o; long c0 = clock(); double bh[2] = { 0, 0 }, bw[2] = { 0, 0 }, bp[2] = { 0, 0 };
    H = mmap(0, sizeof(Host), 3, 0x22, -1, 0); H->first = 1; H->js = fopen(argc > 1 ? argv[1] : "/dev/null", "w");
    fprintf(H->js, "{\"what\":\"lead c014-0, rolling Goron against a vertical wall, real Player_Update and collision code, synthetic rooms and synthetic animations; pass = the centre crosses the wall and is still behind it 4 frames later\",\n\"alignments_per_cell\":%d,\n\"rows\":[\n", NPH);

    /* 0. fall table: how far he has fallen n frames after leaving the edge; everything else follows from it */
    for (cls = 0; cls < 2; cls++) {
        Pad p = rollPad(cls); int f; buildDrop(1200, 3000, B_SAME); Sim_LoadScene(&m); r.speed = runUp(cls, 0, 1200, -3200, 0); place(0, 1200, -0.05f);
        printf("0. FALL TABLE, %s, %.1f units forward per frame: total drop after each frame past the edge\n   ", sCls[cls], r.speed * 1.5f);
        sep(); fprintf(H->js, "{\"case\":\"fall table\",\"state\":\"%s\",\"forward_per_frame\":%.2f,\"total_drop\":[", sCls[cls], r.speed * 1.5f);
        for (f = 0; f < 30; f++) { Sim_Step(p); H->frames++; printf(" %.1f", 1200 - gP->actor.world.pos.y); fprintf(H->js, "%s%.1f", f ? "," : "", 1200 - gP->actor.world.pos.y); }
        printf("\n"); fprintf(H->js, "]}");
    }

    /* 1. drop beside a wall, flat floor */
    for (cls = 0; cls < 2; cls++) {
        printf("\n1. DROP ONTO A FLAT FLOOR IN FRONT OF A VERTICAL WALL, straight approach, %s\n   drop   works for walls at      best wall  alignments  mean over   wall ahead before   fall per       height above floor\n          (from the ledge edge)   distance   that pass   that range  the skipped frame   frame          before that frame\n", sCls[cls]);
        for (h = 100; h <= 600; h += (h >= 115 && h < 120) || (h >= 155 && h < 160) ? 1 : h < 200 ? 5 : 20) {
            dropRow(cls, h, 0, &r); if (r.best > bp[cls]) { bp[cls] = r.best; bh[cls] = h; bw[cls] = r.bestW; }
            if (r.pass) printf("   %4.0f   %5.0f to %-5.0f          %5.0f      %3.0f%%        %4.1f%%       %5.2f to %5.2f      %6.1f to %5.1f  %5.1f to %4.1f%s\n", h, r.wmin, r.wmax, r.bestW, r.best, r.sum / r.cells, r.dmin, r.dmax, r.dymin, r.dymax, r.hmin, r.hmax, r.noFlag ? "  (some without the floor flag!)" : "");
            else printf("   %4.0f   never (%d attempts)\n", h, r.n);
            sep(); fprintf(H->js, "{\"case\":\"drop\",\"state\":\"%s\",\"speed\":%.2f,\"drop\":%g,\"attempts\":%d,\"pass\":%d", sCls[cls], r.speed, h, r.n, r.pass);
            if (r.pass) fprintf(H->js, ",\"wall_from\":%g,\"wall_to\":%g,\"best_wall\":%g,\"best_pct\":%.1f,\"mean_pct_in_range\":%.1f,\"wall_ahead\":[%.2f,%.2f],\"fall_per_frame\":[%.2f,%.2f],\"height_before\":[%.2f,%.2f],\"without_floor_flag\":%d", r.wmin, r.wmax, r.bestW, r.best, r.sum / r.cells, r.dmin, r.dmax, r.dymin, r.dymax, r.hmin, r.hmax, r.noFlag);
            fprintf(H->js, "}"); fflush(stdout);
        }
    }

    /* 2. approach angle, wall distance re-optimised for every angle */
    for (cls = 0; cls < 2; cls++) {
        printf("\n2. APPROACH ANGLE, %s, drop %.0f (0 = straight at the wall), wall distance re-tuned for each angle\n", sCls[cls], bh[cls]);
        for (deg = 0; deg <= 50; deg += 5) {
            dropRow(cls, bh[cls], deg, &r); printf("   %2.0f deg: %s", deg, r.pass ? "" : "never\n");
            if (r.pass) printf("best %3.0f%% of alignments, wall %.0f to %.0f\n", r.best, r.wmin, r.wmax);
            sep(); fprintf(H->js, "{\"case\":\"drop angle\",\"state\":\"%s\",\"drop\":%g,\"approach_deg\":%g,\"attempts\":%d,\"pass\":%d,\"best_pct\":%.1f}", sCls[cls], bh[cls], deg, r.n, r.pass, r.best);
        }
    }

    /* 3. what is behind the wall decides the ending; control run with the flag hidden */
    for (cls = 0; cls < 2; cls++) {
        printf("\n3. WHAT HAPPENS NEXT, %s, drop %.0f, wall %.0f: state up to 200 frames (10 seconds) after passing\n", sCls[cls], bh[cls], bw[cls]);
        for (b = 0; b < B_MAX; b++) {
            int hit = 0, stand = 0, fall = 0, front = 0, voids = 0; float ymin = 1e9f, ymax = -1e9f, zmin = 1e9f;
            buildDrop(bh[cls], bw[cls], b); Sim_LoadScene(&m); if (b == B_DYNA) addSlab(bw[cls]); r.speed = runUp(cls, 0, bh[cls], -3200, 0); Sim_Save(0);
            for (k = 0; k < NPH * 2; k++) {
                Sim_Load(0); place(-300, bh[cls], -0.05f - k * r.speed * 1.5f / (NPH * 2)); trial(cls, bw[cls], 260, 200, &o, 0);
                if (o.back) front++; if (!o.pass) continue; hit++;
                if (gVoidOut) voids++; else if (o.endGround) stand++; else fall++; ymin = MIN(ymin, o.endY); ymax = MAX(ymax, o.endY); zmin = MIN(zmin, o.endZ - bw[cls]);
            }
            printf("   %-28s %3d of %d pass; afterwards standing or rolling on a floor %d, fell out of the world and the game started a respawn %d, still falling %d, pushed back to the front %d; height %.0f to %.0f, at least %.0f behind the wall\n", sBehind[b], hit, NPH * 2, stand, voids, fall, front, hit ? ymin : 0, hit ? ymax : 0, hit ? zmin : 0);
            sep(); fprintf(H->js, "{\"case\":\"ending\",\"state\":\"%s\",\"drop\":%g,\"wall\":%g,\"behind\":\"%s\",\"attempts\":%d,\"pass\":%d,\"on_floor\":%d,\"respawn_started\":%d,\"falling\":%d,\"returned\":%d,\"y\":[%.1f,%.1f]}", sCls[cls], bh[cls], bw[cls], sBehind[b], NPH * 2, hit, stand, voids, fall, front, hit ? ymin : 0, hit ? ymax : 0);
        }
        rInit(&r); H->mask = 1; k = cell(cls, bh[cls], bw[cls], B_SAME, 0, NPH * 2, &r); H->mask = 0; H->controlTrials += NPH * 2; H->controlPasses += k;
        printf("   CONTROL, same attempts with only collision flag 0x200 hidden from the game: %d of %d pass\n", k, NPH * 2);
        sep(); fprintf(H->js, "{\"case\":\"control: flag 0x200 hidden\",\"state\":\"%s\",\"drop\":%g,\"wall\":%g,\"attempts\":%d,\"pass\":%d}", sCls[cls], bh[cls], bw[cls], NPH * 2, k);
    }

    /* 3b. how thick may the wall be when there is no floor inside it? */
    for (cls = 0; cls < 2; cls++) {
        printf("\n3b. WALL THICKNESS (no floor inside the wall, same floor level beyond), %s, drop %.0f, wall %.0f: of the attempts that pass, how many come out standing on the far floor\n   ", sCls[cls], bh[cls], bw[cls]);
        for (sThick = 10; sThick <= 150; sThick += 10) {
            int hit = 0, far = 0; buildDrop(bh[cls], bw[cls], B_THICK); Sim_LoadScene(&m); r.speed = runUp(cls, 0, bh[cls], -3200, 0); Sim_Save(0);
            for (k = 0; k < NPH * 2; k++) { Sim_Load(0); place(-300, bh[cls], -0.05f - k * r.speed * 1.5f / (NPH * 2)); trial(cls, bw[cls], 120, 30, &o, 0); if (o.pass) { hit++; if (o.endGround && o.endY > -1) far++; } }
            printf(" %.0f:%d/%d", sThick, far, hit);
            sep(); fprintf(H->js, "{\"case\":\"wall thickness\",\"state\":\"%s\",\"drop\":%g,\"wall\":%g,\"thickness\":%g,\"pass\":%d,\"out_on_far_floor\":%d}", sCls[cls], bh[cls], bw[cls], sThick, hit, far);
        }
        printf("\n"); sThick = 60;
    }

    /* 4. level ground, slope in front of the wall */
    for (cls = 0; cls < 4; cls++) {
        printf("\n4. LEVEL GROUND, SLOPE THEN WALL, %s: rows slope angle, columns wall distance behind the foot of the slope, cell = %% of %d alignments\n        ", sCls[cls], NPH);
        for (zw = 10; zw <= 34; zw += 2) printf("%4.0f", zw); printf("\n");
        for (th = 40; th <= 64; th += 2) {
            float spd = 0; printf("   %2.0f:  ", th);
            for (zw = 10; zw <= 34; zw += 2) {
                int hit = 0;
                buildRamp(th, zw, B_SAME); Sim_LoadScene(&m); spd = runUp(cls, 0, 0, -3200, 0); Sim_Save(0);
                for (k = 0; k < NPH; k++) { Sim_Load(0); place(0, 0, -2.1f * spd * 1.5f - k * spd * 1.5f / NPH); trial(cls, zw, 12, 4, &o, 0); hit += o.pass; }
                printf("%4d", (hit * 100 + NPH / 2) / NPH);
                if (hit) { sep(); fprintf(H->js, "{\"case\":\"slope\",\"state\":\"%s\",\"speed\":%.2f,\"slope_deg\":%g,\"wall\":%g,\"attempts\":%d,\"pass\":%d}", sCls[cls], spd, th, zw, NPH, hit); }
            }
            printf("   speed %.2f\n", spd); fflush(stdout);
        }
    }

    /* how much run-up do spikes need? */
    { Pad p = rollPad(1); int f = 0; float z0; Mesh_Clear(&m); fl(-6000, 6000, 0); Mesh_Finish(&m); Sim_LoadScene(&m); spawnAt(1, 0, 0, -5000, 0); z0 = gP->actor.world.pos.z;
      while (!spiky() && f++ < 300) { Sim_Step(p); H->frames++; }
      printf("\nSpikes come out %d frames (%.1f s) after pressing stick + A from standing, %.0f units further on; he needs magic.\n", f, f / 20.0, gP->actor.world.pos.z - z0);
      sep(); fprintf(H->js, "{\"case\":\"spike run-up\",\"frames\":%d,\"distance\":%.0f}", f, gP->actor.world.pos.z - z0); }

    /* 5. natural attempts: spawn standing still, hold the pad, nothing placed */
    printf("\n5. NATURAL ATTEMPTS: Link stands still, then holds the stick forward and A; nothing is moved by hand\n");
    for (k = 0; k < 4; k++) {
        int c = k & 1, ramp = k >= 2, i, n = 400, hit = 0, hit2 = 0; double d0 = c ? 2600 : 900, w = ramp ? (c ? 20 : 18) : bw[c], hh = ramp ? 0 : bh[c], a; float s0 = 0;
        for (i = 0; i < n; i++) {   /* first pass: every start position over one step, straight; second: also a random heading up to 3 degrees off */
            int pass2 = i >= n / 2, j = i % (n / 2), yaw = pass2 ? (int)((((j * 7919) % 1000) / 1000.0 - 0.5) * 6 / 180 * 32768) : 0;
            if (ramp) buildRamp(54, w, B_SAME); else buildDrop(hh, w, B_SAME);
            Sim_LoadScene(&m); spawnAt(c, 0, hh, -d0 - j * (c ? 27.0f : 23.4f) / (n / 2), yaw); trial(c, w, 260, 4, &o, 0); if (pass2) hit2 += o.pass; else { if (o.pass && !hit) s0 = -d0 - j * (c ? 27.0f : 23.4f) / (n / 2); hit += o.pass; }
        }
        a = 200.0 / n;
        printf("   %-12s %-34s straight %5.1f%% of start positions, random heading within 3 degrees %5.1f%% (%d attempts each)\n", sCls[c], ramp ? "54 degree slope, wall 18/20 behind" : "drop onto flat floor, best wall", hit * a, hit2 * a, n / 2);
        sep(); fprintf(H->js, "{\"case\":\"natural\",\"state\":\"%s\",\"room\":\"%s\",\"drop\":%g,\"wall\":%g,\"attempts_each\":%d,\"straight_pct\":%.1f,\"within_3_deg_pct\":%.1f}", sCls[c], ramp ? "slope 54" : "drop", hh, w, n / 2, hit * a, hit2 * a);
        if (hit) { if (ramp) buildRamp(54, w, B_SAME); else buildDrop(hh, w, B_SAME); Sim_LoadScene(&m); spawnAt(c, 0, hh, s0, 0); { int f = 0; Pad p = rollPad(c); while (gP->actor.world.pos.z < (ramp ? -60 : w - 95) && f++ < 260) Sim_Step(p); } printf("     example, standing start %.2f before the edge:\n", -s0); trial(c, w, 7, 9, &o, 1); }
        fflush(stdout);
    }
    fprintf(H->js, "\n],\n\"frames\":%ld,\"trials\":%ld,\"passes\":%ld}\n", H->frames, H->trials, H->passes); fclose(H->js);
    printf("\nframes simulated: %ld, attempts %ld, passes %ld, in %.0f s\n", H->frames, H->trials, H->passes, (clock() - c0) / 1e6);
    return 0;
}
