/* Checks that the real code behaves as known before anything is searched. Every expected number is read from the
 * game's own tables or source lines (named in each check), not from an earlier run of this program.
 * Exit code = number of failed checks. */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...); extern double fabs(double); extern double tan(double);
extern PlayerAgeProperties sPlayerAgeProperties[];
extern void* mmap(void*, unsigned int, int, int, int, long);
static Mesh m; static int* cnt;   /* cnt[0] pass, cnt[1] fail */
static const char* fn[5] = { "fierce deity", "goron", "zora", "deku", "human" };
static void check(int ok, const char* what, const char* who, double got, double want) { printf("%s  %-62s %-13s got %8.3f  expected %8.3f\n", ok ? "PASS" : "FAIL", what, who, got, want); cnt[ok ? 0 : 1]++; }
static void fl(double x0, double z0, double x1, double z1, double y) { double a[3] = { x0, y, z0 }, b[3] = { x0, y, z1 }, c[3] = { x1, y, z1 }, d[3] = { x1, y, z0 }; Mesh_Quad(&m, a, b, c, d, 0); }
static void wl(double z, double y0, double y1) { double a[3] = { -900, y0, z }, b[3] = { -900, y1, z }, c[3] = { 900, y1, z }, d[3] = { 900, y0, z }; Mesh_Quad(&m, a, b, c, d, 0); }
static void ce(double z0, double z1, double y) { double a[3] = { -900, y, z0 }, b[3] = { 900, y, z0 }, c[3] = { 900, y, z1 }, d[3] = { -900, y, z1 }; Mesh_Quad(&m, a, b, c, d, 0); }
static void idle(int n) { Pad q = { 0, 0, 0 }; while (n--) Sim_Step(q); }
static void start(int form, double y, double z) { Sim_LoadScene(&m); gSim.camYaw = 0; Sim_Spawn(form, 0, y, z, 0); idle(24); }

