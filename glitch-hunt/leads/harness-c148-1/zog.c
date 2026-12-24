/* c148-1 driver: Mikau (EnZog) carried by Link on a SYNTHETIC beach. Harness code, not game code.
 * Real code that runs: EnZog_*, the whole player update, Actor_UpdateAll, floor/water/wall checks, body-push collision,
 * the cutscene manager, and Player_PostLimbDrawGameplay (the draw step that overwrites Mikau's yaw and position).
 * Synthetic: beach slope, water box, path points, hand position while carrying, animation lengths of Mikau, camera. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Zog/z_en_zog.h"
extern int printf(const char*, ...); extern int atoi(const char*); extern double strtod(const char*, char**);
#define atof(s) strtod(s, NULL)
static int key(const char* a, const char* k) { while (*k) if (*a++ != *k++) return 0; return *a == '='; }
extern void* memset(void*, int, unsigned int);
extern ActorProfile En_Zog_Profile; extern ActorOverlay gActorOverlayTable[];
extern Vec3f* sPlayerCurBodyPartPos; extern u8 gMsgState; extern void Glue_MsgTick(void);
void func_80B943A0(EnZog*, PlayState*); void func_80B943C0(EnZog*, PlayState*); void func_80B94470(EnZog*, PlayState*);
void func_80B9451C(EnZog*, PlayState*); void func_80B9461C(EnZog*, PlayState*); void func_80B946B4(EnZog*, PlayState*);
void func_80B946FC(EnZog*, PlayState*); void func_80B948A8(EnZog*, PlayState*); void func_80B94A00(EnZog*, PlayState*);
void func_80B94C5C(EnZog*, PlayState*); void func_80B94D0C(EnZog*, PlayState*); void func_80B94E34(EnZog*, PlayState*);
void func_80B95128(EnZog*, PlayState*);
void Player_PostLimbDrawGameplay(PlayState*, s32, Gfx**, Gfx**, Vec3s*, Actor*);

/* knobs */
static double kSea = 50, kSlope = 0.15, kEndX = -376, kEndZ = 4793, kEndY = 80, kDepth0 = 90, kWater = 600, kF = 5, kHand = 52;
static double kAim = 180, kDir = 90, kStopDepth = 21, kSide = 0, kDist = 45, kFace = 0;
static int kPts = 5, kAway = 6, kLog = 1, kCsLen = -1, kPush = 1, kTail = 400, kButton = BTN_B, kPre = 0, kTurn = 1, kRun = 0, kKeep = 0, kKeepYaw = 0;

static Mesh sMesh; static Path sPath[1]; static Vec3s sPts[33]; static CutsceneEntry sCs[8];
static EnZog* Z; static Actor* sGull; static int sF;
static void Gull_Update(Actor* a, PlayState* p) {}
static ActorProfile sGullProfile = { ACTOR_EN_TANRON4, ACTORCAT_MISC, 0, GAMEPLAY_KEEP, sizeof(Actor), Gull_Update, Gull_Update, Gull_Update, NULL };

static double ux, uz;   /* uphill unit vector */
extern double sin(double); extern double cos(double); extern double atan2(double, double);
#define RAD(d) ((d) * 3.14159265358979 / 180.0)
static double along(double x, double z) { return (x - kEndX) * ux + (z - kEndZ) * uz; }     /* distance uphill of the path end */
static double floorAt(double x, double z) { return kEndY + kSlope * along(x, z); }

