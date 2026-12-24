/* c022-2: how many times does Epona's head push Link after frames that draw the world but do not update it?
 * Every frame is one call of the game's own Play_Main. Synthetic: the room, the horse skeleton (one head joint at a
 * chosen place), Link's drawn body height, and the moment an enemy dies. Everything else on the path is game code. */
#include "global.h"
#include "sim.h"
#include "z64skin.h"
#include "z64shrink_window.h"
#include "z64horse.h"
#include "overlays/actors/ovl_En_Horse/z_en_horse.h"
#include "overlays/actors/ovl_Obj_Hugebombiwa/z_obj_hugebombiwa.h"
extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
extern int atoi(const char*);
extern int sprintf(char*, const char*, ...);
extern double atof(const char*);
extern void* memset(void*, int, unsigned int);
extern ActorProfile En_Horse_Profile, Obj_Hugebombiwa_Profile;
extern ActorOverlay gActorOverlayTable[];
extern u32 gArenaPos;
extern void Play_Main(GameState*);
extern void KaleidoScopeCall_Init(PlayState*);
extern void Enemy_StartFinishingBlow(PlayState*, Actor*);

/* ---- synthetic horse skeleton: 50 joints at the origin, joint 13 (the head sphere's joint) placed by the test ---- */
#define NL 50
static SkinLimb sL[NL];
static void* sSeg[NL];
static SkinLimbModif sNoModif[1];
static SkinAnimatedLimbData sSkinLimb5 = { 128, 0, sNoModif, NULL };   /* rider seat is read from vertex 120 of joint 5 */
SkeletonHeader gEponaSkel = { sSeg, NL };
static float sFwd = 45, sUp = 45;
static void Head(float fwd, float up) { sFwd = fwd; sUp = up; sL[13].jointPos.z = (s16)(fwd / 0.00648f); sL[13].jointPos.y = (s16)(up / 0.00648f); }
static void Skeleton(void) {
    int i;
    for (i = 0; i < NL; i++) {
        sL[i].child = (i == 0) ? 1 : LIMB_DONE; sL[i].sibling = (i == 0 || i == NL - 1) ? LIMB_DONE : i + 1;
        sL[i].segmentType = (i == 5) ? SKIN_LIMB_TYPE_ANIMATED : 0; sL[i].segment = (i == 5) ? (void*)&sSkinLimb5 : NULL;
        sSeg[i] = &sL[i];
    }
}
/* ---- Link's draw needs ROM models; only the two heights his body cylinder is built from are supplied ---- */
static float sLinkHead = 35.0f;          /* joint height; the game adds 10 */
static void LinkDraw(Actor* a, PlayState* play) {
    Player* p = (Player*)a; int i;
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) p->bodyPartsPos[i] = a->world.pos;
    p->bodyPartsPos[PLAYER_BODYPART_HEAD].y += sLinkHead;
}
static void NoDraw(Actor* a, PlayState* play) {}

/* ---- the enemy's death: called where actors update, exactly what an enemy's own code calls ---- */
static int sBlow, sUpdates;
static Actor sDummyEnemy;
void EffFootmark_Update(PlayState* play) { sUpdates++; if (sBlow) { sBlow = 0; Enemy_StartFinishingBlow(play, &sDummyEnemy); } }

static Gfx sPool[4][0x4000];
static u8 sMenuRam[0x400000] __attribute__((aligned(16)));
static RoomShape sShape;
static Mesh sMesh;
static EnHorse* H;
static ObjHugebombiwa* R;
static int sLog = 1, sF;
static int sPassCopies; static float sPassPush, sPassOverlap, sMaxPush; static int sMaxCopies;   /* last updating frame, and the largest one since the last reset */