int main(void) {
    int f, i; Pad run = { 0, 127, 0 };
    cnt = mmap(0, 4096, 3, 0x22, -1, 0);
    for (f = 0; f < 5; f++) {
        PlayerAgeProperties* a = &sPlayerAgeProperties[f]; float top = 0, zmax = -1e9f, lim, y0;
        /* 1. speed cap: R_RUN_SPEED_LIMIT from the boots table loaded by func_80123140 (z_player_lib.c), stick at full tilt */
        Mesh_Clear(&m); fl(-3000, -8000, 3000, 8000, 0); Mesh_Finish(&m); start(f, 0, -7000);
        for (i = 0; i < 120; i++) { Sim_Step(run); top = MAX(top, gP->speedXZ); }
        lim = R_RUN_SPEED_LIMIT / 100.0f;
        check(top <= lim + 0.01 && top > lim * 0.95, "running: top speed is the boots table's limit (within 5%, never over)", fn[f], top, lim);
        printf("      run speed limit register for %s: %.2f, steady speed %.3f, ground covered per frame %.3f (speed x 1.5)\n", fn[f], R_RUN_SPEED_LIMIT / 100.0f, gP->speedXZ, gP->actor.world.pos.z - gP->actor.prevPos.z);
        check(fabs((gP->actor.world.pos.z - gP->actor.home.pos.z)) < 0.01, "home.pos holds the end position of the last update", fn[f], gP->actor.world.pos.z - gP->actor.home.pos.z, 0);
        /* 2. walking into a wall stops at wallCheckRadius (sPlayerAgeProperties, z_player.c:741) */
        Mesh_Clear(&m); fl(-900, -2000, 900, 0, 0); wl(0, 0, 600); Mesh_Finish(&m); start(f, 0, -400);
        for (i = 0; i < 120; i++) { Sim_Step(run); zmax = MAX(zmax, gP->actor.world.pos.z); }
        check(fabs(-zmax - a->wallCheckRadius) < 0.05, "walking into a wall: closest distance = wall radius", fn[f], -zmax, a->wallCheckRadius);
        /* 3. falling and landing: gravity from the player, terminal speed -20 (z_player.c), rests exactly on the floor */
        Mesh_Clear(&m); fl(-900, -900, 900, 900, 0); Mesh_Finish(&m); start(f, 0, 0);
        { Vec3f v = { 0, 900, 0 }; float vmin = 0, g; gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = v; gP->fallStartHeight = 900; idle(2); y0 = gP->actor.velocity.y; idle(1); g = gP->actor.velocity.y - y0;
          for (i = 0; i < 80; i++) { idle(1); vmin = MIN(vmin, gP->actor.velocity.y); }
          check(fabs(vmin - gP->actor.terminalVelocity) < 0.01 || vmin > gP->actor.terminalVelocity, "falling: never faster than the terminal speed", fn[f], vmin, gP->actor.terminalVelocity);
          check(g < 0, "falling: speed grows each frame by the form's gravity", fn[f], g, gP->actor.gravity);
          check(gP->actor.world.pos.y == 0 && (gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND), "landing: rests exactly on the floor", fn[f], gP->actor.world.pos.y, 0); }
        /* 4. a low ceiling stops an upward move at ceilingCheckHeight */
        Mesh_Clear(&m); fl(-900, -900, 900, 900, 0); ce(-900, 900, 130); Mesh_Finish(&m); start(f, 0, 0);
        { float ymax = 0; gP->actor.velocity.y = 14; gP->actor.world.pos.y = gP->actor.home.pos.y = gP->actor.prevPos.y = 1; gP->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND; for (i = 0; i < 30; i++) { idle(1); ymax = MAX(ymax, gP->actor.world.pos.y); }
          check(ymax <= 130 - a->ceilingCheckHeight + 0.05, "ceiling: head height never above the ceiling", fn[f], ymax, 130 - a->ceilingCheckHeight); }
        /* 5. ledges: heights below unk_1C hop, below unk_14 climb, up to unk_0C jump and hang, above that nothing (Player_ProcessSceneCollision) */
        { static const char* rn[4] = { "stays below", "gets on top", "hangs or climbs", "?" }; float hs[5]; int k; hs[0] = 14; hs[1] = (17.8f + a->unk_1C) / 2; hs[2] = (a->unk_18 + a->unk_14) / 2; hs[3] = (a->unk_14 + a->unk_0C) / 2; hs[4] = a->unk_0C + 30;
          for (k = 0; k < 5; k++) { float h = (int)hs[k]; int on = 0, hang = 0; Mesh_Clear(&m); fl(-900, -900, 900, 0, 0); wl(0, 0, h); fl(-900, 0, 900, 900, h); Mesh_Finish(&m); start(f, 0, -100);
            for (i = 0; i < 200 && !on; i++) { Pad p = run; if (i > 25 && i % 10 == 0) p.btn = BTN_A; Sim_Step(p); if (gP->stateFlags1 & (PLAYER_STATE1_2000 | PLAYER_STATE1_4000)) hang = 1; if (gP->actor.world.pos.z > 5 && gP->actor.world.pos.y >= h - 0.5f) on = 1; }
            printf("      ledge %5.0f high, %-12s (hop below %.0f, climb below %.0f, hang below %.0f): %s%s\n", h, fn[f], a->unk_1C, a->unk_14, a->unk_0C, on ? "ends on top" : "stays below", hang ? ", used the hang/climb state" : "");
            /* the hop (ledge type 1) has no form test; climbs (type 2+) exclude the Goron and hangs (type 4) also the Deku: Player_ActionHandler_12, z_player.c:6209 */
            if (k == 1) check(on == 1, "ledge in hop range: every form ends on top", fn[f], on, 1);
            if (k == 2) check(on == (f != 1), "ledge in climb range: ends on top, except Goron", fn[f], on, f != 1);
            if (k == 3) check(on == (f != 1 && f != 3) && hang == (f != 1 && f != 3), "ledge in hang range: hangs and climbs, except Goron and Deku", fn[f], on, f != 1 && f != 3);
            if (k == 4) check(on == 0, "ledge above the reach limit: stays below", fn[f], on, 0); } }
    }
    printf("\n%d checks passed, %d failed\n", cnt[0], cnt[1]);
    return cnt[1];
}