static double across(double x, double z) { return (x - kEndX) * uz - (z - kEndZ) * ux; }    /* sideways */
static double rel(int yaw) { double d = yaw * 360.0 / 65536.0 - kDir; while (d > 180) d -= 360; while (d < -180) d += 360; return d; } /* 0 = facing the shore along the path */
static const char* act(void) {
    void* f = (void*)Z->actionFunc;
    return f == func_80B95128 ? "wait-talk" : f == func_80B94D0C ? "talk" : f == func_80B94E34 ? "FLOAT/PUSH" : f == func_80B94C5C ? "ashore:stand-up"
         : f == func_80B94A00 ? "ashore:stagger" : f == func_80B948A8 ? "beach:lying/idle" : f == func_80B946FC ? "beach:talk" : f == func_80B9451C ? "beach:2" : "other";
}
static const char* lact(void) {
    if (gP->heldActor == &Z->actor) return "CARRY";
    if (gP->csAction != PLAYER_CSACTION_NONE) return "cutscene";
    return (gP->stateFlags1 & PLAYER_STATE1_8000000) ? "swim" : "stand";
}
static int ashoreFlag(void) { return CHECK_WEEKEVENTREG(WEEKEVENTREG_88_10) ? 1 : 0; }
static void log1(const char* tag) {
    printf("%4d %-6s Link up%7.1f side%6.1f y%6.1f dep%5.1f face%5.0f %-8s| Mikau up%7.1f side%6.1f y%8.1f yaw%5.0f next=%ld/%d done=%d gnd=%d %-16s anim%d t%d/%d->%d/%d cs=%d ashore=%d\n",
        sF, tag, along(gP->actor.world.pos.x, gP->actor.world.pos.z), across(gP->actor.world.pos.x, gP->actor.world.pos.z), gP->actor.world.pos.y,
        gP->actor.depthInWater, rel(gP->actor.shape.rot.y), lact(), along(Z->actor.world.pos.x, Z->actor.world.pos.z),
        across(Z->actor.world.pos.x, Z->actor.world.pos.z), Z->actor.world.pos.y, rel(Z->actor.world.rot.y), Z->unk_2EC + 1, kPts, Z->unk_30A & 1,
        Z->actor.bgCheckFlags & BGCHECKFLAG_GROUND ? 1 : 0, act(), Z->animIndex, Z->unk_2FC, Z->unk_302, Z->unk_2FE, Z->unk_300,
        CutsceneManager_GetCurrentCsId(), ashoreFlag());
}

/* The draw step. Limb positions are synthetic (hands kHand above the feet, kF in front of Link's centre); what is done with
 * them is the game's own Player_PostLimbDrawGameplay. */