static int HeadCopies(void) {
    int i, n = 0; CollisionCheckContext* c = &gPlay.colChkCtx;
    for (i = 0; i < c->colOCCount; i++) n += (c->colOC[i] == &H->colliderJntSph.base);
    return n;
}
static float Overlap(void) {   /* by the game's own overlap function, on the game's own colliders */
    float o = 0; if (!Math3D_SphVsCylOverlap(&H->colliderJntSph.elements[0].dim.worldSphere, &gP->cylinder.dim, &o)) return 0; return o;
}
static void Frame(int x, int y, int btn) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state); GraphicsContext* g = play->state.gfxCtx;
    TwoHeadGfxArena* a[4] = { &g->polyOpa, &g->polyXlu, &g->overlay, &g->work };
    int i, c0 = HeadCopies(), u0 = sUpdates, updated; u32 gf = play->gameplayFrames; float push; Vec3f p0 = gP->actor.world.pos; float o0 = Overlap();
    for (i = 0; i < 4; i++) { a[i]->start = sPool[i]; a[i]->size = sizeof(sPool[i]); a[i]->p = sPool[i]; a[i]->d = (u8*)sPool[i] + sizeof(sPool[i]); }
    in->prev = in->cur; in->cur.button = btn; in->cur.stick_x = x; in->cur.stick_y = y;
    in->press.button = btn & ~in->prev.button; in->rel.button = ~btn & in->prev.button; in->rel.stick_x = x; in->rel.stick_y = y;
    Play_Main(&play->state);
    sF++;
    updated = sUpdates != u0;
    push = gP->actor.world.pos.z - p0.z;
    if (updated) { sPassCopies = c0; sPassPush = push; sPassOverlap = o0; if (c0 > sMaxCopies) { sMaxCopies = c0; sMaxPush = push; } }
    if (sLog) {
        printf("%4d %-6s pause=%2d freeze=%d letterbox=%2d | head copies %2d -> %2d (list %2d) | overlap %5.2f | Link z %8.2f -> %8.2f (%+7.2f)%s%s\n", sF,
               updated ? "UPDATE" : play->pauseCtx.state ? "menu" : (play->gameplayFrames != gf) ? "frozen" : "menu", play->pauseCtx.state, play->actorCtx.freezeFlashTimer,
               ShrinkWindow_Letterbox_GetSize(), c0, HeadCopies(), play->colChkCtx.colOCCount, o0, p0.z, gP->actor.world.pos.z, push,
               (gP->actor.bgCheckFlags & BGCHECKFLAG_WALL) ? " WALL" : "", (gP->actor.bgCheckFlags & BGCHECKFLAG_GROUND) ? "" : " in the air");
    }
}
static void Quad(double x0, double y0, double z0, double x1, double y1, double z1, double x2, double y2, double z2, double x3, double y3, double z3) {
    double a[3] = { x0, y0, z0 }, b[3] = { x1, y1, z1 }, c[3] = { x2, y2, z2 }, d[3] = { x3, y3, z3 }; Mesh_Quad(&sMesh, a, b, c, d, 0);
}
/* room: floor from z=-1500 to gap0, then from gap1 to 1500 (gap0==gap1: no gap; the hole has a floor 400 below); optional wall across z=wall facing Link */
static void World(int form, float linkZ, float gap0, float gap1, float wall, float boulderZ) {
    PlayState* play = &gPlay;
    Mesh_Clear(&sMesh);
    if (gap0 == gap1) Quad(-1500, 0, -1500, -1500, 0, 1500, 1500, 0, 1500, 1500, 0, -1500);
    else {
        Quad(-1500, 0, -1500, -1500, 0, gap0, 1500, 0, gap0, 1500, 0, -1500);
        Quad(-1500, 0, gap1, -1500, 0, 1500, 1500, 0, 1500, 1500, 0, gap1);
        Quad(-1500, -400, gap0, -1500, -400, gap1, 1500, -400, gap1, 1500, -400, gap0);
    }
    if (wall != 0) Quad(-1500, 0, wall, -1500, 300, wall, 1500, 300, wall, 1500, 0, wall);
    Mesh_Finish(&sMesh);
    Sim_LoadScene(&sMesh);
    play->sceneId = SCENE_ROMANYMAE;
    play->roomCtx.curRoom.roomShape = &sShape;
    play->objectCtx.spaceStart = sMenuRam; play->objectCtx.spaceEnd = sMenuRam + sizeof(sMenuRam);
    gActorOverlayTable[ACTOR_EN_HORSE].profile = &En_Horse_Profile;
    gActorOverlayTable[ACTOR_OBJ_HUGEBOMBIWA].profile = &Obj_Hugebombiwa_Profile;
    ShrinkWindow_Init(); Matrix_Init(&play->state); KaleidoScopeCall_Init(play); Skeleton(); Head(sFwd, sUp);
    gSim.camYaw = 0x8000;                                  /* stick up = toward the horse */
    Sim_Spawn(form, 0, 0, linkZ, 0x8000);
    gP->actor.draw = LinkDraw; gP->actor.shape.shadowDraw = NULL;
    H = (EnHorse*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_HORSE, 0, 0, 0, 0, 0, 0, ENHORSE_PARAMS(ENHORSE_PARAM_4000, ENHORSE_1));
    H->actor.shape.shadowDraw = NULL;
    R = NULL;
    if (boulderZ != 0) { R = (ObjHugebombiwa*)Actor_Spawn(&play->actorCtx, play, ACTOR_OBJ_HUGEBOMBIWA, 0, 0, boulderZ, 0, 0, 0, 0x7F); R->actor.draw = NoDraw; }
    sF = 0;
}
/* one whole pause: START, wait for the menu, START, wait until it has closed (state 0). Returns frames used. */
static int sClose = BTN_START;
static int PauseCycle(int x, int y) {
    int n = 0;
    Frame(x, y, BTN_START); n++;
    while (gPlay.pauseCtx.state != PAUSE_STATE_MAIN && n < 100) { Frame(x, y, 0); n++; }
    Frame(x, y, sClose); n++;
    while (gPlay.pauseCtx.state != PAUSE_STATE_OFF && n < 200) { Frame(x, y, 0); n++; }
    return n;
}
/* walk Link into the head until contact is steady */
static void Contact(int runFrames) {
    int i, l = sLog; sLog = 0;
    for (i = 0; i < 24; i++) Frame(0, 0, 0);
    for (i = 0; i < runFrames; i++) Frame(0, 127, 0);
    sLog = l;
}
/* the camera is not run, so the harness asks for the black bars the way Camera_UpdateInterface does (z_camera.c:1130) */
static void Bars(int size) { int i, l = sLog; sLog = 0; ShrinkWindow_Letterbox_SetSizeTarget(size); for (i = 0; i < 6; i++) Frame(0, 127, 0); sLog = l; }
static void Reset(void) { sMaxCopies = 0; sMaxPush = 0; }
static void Row(const char* name) { printf("%-62s | %2d copies | %+8.2f units in one frame\n", name, sMaxCopies, sMaxPush); }
static void After(int n) { int i; for (i = 0; i < n; i++) Frame(0, 0, 0); }
/* k menu visits with START pressed again on the first frame after each close */
static int Chain(int k, int y) { int i, n = 0; for (i = 0; i < k; i++) n += PauseCycle(0, y); return n; }

