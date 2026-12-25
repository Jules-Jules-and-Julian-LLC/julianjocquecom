/* Thin two-sided walls (fences, partitions, door leaves): does the far face push the player out on its own side?
 * Natural attempts only: the player spawns standing, walks up to the wall and does the move with pad input. Real code: all movement
 * and collision. Harness: the room. usage: thinwall OUT.json */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...); extern int fprintf(void*, const char*, ...); extern void* fopen(const char*, const char*); extern int fclose(void*);
extern double sin(double); extern double cos(double); extern void* mmap(void*, unsigned int, int, int, int, long); extern double fabs(double);
#define RAD (3.14159265358979 / 180)
typedef struct Host { long frames, tries; int first; void* js; } Host; static Host* H;
static Mesh m, sLeaf; static double ph;   /* wall direction */
static const char* fn[5] = { "fierce deity", "goron", "zora", "deku", "human" };
static void P(double u, double y, double v, double* o) { o[0] = u * cos(ph) + v * sin(ph); o[1] = y; o[2] = -u * sin(ph) + v * cos(ph); }
static void Q(double u0, double v0, double u1, double v1, double yb, double yt) { double a[3], b[3], c[3], d[3]; P(u0, yb, v0, a); P(u0, yt, v0, b); P(u1, yt, v1, c); P(u1, yb, v1, d); Mesh_Quad(&m, a, b, c, d, 0); }
static void F(double y) { double a[3], b[3], c[3], d[3]; P(-900, y, -900, a); P(-900, y, 900, b); P(900, y, 900, c); P(900, y, -900, d); Mesh_Quad(&m, a, b, c, d, 0); }
/* the wall stands at v = 0 (near face, seen from v < 0) and v = T (far face) */
static void faces(int order, double T, double h) { if (order == 1) Q(700, T, -700, T, 0, h); Q(-700, 0, 700, 0, 0, h); if (order == 0) Q(700, T, -700, T, 0, h); }
static void LeafInit(Actor* a, PlayState* p) { Actor_SetScale(a, 1.0f); DynaPolyActor_Init((DynaPolyActor*)a, 1); DynaPolyActor_LoadMesh(p, (DynaPolyActor*)a, &sLeaf.h); }
static void LeafUpdate(Actor* a, PlayState* p) {}
static ActorProfile sLeafProfile = { ACTOR_OBJ_OSHIHIKI, ACTORCAT_BG, ACTOR_FLAG_UPDATE_CULLING_DISABLED, GAMEPLAY_KEEP, sizeof(DynaPolyActor), LeafInit, NULL, LeafUpdate, NULL };
extern ActorOverlay gActorOverlayTable[];
static double distV(void) { return gP->actor.world.pos.x * sin(ph) + gP->actor.world.pos.z * cos(ph); }
enum { M_SIDEHOP, M_SIDEHOP_STAND, M_ROLL, M_BACKFLIP, M_RUN, M_GROLL, M_DSPIN, M_MAX };
static const char* mn[M_MAX] = { "sidehop, stick held towards the wall", "sidehop from standing against the wall", "roll from standing against the wall", "backflip from standing against the wall", "run", "goron roll from 200 away", "deku spin from standing against the wall" };
static int allowed(int f, int mv) { if (mv == M_GROLL) return f == 1; if (mv == M_DSPIN) return f == 3; if (mv <= M_BACKFLIP) return f != 1 && !(mv == M_ROLL && f == 3); return 1; }
/* one natural attempt; returns 1 if he ends on the far side and stays there */
static int attempt(int form, int mv, double T, int order, int dyna, int side, double start, int trace) {
    Pad q = { 0, 0, 0 }, p; int i, yaw, toWall = (int)(ph / RAD / 180 * 32768), pass = 0, n = 0; double o[3], d;
    Mesh_Clear(&m); F(0); if (!dyna && order < 2) faces(order, T, 200); if (order == 2) Q(-700, 0, 700, 0, 0, 200); Mesh_Finish(&m);
    if (dyna) { Mesh keep = m; Mesh_Clear(&m); faces(order, T, 200); Mesh_Finish(&m); sLeaf = m; Mesh_Finish(&sLeaf); m = keep; Mesh_Finish(&m); }
    Sim_LoadScene(&m);
    if (dyna) { gActorOverlayTable[ACTOR_OBJ_OSHIHIKI].profile = &sLeafProfile; Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_OSHIHIKI, 0, 0, 0, 0, 0, 0, 0); }
    yaw = mv <= M_SIDEHOP_STAND ? toWall + side * 0x4000 : mv == M_BACKFLIP ? toWall + 0x8000 : toWall;   /* side 1: wall on his right, -1: on his left */
    P(0, 0, mv == M_GROLL ? -200 - start : mv == M_RUN ? -100 - start : -40 - start, o); gSim.camYaw = yaw; Sim_Spawn(form, o[0], 0, o[2], yaw);
    for (i = 0; i < 24; i++) Sim_Step(q); n += i;
    #define GO(px, py, b, cnt) { p.x = (px); p.y = (py); p.btn = (b); for (i = 0; i < (cnt); i++) { d = distV(); Sim_Step(p); n++; \
        if (trace && d > -45) printf("      %-30s %8.3f -> %8.3f from the wall%s\n", (p.btn & BTN_A) ? "A" : p.btn ? "Z" : "", d, distV(), (gP->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? "  touching" : ""); } }
    switch (mv) {
        case M_SIDEHOP: GO(side * 127, 0, BTN_Z, 40); GO(side * 127, 0, BTN_Z | BTN_A, 1); GO(side * 127, 0, BTN_Z, 3); GO(0, 0, 0, 16); break;
        case M_SIDEHOP_STAND: GO(side * 127, 0, BTN_Z, 40); GO(0, 0, 0, 14); GO(0, 0, BTN_Z, 6); GO(side * 127, 0, BTN_Z, 1); GO(side * 127, 0, BTN_Z | BTN_A, 1); GO(side * 127, 0, BTN_Z, 3); GO(0, 0, 0, 16); break;
        case M_ROLL: GO(0, 127, 0, 30); GO(0, 0, 0, 14); GO(0, 127, BTN_A, 1); GO(0, 127, 0, 12); GO(0, 0, 0, 14); break;
        case M_BACKFLIP: GO(0, -127, BTN_Z, 40); GO(0, 0, 0, 14); GO(0, 0, BTN_Z, 6); GO(0, -127, BTN_Z, 1); GO(0, -127, BTN_Z | BTN_A, 1); GO(0, 0, BTN_Z, 16); break;
        case M_RUN: GO(0, 127, 0, 60); break;
        case M_GROLL: GO(0, 127, BTN_A, 26); break;
        case M_DSPIN: GO(0, 127, 0, 30); GO(0, 0, 0, 14); GO(0, 127, BTN_A, 1); GO(0, 127, 0, 20); break;
    }
    H->frames += n; H->tries++; pass = distV() > T + 5;
    return pass;
}
static void cell(int form, int mv, double T, int order, int dyna, const char* what) {
    int a, s, k, hit = 0, n = 0, nk = mv == M_GROLL || mv == M_RUN ? 8 : 2;
    for (a = 0; a < 90; a += 5) for (s = -1; s <= 1; s += 2) for (k = 0; k < nk; k++) { ph = a * RAD; hit += attempt(form, mv, T, order, dyna, s, k * 24.0 / nk + (s > 0 ? 1.7 : 0), 0); n++; }
    printf("%5.0f%%", hit * 100.0 / n);
    fprintf(H->js, "%s{\"form\":\"%s\",\"move\":\"%s\",\"wall\":\"%s\",\"thickness\":%g,\"attempts\":%d,\"pass\":%d}", H->first ? "" : ",\n", fn[form], mn[mv], what, T, n, hit); H->first = 0;
}
int main(int argc, char** argv) {
    int f, mv, w; double T; static const char* wn[6] = { "level wall, far face listed first", "level wall, near face listed first", "level wall, one-sided", "door/object, far face listed last", "door/object, far face listed first", "" };
    H = mmap(0, 4096, 3, 0x22, -1, 0); H->first = 1; H->js = fopen(argc > 1 ? argv[1] : "/dev/null", "w"); fprintf(H->js, "{\"what\":\"natural attempts at thin two-sided walls, 18 wall directions, real player and collision code\",\"rows\":[\n");
    for (w = 0; w < 5; w++) {
        printf("\n%s: percent of attempts that end on the far side (18 wall directions, wall on either side, 2-8 start distances)\n%-52s thickness 0     1     2     3     4\n", wn[w], "");
        for (f = 4; f >= 0; f--) for (mv = 0; mv < M_MAX; mv++) { if (!allowed(f, mv)) continue; if (w && mv != M_SIDEHOP && mv != M_SIDEHOP_STAND && mv != M_GROLL) continue;
            printf("%-13s %-42s   ", fn[f], mn[mv]); for (T = 0; T <= 4; T++) cell(f, mv, T, w == 0 ? 1 : w == 1 ? 0 : w == 2 ? 2 : w == 3 ? 0 : 1, w >= 3, wn[w]); printf("\n"); }
    }
    ph = 0; printf("\nExample, human, 1 unit thick, sidehop from standing against the wall (last frames):\n"); attempt(4, M_SIDEHOP_STAND, 1, 1, 0, 1, 0, 1);
    fprintf(H->js, "\n],\"frames\":%ld,\"attempts\":%ld}\n", H->frames, H->tries); fclose(H->js); printf("\nframes simulated %ld, attempts %ld\n", H->frames, H->tries); return 0;
}