static void Draw(void) {
    PlayState* play = &gPlay; Player* p = gP; int i; Vec3f* b = p->bodyPartsPos; Gfx *d1 = NULL, *d2 = NULL; Vec3s rot = { 0, 0, 0 };
    f32 s = Math_SinS(p->actor.shape.rot.y), c = Math_CosS(p->actor.shape.rot.y); Vec3f o = p->actor.world.pos;
    int carry = (p->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) != 0; f32 h = carry ? kHand : 20, f = carry ? kF : 0;
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) { b[i] = o; b[i].y += 20; }
    b[PLAYER_BODYPART_LEFT_FOOT].y = b[PLAYER_BODYPART_RIGHT_FOOT].y = o.y; b[PLAYER_BODYPART_HEAD].y = o.y + 38;
    b[PLAYER_BODYPART_LEFT_HAND].x = o.x + s * f + c * 8; b[PLAYER_BODYPART_LEFT_HAND].z = o.z + c * f - s * 8; b[PLAYER_BODYPART_LEFT_HAND].y = o.y + h;
    b[PLAYER_BODYPART_RIGHT_HAND].x = o.x + s * f - c * 8; b[PLAYER_BODYPART_RIGHT_HAND].z = o.z + c * f + s * 8; b[PLAYER_BODYPART_RIGHT_HAND].y = o.y + h;
    { s16 own = Z->actor.world.rot.y;   /* keepyaw=1: control experiment, undo only the yaw overwrite under test */
    sPlayerCurBodyPartPos = &b[PLAYER_BODYPART_LEFT_HAND];
    Matrix_SetTranslateRotateYXZ(b[PLAYER_BODYPART_LEFT_HAND].x, b[PLAYER_BODYPART_LEFT_HAND].y, b[PLAYER_BODYPART_LEFT_HAND].z, &p->actor.shape.rot);
    Player_PostLimbDrawGameplay(play, PLAYER_LIMB_LEFT_HAND, &d1, &d2, &rot, &p->actor);
    if (kKeepYaw) Z->actor.world.rot.y = own; }
    sPlayerCurBodyPartPos = &b[PLAYER_BODYPART_RIGHT_HAND];
    Player_PostLimbDrawGameplay(play, PLAYER_LIMB_RIGHT_HAND, &d1, &d2, &rot, &p->actor);
    /* Mikau's draw: records where his root limb is drawn */
    Z->unk_2F0 = Z->actor.world.pos; Z->actor.focus.pos = Z->actor.world.pos; Z->actor.focus.pos.y += 30;
    Z->actor.flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; Z->actor.isDrawn = true;
}
static void Step(int sx, int sy, int btn) {   /* one 20 Hz game frame: Play_Main order (z_play.c:1486-1515) */
    Pad p; p.x = sx; p.y = sy; p.btn = btn;
    Sim_Step(p); Draw(); CutsceneManager_Update(); CutsceneManager_ClearWaiting(); Glue_MsgTick(); sF++;
}
static void World(void) {
    int i; double x0, x1, za, zb, s0 = (kSea - kDepth0 - kEndY) / kSlope, a[3], b[3], c[3], d[3], sx, sz;
    double* q[4] = { a, b, c, d }; static const int S[4] = { -5000, -5000, 2400, 2400 }, T[4] = { -2400, 2400, 2400, -2400 };
    ux = sin(RAD(kDir)); uz = cos(RAD(kDir));
    x0 = za = 1e9; x1 = zb = -1e9;
    for (i = 0; i < 4; i++) { q[i][0] = kEndX + ux * S[i] - uz * T[i]; q[i][2] = kEndZ + uz * S[i] + ux * T[i]; q[i][1] = floorAt(q[i][0], q[i][2]);
        if (q[i][0] < x0) x0 = q[i][0]; if (q[i][0] > x1) x1 = q[i][0]; if (q[i][2] < za) za = q[i][2]; if (q[i][2] > zb) zb = q[i][2]; }
    if (kWater < 5000) x1 = kEndX + kWater;      /* only meaningful with dir=90: where the water box stops */
    sx = kEndX + ux * s0; sz = kEndZ + uz * s0;
    Mesh_Clear(&sMesh); Mesh_Quad(&sMesh, a, b, c, d, 0);
    Mesh_Water(&sMesh, x0, za, x1 - x0, zb - za, kSea); Mesh_Finish(&sMesh);
    Sim_LoadScene(&sMesh);
    gActorOverlayTable[ACTOR_EN_ZOG].profile = &En_Zog_Profile; gActorOverlayTable[ACTOR_EN_TANRON4].profile = &sGullProfile;
    gSaveContext.save.day = 1; Matrix_Init(&gPlay.state);
    for (i = 0; i < kPts; i++) { sPts[i].x = sx + (kEndX - sx) * i / (kPts - 1); sPts[i].z = sz + (kEndZ - sz) * i / (kPts - 1); sPts[i].y = floorAt(sPts[i].x, sPts[i].z); }
    sPts[kPts].x = 0x1234; sPts[kPts].z = 0x2345;     /* whatever follows the path in the scene file */
    sPath[0].count = kPts; sPath[0].points = sPts; gPlay.setupPathList = sPath;
    memset(sCs, 0, sizeof(sCs));
    for (i = 0; i < 7; i++) { sCs[i].priority = 500; sCs[i].length = i ? -1 : kCsLen;   /* entry 0 is the ashore scene */ sCs[i].csCamId = CS_CAM_ID_NONE; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE;
        sCs[i].additionalCsId = i < 6 ? i + 1 : CS_ID_NONE; sCs[i].endSfx = CS_END_SFX_NONE; sCs[i].customValue = 255; sCs[i].endCam = CS_END_CAM_0; }
    CutsceneManager_Init(&gPlay, sCs, 7);
    gSim.camYaw = (s16)(kDir * 65536.0 / 360.0);    /* camera looks at the shore: stick up = towards the beach (+X) */
    Sim_Spawn(PLAYER_FORM_HUMAN, sx - 60 * ux, kSea - 20, sz - 60 * uz, gSim.camYaw);
    Z = (EnZog*)Actor_SpawnAsChildAndCutscene(&gPlay.actorCtx, &gPlay, ACTOR_EN_ZOG, sx, kSea - 10, sz, 0, 0, 0, 0, 0, HALFDAYBIT_ALL, NULL);
    if (Z == NULL) Sim_Fatal("no Mikau"); sF = 0;
    printf("# SYNTHETIC beach: uphill/path heading %.0f deg, slope %.2f, sea y=%.0f, path of %d points, end (%.0f,%.0f) floor y=%.0f = %.0f above the sea, water box to x=%.0f, hands %.0f up %.0f forward, cs length %d\n",
        kDir, kSlope, kSea, kPts, kEndX, kEndZ, kEndY, kEndY - kSea, kEndX + kWater, kHand, kF, kCsLen);
    printf("#  path points, uphill distance from the end (floor under them): ");
    for (i = 0; i < kPts; i++) printf(" %.0f(%.0f)", along(sPts[i].x, sPts[i].z), floorAt(sPts[i].x, sPts[i].z)); printf("\n");
}