/* the same, but START comes one frame late each time, so the game updates once between visits */
static void ChainLate(int k, int y) { int i; for (i = 0; i < k; i++) { PauseCycle(0, y); Frame(0, y, 0); } }
static void Blow(int y) { sBlow = 1; Frame(0, y, 0); }

int main(int argc, char** argv) {
    const char* what = argc > 1 ? argv[1] : "help"; int i, k, form = PLAYER_FORM_HUMAN; char nm[96];
    int a2 = argc > 2 ? atoi(argv[2]) : 0;
    if (!strcmp(what, "base")) {
        World(form, 110, 0, 0, 0, 0); Contact(20);
        printf("Epona type %d scale %.5f head radius %d body radii %d %d mass %d | Link cylinder radius %d height %d mass %d\n", H->type, H->actor.scale.x,
               H->colliderJntSph.elements[0].dim.worldSphere.radius, H->colliderCylinder1.dim.radius, H->colliderCylinder2.dim.radius, H->actor.colChkInfo.mass, gP->cylinder.dim.radius, gP->cylinder.dim.height, gP->actor.colChkInfo.mass);
        for (i = 0; i < 6; i++) Frame(0, 127, 0);
    } else if (!strcmp(what, "blow")) {                    /* an enemy dies while Link touches the head: no menu involved */
        World(form, 110, 0, 0, 0, 0); Contact(20); Frame(0, 127, 0); Blow(127); for (i = 0; i < 8; i++) Frame(0, 127, 0);
    } else if (!strcmp(what, "pause")) {                   /* one ordinary pause; argument: black bar size */
        World(form, 110, 0, 0, 0, 0); Contact(20); if (a2) Bars(a2); Frame(0, 127, 0); PauseCycle(0, 127); for (i = 0; i < 3; i++) Frame(0, 127, 0);
    } else if (!strcmp(what, "chain")) {                   /* argument: number of menu visits */
        World(form, 110, 0, 0, 0, 0); Contact(20); Frame(0, 127, 0); k = Chain(a2, 127); printf("---- %d menu frames ----\n", k); for (i = 0; i < 3; i++) Frame(0, 127, 0);
    } else if (!strcmp(what, "table")) {
        static const int bars[] = { 0, 26, 27, 32 }; int b;
        sLog = 0;
        World(form, 110, 0, 0, 0, 0); Contact(20); Reset(); for (i = 0; i < 5; i++) Frame(0, 127, 0); Row("walking into the head, no trick");
        World(form, 110, 0, 0, 0, 0); Contact(20); Reset(); Blow(127); for (i = 0; i < 8; i++) Frame(0, 127, 0); Row("enemy dies (finishing blow), no menu");
        for (b = 0; b < 4; b++) {
            World(form, 110, 0, 0, 0, 0); Contact(20); if (bars[b]) Bars(bars[b]); Reset(); PauseCycle(0, 127); Frame(0, 127, 0); sprintf(nm, "one menu visit, black bars at %d", bars[b]); Row(nm);
        }
        World(form, 110, 0, 0, 0, 0); Contact(20); Bars(27); Reset(); Blow(127); Frame(0, 127, 0); PauseCycle(0, 127); for (i = 0; i < 8; i++) Frame(0, 127, 0); Row("enemy dies, START two frames later (in the freeze), bars at 27");
        for (k = 1; k <= 30; k += (k < 8) ? 1 : (k < 16 ? 4 : 5)) {
            int n; if (k == 1) { World(form, 110, 0, 0, 0, 0); Contact(20); Reset(); ChainLate(8, 127); Row("8 menu visits, START one frame late each time (largest push)"); }
            if (k == 1) { sClose = BTN_B; World(form, 110, 0, 0, 0, 0); Contact(20); Reset(); n = Chain(8, 127); Frame(0, 127, 0); sClose = BTN_START; sprintf(nm, " 8 menu visits back to back, closing with B (%d menu frames)", n); Row(nm); }
            World(form, 110, 0, 0, 0, 0); Contact(20); Reset(); n = Chain(k, 127); Frame(0, 127, 0); sprintf(nm, "%2d menu visits back to back (%d menu frames)", k, n); Row(nm);
        }
    } else if (!strcmp(what, "wall")) {                    /* a real wall 30 units behind Link */
        World(form, 60, 0, 0, 90, 0); Contact(20); Frame(0, 127, 0); k = sLog; sLog = 0; Chain(a2, 127); sLog = k; Frame(0, 127, 0); After(4);
    } else if (!strcmp(what, "gap")) {                     /* a hole behind Link, 120 units wide */
        World(form, 60, 75, 195, 0, 0); Contact(20); Frame(0, 127, 0); k = sLog; sLog = 0; Chain(a2, 127); sLog = k; Frame(0, 127, 0); After(6);
    } else if (!strcmp(what, "boulder")) {                 /* the real powder keg boulder behind Link; arguments: menu visits, bar size */
        int bs = argc > 3 ? atoi(argv[3]) : 0;
        World(form, 110, 0, 0, 0, 195);
        printf("boulder: radius %d height %d centre z %.0f mass %d (Link must cross z=%.0f)\n", R->collider.dim.radius, R->collider.dim.height, R->actor.world.pos.z, R->actor.colChkInfo.mass, R->actor.world.pos.z);
        Contact(20); if (bs) Bars(bs); Frame(0, 127, 0); k = sLog; sLog = 0; Chain(a2, 127); sLog = k; Frame(0, 127, 0); After(5);
    } else if (!strcmp(what, "late")) {                    /* boulder again, START one frame late each time */
        World(form, 110, 0, 0, 0, 195); Contact(20); k = sLog; sLog = 0; ChainLate(a2, 127); sLog = k; printf("after %d visits with one update in between:\n", a2); After(3);
    } else if (!strcmp(what, "plan")) {                    /* ../c022-2.plan.json played as fixed frame counts, without looking at the game's state */
        int v, n = 0; World(form, 110, 0, 0, 0, 195); Contact(20); sLog = 0; Reset();
        Frame(0, 127, BTN_START); n++;
        for (v = 1; v <= 9; v++) {
            for (i = 0; i < 11; i++, n++) Frame(0, 0, 0);
            Frame(0, 0, BTN_B); n++;
            for (i = 0; i < 6; i++, n++) Frame(0, 0, 0);
            printf("visit %d: menu state %d, head copies stored %2d, Link z %.2f\n", v, gPlay.pauseCtx.state, HeadCopies(), gP->actor.world.pos.z);
            if (v < 9) { Frame(0, 0, BTN_START); n++; }
        }
        printf("%d frames from the first START to the last closing frame\n", n); sLog = 1; After(10);
    } else if (!strcmp(what, "deep")) {                     /* how far into the head can Link get before the push? tries start distances and the frame A (roll) is pressed */
        float best[2] = { 0, 0 }, bz[2]; int bt[2], bf[2], z, t, f;
        sLog = 0;
        for (z = 100; z <= 260; z += 1) for (t = -1; t < 24; t++) {
            int kind = (t >= 0);
            World(form, z, 0, 0, 0, 0); for (f = 0; f < 24; f++) Frame(0, 0, 0);
            for (f = 0; f < 40; f++) { Frame(0, 127, (f == t) ? BTN_A : 0); if (Overlap() > best[kind]) { best[kind] = Overlap(); bz[kind] = z; bt[kind] = t; bf[kind] = f; } }
        }
        printf("running : deepest overlap %5.2f (start z %.0f, frame %d)\n", best[0], bz[0], bf[0]);
        printf("rolling : deepest overlap %5.2f (start z %.0f, A on frame %d, START on frame %d)\n", best[1], bz[1], bt[1], bf[1] + 1);
        for (k = 0; k < 2; k++) { World(form, bz[k], 0, 0, 0, 0); for (f = 0; f < 24; f++) Frame(0, 0, 0); for (f = 0; f <= bf[k]; f++) Frame(0, 127, (f == bt[k]) ? BTN_A : 0);
            Reset(); PauseCycle(0, 127); Frame(0, 127, 0); Row(k ? "one menu visit at the deepest rolling frame" : "one menu visit at the deepest running frame"); }
    } else if (!strcmp(what, "nod")) {                     /* the idle animation lowers the head onto a standing Link (synthetic head path) */
        sLog = 0; sUp = 100; World(form, 47, 0, 0, 0, 0); Contact(0); sLog = 1; Frame(0, 0, 0); Head(45, 45); Frame(0, 0, 0);
        k = sLog; sLog = 0; if (a2) Chain(a2, 0); sLog = k; for (i = 0; i < 3; i++) Frame(0, 0, 0);
    } else printf("usage: horse base | blow | pause [bars] | chain K | table | wall K | gap K | boulder K [bars] | late K | plan | deep | nod [K]\n");
    return 0;
}
