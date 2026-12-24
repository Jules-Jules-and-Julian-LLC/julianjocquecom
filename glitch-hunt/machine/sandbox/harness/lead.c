/* The first lead: does a rolling Goron lose wall collision on a frame where the wall line test hits a floor-class
 * polygon? Every position below comes from the real Player_Update; only the starting point is placed by hand after a
 * real run-up on flat floor. Output: one JSON object per line, then readable tables on stderr-free stdout. */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...); extern int fprintf(void*, const char*, ...); extern void* fopen(const char*, const char*); extern int fclose(void*);
extern double tan(double); extern double sin(double); extern double cos(double); extern long clock(void);
static Mesh m;
static long frames;
#define RAD (3.14159265358979 / 180)
/* flat floor z<0, ramp of th degrees from z=0, vertical wall (facing the player) at zw; mode 1: no ramp behind the wall */
static void buildRamp(double th, double zw, int cut) {
    double t = tan(th * RAD), zt = cut ? zw : 600 / t;
    double a[3] = { -1500, 0, -2600 }, b[3] = { -1500, 0, 0 }, c[3] = { 1500, 0, 0 }, d[3] = { 1500, 0, -2600 };
    double e[3] = { -1500, zt * t, zt }, f[3] = { 1500, zt * t, zt };
    double wa[3] = { -1500, 0, zw }, wb[3] = { -1500, 700, zw }, wc[3] = { 1500, 700, zw }, wd[3] = { 1500, 0, zw };
    Mesh_Clear(&m); Mesh_Quad(&m, a, b, c, d, 0); Mesh_Quad(&m, b, e, f, c, 0); Mesh_Quad(&m, wa, wb, wc, wd, 0);
    if (cut) { double g[3] = { -1500, zt * t, 900 }, h[3] = { 1500, zt * t, 900 }; Mesh_Quad(&m, e, g, h, f, 0); }  /* flat floor behind the wall */
    Mesh_Finish(&m);
}
/* ledge of height h ending at z=0, lower floor y=0, wall at zw */
static void buildDrop(double h, double zw) {
    double a[3] = { -1500, h, -2600 }, b[3] = { -1500, h, 0 }, c[3] = { 1500, h, 0 }, d[3] = { 1500, h, -2600 };
    double a2[3] = { -1500, 0, 0 }, b2[3] = { -1500, 0, zw + 900 }, c2[3] = { 1500, 0, zw + 900 }, d2[3] = { 1500, 0, 0 };
    double wa[3] = { -1500, 0, zw }, wb[3] = { -1500, h + 500, zw }, wc[3] = { 1500, h + 500, zw }, wd[3] = { 1500, 0, zw };
    Mesh_Clear(&m); Mesh_Quad(&m, a, b, c, d, 0); Mesh_Quad(&m, a2, b2, c2, d2, 0); Mesh_Quad(&m, wa, wb, wc, wd, 0);
    Mesh_Quad(&m, a2, d2, c, b, 0); Mesh_Finish(&m);
}
/* run up a rolling Goron: speed class 0 = roll 15.6, 1 = spikes 18, 2.. = tilted stick for slower rolls */
static int stickFor(int cls) { return cls < 2 ? 127 : (cls == 2 ? 48 : 38); }
static float runUp(int cls, float x, float y, float z, int yaw) {
    Pad p = { 0, 0, 0 }, q = { 0, 0, 0 }; int i;
    p.y = stickFor(cls); p.btn = BTN_A; gSim.camYaw = yaw;
    Sim_Spawn(PLAYER_FORM_GORON, x, y, z, yaw);
    for (i = 0; i < 22; i++) Sim_Step(q);
    for (i = 0; i < (cls == 1 ? 76 : 24); i++) Sim_Step(p);
    frames += 22 + i;
    return gP->speedXZ;
}
static void place(float x, float y, float z) {
    Vec3f v; v.x = x; v.y = y; v.z = z;
    gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = v;
}
/* returns 1 if he is behind the wall for 4 frames in a row */
static int tryIt(int cls, double zw, int maxf, float* zEnd) {
    Pad p = { 0, 0, BTN_A }; int j, b = 0; p.y = stickFor(cls);
    for (j = 0; j < maxf; j++) {
        Sim_Step(p); frames++;
        if (gP->actor.world.pos.z > zw + 1 && gP->actor.world.pos.y > -100) { if (++b >= 4) { *zEnd = gP->actor.world.pos.z; return 1; } } else b = 0;
    }
    return 0;
}
int main(int argc, char** argv) {
    static const char* cn[4] = { "roll 15.6", "spikes 18.0", "half stick", "low stick" };
    void* js = fopen(argc > 1 ? argv[1] : "/dev/null", "w"); int cls, k; double th, zw; long c0 = clock(); int first = 1; float ze = 0;
    fprintf(js, "{\"what\":\"rolling Goron vs wall, real Player_Update; pass = behind the wall 4 frames in a row\",\n\"rows\":[\n");
    for (cls = 0; cls < 4; cls++) {
        int cut;
        for (cut = 0; cut < 2; cut++) {
            printf("\nRAMP + WALL, %s, %s: rows = ramp angle, columns = wall distance behind the foot of the ramp, cell = %% of 54 approach phases that pass\n      ", cn[cls], cut ? "flat floor behind the wall" : "ramp goes on behind the wall");
            for (zw = 6; zw <= 40; zw += 2) printf("%4d", (int)zw); printf("\n");
            for (th = 40; th <= 62; th += 2) {
                float spd = 0; printf("%4d: ", (int)th);
                for (zw = 6; zw <= 40; zw += 2) {
                    int hit = 0; float step;
                    buildRamp(th, zw, cut); Sim_LoadScene(&m); spd = runUp(cls, 0, 0, -2500, 0); step = spd * 1.5f; Sim_Save(0);
                    for (k = 0; k < 54; k++) { Sim_Load(0); place(0, 0, -2.1f * step - k * step / 54); hit += tryIt(cls, zw, 12, &ze); }
                    printf("%4d", hit * 100 / 54);
                    if (hit) { fprintf(js, "%s{\"case\":\"ramp\",\"speed\":%.3f,\"floor_behind\":\"%s\",\"ramp_deg\":%g,\"wall_dist\":%g,\"pass\":%d,\"of\":54}", first ? "" : ",\n", spd, cut ? "flat" : "ramp", th, zw, hit); first = 0; }
                }
                printf("   speed %.2f\n", spd);
            }
        }
    }
    for (cls = 0; cls < 2; cls++) {   /* oblique approach at 54 degrees, wall 18 behind the foot */
        printf("\nOBLIQUE APPROACH, ramp 54 deg, wall 18 behind the foot, %s: approach angle -> %% pass\n", cn[cls]);
        for (th = 0; th <= 60; th += 5) {
            int hit = 0, yaw = th / 180.0 * 32768; float spd, step;
            buildRamp(54, 18, 0); Sim_LoadScene(&m); spd = runUp(cls, 0, 0, -2500, yaw); step = spd * 1.5f * cos(th * RAD); Sim_Save(0);
            for (k = 0; k < 54; k++) { Sim_Load(0); place(-200, 0, -2.1f * step - k * step / 54); hit += tryIt(cls, 18, 14, &ze); }
            printf("  %2d:%3d%%", (int)th, hit * 100 / 54);
            if (hit) { fprintf(js, "%s{\"case\":\"ramp oblique\",\"speed\":%.3f,\"ramp_deg\":54,\"wall_dist\":18,\"approach_deg\":%g,\"pass\":%d,\"of\":54}", first ? "" : ",\n", spd, th, hit); first = 0; }
        }
        printf("\n");
    }
    for (cls = 0; cls < 2; cls++) {   /* fast fall on flat floor beside a wall */
        double h; printf("\nDROP + WALL, %s, flat floor at the bottom: rows = drop height, columns = wall distance from the ledge edge (every 10), cell = %% of (10 wall offsets x 27 phases) that pass\n      ", cn[cls]);
        for (zw = 40; zw <= 400; zw += 20) printf("%4d", (int)zw); printf("\n");
        for (h = 60; h <= 460; h += 40) {
            printf("%4d: ", (int)h);
            for (zw = 40; zw <= 400; zw += 20) {
                int hit = 0, n = 0, o; float step = 0, spd = 0;
                for (o = 0; o < 20; o += 4) {
                    buildDrop(h, zw + o); Sim_LoadScene(&m); spd = runUp(cls, 0, h, -2500, 0); step = spd * 1.5f; Sim_Save(0);
                    for (k = 0; k < 27; k++) { int r; Sim_Load(0); place(0, h, -1.1f * step - k * step / 27); r = tryIt(cls, zw + o, 45, &ze); hit += r; n++; }
                }
                printf("%4.0f", hit * 100.0 / n);
                if (hit) { fprintf(js, "%s{\"case\":\"drop\",\"speed\":%.3f,\"drop_height\":%g,\"wall_dist_from\":%g,\"wall_dist_to\":%g,\"pass\":%d,\"of\":%d}", first ? "" : ",\n", spd, h, zw, zw + 16, hit, n); first = 0; }
            }
            printf("\n");
        }
    }
    fprintf(js, "\n],\n\"frames\":%ld}\n", frames); fclose(js);
    printf("\nframes simulated: %ld in %.1f s\n", frames, (clock() - c0) / 1e6);
    return 0;
}