/* what became of Mikau, judged only from game state */
static const char* verdict(void) {
    double fl = floorAt(Z->actor.world.pos.x, Z->actor.world.pos.z);
    if (Z->actor.world.pos.y < fl - 20000) return ashoreFlag() ? "LOST: fell out of the world, ashore scene never ends" : "LOST: fell out of the world";
    if (!ashoreFlag()) return Z->actor.world.pos.y < fl - 1 ? "BURIED under the beach, no cutscene" : "still floating";
    if (Z->unk_2FC == 3) return "OK: collapsed on the beach, control back";
    if (Z->actionFunc == func_80B948A8 && Z->unk_302 == 0 && Z->unk_300 == 0 && Z->unk_2FC == 2) return "STUCK: walks on the spot for ever";
    return "cutscene still running";
}
static int sPrevAct; static int sLastLog = -99;
static void L(const char* t, int every) { if (kLog && (sF - sLastLog >= every)) { log1(t); sLastLog = sF; } }

/* autopilot: pad input only. Angles are relative to the camera, which looks along the path (0 = towards the shore, + = same sense as game yaw). */
static double dsqrt(double x) { double r; __asm__("sqrtsd %1, %0" : "=x"(r) : "x"(x)); return r; }
static void Aim(double mag, double relDeg, int btn) { Step((int)(-sin(RAD(relDeg)) * mag), (int)(cos(RAD(relDeg)) * mag), btn); }
static void Walk(const char* t, double up, double side, double tol, int maxf) {
    int i; for (i = 0; i < maxf; i++) {
        double du = up - along(gP->actor.world.pos.x, gP->actor.world.pos.z), ds = side - across(gP->actor.world.pos.x, gP->actor.world.pos.z), d = dsqrt(du * du + ds * ds);
        if (d < tol) break;
        Aim(d > 40 ? 60 : 32, atan2(ds, du) * 180 / 3.14159265, 0); L(t, 15);
    }
}
static void FaceTo(double relDeg) { int i; for (i = 0; i < 12; i++) { double e = relDeg - rel(gP->actor.shape.rot.y); while (e > 180) e -= 360; while (e < -180) e += 360; if (e < 3 && e > -3) break; Aim(24, relDeg, 0); } }

int main(int argc, char** argv) {
    int i, t0, lift = -1, drop = -1, warpX = 0, gnd = -1, end = -1; void* prev = NULL;
    for (i = 1; i < argc; i++) { char* a = argv[i]; char* v = a; while (*v && *v != '=') v++; if (!*v) continue; v++;
#define K(n, var, conv) if (key(a, n)) var = conv(v)
        K("sea", kSea, atof); K("slope", kSlope, atof); K("pts", kPts, atoi); K("away", kAway, atoi); K("log", kLog, atoi); K("cslen", kCsLen, atoi);
        K("water", kWater, atof); K("fwd", kF, atof); K("hand", kHand, atof); K("push", kPush, atoi); K("tail", kTail, atoi); K("depth0", kDepth0, atof);
        K("pre", kPre, atoi); K("dir", kDir, atof); K("stop", kStopDepth, atof); K("side", kSide, atof); K("dist", kDist, atof); K("face", kFace, atof); K("turn", kTurn, atoi); K("aim", kAim, atof); K("run", kRun, atoi); K("keep", kKeep, atoi); K("keepyaw", kKeepYaw, atoi);
        if (key(a, "btn")) kButton = (*v == 'A') ? BTN_A : BTN_B;
    }
    World();
    /* 1. first talk, run for real (he opens it himself), A every 8th frame */
    for (i = 0; i < 300 && Z->actionFunc != func_80B94E34; i++) { Step(0, 0, (i % 8 == 0) ? BTN_A : 0); if (i < 3) L("talk", 1); }
    for (i = 0; i < 20; i++) Step(0, 0, 0);
    L("talked", 0);
    if (Z->actionFunc != func_80B94E34) { printf("first talk did not finish\n"); return 1; }
    /* 2. push: hold A and swim at the shore, until the water under Mikau is only kStopDepth deep (push=2: all the way) */
    t0 = sF;
    for (i = 0; i < 3000 && !ashoreFlag(); i++) {
        if (kPush == 1 && kSea - floorAt(Z->actor.world.pos.x, Z->actor.world.pos.z) <= kStopDepth) break;
        Step(0, 127, BTN_A); L("push", 40);
    }
    L("pushed", 0);
    if (kPush == 1 && !ashoreFlag()) {
        /* 3. walk round him with the stick only: first into the shallows on one side, then to the chosen spot */
        double mu = along(Z->actor.world.pos.x, Z->actor.world.pos.z), ms = across(Z->actor.world.pos.x, Z->actor.world.pos.z), sg = kSide < 0 ? -1 : 1;
        double pu = mu - cos(RAD(kSide)) * kDist, ps = ms + sin(RAD(kSide)) * kDist;
        Walk("round", mu - 60, ms + sg * 90, 20, 200); Walk("round", mu + 60, ms + sg * 90, 20, 200);
        Walk("back", pu, ps, 4, 200);
        FaceTo(rel((s16)(atan2(Z->actor.world.pos.x - gP->actor.world.pos.x, Z->actor.world.pos.z - gP->actor.world.pos.z) * 32768.0 / 3.14159265)) + kFace);
        for (i = 0; i < 4; i++) Step(0, 0, 0);
        L("ready", 0);
        for (i = 0; i < 40 && gP->heldActor != &Z->actor; i++) { Step(0, 0, i == 0 ? BTN_A : 0); L("lift", 1); }
        if (gP->heldActor != &Z->actor) { log1("nolift"); printf("RESULT lift failed: grab offered %d, Link %s, ashore %d\n", gP->interactRangeActor == &Z->actor, lact(), ashoreFlag()); return 2; }
        lift = sF;
        /* 4. hold him for kAway more frames (stick towards kAim if turn=1), then press the drop button */
        { Vec3f q = gP->actor.world.pos, q0 = q; double m = 0;
          for (i = 0; i < kAway && gP->heldActor == &Z->actor; i++) { Aim(kTurn ? 60 : 0, kAim, 0); L("hold", 1);
              { double dx = gP->actor.world.pos.x - q.x, dz = gP->actor.world.pos.z - q.z, d = dx * dx + dz * dz; if (d > m) m = d; q = gP->actor.world.pos; } }
          { double dx = gP->actor.world.pos.x - q0.x, dz = gP->actor.world.pos.z - q0.z;
            printf("#  while holding him for %d frames Link ended %.0f units away from where he lifted (stick %s), biggest single-frame move %.1f\n", i, dsqrt(dx * dx + dz * dz), kTurn ? "used" : "untouched", dsqrt(m)); } }
        for (i = 0; i < 60 && gP->heldActor == &Z->actor; i++) { Aim(kKeep ? 60 : 0, kAim, i % 2 == 0 ? kButton : 0); L("drop", 1); }
        drop = sF;
    }
    /* 5. watch */
    for (i = 0; i < kTail; i++) {
        Step(0, 0, 0);
        if (gnd < 0 && ashoreFlag()) { gnd = sF; warpX = Z->actor.world.pos.x; }
        if (end < 0 && Z->unk_2FC == 3 && CutsceneManager_GetCurrentCsId() == CS_ID_NONE && gP->csAction == PLAYER_CSACTION_NONE) end = sF;
        if ((void*)Z->actionFunc != prev) { sLastLog = -99; prev = (void*)Z->actionFunc; }
        L("after", i < 6 ? 1 : 60);
    }
    log1("final");
    if (kRun && gP->csAction == PLAYER_CSACTION_NONE) {   /* yardstick: plain running on dry sand, along the beach */
        double a, b; Walk("dry", along(gP->actor.world.pos.x, gP->actor.world.pos.z) + 200, across(gP->actor.world.pos.x, gP->actor.world.pos.z), 10, 100);
        for (i = 0; i < 20; i++) Aim(60, 90, 0); a = across(gP->actor.world.pos.x, gP->actor.world.pos.z);
        for (i = 0; i < 20; i++) Aim(60, 90, 0); b = across(gP->actor.world.pos.x, gP->actor.world.pos.z);
        printf("YARDSTICK plain running: %.2f units per frame\n", dsqrt((b - a) * (b - a)) / 20);
    }
    printf("RESULT push-start %d lift %d drop %d ashore %d control-back %d Mikau (%.0f,%.1f) path-end %d/%d csAction %d : %s\n", t0, lift, drop, gnd, end,
        Z->actor.world.pos.x, Z->actor.world.pos.y, Z->unk_30A & 1, kPts, gP->csAction, verdict());
    return 0;
}
